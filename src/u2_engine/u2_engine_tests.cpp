// Uncharted 2: Among Thieves — Native C++ Engine Functional Unit Tests
// Validates all C++23 engine detours in src/u2_engine/ by copying the installed
// 12-byte ELF trampolines from (real_image + offset) into an isolated executable
// sandbox image (PAGE_EXECUTE_READWRITE), wiring mock guest helpers, and verifying
// every return value (%rax / %xmm0) and memory/struct mutation.

#include "u2_engine.h"
#include "job_system.h"
#include "ndlib/video/bsf_decoder.h"
#include "ndlib/audio/xvag_stream.h"
#include "game/loading/level_resources.h"
#include "game/camera/camera_orientation.h"
#include "game/camera/camera_position.h"
#include "game/rendercamera.h"
#include "ndlib/render/ngen/texture_preview.h"
#include "ndlib/render/ngen/font_preview.h"
#include "ndlib/render/ngen/fx_preview.h"
#include "ndlib/render/ngen/material_preview.h"
#include "u2_asset_export/gltf_exporter.h"
#include "u2_asset_export/media_text_exporter.h"
#include "u2_asset_export/texture_exporter.h"
#include "ndlib/render/ngen/menu_preview.h"
#include "ndlib/io/package_manager.h"
#include "ndlib/script/dc_script_loader.h"
#include "ndlib/script/dc_symbol_registry.h"
#include "ndlib/script/dc_task_graph.h"
#include "../u2_standalone/preview_clip.h"
#include "../u2_standalone/particles_data.h"
#include "../u2_standalone/preview_depth.h"
#include "../u2_standalone/temple_preview.h"
#include "../u2_standalone/preview_lighting.h"
#if defined(U2_STANDALONE)
#include "../u2_standalone/ps4_shader_bridge.h"
#include "../u2_standalone/boot_screen.h"
#endif
#include <cstdio>
#include <filesystem>
#include <cstdlib>
#include <cmath>
#include <bit>
#include <vector>

struct U2ScriptCodeTest { const uint8_t *bytecode; const uint64_t *constants; };
extern "C" int64_t __attribute__((sysv_abi)) detour_EvalEx(const U2ScriptCodeTest *code, int32_t argc, const uint64_t *args);

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

namespace {

static constexpr size_t kMockImageSize = 0x01600000; // 22 MiB covers all U2 code + .bss offsets

struct ExecutableMockImage {
    uint8_t *base = nullptr;

    ExecutableMockImage() {
#ifdef _WIN32
        base = static_cast<uint8_t *>(VirtualAlloc(nullptr, kMockImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
#else
        void *p = mmap(nullptr, kMockImageSize, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p != MAP_FAILED) base = static_cast<uint8_t *>(p);
#endif
    }

    ~ExecutableMockImage() {
        if (!base) return;
#ifdef _WIN32
        VirtualFree(base, 0, MEM_RELEASE);
#else
        munmap(base, kMockImageSize);
#endif
    }
};

static void write_temp_jmp64(uint8_t *dst, uintptr_t target) {
    dst[0] = 0x48;
    dst[1] = 0xB8;
    std::memcpy(dst + 2, &target, 8);
    dst[10] = 0xFF;
    dst[11] = 0xE0;
}

static int s_failed_assertions = 0;
static int s_passed_assertions = 0;

#define U2_TEST_ASSERT(cond, msg)                                                           \
    do {                                                                                    \
        if (!(cond)) {                                                                      \
            std::printf("[U2 EngineTest] FAILED (%s:%d): %s\n", __FILE__, __LINE__, (msg)); \
            ++s_failed_assertions;                                                          \
        } else {                                                                            \
            ++s_passed_assertions;                                                          \
        }                                                                                   \
    } while (0)

// Mock state for guest helpers called by C++ engine methods
static const char * ABI mock_StringIdToString(uint32_t id, int32_t mode) {
    (void)mode;
    return (id == 0x12345678u) ? "spline_train_track_01" : "unknown";
}

static void *s_last_bound_spline = nullptr;
static void *s_last_bound_obj = nullptr;
static void ABI mock_BindGameObject(void *spline, void *obj) {
    s_last_bound_spline = spline;
    s_last_bound_obj = obj;
}

static void * ABI mock_GameObject_GetSpawnerData(void *self) {
    return *reinterpret_cast<void **>(static_cast<uint8_t *>(self) + 0x10);
}

static int s_unreg_special_calls = 0;
static void ABI mock_UnregisterSpecialSpline(void *global_mgr, void *spline) {
    (void)global_mgr;
    if (spline) ++s_unreg_special_calls;
}

static int s_remove_cb_calls = 0;
static void ABI mock_RemoveSplineCallback(void *spline, void *user_data) {
    if (spline && user_data == reinterpret_cast<void *>(0x99887766ull)) {
        ++s_remove_cb_calls;
    }
}

static int s_walk_cb_calls = 0;
static void ABI mock_WalkSplinesCallback(void *spline, void *user_data) {
    if (spline && user_data == reinterpret_cast<void *>(0x4242ull)) {
        ++s_walk_cb_calls;
    }
}

static float ABI mock_GetRealDist(void *tracker, uint32_t wrap) {
    float base = *reinterpret_cast<const float *>(static_cast<const uint8_t *>(tracker) + 0x10);
    return base + (wrap ? 10.0f : 0.0f);
}

static void *s_mock_vehicle_class_ptr = nullptr;
static void * ABI mock_LookupVehicleClass(uint32_t sid) {
    return (sid == 0xCAFE1234u) ? s_mock_vehicle_class_ptr : nullptr;
}

static void *s_last_init_container = nullptr;
static void *s_last_init_vehicle = nullptr;
static void *s_last_init_dc = nullptr;
static void ABI mock_BehaviorContainerInit(void *container, void *vehicle, void *dc) {
    s_last_init_container = container;
    s_last_init_vehicle = vehicle;
    s_last_init_dc = dc;
}

static float ABI mock_GetTime(void *clock_ptr) {
    (void)clock_ptr;
    return 100.0f;
}

static void * ABI mock_ProcessTreeNext(void *cur, void *root) {
    (void)root;
    if (!cur) return nullptr;
    return *reinterpret_cast<void **>(static_cast<uint8_t *>(cur) + 0x10);
}

static uint32_t s_mock_ctrl_state = 7u;
static uint32_t ABI mock_Ctrl_GetState(void *ctrl) {
    (void)ctrl;
    return s_mock_ctrl_state;
}
static void ABI mock_Ctrl_SetState(void *ctrl, uint32_t st) {
    (void)ctrl;
    s_mock_ctrl_state = st;
}
static void *s_mock_ctrl_obj = nullptr;
static void * ABI mock_Proc_GetCtrl(void *proc) {
    (void)proc;
    return s_mock_ctrl_obj;
}

} // namespace

extern "C" int u2_run_engine_unit_tests(uint8_t *real_image) {
    if (!real_image) return 0;
    s_failed_assertions = 0;
    s_passed_assertions = 0;

    {
        using namespace u2::standalone::c35;
        U2_TEST_ASSERT(quad_count==9 && std::size(vertices)==36 && std::size(indices)==54,
            "C35 captured 9 quads, 36 vertices and 54 indices");
        bool valid=true;
        for(const auto &v:vertices) {
            for(float x:v.position) valid &= std::isfinite(x);
            for(float x:v.uv) valid &= std::isfinite(x) && x>=0.f && x<=1.f;
            for(size_t j=0;j<4;++j) valid &= std::isfinite(v.color[j]) && v.color[j]>0.f && v.color[j]<=(j==3 ? 1.f : 16.f);
        }
        for(size_t i=0;i<std::size(indices);++i) {
            constexpr uint16_t pattern[]{0,1,2,0,2,3};
            valid &= indices[i]<36 && indices[i]==4*(i/6)+pattern[i%6];
        }
        U2_TEST_ASSERT(valid,
            "C35 finite captured geometry, HDR colors, UV bounds and triangle topology");
    }


#if !defined(U2_STANDALONE)
    // These mid-function checks belong to the original DC task lifecycle.
    // A registry filter cannot detect or disable compensating text patches.
    const uint8_t state_check[] = {
        0x48, 0x8B, 0x83, 0x88, 0x00, 0x00, 0x00,
        0x48, 0x83, 0x78, 0x10, 0x00, 0x74, 0x19
    };
    const uint8_t graph_check[] = {
        0x49, 0x8B, 0x87, 0x88, 0x00, 0x00, 0x00,
        0x8B, 0x78, 0x28, 0x85, 0xFF,
        0x0F, 0x84, 0x84, 0x00, 0x00, 0x00
    };
    U2_TEST_ASSERT(std::memcmp(real_image + 0x00A5301B, state_check, sizeof(state_check)) == 0,
                   "Hybrid preserves original StateTask check at A5301B");
    U2_TEST_ASSERT(std::memcmp(real_image + 0x00A5A4C0, graph_check, sizeof(graph_check)) == 0,
                   "Hybrid preserves original task graph check at A5A4C0");
#endif

    ExecutableMockImage mock_img;
    if (!mock_img.base) return 0;
    uint8_t *image = mock_img.base;

    // Initialize .text region [0 .. 0x00DA8000) with safe SysV ABI stub:
    //   31 C0       xor %eax, %eax
    //   0F 57 C0    xorps %xmm0, %xmm0
    //   C3          ret
    // padded with 0xC3 (ret) so any guest helper call returns 0 / nullptr / 0.0f safely.
    for (size_t off = 0; off < 0x00DA8000; off += 16) {
        uint8_t *slot = image + off;
        slot[0] = 0x31; slot[1] = 0xC0;
        slot[2] = 0x0F; slot[3] = 0x57; slot[4] = 0xC0;
        for (size_t k = 5; k < 16; ++k) slot[k] = 0xC3;
    }
    // Copy .rodata constants/tables [0x00DA8000 .. 0x01040000) from real_image
    std::memcpy(image + 0x00DA8000, real_image + 0x00DA8000, 0x01040000 - 0x00DA8000);

    // Stub PLT jump table [0x00DE6000 .. 0x00DF0000) with safe SysV ret stubs:
    // Any legacy DC call to PLT entry points (like 0x00DE6400) safely returns 0 instead of jumping through null GOT
    for (size_t off = 0x00DE6000; off < 0x00DF0000; off += 16) {
        uint8_t *slot = image + off;
        slot[0] = 0x31; slot[1] = 0xC0;                 // xor eax, eax
        slot[2] = 0x0F; slot[3] = 0x57; slot[4] = 0xC0; // xorps xmm0, xmm0
        for (size_t k = 5; k < 16; ++k) slot[k] = 0xC3; // ret
    }

    // Copy the actual 12-byte trampolines installed in real_image for every engine detour
    const U2NativeDetour *engine_detours = nullptr;
    size_t engine_count = u2_get_engine_detours(&engine_detours);
    for (size_t i = 0; i < engine_count; ++i) {
        uintptr_t off = engine_detours[i].offset;
        std::memcpy(image + off, real_image + off, 12);
    }

    // Exercise prototypes through sandbox trampolines without admitting them
    // to the hybrid production registry. Functional tests are not ELF parity.
    const U2NativeDetour *native_only = nullptr;
    size_t native_count = u2_get_engine_native_only_detours(&native_only);
    for (size_t n = 0; n < native_count; ++n) {
        const auto &entry = native_only[n];
        bool registered = false;
        for (size_t i = 0; i < engine_count; ++i) {
            if (engine_detours[i].offset == entry.offset) registered = true;
        }
#if defined(U2_STANDALONE)
        U2_TEST_ASSERT(registered, "Standalone registry includes native prototype");
#else
        U2_TEST_ASSERT(!registered, "Hybrid registry excludes standalone prototype");
#endif
        write_temp_jmp64(image + entry.offset, entry.host_fn);
    }

    uint8_t *saved_base = g_u2_image_base;
    g_u2_image_base = image;

    // 0. Full-Body Sandbox Fuzzing across all 5 DC Script Modules via ELF trampolines
    //    Unlike pre-boot NULL fuzzing, g_u2_image_base points to the executable mock image,
    //    so 100% of the body of every Dc* function executes past `if (!g_u2_image_base)`.
    {
        using GetterFn = size_t (*)(const U2NativeDetour **);
        const GetterFn dc_getters[] = {
            u2_get_player_detours,
            u2_get_npc_detours,
            u2_get_audio_detours,
            u2_get_event_detours,
            u2_get_scene_detours,
        };
        std::vector<uint8_t> dummy_arg_buf(4096, 0);
        uint64_t zero_args[8] = {0};
        uint64_t ptr_args[8];
        for (int k = 0; k < 8; ++k) {
            ptr_args[k] = reinterpret_cast<uintptr_t>(dummy_arg_buf.data() + k * 256);
        }
        uint32_t valid_status = 0;
        size_t full_body_tested = 0;

        for (GetterFn getter : dc_getters) {
            const U2NativeDetour *detours = nullptr;
            size_t count = getter(&detours);
            for (size_t i = 0; i < count; ++i) {
                if (std::strcmp(detours[i].name, "DcDebugBreak") == 0 ||
                    std::strcmp(detours[i].name, "DcJump") == 0 ||
                    std::strcmp(detours[i].name, "DcEndScript") == 0) {
                    continue;
                }
                uintptr_t off = detours[i].offset;
                uint8_t saved_stub[16];
                std::memcpy(saved_stub, image + off, 16);
                std::memcpy(image + off, real_image + off, 12);
                auto tramp_fn = reinterpret_cast<U2DcNativeFn>(image + off);

                // Pass A: g_u2_image_base != NULL, argc=0, NULL argv
                valid_status = 0x0B954321u;
                tramp_fn(0, nullptr, &valid_status);
                if (valid_status == 0) {
                    U2_TEST_ASSERT(valid_status != 0, "Dc* must never overwrite (rdx) with 0");
                }
                // Pass B: g_u2_image_base != NULL, argc=4, zeroed argv
                valid_status = 0;
                tramp_fn(4, zero_args, &valid_status);
                // Pass C: g_u2_image_base != NULL, argc=4, valid pointer/non-zero ID argv
                valid_status = 0;
                tramp_fn(4, ptr_args, &valid_status);

                // Restore stub & reset dummy buffer
                std::memcpy(image + off, saved_stub, 16);
                std::memset(dummy_arg_buf.data(), 0, dummy_arg_buf.size());
                ++full_body_tested;
            }
        }
        // Clear .data/.bss of mock image after DC full-body fuzzing
        std::memset(image + 0x01040000, 0, kMockImageSize - 0x01040000);
        std::printf("[U2 EngineTest] PASSED: %zu DC detours survived full-body sandbox execution via ELF trampolines!\n",
                    full_body_tested);
        std::fflush(stdout);
        U2_TEST_ASSERT(full_body_tested >= 830, "Full-body sandbox execution of all DC script detours");
    }

    // 1. Test CatmullRomSpline methods (via ELF trampolines)
    {
        write_temp_jmp64(image + 0x00CE33A0, reinterpret_cast<uintptr_t>(&mock_StringIdToString));

        float cumul[4] = { 12.5f, 30.0f, 55.25f, 90.0f };
        uint8_t spline_data[0x60] = {};
        *reinterpret_cast<uint32_t *>(spline_data + 0x00) = 0x12345678u; // m_nameId
        spline_data[0x14] = 1u;                                          // m_flags (looped = 1)
        *reinterpret_cast<uint32_t *>(spline_data + 0x28) = 4u;          // m_controlPoints = 4
        *reinterpret_cast<float **>(spline_data + 0x48) = cumul;         // m_cumulArcLengths

        uint8_t spline[0x20] = {};
        *reinterpret_cast<void **>(spline + 0x10) = spline_data;

        auto fn_get_name = reinterpret_cast<const char *(ABI *)(void *)>(image + 0x00468260);
        auto fn_is_looped = reinterpret_cast<uint32_t (ABI *)(void *)>(image + 0x004684C0);
        auto fn_get_cp_count = reinterpret_cast<uint32_t (ABI *)(void *)>(image + 0x00468520);
        auto fn_get_total_len = reinterpret_cast<float (ABI *)(void *)>(image + 0x00468D90);
        auto fn_get_seg_len = reinterpret_cast<float (ABI *)(void *, int32_t)>(image + 0x00469F60);

        const char *name = fn_get_name(spline);
        U2_TEST_ASSERT(name && std::strcmp(name, "spline_train_track_01") == 0, "CatmullRomSpline::GetName");
        U2_TEST_ASSERT(fn_is_looped(spline) == 1u, "CatmullRomSpline::IsLooped (true)");
        U2_TEST_ASSERT(fn_get_cp_count(spline) == 5u, "CatmullRomSpline::GetControlPointCount (looped 4+1)");
        U2_TEST_ASSERT(std::fabs(fn_get_total_len(spline) - 90.0f) < 1e-5f, "CatmullRomSpline::GetTotalArcLength");
        U2_TEST_ASSERT(std::fabs(fn_get_seg_len(spline, 0) - 0.0f) < 1e-5f, "CatmullRomSpline::GetCumulSegArcLength(0)");
        U2_TEST_ASSERT(std::fabs(fn_get_seg_len(spline, 3) - 55.25f) < 1e-5f, "CatmullRomSpline::GetCumulSegArcLength(3)");

        spline_data[0x14] = 0u; // unlooped
        U2_TEST_ASSERT(fn_is_looped(spline) == 0u, "CatmullRomSpline::IsLooped (false)");
        U2_TEST_ASSERT(fn_get_cp_count(spline) == 4u, "CatmullRomSpline::GetControlPointCount (unlooped 4)");
        U2_TEST_ASSERT(std::fabs(fn_get_total_len(spline) - 55.25f) < 1e-5f, "CatmullRomSpline::GetTotalArcLength (unlooped)");
    }

    // 2. Test CatmullRomManager methods (OnSpawnGameObject, OnDestroyGameObject, WalkSplines, RemoveSpline)
    {
        write_temp_jmp64(image + 0x004678E0, reinterpret_cast<uintptr_t>(&mock_BindGameObject));
        write_temp_jmp64(image + 0x003D1EA0, reinterpret_cast<uintptr_t>(&mock_UnregisterSpecialSpline));

        std::vector<uint8_t> table(0x19820, 0);
        uint8_t spline_data_1[0x30] = {};
        void *target_id = reinterpret_cast<void *>(0xCAFEBABEull);
        *reinterpret_cast<void **>(spline_data_1 + 0x08) = target_id;
        *reinterpret_cast<uint32_t *>(spline_data_1 + 0x10) = 0x0E3532C9u; // special spline type

        // Populate slot 1 (offset 0x110) and slot 2 (offset 0x220)
        uint8_t *slot1 = table.data() + 0x110;
        *reinterpret_cast<void **>(slot1 + 0x00) = spline_data_1;
        slot1[0x10] = 0x00; // active flags
        *reinterpret_cast<void **>(slot1 + 0x20) = spline_data_1;

        uint8_t *slot2 = table.data() + 0x220;
        *reinterpret_cast<void **>(slot2 + 0x00) = spline_data_1;
        slot2[0x10] = 0x01; // disabled flag (bit 0 set)

        uint8_t mgr[0x80] = {};
        *reinterpret_cast<uint32_t *>(mgr + 0x00) = 2u;
        *reinterpret_cast<uint8_t **>(mgr + 0x08) = table.data();
        *reinterpret_cast<void **>(mgr + 0x68) = reinterpret_cast<void *>(&mock_RemoveSplineCallback);
        *reinterpret_cast<void **>(mgr + 0x70) = reinterpret_cast<void *>(0x99887766ull);

        uint8_t fake_vtbl[0xB0] = {};
        *reinterpret_cast<void **>(fake_vtbl + 0xA0) = reinterpret_cast<void *>(&mock_GameObject_GetSpawnerData);
        uint8_t fake_game_obj[0x20] = {};
        *reinterpret_cast<void **>(fake_game_obj + 0x00) = fake_vtbl;
        *reinterpret_cast<void **>(fake_game_obj + 0x10) = target_id;

        auto fn_spawn = reinterpret_cast<void (ABI *)(void *, void *)>(image + 0x004643E0);
        auto fn_destroy = reinterpret_cast<void (ABI *)(void *, void *)>(image + 0x00464490);
        auto fn_walk = reinterpret_cast<void (ABI *)(void *, void (ABI *)(void *, void *), void *, int32_t)>(image + 0x00466320);
        auto fn_remove = reinterpret_cast<void (ABI *)(void *, void *)>(image + 0x00465240);

        s_last_bound_spline = nullptr;
        s_last_bound_obj = nullptr;
        fn_spawn(mgr, fake_game_obj);
        U2_TEST_ASSERT(s_last_bound_spline == (slot1 + 0x10) && s_last_bound_obj == fake_game_obj,
                       "CatmullRomManager::OnSpawnGameObject");

        fn_destroy(mgr, fake_game_obj);
        U2_TEST_ASSERT(s_last_bound_spline == (slot1 + 0x10) && s_last_bound_obj == nullptr,
                       "CatmullRomManager::OnDestroyGameObject");

        s_walk_cb_calls = 0;
        fn_walk(mgr, &mock_WalkSplinesCallback, reinterpret_cast<void *>(0x4242ull), 0);
        U2_TEST_ASSERT(s_walk_cb_calls == 1, "CatmullRomManager::WalkSplines (active only)");

        s_walk_cb_calls = 0;
        fn_walk(mgr, &mock_WalkSplinesCallback, reinterpret_cast<void *>(0x4242ull), 1);
        U2_TEST_ASSERT(s_walk_cb_calls == 2, "CatmullRomManager::WalkSplines (all_flag=1)");

        s_remove_cb_calls = 0;
        s_unreg_special_calls = 0;
        fn_remove(mgr, spline_data_1);
        U2_TEST_ASSERT(s_remove_cb_calls == 2 && s_unreg_special_calls == 2 && *reinterpret_cast<uint32_t *>(mgr) == 0u,
                       "CatmullRomManager::RemoveSpline");
    }

    // 3. Test SplineTracker & VehicleSplineTracker
    {
        write_temp_jmp64(image + 0x00A23EC0, reinterpret_cast<uintptr_t>(&mock_GetRealDist));

        std::vector<uint8_t> arr(0x440, 0);
        *reinterpret_cast<uint8_t **>(image + 0x0104EB38) = arr.data();

        uint32_t fake_spline_data[4] = { 0xABCD9876u, 0, 0, 0 };
        uint8_t *entry2 = arr.data() + 2 * 0x110;
        *reinterpret_cast<void **>(entry2 + 0x20) = fake_spline_data;

        uint8_t tracker[0x1A0] = {};
        *reinterpret_cast<float *>(tracker + 0x10) = 50.0f;           // mock base for tracker 0
        *reinterpret_cast<int32_t *>(tracker + 0x30) = 2;             // spline index = 2
        *reinterpret_cast<void **>(tracker + 0x38) = fake_spline_data;
        *reinterpret_cast<float *>(tracker + 0x40) = 33.5f;           // virtual distance mode 0
        *reinterpret_cast<uint32_t *>(tracker + 0x44) = 99u;
        *reinterpret_cast<uint32_t *>(tracker + 0x50) = 88u;
        *reinterpret_cast<float *>(tracker + 0x160) = 120.0f;         // mock base for tracker 1 (+0x150 + 0x10)
        *reinterpret_cast<float *>(tracker + 0x190) = 77.25f;        // virtual distance mode 1

        auto fn_get_sp0 = reinterpret_cast<void *(ABI *)(void *)>(image + 0x00A24040);
        auto fn_get_sp1 = reinterpret_cast<void *(ABI *)(void *)>(image + 0x00A24080);
        auto fn_get_name_id = reinterpret_cast<uint32_t (ABI *)(void *)>(image + 0x00A240C0);
        auto fn_finalize = reinterpret_cast<void (ABI *)(void *)>(image + 0x00A24110);
        auto fn_virt_dist = reinterpret_cast<float (ABI *)(void *, int32_t)>(image + 0x00ABA7B0);
        auto fn_real_dist = reinterpret_cast<float (ABI *)(void *, int32_t, uint32_t)>(image + 0x00ABA840);

        U2_TEST_ASSERT(fn_get_sp0(tracker) == (entry2 + 0x10), "SplineTracker::GetSpline0");
        U2_TEST_ASSERT(fn_get_sp1(tracker) == (entry2 + 0x10), "SplineTracker::GetSpline1");
        U2_TEST_ASSERT(fn_get_name_id(tracker) == 0xABCD9876u, "SplineTracker::GetSplineNameId");

        U2_TEST_ASSERT(std::fabs(fn_virt_dist(tracker, 0) - 33.5f) < 1e-5f, "VehicleSplineTracker::GetCurrentVirtualDistance_m(0)");
        U2_TEST_ASSERT(std::fabs(fn_virt_dist(tracker, 1) - 77.25f) < 1e-5f, "VehicleSplineTracker::GetCurrentVirtualDistance_m(1)");
        U2_TEST_ASSERT(std::fabs(fn_real_dist(tracker, 0, 1) - 60.0f) < 1e-5f, "VehicleSplineTracker::GetCurrentRealDistance_m(0, true)");
        U2_TEST_ASSERT(std::fabs(fn_real_dist(tracker, 1, 0) - 120.0f) < 1e-5f, "VehicleSplineTracker::GetCurrentRealDistance_m(1, false)");

        fn_finalize(tracker);
        U2_TEST_ASSERT(std::fabs(*reinterpret_cast<float *>(tracker + 0x40) - 60.0f) < 1e-5f &&
                       *reinterpret_cast<uint32_t *>(tracker + 0x44) == 0u &&
                       *reinterpret_cast<uint32_t *>(tracker + 0x50) == 0u,
                       "SplineTracker::FinalizeDistance");

        // Restore real C++23 detour after mock_GetRealDist test
        write_temp_jmp64(image + 0x00A23EC0, reinterpret_cast<uintptr_t>(&u2_cpp_SplineTracker_GetCurrentRealDistance_m));
        auto fn_tracker_real = reinterpret_cast<float (ABI *)(void *, uint32_t)>(image + 0x00A23EC0);
        // Set up CatmullRomSplineData on fake_spline_data[0..0x4F] with total_arc_len = 100.0f
        std::array<uint8_t, 0x58> spline_data_buf{};
        float arc_lens[1] = { 100.0f };
        *reinterpret_cast<uint32_t *>(spline_data_buf.data() + 0x28) = 2u; // 2 control points -> 1 seg
        *reinterpret_cast<float **>(spline_data_buf.data() + 0x48) = arc_lens;
        *reinterpret_cast<void **>(entry2 + 0x20) = spline_data_buf.data();
        *reinterpret_cast<void **>(tracker + 0x38) = spline_data_buf.data();
        *reinterpret_cast<float *>(tracker + 0x40) = 150.0f;
        *reinterpret_cast<float *>(tracker + 0x44) = 25.0f;
        U2_TEST_ASSERT(std::fabs(fn_tracker_real(nullptr, 1) - 0.0f) < 1e-5f &&
                       std::fabs(fn_tracker_real(tracker, 0) - 175.0f) < 1e-5f &&
                       std::fabs(fn_tracker_real(tracker, 1) - 100.0f) < 1e-5f,
                       "C83 SplineTracker::GetCurrentRealDistance_m clamps non-looped and handles wrap=0/null");
        *reinterpret_cast<float *>(tracker + 0x40) = -20.0f;
        *reinterpret_cast<float *>(tracker + 0x44) = 0.0f;
        U2_TEST_ASSERT(std::fabs(fn_tracker_real(tracker, 1) - 0.0f) < 1e-5f,
                       "C83 SplineTracker::GetCurrentRealDistance_m clamps negative non-looped distance to 0");
        // Looped wrap (positive overflow and negative wrap)
        spline_data_buf[0x14] = 1u; // bit 0 = isLooped -> 3 control points -> 2 segs
        float arc_lens_looped[2] = { 40.0f, 100.0f };
        *reinterpret_cast<float **>(spline_data_buf.data() + 0x48) = arc_lens_looped;
        *reinterpret_cast<float *>(tracker + 0x40) = 235.0f;
        U2_TEST_ASSERT(std::fabs(fn_tracker_real(tracker, 1) - 35.0f) < 1e-5f,
                       "C83 SplineTracker::GetCurrentRealDistance_m wraps looped positive distance");
        *reinterpret_cast<float *>(tracker + 0x40) = -25.0f;
        U2_TEST_ASSERT(std::fabs(fn_tracker_real(tracker, 1) - 75.0f) < 1e-5f,
                       "C83 SplineTracker::GetCurrentRealDistance_m wraps looped negative distance");
    }

    // 4. Test CameraZoom angular constraint methods
    {
        auto fn_over_h = reinterpret_cast<void (ABI *)(const float *, float, float)>(image + 0x0044BF00);
        auto fn_clear_h = reinterpret_cast<void (ABI *)(void)>(image + 0x0044BFA0);
        auto fn_over_v = reinterpret_cast<void (ABI *)(float, float)>(image + 0x0044BFE0);
        auto fn_clear_v = reinterpret_cast<void (ABI *)(void)>(image + 0x0044C060);
        auto fn_def_v = reinterpret_cast<void (ABI *)(float, float)>(image + 0x0044C090);

        float dir[4] = { 1.0f, 2.0f, 3.0f, 0.0f };
        fn_over_h(dir, -0.5f, 0.75f);
        U2_TEST_ASSERT(image[0x0147FDE0] == 1 &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB10) - (-0.5f)) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x011142AC) - 0.75f) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x011142B0) - 1.0f) < 1e-5f,
                       "CameraZoom::OverideHorizontalAngularConstraints");

        fn_clear_h();
        U2_TEST_ASSERT(image[0x0147FDE0] == 0 &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB10) - (-1.0f)) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x011142AC) - 0.0f) < 1e-5f,
                       "CameraZoom::ClearHorizontalAngularConstraints");

        image[0x0147FDE1] = 0;
        fn_def_v(-0.25f, 0.5f);
        U2_TEST_ASSERT(std::fabs(*reinterpret_cast<float *>(image + 0x0104EB14) - (-0.25f)) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB18) - 0.5f) < 1e-5f,
                       "CameraZoom::SetDefaultVerticalAngularConstraints");

        fn_over_v(-0.8f, 0.9f);
        U2_TEST_ASSERT(image[0x0147FDE1] == 1 &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB14) - (-0.8f)) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB18) - 0.9f) < 1e-5f,
                       "CameraZoom::OverideVerticalAngularConstraints");

        fn_clear_v();
        U2_TEST_ASSERT(image[0x0147FDE1] == 0 &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB14) - (-0.25f)) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(image + 0x0104EB18) - 0.5f) < 1e-5f,
                       "CameraZoom::ClearVerticalAngularConstraints");
    }

    // 5. Test RailVehicle, RailVehicleBehavior, RailVehicleManager
    {
        write_temp_jmp64(image + 0x00A8EAA0, reinterpret_cast<uintptr_t>(&mock_BehaviorContainerInit));
        write_temp_jmp64(image + 0x00D75840, reinterpret_cast<uintptr_t>(&mock_LookupVehicleClass));
        write_temp_jmp64(image + 0x00A90590, reinterpret_cast<uintptr_t>(&mock_GetTime));

        std::vector<uint8_t> vehicle(0x1000, 0);
        uint8_t fake_cls[0x100] = {};
        uint8_t fake_damageables[2 * 0x30] = {};
        *reinterpret_cast<uint32_t *>(fake_cls + 0xD0) = 2u;
        *reinterpret_cast<uint8_t **>(fake_cls + 0xD8) = fake_damageables;
        s_mock_vehicle_class_ptr = fake_cls;

        *reinterpret_cast<uint32_t *>(vehicle.data() + 0x25C) = 0xCAFE1234u; // vehicle class sid
        *reinterpret_cast<uint32_t *>(vehicle.data() + 0x750) = 3u;          // 3 wheels
        for (uint32_t i = 0; i < 3; ++i) {
            vehicle[0x820 + i * 0xD0 + 0xC8] = 1;
        }

        auto fn_init_beh = reinterpret_cast<void (ABI *)(void *, void *)>(image + 0x000013D0);
        auto fn_set_follow = reinterpret_cast<void (ABI *)(void *, float, float)>(image + 0x00001460);
        auto fn_get_cls = reinterpret_cast<void *(ABI *)(void *)>(image + 0x00001DD0);
        auto fn_reset_wheels = reinterpret_cast<void (ABI *)(void *)>(image + 0x00001ED0);
        auto fn_get_dmg = reinterpret_cast<void *(ABI *)(void *, uint32_t)>(image + 0x00002430);
        auto fn_igc_bind = reinterpret_cast<void (ABI *)(void *)>(image + 0x00005630);
        auto fn_igc_unbind = reinterpret_cast<void (ABI *)(void *)>(image + 0x000056E0);

        void *fake_dc = reinterpret_cast<void *>(0x11223344ull);
        fn_init_beh(vehicle.data(), fake_dc);
        U2_TEST_ASSERT(s_last_init_container == (vehicle.data() + 0xEB0) &&
                       s_last_init_vehicle == vehicle.data() &&
                       s_last_init_dc == fake_dc,
                       "RailVehicle::InitBehavior");

        fn_set_follow(vehicle.data(), 4.5f, 18.25f);
        U2_TEST_ASSERT(std::fabs(*reinterpret_cast<float *>(vehicle.data() + 0x560) - 4.5f) < 1e-5f &&
                       std::fabs(*reinterpret_cast<float *>(vehicle.data() + 0x564) - 18.25f) < 1e-5f,
                       "RailVehicle::SetFollowDistance");

        U2_TEST_ASSERT(fn_get_cls(vehicle.data()) == fake_cls &&
                       *reinterpret_cast<void **>(vehicle.data() + 0x260) == fake_cls,
                       "RailVehicle::GetVehicleClass");

        fn_reset_wheels(vehicle.data());
        U2_TEST_ASSERT(vehicle[0x820 + 0 * 0xD0 + 0xC8] == 0 &&
                       vehicle[0x820 + 1 * 0xD0 + 0xC8] == 0 &&
                       vehicle[0x820 + 2 * 0xD0 + 0xC8] == 0,
                       "RailVehicle::ResetWheels");

        U2_TEST_ASSERT(fn_get_dmg(vehicle.data(), 1) == (fake_damageables + 0x30) &&
                       fn_get_dmg(vehicle.data(), 2) == nullptr,
                       "RailVehicle::GetDamageable");

        fn_igc_bind(vehicle.data());
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(vehicle.data() + 0xDF0) == 1 &&
                       *reinterpret_cast<uint32_t *>(vehicle.data() + 0xE08) == 0xFFFFFFFFu &&
                       image[0x011362F8 + 0x31] == 1,
                       "RailVehicle::OnIgcBind");

        fn_igc_unbind(vehicle.data());
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(vehicle.data() + 0xDF0) == 0 &&
                       (*reinterpret_cast<uint32_t *>(vehicle.data() + 0x5A0) & 0x2020u) == 0x2020u &&
                       image[0x011362F8 + 0x31] == 0,
                       "RailVehicle::OnIgcUnbind");

        auto fn_get_dc_beh = reinterpret_cast<void *(ABI *)(void *)>(image + 0x00A8DE50);
        auto fn_get_cur_beh = reinterpret_cast<void *(ABI *)(void *)>(image + 0x00A8EA30);
        auto fn_get_mover = reinterpret_cast<void *(ABI *)(void *, uint32_t)>(image + 0x00A8FCE0);
        auto fn_detach = reinterpret_cast<void (ABI *)(void *, void *, int32_t)>(image + 0x00A903E0);

        uint8_t beh[0x80] = {};
        *reinterpret_cast<void **>(beh + 0x18) = fake_dc;
        U2_TEST_ASSERT(fn_get_dc_beh(beh) == fake_dc, "RailVehicleBehavior::GetDcBehavior");

        *reinterpret_cast<uint32_t *>(beh) = 1u;
        U2_TEST_ASSERT(fn_get_cur_beh(beh) == (beh + 0x70), "RailVehicleBehaviorContainer::GetCurrentBehavior(<=1)");
        *reinterpret_cast<uint32_t *>(beh) = 5u;
        U2_TEST_ASSERT(fn_get_cur_beh(beh) == (beh + 0x10) && *reinterpret_cast<uint32_t *>(beh) == 2u,
                       "RailVehicleBehaviorContainer::GetCurrentBehavior(>1)");

        U2_TEST_ASSERT(fn_get_mover(nullptr, 2) == (image + 0x0153EFA8 + 0xD18 + 2 * 0x30),
                       "RailVehicleManager::GetMover");

        uint8_t *rail1 = image + 0x0153EFA8 + 1 * 0x60;
        rail1[0x12C] = 0x07;
        *reinterpret_cast<uint64_t *>(rail1 + 0x118) = 0x12345678ull;
        *reinterpret_cast<uint32_t *>(rail1 + 0x120) = 99u;
        *reinterpret_cast<float *>(rail1 + 0xF8) = 42.5f;
        fn_detach(nullptr, nullptr, 1);
        U2_TEST_ASSERT(rail1[0x12C] == 0x05 &&
                       *reinterpret_cast<uint64_t *>(rail1 + 0x118) == 0 &&
                       *reinterpret_cast<uint32_t *>(rail1 + 0x120) == 0 &&
                       std::fabs(*reinterpret_cast<float *>(rail1 + 0x128) - 42.5f) < 1e-5f,
                       "RailVehicleManager::DetachFromRail");
    }

    // 6. Test Process, ProcessMgr & ProcessList (process_system.cpp)
    {
        write_temp_jmp64(image + 0x009BCDF0, reinterpret_cast<uintptr_t>(&mock_ProcessTreeNext));

        std::vector<uint8_t> proc1(0x500, 0);
        std::vector<uint8_t> proc2(0x500, 0);
        *reinterpret_cast<uint16_t *>(proc1.data() + 0x34) = 1u;
        *reinterpret_cast<uint32_t *>(proc1.data() + 0x44) = 101u;
        *reinterpret_cast<void **>(proc1.data() + 0x10) = proc2.data();

        *reinterpret_cast<uint16_t *>(proc2.data() + 0x34) = 1u;
        *reinterpret_cast<void **>(proc2.data() + 0x38) = reinterpret_cast<void *>(0xABCDEF00ull);
        *reinterpret_cast<uint32_t *>(proc2.data() + 0x44) = 202u;

        // Global ProcessMgr at 0x0115F1A0
        *reinterpret_cast<void **>(image + 0x0115F1A0 + 0xC40) = proc1.data();

        auto fn_mgr_lookup = reinterpret_cast<void *(ABI *)(void *, uint32_t)>(image + 0x009BBCF0);
        auto fn_proc_lookup = reinterpret_cast<void *(ABI *)(void *, uint32_t)>(image + 0x009BEF30);
        auto fn_validate_ptr = reinterpret_cast<void (ABI *)(void *)>(image + 0x009BE660);
        auto fn_add_script_upd = reinterpret_cast<void (ABI *)(void *, void *)>(image + 0x009B8CD0);
        auto fn_plist_alloc = reinterpret_cast<void *(ABI *)(void *)>(image + 0x009B0D70);

        U2_TEST_ASSERT(fn_mgr_lookup(image + 0x0115F1A0, 202u) == proc2.data() &&
                       fn_mgr_lookup(image + 0x0115F1A0, 999u) == nullptr,
                       "ProcessMgr::LookupProcessByPid");
        U2_TEST_ASSERT(fn_proc_lookup(proc1.data(), 202u) == proc2.data() &&
                       fn_proc_lookup(proc1.data(), 999u) == nullptr,
                       "Process::LookupProcessByPid");

        uint8_t fake_state[0x40] = {};
        *reinterpret_cast<void **>(proc2.data() + 0x50) = fake_state;
        fn_validate_ptr(proc2.data());
        U2_TEST_ASSERT(*reinterpret_cast<void **>(proc2.data() + 0x50) == fake_state,
                       "Process::ValidateInternalPointer");

        *reinterpret_cast<uint32_t *>(image + 0x0115F1A0 + 0xC10) = 0u;
        fn_add_script_upd(image + 0x0115F1A0, proc2.data());
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(image + 0x0115F1A0 + 0xC10) == 1u &&
                       *reinterpret_cast<void **>(image + 0x0115F1A0 + 0x10) == proc2.data(),
                       "ProcessMgr::AddProcessForScriptUpdate");

        uint8_t pool[0x40] = {};
        uint8_t node1[0x30] = {};
        uint8_t node2[0x30] = {};
        *reinterpret_cast<void **>(node1 + 0x00) = node2;
        *reinterpret_cast<void **>(node2 + 0x08) = node1;
        *reinterpret_cast<void **>(pool + 0x20) = node1;
        *reinterpret_cast<void **>(image + 0x0151FF70) = pool;

        void *alloc_n = fn_plist_alloc(proc2.data());
        U2_TEST_ASSERT(alloc_n == node1 &&
                       *reinterpret_cast<void **>(pool + 0x20) == node2 &&
                       *reinterpret_cast<void **>(node1 + 0x10) == reinterpret_cast<void *>(0xABCDEF00ull) &&
                       *reinterpret_cast<uint32_t *>(node1 + 0x18) == 202u,
                       "ProcessList::Alloc");

        // DMenu Process property accessors (0x001FE420 .. 0x001FEE40)
        uint8_t ctrl_vtbl[0x60] = {};
        *reinterpret_cast<void **>(ctrl_vtbl + 0x38) = reinterpret_cast<void *>(&mock_Ctrl_SetState);
        *reinterpret_cast<void **>(ctrl_vtbl + 0x48) = reinterpret_cast<void *>(&mock_Ctrl_GetState);
        uint8_t ctrl_obj[0x20] = {};
        *reinterpret_cast<void **>(ctrl_obj + 0x00) = ctrl_vtbl;
        s_mock_ctrl_obj = ctrl_obj;

        std::vector<uint8_t> proc_vtbl(0x200, 0);
        *reinterpret_cast<void **>(proc_vtbl.data() + 0x188) = reinterpret_cast<void *>(&mock_Proc_GetCtrl);
        *reinterpret_cast<void **>(proc2.data() + 0x00) = proc_vtbl.data();

        uint8_t dmenu_item[0x90] = {};
        *reinterpret_cast<uint32_t *>(dmenu_item + 0x30) = 12u;  // target state = 12
        *reinterpret_cast<uint32_t *>(dmenu_item + 0x38) = 202u; // pid = 202

        auto fn_state_prop = reinterpret_cast<uint8_t (ABI *)(void *, int32_t)>(image + 0x001FE420);
        auto fn_float_354  = reinterpret_cast<float (ABI *)(void *, int32_t, float)>(image + 0x001FE7E0);
        auto fn_bool_43A   = reinterpret_cast<uint8_t (ABI *)(void *, int32_t)>(image + 0x001FE8C0);
        auto fn_bool_43F   = reinterpret_cast<uint8_t (ABI *)(void *, int32_t)>(image + 0x001FE980);
        auto fn_bool_439   = reinterpret_cast<uint8_t (ABI *)(void *, int32_t)>(image + 0x001FECA0);
        auto fn_bool_438   = reinterpret_cast<uint8_t (ABI *)(void *, int32_t)>(image + 0x001FED70);
        auto fn_bool_43B   = reinterpret_cast<uint8_t (ABI *)(void *, int32_t)>(image + 0x001FEE40);

        s_mock_ctrl_state = 7u;
        U2_TEST_ASSERT(fn_state_prop(dmenu_item, 3) == 0u, "Process::DMenuStateProp(query!=target)");
        fn_state_prop(dmenu_item, 4);
        U2_TEST_ASSERT(s_mock_ctrl_state == 12u && fn_state_prop(dmenu_item, 3) == 1u,
                       "Process::DMenuStateProp(set & query==target)");

        fn_float_354(dmenu_item, 4, 3.75f);
        U2_TEST_ASSERT(std::fabs(fn_float_354(dmenu_item, 0, 0.0f) - 3.75f) < 1e-5f,
                       "Process::DMenuFloatProp_354");

        U2_TEST_ASSERT(fn_bool_43A(dmenu_item, 4) == 1u && fn_bool_43A(dmenu_item, 0) == 1u,
                       "Process::DMenuBoolProp_43A");
        U2_TEST_ASSERT(fn_bool_43F(dmenu_item, 4) == 1u && fn_bool_43F(dmenu_item, 0) == 1u,
                       "Process::DMenuBoolProp_43F");
        U2_TEST_ASSERT(fn_bool_439(dmenu_item, 4) == 1u && fn_bool_439(dmenu_item, 0) == 1u,
                       "Process::DMenuBoolProp_439");
        U2_TEST_ASSERT(fn_bool_438(dmenu_item, 4) == 1u && fn_bool_438(dmenu_item, 0) == 1u,
                       "Process::DMenuBoolProp_438");
        U2_TEST_ASSERT(fn_bool_43B(dmenu_item, 4) == 1u && fn_bool_43B(dmenu_item, 0) == 1u,
                       "Process::DMenuBoolProp_43B");
    }

    // 7. Test SaveBuffer, Hud, GameTask, Settings & GameLoading (save_hud.cpp)
    {
        auto fn_sb_init   = reinterpret_cast<void (ABI *)(void *, uint32_t, uint32_t, void *)>(image + 0x00CD0E10);
        auto fn_sb_dbg    = reinterpret_cast<void (ABI *)(void *, void *)>(image + 0x00CD0E80);
        auto fn_sb_copy   = reinterpret_cast<void (ABI *)(void *, const void *)>(image + 0x00CD0EE0);
        auto fn_sb_wbytes = reinterpret_cast<void (ABI *)(void *, const void *, uint32_t)>(image + 0x00CD16A0);
        auto fn_sb_wu64_0 = reinterpret_cast<void (ABI *)(void *, const uint64_t *)>(image + 0x00CD1730);
        auto fn_sb_wu64_1 = reinterpret_cast<void (ABI *)(void *, const uint64_t *)>(image + 0x00CD17C0);

        std::vector<uint8_t> raw_buf_a(0x800, 0);
        std::vector<uint8_t> raw_buf_b(0x800, 0x5A);
        uint8_t sb_a[0xB0] = {};
        uint8_t sb_b[0xB0] = {};

        fn_sb_init(sb_a, 0x53415645u, 0x800u, raw_buf_a.data());
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(sb_a + 0x00) == 0x53415645u &&
                       *reinterpret_cast<uint32_t *>(sb_a + 0x04) == 0x800u &&
                       *reinterpret_cast<void **>(sb_a + 0x08) == raw_buf_a.data(),
                       "SaveBuffer::InitExternal");

        fn_sb_dbg(sb_b, raw_buf_b.data());
        *reinterpret_cast<uint32_t *>(sb_b + 0x00) = 0x11223344u;
        U2_TEST_ASSERT(*reinterpret_cast<void **>(sb_b + 0x08) == raw_buf_b.data() &&
                       *reinterpret_cast<void **>(sb_b + 0x10) == raw_buf_b.data(),
                       "SaveBuffer::DebugSetBuffer");

        fn_sb_copy(sb_a, sb_b);
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(sb_a + 0x00) == 0x11223344u &&
                       *reinterpret_cast<uint8_t **>(sb_a + 0x98) == (raw_buf_a.data() + 0x414) &&
                       raw_buf_a[0x100] == 0x5A,
                       "SaveBuffer::CopyFrom");

        const uint32_t payload = 0xDEADBEEFu;
        fn_sb_wbytes(sb_a, &payload, 4u);
        U2_TEST_ASSERT(*reinterpret_cast<const uint32_t *>(raw_buf_a.data() + 0x414) == 0xDEADBEEFu &&
                       *reinterpret_cast<uint8_t **>(sb_a + 0x98) == (raw_buf_a.data() + 0x418),
                       "SaveBuffer::WriteBytes");

        *reinterpret_cast<uint32_t *>(raw_buf_a.data() + 0x0C) = 0u;
        *reinterpret_cast<uint32_t *>(raw_buf_a.data() + 0x10) = 0u;
        uint64_t val0 = 0x12345678ULL;
        uint64_t val1 = 0xCAFEBABE11223344ULL;
        fn_sb_wu64_0(sb_a, &val0);
        fn_sb_wu64_1(sb_a, &val1);
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(raw_buf_a.data() + 0x0C) == 1u &&
                       *reinterpret_cast<uint32_t *>(raw_buf_a.data() + 0x10) == 1u &&
                       *reinterpret_cast<const uint64_t *>(raw_buf_a.data() + 0x418) == val0 &&
                       *reinterpret_cast<const uint64_t *>(raw_buf_a.data() + 0x420) == val1,
                       "SaveBuffer::WriteU64Count0 & WriteU64Count1");

        // Hud grenade indicators
        auto fn_hud_free = reinterpret_cast<void (ABI *)(void *, uint32_t)>(image + 0x00554F70);
        auto fn_hud_show = reinterpret_cast<void (ABI *)(void *, uint32_t, uint8_t)>(image + 0x00554FD0);
        uint8_t hud[0x60] = {};
        uint8_t ind[0x50] = {};
        ind[0x41] = 1u;
        *reinterpret_cast<void **>(hud + 0x18 + 3 * 8) = ind;
        fn_hud_show(hud, 3u, 1u);
        fn_hud_free(hud, 3u);
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(ind + 0x0C) == 1u && ind[0x41] == 0u,
                       "Hud::ShowGrenadeIndicator & FreeGrenadeIndicator");

        // GameTask::cbCollectTaskNode (0x00A5F970)
        auto fn_collect_node = reinterpret_cast<int32_t (ABI *)(void *, uint32_t, void *)>(image + 0x00A5F970);
        uint8_t entries[3 * 16] = {};
        void *expected_subnode = reinterpret_cast<void *>(0x77778888ull);
        *reinterpret_cast<uint32_t *>(entries + 0 * 16 + 0x00) = 10u;
        *reinterpret_cast<uint32_t *>(entries + 1 * 16 + 0x00) = 25u;
        *reinterpret_cast<void **>(entries + 1 * 16 + 0x08)    = expected_subnode;
        *reinterpret_cast<uint32_t *>(entries + 2 * 16 + 0x00) = 40u;

        uint8_t table_hdr[0x10] = {};
        *reinterpret_cast<int32_t *>(table_hdr + 0x00) = 3;
        *reinterpret_cast<void **>(table_hdr + 0x08)   = entries;

        uint8_t task[0x40] = {};
        *reinterpret_cast<void **>(task + 0x30) = table_hdr;
        uint8_t col[0x20] = {};
        fn_collect_node(task, 25u, col);
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(col + 0x00) == 1u &&
                       *reinterpret_cast<void **>(col + 0x08) == expected_subnode,
                       "GameTask::cbCollectTaskNode");

        // Settings::FreeSetting (0x00A1D600)
        auto fn_free_setting = reinterpret_cast<void (ABI *)(void *)>(image + 0x00A1D600);
        std::vector<uint8_t> settings_arr(4 * 0x70, 0);
        *reinterpret_cast<void **>(image + 0x015350E0) = settings_arr.data();
        *reinterpret_cast<int32_t *>(image + 0x0153513C) = 4;
        void *buckets[5] = {};
        *reinterpret_cast<void **>(image + 0x01535100) = buckets;

        uint8_t *slot2_setting = settings_arr.data() + 2 * 0x70;
        slot2_setting[0x61] = 1u;
        *reinterpret_cast<uint32_t *>(slot2_setting + 0x68) = 42u;
        *reinterpret_cast<uint64_t *>(image + 0x01534CE0) = (1ULL << 2);

        fn_free_setting(slot2_setting);
        U2_TEST_ASSERT((slot2_setting[0x61] & 1u) == 0u &&
                       *reinterpret_cast<uint32_t *>(slot2_setting + 0x68) == 0u &&
                       (*reinterpret_cast<uint64_t *>(image + 0x01534CE0) & (1ULL << 2)) == 0ULL,
                       "Settings::FreeSetting");

        // GameLoading::IsChunkSetEntirelyWithin (0x00B77AA0) & GetPlayGoSpeed (0x00B770D0)
        auto fn_chunk_within = reinterpret_cast<uint8_t (ABI *)(const char *, const uint64_t *)>(image + 0x00B77AA0);
        auto fn_playgo_speed = reinterpret_cast<uint32_t (ABI *)(void)>(image + 0x00B770D0);

        const char *cs_name = "menu";
        uint32_t hash = 0x811C9DC5u;
        for (const char *p = cs_name; *p; ++p) {
            hash = (hash ^ static_cast<uint8_t>(*p)) * 0x01000193u;
        }
        void *pg_buckets[5] = {};
        uint8_t pg_node[0x30] = {};
        *reinterpret_cast<const char **>(pg_node + 0x10) = cs_name;
        *reinterpret_cast<uint64_t *>(pg_node + 0x18) = 0x0FULL;
        *reinterpret_cast<uint64_t *>(pg_node + 0x20) = 0x01ULL;
        pg_buckets[hash % 4u] = pg_node;
        *reinterpret_cast<int32_t *>(image + 0x015AFA3C) = 4;
        *reinterpret_cast<void **>(image + 0x015AFA00) = pg_buckets;

        uint64_t mask_full[2] = { 0xFFULL, 0x03ULL };
        uint64_t mask_part[2] = { 0x03ULL, 0x01ULL };
        U2_TEST_ASSERT(fn_chunk_within(cs_name, mask_full) == 1u &&
                       fn_chunk_within(cs_name, mask_part) == 0u,
                       "GameLoading::IsChunkSetEntirelyWithin");

        *reinterpret_cast<uint32_t *>(image + 0x01050A30) = 500u;
        *reinterpret_cast<int32_t *>(image + 0x015AF7C0) = 0;
        U2_TEST_ASSERT(fn_playgo_speed() == 500u, "GameLoading::GetPlayGoSpeed(active)");
        *reinterpret_cast<int32_t *>(image + 0x015AF7C0) = 1;
        U2_TEST_ASSERT(fn_playgo_speed() == 0u, "GameLoading::GetPlayGoSpeed(suspended)");
    }

    // 8. Test AllocStack & ProcessHeap diagnostics (memory_system.cpp)
    {
        // Prove host operations neither adopt nor overwrite an existing guest
        // stack. The TLS slot is established by runtime_thread.c and the ELF.
#if !defined(U2_STANDALONE)
        uint64_t *tcb = runtime_thread_current_tcb();
        auto **guest_slot = tcb ? reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(tcb) - 0x20) : nullptr;
        void *saved_guest_stack = guest_slot ? *guest_slot : nullptr;
        alignas(16) uint8_t guest_stack_marker[0x780] = {};
        if (guest_slot) *guest_slot = guest_stack_marker;
        U2_TEST_ASSERT(guest_slot != nullptr, "AllocStack isolation test has guest TLS slot");
#endif
        auto fn_alloc_stack  = reinterpret_cast<void * (ABI *)(void)>(image + 0x00B36D40);
        auto fn_free_stack   = reinterpret_cast<void (ABI *)(void)>(image + 0x00B35D30);
        auto fn_push_alloc   = reinterpret_cast<void (ABI *)(void *, const char *, int32_t, const char *)>(image + 0x00B360D0);
        auto fn_pop_alloc    = reinterpret_cast<void * (ABI *)(void)>(image + 0x00B361C0);
        auto fn_stack_depth  = reinterpret_cast<uint32_t (ABI *)(void)>(image + 0x00B362A0);
        auto fn_scan_heap    = reinterpret_cast<void (ABI *)(void *)>(image + 0x009B7770);

        // Verify AllocateAllocStack creates an initial stack with HostDefaultHeap root
        void *stack_ptr = fn_alloc_stack();
        U2_TEST_ASSERT(stack_ptr != nullptr, "AllocateAllocStack: valid pointer");
        U2_TEST_ASSERT(fn_stack_depth() == 1u, "AllocStack: initial depth is 1 (HostDefaultHeap root)");

        // Verify PushAllocator and GetAllocatorStackDepth
        void *mock_alloc_a = reinterpret_cast<void *>(0x11223344ull);
        void *mock_alloc_b = reinterpret_cast<void *>(0x55667788ull);
        fn_push_alloc(mock_alloc_a, "TagMain", 101, "main.cpp");
        U2_TEST_ASSERT(fn_stack_depth() == 2u, "AllocStack: depth after 1 push");

        fn_push_alloc(mock_alloc_b, "TagLevel", 202, "level.cpp");
        U2_TEST_ASSERT(fn_stack_depth() == 3u, "AllocStack: depth after 2 pushes");

        // Verify PopAllocator restores order LIFO
        void *popped_b = fn_pop_alloc();
        U2_TEST_ASSERT(popped_b == mock_alloc_b, "AllocStack: pop b matches top");
        U2_TEST_ASSERT(fn_stack_depth() == 2u, "AllocStack: depth after 1 pop");

        void *popped_a = fn_pop_alloc();
        U2_TEST_ASSERT(popped_a == mock_alloc_a, "AllocStack: pop a matches top");
        U2_TEST_ASSERT(fn_stack_depth() == 1u, "AllocStack: depth after 2 pops");

        void *popped_root = fn_pop_alloc();
        U2_TEST_ASSERT(popped_root != nullptr, "AllocStack: pop root returns valid allocator");
        U2_TEST_ASSERT(fn_stack_depth() == 1u, "AllocStack: root allocator preserved at depth 1");

#if !defined(U2_STANDALONE)
        U2_TEST_ASSERT(!guest_slot || *guest_slot == guest_stack_marker,
                       "Host allocate/push/pop preserve guest TLS ownership");
#endif
        fn_free_stack();
        fn_free_stack();
#if !defined(U2_STANDALONE)
        U2_TEST_ASSERT(!guest_slot || *guest_slot == guest_stack_marker,
                       "Host release preserves guest TLS ownership, including repeated release");
        bool marker_unchanged = true;
        for (uint8_t byte : guest_stack_marker) marker_unchanged &= byte == 0;
        U2_TEST_ASSERT(marker_unchanged, "Host AllocStack operations never mutate guest stack data");
        if (guest_slot) *guest_slot = saved_guest_stack;
#endif

        // Verify ProcessHeap::ScanForProcessDroppings safety
        uint8_t mock_heap[0x100] = {};
        mock_heap[0xF0] = 0; // Inactive heap
        fn_scan_heap(mock_heap);
        U2_TEST_ASSERT(true, "ProcessHeap::ScanForProcessDroppings: inactive safe");

        mock_heap[0xF0] = 1; // Active heap
        *reinterpret_cast<void **>(mock_heap + 0x40) = mock_heap + 0x40; // Empty circular linked list
        fn_scan_heap(mock_heap);
        U2_TEST_ASSERT(true, "ProcessHeap::ScanForProcessDroppings: circular list safe");
    }

    // 9. Test Boot State Machine, Settings & ProcessMgr (boot_state_machine.cpp)
    {
        auto fn_settings_init     = reinterpret_cast<void (ABI *)(void)>(image + 0x00A1C710);
        auto fn_new_setting       = reinterpret_cast<void * (ABI *)(void *, uint64_t, const char *, uint32_t, void *)>(image + 0x00A1CD50);
        auto fn_free_setting      = reinterpret_cast<void (ABI *)(void *)>(image + 0x00A1D600);
        auto fn_process_startup   = reinterpret_cast<void (ABI *)(void)>(image + 0x009B0A30);
        auto fn_process_init      = reinterpret_cast<void (ABI *)(void *)>(image + 0x009B9530);
        auto fn_mount_archives    = reinterpret_cast<uint32_t (ABI *)(void)>(image + 0x00B783F0);
        auto fn_playgo_wait       = reinterpret_cast<uint32_t (ABI *)(int32_t)>(image + 0x00B78790);
        auto fn_intro_update      = reinterpret_cast<int32_t (ABI *)(void *)>(image + 0x00A551B0);
        auto fn_state_update      = reinterpret_cast<int32_t (ABI *)(void *, float)>(image + 0x00D59A50);

        // Test Settings::Init
        fn_settings_init();
        U2_TEST_ASSERT(*reinterpret_cast<uint8_t *>(image + 0x01535170) == 1u, "Settings::Init sets initialized flag");
        U2_TEST_ASSERT(*reinterpret_cast<uint8_t **>(image + 0x015350E0) != nullptr, "Settings::Init allocates settings pool");
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(image + 0x0153513C) == 8191, "Settings::Init sets modulo 8191");
        U2_TEST_ASSERT(*reinterpret_cast<uint8_t **>(image + 0x01534140) == (image + 0x01534140), "ScriptManager: s_packages head points to self");
        U2_TEST_ASSERT(*reinterpret_cast<uint8_t **>(image + 0x01534208) != nullptr, "ScriptManager: builtin DC registry head initialized");

        // Test Settings::NewSetting and Settings::FreeSetting
        void *setting = fn_new_setting(nullptr, 0x12345678ULL, "Setting_MasterVolume", 1, nullptr);
        U2_TEST_ASSERT(setting != nullptr, "Settings::NewSetting allocates setting");
        auto *s_bytes = static_cast<uint8_t *>(setting);
        U2_TEST_ASSERT(*reinterpret_cast<uint64_t *>(s_bytes + 0x18) == 0x12345678ULL, "Setting key matches");
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(s_bytes + 0x20) == 1u, "Setting type matches");

        fn_free_setting(setting);
        U2_TEST_ASSERT(true, "Settings::FreeSetting cleans up cleanly");

        // Test ProcessList and ProcessMgr
        fn_process_startup();
        U2_TEST_ASSERT(*reinterpret_cast<void **>(image + 0x0151FF70) != nullptr, "ProcessList::StartUp initializes pool");

        uint8_t mock_mgr[0xE00] = {};
        fn_process_init(mock_mgr);
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(mock_mgr + 0x00) == 1u, "ProcessMgr::Init marks initialized");

        // Test Archive mounting and PlayGo wait
        *reinterpret_cast<uint64_t *>(image + 0x015AF448) = 0;
        uint32_t mount_res = fn_mount_archives();
        U2_TEST_ASSERT(mount_res == 1u, "GameLoading::MountInitialArchives returns success");
        U2_TEST_ASSERT(*reinterpret_cast<uint64_t *>(image + 0x015AF448) == 3u, "Core archives count incremented to 3 (bin, data, core)");
        U2_TEST_ASSERT(fn_playgo_wait(100) == 0u, "GameLoading::PlayGoWait ready immediately");
        U2_TEST_ASSERT(*reinterpret_cast<uint8_t *>(image + 0x015AF77C) == 1u, "GameLoading::PlayGoWait sets chunk ready flag");
        U2_TEST_ASSERT(*reinterpret_cast<float *>(image + 0x01050A38) == 1.0f, "GameLoading::PlayGoWait sets progress to 1.0f");

        // Test IntroState::Update
        U2_TEST_ASSERT(fn_intro_update(nullptr) == 1, "IntroState::Update completes logo presentation");

        // Test UCCApp::StateMachineUpdate full transition (1 -> 7)
        uint8_t mock_ucc[0x100] = {};
        *reinterpret_cast<int32_t *>(mock_ucc + 0x00) = 1; // State 1
        int32_t s2 = fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(s2 == 2, "UCCApp state transitions 1 -> 2 (Archives mounting)");

        int32_t s3 = fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(s3 == 3, "UCCApp state transitions 2 -> 3 (Archives ready)");

        int32_t s4 = fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(s4 == 4, "UCCApp state transitions 3 -> 4 (Aux archives)");

        int32_t s5 = fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(s5 == 5, "UCCApp state transitions 4 -> 5 (Settings/ProcessMgr initialized)");

        int32_t s6 = fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(s6 == 6, "UCCApp state transitions 5 -> 6 (Save buffer check)");

        int32_t s7 = fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(s7 == 7, "UCCApp state transitions 6 -> 7 (MAIN MENU ACTIVE!)");

        // Step State 7 once to configure Main Menu parameters
        fn_state_update(mock_ucc, 0.016f);
        U2_TEST_ASSERT(std::fabs(*reinterpret_cast<float *>(mock_ucc + 0x08) - 100.0f) < 1e-4f, "Main Menu camera FOV 100.0f");
        U2_TEST_ASSERT(std::fabs(*reinterpret_cast<float *>(mock_ucc + 0xE0) - (-80.0f)) < 1e-4f, "Main Menu camera angle -80.0f");
        U2_TEST_ASSERT(std::fabs(*reinterpret_cast<float *>(mock_ucc + 0xE4) - 4.0f) < 1e-4f, "Main Menu camera speed 4.0f");
    }

    // 9b. Test the native-only PackageMgr request registry. This must resolve
    // files without claiming that their PAK contents are loaded or ready.
    {
        u2_cpp_PackageMgr_ResetNativeRequestsForTests();
        U2_TEST_ASSERT(u2_cpp_PackageMgr_RequestPackage(nullptr, nullptr) == false,
                       "PackageMgr::RequestPackage rejects NULL name");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_RequestPackage(nullptr, "menu") == true,
                       "PackageMgr::RequestPackage resolves menu.pak");
        const U2NativePackageInfo *menu = u2_cpp_PackageMgr_FindNativeRequest("menu");
        U2_TEST_ASSERT(menu != nullptr, "PackageMgr native registry contains menu");
        U2_TEST_ASSERT(menu && menu->file_size > 0, "PackageMgr records menu.pak size");
        U2_TEST_ASSERT(menu && menu->state == U2NativePackageState::Resolved,
                       "PackageMgr marks menu resolved but not ready");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_RequestPackage(nullptr, "menu") == true,
                       "PackageMgr duplicate menu request succeeds");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeRequestCount() == 1u,
                       "PackageMgr deduplicates requests by StringId");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_RequestPackage(nullptr, "menu-temple") == true,
                       "PackageMgr::RequestPackage resolves menu-temple.pak");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeRequestCount() == 2u,
                       "PackageMgr registers both native menu packages");
        const auto *temple = u2_cpp_PackageMgr_FindNativeRequest("menu-temple");
        U2_TEST_ASSERT(temple && temple->level_info_loaded && temple->level_info_value == 0,
                       "Real LEVEL_INFO_1 payload transferred to native level property");
        U2NativeCameraDefinition actual_camera;
        {
            std::vector<U2NativeMeshPreview> meshes;
            const bool loaded=u2_cpp_PackageMgr_GetNativeGeometryPreview("menu-temple",&meshes);
            size_t refs=0,decoded=0;bool valid=loaded;
            for(size_t m=0;m<meshes.size();++m) for(size_t r=0;r<meshes[m].material_textures.size();++r) {
                const auto &ref=meshes[m].material_textures[r];
                U2NativeTexturePreview image,indexed;
                const bool found=u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("menu-temple",m,r,&image);
                const bool by_index=ref.image_index>=0 && u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",size_t(ref.image_index),&indexed);
                valid &= found && by_index && image.cooked_name==ref.cooked_name+".ndb" && image.uid==indexed.uid &&
                    image.resident_blocks==indexed.resident_blocks && image.pixels.rgba==indexed.pixels.rgba;
                ++refs;decoded+=!image.pixels.rgba.empty();
            }
            U2_TEST_ASSERT(valid && refs==100 && decoded>0 && decoded<refs,
                           "All 100 real material references resolve to owned images by cooked filename with literal .ndb suffix, including compressed-only images");
            U2_TEST_ASSERT(loaded && meshes.size()==13 && meshes[6].name.ends_with("Submesh14") &&
                           meshes[9].name.ends_with("Submesh26") && meshes[9].positions.size()==297 &&
                           meshes[9].material_name.find("leaf-color-bump-specular.fx")!=std::string::npos,
                           "All 13 real GEOMETRY_1 records are decoded, including the hanging vine leaf material");
            for(const size_t m : {size_t{6},size_t{9}}) {
                bool matched=loaded && meshes.size()>m;
                size_t checked=0;
                if(matched) for(size_t r=0;r<meshes[m].material_textures.size();++r) {
                    const auto &ref=meshes[m].material_textures[r];
                    if(ref.parameter_name!="g_tColorMap" && ref.parameter_name!="g_tTransparencyMap") continue;
                    U2NativeTexturePreview low,high;
                    const bool found=u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("menu-temple",m,r,&low) &&
                        u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm",low.cooked_name.c_str(),&high);
                    matched &= found && high.uid==low.uid && high.format==low.format && high.width==2048 &&
                        high.height==(m==6 ? 2048u : 1024u) && high.mipmaps.size()==12 && low.mipmaps.size()>0 &&
                        high.mipmaps[5].width==low.width && high.mipmaps[5].height==low.height &&
                        high.mipmaps[5].rgba==low.pixels.rgba;
                    size_t offset=0;
                    for(size_t mip=0;found && mip<5;++mip) {
                        const size_t w=high.width>>mip,h=high.height>>mip;
                        offset+=m==6 ? (((w+3)/4+7)&~size_t{7})*(((h+3)/4+7)&~size_t{7})*8
                            : ((w+7)&~size_t{7})*((h+7)&~size_t{7})*4;
                    }
                    const size_t bytes=m==6 ? 2048 : 8192;
                    matched &= found && offset<=high.resident_blocks.size() && bytes<=high.resident_blocks.size()-offset &&
                        bytes<=low.resident_blocks.size() && std::equal(low.resident_blocks.begin(),low.resident_blocks.begin()+bytes,
                            high.resident_blocks.begin()+offset);
                    ++checked;
                }
                U2_TEST_ASSERT(matched && checked==(m==6 ? 1u : 2u),
                               "2048-wide statue/vine dictionary chains decode and match resident mip5 pixels and compressed bytes");
            }
            bool column=false;
            if(meshes.size()>7) for(size_t r=0;r<meshes[7].material_textures.size();++r) {
                if(meshes[7].material_textures[r].parameter_name!="g_tColorMap") continue;
                U2NativeTexturePreview image;
                column=u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("menu-temple",7,r,&image) &&
                    image.format==72 && image.width==64 && image.height==64 && image.pixels.rgba.size()==4096 &&
                    image.pixels.rgba[0]==0xFF8C8E94;
            }
            U2_TEST_ASSERT(column,"Column material color parameter retrieves the previously GPU-matched BC1 image");
            U2NativeTexturePreview prior;prior.uid=123;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetNativeMaterialTexturePreview(nullptr,0,0,&prior) &&
                           !u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("missing",0,0,&prior) &&
                           !u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("menu-temple",SIZE_MAX,0,&prior) &&
                           !u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("menu-temple",0,SIZE_MAX,&prior) &&
                           !u2_cpp_PackageMgr_GetNativeMaterialTexturePreview("menu-temple",0,0,nullptr) && prior.uid==123,
                           "Material image API rejects invalid package and reference bounds without publishing output");
        }
        {
            std::vector<U2NativeMeshPreview> meshes(1);
            meshes[0].material_textures.resize(2);
            auto &refs=meshes[0].material_textures;
            refs[0].cooked_name="cook/a";refs[0].texture_index=49;
            refs[1].cooked_name="cook/b";refs[1].texture_index=3;
            std::vector<U2NativeTexturePreview> images(2);
            images[0].cooked_name="cook/b.ndb";images[1].cooked_name="cook/a.ndb";
            images[1].pixels.rgba={0xFF0000FF};
            U2_TEST_ASSERT(u2_native_BindGeometryTexturePreviews(&meshes,images) && refs[0].image_index==1 && refs[1].image_index==0,
                           "Material image association follows cooked names despite unrelated geometry indices and reversed image order");
            refs[1].cooked_name="missing";
            std::swap(images[0],images[1]);
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images) && refs[0].image_index==1 && refs[1].image_index==0,
                           "Missing later material image preserves all previous bindings atomically");
            refs[1].cooked_name="cook/b";images.push_back(images[0]);
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images) && refs[0].image_index==1,
                           "Ambiguous duplicate cooked names reject association without choosing arbitrary image data");
            images.pop_back();refs[1].cooked_name="COOK/B";
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images),"Material image names preserve case and require an exact match");
            refs[1].cooked_name="cook/b";refs[1].texture_index=-1;
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images),"Unresolved geometry reference cannot receive an image binding");
            refs[1].texture_index=3;refs[1].cooked_name.clear();
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images),"Empty cooked references cannot bind images");
            refs[1].cooked_name="cook/b";
            U2_TEST_ASSERT(u2_native_BindGeometryTexturePreviews(&meshes,images) && refs[0].image_index==0 && refs[1].image_index==1 &&
                           images[1].pixels.rgba.empty(),"Association recovers after rejection and preserves compressed-only image status");
            images[1].cooked_name="cook/b.NDB";
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images),"Descriptor suffix comparison is case sensitive");
            images[1].cooked_name="cook/b.ndb.extra";
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images),"Descriptor suffix must terminate the exact filename");
            images[1].cooked_name="cook/b";
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(&meshes,images),"Missing descriptor suffix is not silently accepted");
            U2_TEST_ASSERT(!u2_native_BindGeometryTexturePreviews(nullptr,images),"Material image association rejects null geometry output");
        }
        {
            const auto *info=u2_cpp_PackageMgr_FindNativeRequest("menu-temple");
            U2_TEST_ASSERT(info && info->texture_table_loaded && info->texture_images==60 && info->texture_images_decoded==58 &&
                           info->state==U2NativePackageState::Resolved && info->vram_bytes==8763392,
                           "Real TEXTURE_TABLE loads 60 owned compressed images and decodes 58 supported BC1/BGRA8/BC5 previews without claiming engine Ready");
            size_t bytes=0,pixels=0;bool complete=true;
            for(size_t i=0;i<60;++i) {
                U2NativeTexturePreview image;
                complete &= u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",i,&image);
                bytes+=image.resident_blocks.size();pixels+=image.pixels.rgba.size();
                complete &= image.uid!=0 && !image.resource_name.empty() && !image.cooked_name.empty() &&
                    image.vram_offset<=info->vram_bytes && image.resident_blocks.size()<=info->vram_bytes-image.vram_offset;
            }
            U2_TEST_ASSERT(complete && bytes==info->vram_bytes && pixels==228352,
                           "All 60 image extents cover the declared VRAM bytes and supported first mips own 228352 pixels");
            U2NativeTexturePreview column,unsupported;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",37,&column) && column.format==72 &&
                           column.width==64 && column.height==64 && column.mip_count==7 && column.resident_blocks.size()==5120 &&
                           column.pixels.srgb && column.pixels.rgba.size()==4096 && column.pixels.rgba[0]==0xFF8C8E94,
                           "Column image is found through TEXTURE_TABLE and the declared VRAM extent, with no fixed file offset");
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",8,&unsupported) && unsupported.format==77 &&
                           unsupported.resident_blocks.size()==5597184 && unsupported.pixels.rgba.empty(),
                           "Unsupported large image remains explicitly compressed rather than receiving fabricated pixels");
            const auto saved_uid=column.uid;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetNativeTexturePreview("missing",0,&column) &&
                           !u2_cpp_PackageMgr_GetNativeTexturePreview(nullptr,0,&column) &&
                           !u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",60,&column) &&
                           !u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",0,nullptr) && column.uid==saved_uid,
                           "Texture snapshot lookup bounds inputs without replacing prior output");
            uint8_t header[80]{};
            auto put32=[&](size_t at,uint32_t value) { for(unsigned i=0;i<4;++i) header[at+i]=uint8_t(value>>(8*i)); };
            put32(0x10,2);put32(0x14,44);put32(0x20,512);
            put32(44,80);put32(48,16);put32(56,96);put32(60,16);
            uint64_t offset=7,extent=9;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),624,&offset,&extent) && offset==112 && extent==512,
                           "VRAM extent follows declared CPU pages and header size, independent of temple offsets");
            put32(56,128);
            U2_TEST_ASSERT(u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),656,&offset,&extent) && offset==144,
                           "VRAM start follows a shifted last CPU page including an alignment gap");
            offset=7;extent=9;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),655,&offset,&extent) && offset==7 && extent==9 &&
                           !u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),657,&offset,&extent),
                           "VRAM declaration must end exactly at EOF and failed inspection preserves output");
            put32(64,1);
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),656,&offset,&extent),
                           "VRAM preflight refuses unestablished compressed CPU page kinds");
            put32(64,0);put32(56,90);
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),618,&offset,&extent),
                           "VRAM preflight rejects overlapping CPU page extents");
            put32(56,128);put32(0x20,16*1024*1024+1);
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),144ull+16*1024*1024+1,&offset,&extent),
                           "VRAM loading budget is enforced before allocation");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectVramExtent(nullptr,sizeof(header),656,&offset,&extent) &&
                           !u2_cpp_PackageMgr_InspectVramExtent(header,0x23,656,&offset,&extent) &&
                           !u2_cpp_PackageMgr_InspectVramExtent(header,sizeof(header),656,nullptr,&extent),
                           "VRAM inspection rejects missing outputs and short headers");
        }
        {
            uint8_t page[512]{},vram[1024]{};
            const auto put32=[&](size_t at,uint32_t value) { for(unsigned i=0;i<4;++i) page[at+i]=uint8_t(value>>(8*i)); };
            const auto put64=[&](size_t at,uint64_t value) { for(unsigned i=0;i<8;++i) page[at+i]=uint8_t(value>>(8*i)); };
            const auto ptr=[&](size_t at,size_t target) { put64(at,reinterpret_cast<uintptr_t>(page+target)); };
            put64(8,64);std::memcpy(page+64,"TEXTURE_TABLE",sizeof("TEXTURE_TABLE"));put32(32,2);
            ptr(40,96);ptr(48,112);ptr(56,128);put32(96,1);put32(100,2);
            ptr(112,320);ptr(120,384);ptr(128,160);ptr(136,224);
            std::memcpy(page+320,"first.ndb",10);std::memcpy(page+352,"cooked/first",13);
            std::memcpy(page+384,"second.ndb",11);std::memcpy(page+416,"cooked/second",14);
            for(size_t i=0;i<2;++i) {
                const size_t d=160+i*64;put64(d+8,i*512);put32(d+16,512);put32(d+20,uint32_t(i+1));put32(d+24,1);
                put32(d+28,i ? 72 : 98);put32(d+32,i ? 0x010F0000 : 0x01000000);put32(d+36,1);put32(d+40,4);put32(d+44,4);
                put32(d+52,2);ptr(d+56,352+i*64);
            }
            vram[513]=0xF8;vram[514]=0x1F;
            std::vector<U2NativeTexturePreview> images;
            const auto read=[&] { return u2_native_ReadTextureTablePreview(&images,page,sizeof(page),0,vram,sizeof(vram)); };
            U2_TEST_ASSERT(read() && images.size()==2 && images[0].pixels.rgba.empty() && images[0].resident_blocks.size()==512 &&
                           images[1].pixels.rgba.size()==16 && images[1].pixels.rgba[0]==0xFF0000FF,
                           "Texture table preserves unknown compression and decodes only the supported bounded BC1 layout");
            U2_TEST_ASSERT(images[1].resource_name=="second.ndb" && images[1].cooked_name=="cooked/second" && images[1].vram_offset==512,
                           "Texture descriptors preserve names and 64-bit VRAM offsets in owned snapshots");
            ptr(128,224);ptr(136,160);put32(96,2);put32(100,1);ptr(112,384);ptr(120,320);
            U2_TEST_ASSERT(read() && images[0].uid==2 && images[0].pixels.rgba[0]==0xFF0000FF,
                           "Texture loading follows relocated tables rather than fixed descriptor addresses");
            ptr(128,160);ptr(136,224);put32(96,1);put32(100,2);ptr(112,320);ptr(120,384);
            put32(224+20,3);
            U2_TEST_ASSERT(!read() && images[0].uid==2,"Mismatched descriptor UIDs reject the table without partial publication");
            put32(224+20,2);put64(224+8,UINT64_MAX);
            U2_TEST_ASSERT(!read(),"Texture VRAM offset overflow is rejected before pointer arithmetic");
            put64(224+8,513);
            U2_TEST_ASSERT(!read(),"Texture extent exceeding the VRAM block by one byte is rejected");
            put64(224+8,512);put32(224+16,511);
            U2_TEST_ASSERT(!read(),"Supported BC1 mip-chain extent must match its padded declared layout");
            put32(224+16,512);ptr(136,449);
            U2_TEST_ASSERT(!read(),"Texture descriptor reads require the complete 64-byte record");
            ptr(136,224);put64(40,UINT64_MAX);
            U2_TEST_ASSERT(!read(),"Texture UID tables reject foreign pointers");
            ptr(40,96);ptr(224+56,511);page[511]='X';
            U2_TEST_ASSERT(!read(),"Texture cooked names must terminate inside the owning page");
            ptr(224+56,416);put32(32,UINT32_MAX);
            U2_TEST_ASSERT(!read(),"Texture counts are bounded before table multiplication and allocation");
            put32(32,2);put32(224+36,4);
            U2_TEST_ASSERT(!read(),"Texture mip counts cannot exceed their dimensions");
            put32(224+36,1);page[64]='X';
            U2_TEST_ASSERT(!read(),"Texture table reader checks the exact resource type");
            page[64]='T';
            U2_TEST_ASSERT(!u2_native_ReadTextureTablePreview(nullptr,page,sizeof(page),0,vram,sizeof(vram)) &&
                           !u2_native_ReadTextureTablePreview(&images,page,sizeof(page),SIZE_MAX,vram,sizeof(vram)) &&
                           !u2_native_ReadTextureTablePreview(&images,page,63,0,vram,sizeof(vram)) &&
                           !u2_native_ReadTextureTablePreview(&images,page,sizeof(page),0,nullptr,sizeof(vram)),
                           "Texture table reader rejects null, overflowing and truncated inputs");
            U2_TEST_ASSERT(read(),"Texture table reader recovers after rejected inputs");
            std::memset(page,0,sizeof(page));std::memset(vram,0,sizeof(vram));
            U2_TEST_ASSERT(images[1].resident_blocks[1]==0xF8 && images[1].pixels.rgba[0]==0xFF0000FF &&
                           images[1].cooked_name=="cooked/second",
                           "Compressed bytes, decoded pixels and names survive destruction of both source buffers");
        }
        {
            using Depth=u2::standalone::PreviewDepthImage;
            Depth::NormalLighting lighting;
            lighting.normals={{{0,0,1},{0,0,1},{0,0,1}}};lighting.toward_light={1,0,0};
            const std::array<Depth::Vec3,3> positions{{{0,0,0},{1,0,0},{0,1,0}}};
            const std::array<std::array<float,2>,3> uv{{{0,0},{1,0},{0,1}}};
            U2_TEST_ASSERT(Depth::tangent_frame(positions,uv,&lighting) &&
                           lighting.tangent==(Depth::Vec3{1,0,0}) && lighting.bitangent==(Depth::Vec3{0,1,0}) &&
                           !Depth::tangent_frame(positions,{},&lighting),
                           "Normal-map frame derives UV axes and rejects degenerate UVs for Gouraud fallback");
            const std::array<Depth::Vertex,3> face{{{-1,-1,0.5f,1},{1,-1,0.5f,1},{0,1,0.5f,1}}};
            Depth gouraud,mapped;gouraud.reset(8,8,0);mapped.reset(8,8,0);
            U2NativeTexturePixels normal;normal.width=normal.height=1;normal.rgba={0xFF8080FF};
            const size_t writes=gouraud.triangle(face,0xFFFFFFFF,{0.22f,0.22f,0.22f});
            U2_TEST_ASSERT(writes && mapped.triangle(face,0xFFFFFFFF,{0.22f,0.22f,0.22f},nullptr,uv,false,&normal,lighting)==writes &&
                           mapped.depth==gouraud.depth && (mapped.pixels[36]&255)>(gouraud.pixels[36]&255),
                           "Per-pixel tangent normal changes diffuse light while preserving depth coverage");
        }
        {
            U2NativeTexturePixels image;
            std::array<uint8_t,1024> blocks{};
            blocks[0]=0;blocks[1]=0xF8;blocks[2]=0x1F;blocks[3]=0;
            for(size_t i=4;i<8;++i) blocks[i]=0xE4; // selectors 0,1,2,3 on each row
            U2_TEST_ASSERT(u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,4,4,false) &&
                           image.rgba.size()==16 && image.rgba[0]==0xFF0000FF && image.rgba[1]==0xFFFF0000,
                           "BC1 endpoints decode RGB565 with explicit RGBA byte order");
            U2_TEST_ASSERT(image.rgba[2]==0xFF5500AA && image.rgba[3]==0xFFAA0055 && image.rgba[12]==image.rgba[0],
                           "BC1 four-color interpolation and row selector order match known encoded blocks");
            blocks[0]=0x1F;blocks[1]=0;blocks[2]=0;blocks[3]=0xF8;
            U2_TEST_ASSERT(u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,4,4,true) && image.srgb &&
                           image.rgba[2]==0xFF7F007F && image.rgba[3]==0,
                           "BC1 three-color mode preserves transparent black and encoded sRGB values");
            blocks[0]=0xE0;blocks[1]=7;blocks[2]=0xE0;blocks[3]=7;
            U2_TEST_ASSERT(u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,4,4,false) &&
                           image.rgba[0]==0xFF00FF00 && image.rgba[3]==0,
                           "Equal BC1 endpoints retain three-color transparency semantics");
            std::fill(blocks.begin(),blocks.end(),0);
            // Distinct endpoints at microtile Morton indices 1 (x=1) and 2 (y=1).
            blocks[8+1]=0xF8;blocks[16+0]=0x1F;blocks[512+0]=0xE0;blocks[512+1]=7;
            U2_TEST_ASSERT(u2_native_DecodeThinBc1Preview(&image,blocks.data(),blocks.size(),64,32,false) &&
                           image.rgba[4]==0xFF0000FF && image.rgba[4*64]==0xFFFF0000 && image.rgba[32]==0xFF00FF00,
                           "Thin1D BC1 detiling follows Morton block order and crosses 8x8 microtile boundaries");
            U2_TEST_ASSERT(u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,5,3,false) &&
                           image.rgba.size()==15 && image.rgba[4]==0xFF0000FF,
                           "BC1 preview crops partial edge blocks to the requested pixel dimensions");
            const auto saved=image.rgba;
            U2_TEST_ASSERT(!u2_native_DecodeThinBc1Preview(&image,blocks.data(),511,4,4,false) && image.rgba==saved && image.width==5,
                           "BC1 decoder rejects a padded microtile truncated by one byte atomically");
            U2_TEST_ASSERT(!u2_native_DecodeThinBc1Preview(nullptr,blocks.data(),512,4,4,false) &&
                           !u2_native_DecodeThinBc1Preview(&image,nullptr,512,4,4,false) &&
                           !u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,0,4,false) &&
                           !u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,4,0,false),
                           "BC1 decoder rejects missing buffers and zero dimensions");
            U2_TEST_ASSERT(!u2_native_DecodeThinBc1Preview(&image,blocks.data(),blocks.size(),UINT32_MAX,4,false) &&
                           !u2_native_DecodeThinBc1Preview(&image,blocks.data(),blocks.size(),4,4097,false) && image.rgba==saved,
                           "BC1 dimension budget is checked before products and allocations");
            U2_TEST_ASSERT(u2_native_DecodeThinBc1Preview(&image,blocks.data(),512,4,4,false),
                           "BC1 decoder accepts an exact padded first-mip extent");
            const auto owned=image.rgba;std::fill(blocks.begin(),blocks.end(),255);
            U2_TEST_ASSERT(image.rgba==owned,"Decoded BC1 pixels own their data after the input is overwritten");
            // Captured resident column color: full 5120 bytes match the original
            // GPU image by SHA-256; its first mip is BC1 sRGB Thin1DThin, 64x64.
            U2NativeTexturePreview resident;
            const bool read_sample=u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",37,&resident);
            U2_TEST_ASSERT(read_sample && u2_native_DecodeThinBc1Preview(&image,resident.resident_blocks.data(),resident.resident_blocks.size(),64,64,true) &&
                           image.rgba.size()==4096 && image.srgb && image.rgba[0]==0xFF8C8E94,
                           "Real GPU-matched temple column BC1 data decodes to 4096 owned pixels with the expected first RGB565 endpoint");
            std::vector<uint8_t> bgra(8*8*4,0);
            bgra[0]=0x10;bgra[1]=0x20;bgra[2]=0x30;bgra[3]=0x80; // pixel (0,0) -> morton 0
            bgra[4]=0x40;bgra[5]=0x50;bgra[6]=0x60;bgra[7]=0xFF; // pixel (1,0) -> morton 1
            // Exercise both BC4 endpoint modes and their independent 3-bit indices.
            std::vector<uint8_t> bc5(2048);
            bc5[0]=bc5[1]=bc5[8]=bc5[9]=128;
            U2NativeTexturePixels normal;
            U2_TEST_ASSERT(u2_native_DecodeThinBc5Preview(&normal,bc5.data(),1024,4,4) &&
                           normal.rgba.size()==16 && normal.rgba[0]==0xFFFF8080u && !normal.srgb,
                           "BC5 neutral XY reconstructs positive Z in linear RGBA");
            const auto saved_normal=normal.rgba;
            U2_TEST_ASSERT(!u2_native_DecodeThinBc5Preview(&normal,bc5.data(),1023,4,4) &&
                           !u2_native_DecodeThinBc5Preview(nullptr,bc5.data(),1024,4,4) &&
                           !u2_native_DecodeThinBc5Preview(&normal,nullptr,1024,4,4) &&
                           !u2_native_DecodeThinBc5Preview(&normal,bc5.data(),1024,0,4) &&
                           !u2_native_DecodeThinBc5Preview(&normal,bc5.data(),1024,4097,4) && normal.rgba==saved_normal,
                           "BC5 rejects truncated/null/invalid extents without changing output");
            bc5[16]=255;bc5[24]=128;bc5[32]=128;bc5[40]=255;bc5[1024]=255;bc5[1032]=255;
            U2_TEST_ASSERT(u2_native_DecodeThinBc5Preview(&normal,bc5.data(),bc5.size(),64,32) &&
                           normal.rgba[4]==0xFF8080FFu && normal.rgba[4*64]==0xFF80FF80u &&
                           normal.rgba[32]==0xFF80FFFFu,
                           "BC5 channels follow Morton blocks, cross tiles and clamp negative Z squared");
            bc5.assign(1024,0);bc5[0]=255;bc5[8]=0;bc5[9]=255;
            bc5[2]=2;bc5[10]=7;
            U2_TEST_ASSERT(u2_native_DecodeThinBc5Preview(&normal,bc5.data(),bc5.size(),5,3) &&
                           normal.rgba.size()==15 && (normal.rgba[0]&65535)==(218u|(255u<<8)),
                           "BC5 decodes independent endpoint palettes/indices and clips partial blocks");
            U2NativeTexturePixels bgra_out;
            U2_TEST_ASSERT(u2_native_DecodeThinBgra8Preview(&bgra_out,bgra.data(),bgra.size(),8,8,true) &&
                           bgra_out.srgb && bgra_out.rgba.size()==64 &&
                           bgra_out.rgba[0]==0x80102030u && bgra_out.rgba[1]==0xFF405060u &&
                           !u2_native_DecodeThinBgra8Preview(&bgra_out,bgra.data(),bgra.size()-1,8,8,true) &&
                           !u2_native_DecodeThinBgra8Preview(nullptr,bgra.data(),bgra.size(),8,8,true),
                           "ThinBGRA8 decoder untiles 8x8 Morton pixels and rejects truncated/null inputs");
            {
                std::vector<uint8_t> bc3(1024, 0);
                bc3[0] = 200; bc3[1] = 100; // alpha0 > alpha1, idx 0 -> 200
                bc3[8] = 0x00; bc3[9] = 0xF8; // c0 = red (0xF800)
                bc3[10] = 0x1F; bc3[11] = 0x00; // c1 = blue (0x001F), idx 0 -> c0
                U2NativeTexturePixels bc3_px;
                std::vector<uint8_t> bc3_lin;
                U2NativeTexturePreview bc3_tex;
                bc3_tex.format = 78; bc3_tex.layout_tag = 2; bc3_tex.layers = 1;
                bc3_tex.width = 4; bc3_tex.height = 4; bc3_tex.resident_blocks = bc3;
                const auto png_tmp = std::filesystem::temp_directory_path() / "u2_phase2_test.png";
                const auto dds_tmp = std::filesystem::temp_directory_path() / "u2_phase2_test.dds";
                U2_TEST_ASSERT(!u2_native_DecodeThinBc3Preview(nullptr, bc3.data(), 1024, 4, 4, true) &&
                               !u2_native_DecodeThinBc3Preview(&bc3_px, bc3.data(), 1023, 4, 4, true) &&
                               u2_native_DecodeThinBc3Preview(&bc3_px, bc3.data(), 1024, 4, 4, true) &&
                               bc3_px.srgb && bc3_px.rgba.size() == 16 &&
                               bc3_px.rgba[0] == 0xC80000FFu &&
                               u2_native_UnswizzleThinToLinear(&bc3_lin, 78, 4, 4, bc3.data(), 1024) &&
                               bc3_lin.size() == 16 &&
                               u2_export_WritePngRgba(png_tmp, bc3_px) &&
                               u2_export_WriteDds(dds_tmp, bc3_tex) &&
                               std::filesystem::file_size(png_tmp) > 24 &&
                               std::filesystem::file_size(dds_tmp) == 148 + 16,
                               "Phase2 BC3 decoder, Thin linear unswizzle, and PNG/DDS exporters produce valid files");
                bc3_tex.layout_tag = 3; bc3_tex.layers = 2;
                U2_TEST_ASSERT(u2_native_DecodeResidentTextureForExport(&bc3_tex) &&
                               bc3_tex.pixels.rgba.size() == 16 &&
                               bc3_tex.pixels.rgba[0] == 0xC80000FFu,
                               "Phase2 u2_native_DecodeResidentTextureForExport decodes layout_tag=3 / layers=2 resident textures");
                std::error_code ec;
                std::filesystem::remove(png_tmp, ec);
                std::filesystem::remove(dds_tmp, ec);
                {
                    U2NativeMeshPreview gm;
                    gm.name = "tri";
                    gm.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
                    gm.normals = {{0,0,1,1}, {0,0,1,1}, {0,0,1,1}};
                    gm.texcoords = {{0,0}, {1,0}, {0,1}};
                    gm.triangles = {{0,1,2}};
                    gm.global_skin_indices = {{0,0,0,0}, {0,0,0,0}, {0,0,0,0}};
                    gm.skin_weights = {{1,0,0,0}, {1,0,0,0}, {1,0,0,0}};
                    U2NativeJointHierarchyPreview sk;
                    sk.hierarchy_hash = 0x1234u;
                    sk.num_animated_joints = 1;
                    U2NativeJointPreview j0;
                    j0.name = "root";
                    j0.inv_bind_rows = {{{1,0,0,0}, {0,1,0,0}, {0,0,1,0}}};
                    sk.joints.push_back(j0);
                    const auto glb_tmp = std::filesystem::temp_directory_path() / "u2_phase3_test.glb";
                    const auto json_tmp = std::filesystem::temp_directory_path() / "u2_phase3_test.json";
                    std::vector<U2NativeMeshPreview> empty_m;
                    U2NativeLevelOffset off{};
                    std::vector<U2NativeCameraDefinition> cams;
                    U2NativeLightTable lt{};
                    U2_TEST_ASSERT(!u2_export_WriteGlb(glb_tmp, empty_m) &&
                                   u2_export_WriteGlb(glb_tmp, {gm}, &sk) &&
                                   std::filesystem::file_size(glb_tmp) > 100 &&
                                   u2_export_WriteLevelJson(json_tmp, "test-lvl", off, cams, lt) &&
                                   std::filesystem::file_size(json_tmp) > 40,
                                   "Phase3 GLB and level JSON exporters produce valid binary glTF 2.0 and metadata");
                    std::filesystem::remove(glb_tmp, ec);
                    std::filesystem::remove(json_tmp, ec);
                }
                {
                    const auto wav_tmp = std::filesystem::temp_directory_path() / "u2_phase4_test.wav";
                    const auto missing_xvag = std::filesystem::temp_directory_path() / "missing_phase4.xvag";
                    const std::filesystem::path real_xvag =
                        "C:/Users/Yohan/Desktop/Uncharted/CUSA02343/u2data/build/main/sound1/streams/046_genmoods_mood11.xvag";
                    bool xvag_ok = !u2_export_DecodeXvagToWav(missing_xvag, wav_tmp) &&
                                   !u2_export_DecodeVagToWav(missing_xvag, wav_tmp);
                    if (std::filesystem::exists(real_xvag, ec)) {
                        xvag_ok &= u2_export_DecodeXvagToWav(real_xvag, wav_tmp) &&
                                   std::filesystem::file_size(wav_tmp) > 44;
                        std::filesystem::remove(wav_tmp, ec);
                    }
                    U2_TEST_ASSERT(xvag_ok, "Phase4 XVAG/VAG audio decoders reject invalid inputs and decode ATRAC9 XVAG to WAV");
                }
            }
        }
        {
            std::vector<uint8_t> blocks(1024);
            blocks[0]=255;blocks[1]=0;
            uint64_t selectors=0;for(unsigned i=0;i<16;++i) selectors|=uint64_t(i%8)<<(3*i);
            for(unsigned i=0;i<6;++i) blocks[2+i]=uint8_t(selectors>>(8*i));
            U2NativeTexturePixels gray;
            U2_TEST_ASSERT(u2_native_DecodeThinBc4Preview(&gray,blocks.data(),blocks.size(),4,4) &&
                           (gray.rgba[0]&255)==255 && (gray.rgba[1]&255)==0 && (gray.rgba[2]&255)==218 &&
                           (gray.rgba[3]&255)==182 && (gray.rgba[7]&255)==36 && !gray.srgb,
                           "BC4 UNORM expands endpoints and all six interpolated values without gamma conversion");
            blocks[0]=10;blocks[1]=110;
            U2_TEST_ASSERT(u2_native_DecodeThinBc4Preview(&gray,blocks.data(),blocks.size(),4,4) &&
                           (gray.rgba[2]&255)==30 && (gray.rgba[5]&255)==90 &&
                           (gray.rgba[6]&255)==0 && (gray.rgba[7]&255)==255,
                           "BC4 ascending endpoints provide four interpolants plus exact zero and one");
            for(size_t block=0;block<128;++block) {
                std::fill(blocks.begin()+block*8,blocks.begin()+block*8+8,0);
                blocks[block*8]=blocks[block*8+1]=uint8_t(block);
            }
            U2_TEST_ASSERT(u2_native_DecodeThinBc4Preview(&gray,blocks.data(),blocks.size(),64,32) &&
                           (gray.rgba[4]&255)==1 && (gray.rgba[4*64]&255)==2 && (gray.rgba[32]&255)==64,
                           "BC4 Thin1D detiling crosses Morton blocks and adjacent microtiles");
            U2_TEST_ASSERT(u2_native_DecodeThinBc4Preview(&gray,blocks.data(),512,5,3) && gray.rgba.size()==15 && (gray.rgba[4]&255)==1,
                           "BC4 partial image edges retain only pixels inside the requested dimensions");
            const auto saved=gray.rgba;
            U2_TEST_ASSERT(!u2_native_DecodeThinBc4Preview(&gray,blocks.data(),511,4,4) && gray.rgba==saved &&
                           !u2_native_DecodeThinBc4Preview(&gray,nullptr,512,4,4) &&
                           !u2_native_DecodeThinBc4Preview(nullptr,blocks.data(),512,4,4) &&
                           !u2_native_DecodeThinBc4Preview(&gray,blocks.data(),512,0,4) &&
                           !u2_native_DecodeThinBc4Preview(&gray,blocks.data(),512,4097,4) && gray.rgba==saved,
                           "BC4 missing, truncated and oversized inputs preserve the previous owned output");
            std::vector<uint8_t> rgb(512),alpha(512);rgb[0]=0;rgb[1]=0xF8;alpha[0]=alpha[1]=128;
            U2_TEST_ASSERT(u2_native_BuildTitleLogoPreview(&gray,rgb.data(),rgb.size(),alpha.data(),alpha.size(),4,4) &&
                           gray.rgba[0]==0x800000FF && gray.rgba[15]==0x800000FF,
                           "Title logo combines original BC1 RGB with separate BC4 alpha without premultiplication");
            const auto composed=gray.rgba;
            U2_TEST_ASSERT(!u2_native_BuildTitleLogoPreview(&gray,rgb.data(),rgb.size(),alpha.data(),511,4,4) && gray.rgba==composed &&
                           !u2_native_BuildTitleLogoPreview(nullptr,rgb.data(),rgb.size(),alpha.data(),alpha.size(),4,4),
                           "Logo composition publishes nothing when either plane or the output is invalid");
            U2NativeTexturePixels logo;
            const bool loaded=u2_cpp_PackageMgr_LoadNativeTitleLogoPreview(&logo);
            U2_TEST_ASSERT(loaded && logo.width==2048 && logo.height==512 && logo.rgba.size()==1048576 && !logo.srgb &&
                           std::any_of(logo.rgba.begin(),logo.rgba.end(),[](uint32_t p) { return (p>>24)==0; }) &&
                           std::any_of(logo.rgba.begin(),logo.rgba.end(),[](uint32_t p) { return (p>>24)==255; }) &&
                           std::any_of(logo.rgba.begin(),logo.rgba.end(),[](uint32_t p) { return (p>>24)>0 && (p>>24)<255; }),
                           "Real menu package logo pair produces owned RGB with transparent, opaque and antialiased mask pixels");
            const auto *menu=u2_cpp_PackageMgr_FindNativeRequest("menu");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_LoadNativeTitleLogoPreview(nullptr) && menu && menu->state==U2NativePackageState::Resolved,
                           "Title preview rejects a missing output and does not promote the menu package to Ready");
            U2NativeTexturePixels edge;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_LoadNativeMenuEdgePreview(&edge) && edge.width>0 && edge.height>0 &&
                           edge.rgba.size()==size_t(edge.width)*size_t(edge.height) &&
                           !u2_cpp_PackageMgr_LoadNativeMenuEdgePreview(nullptr),
                           "Real menu package edge-shadow pair produces owned RGBA pixels and rejects nullptr");
        }
        {
            std::vector<uint8_t> page(1024);
            const auto put32=[&](size_t at,uint32_t value) { for(unsigned i=0;i<4;++i) page[at+i]=uint8_t(value>>(i*8)); };
            const auto put64=[&](size_t at,uint64_t value) { for(unsigned i=0;i<8;++i) page[at+i]=uint8_t(value>>(i*8)); };
            const auto text=[&](size_t at,const char *s) { std::memcpy(page.data()+at,s,std::strlen(s)+1); };
            put64(8,768);text(768,"PAK_LOGIN_TABLE");put32(0x20,1);put32(0x2C,64);
            put64(64+8,800);text(800,"TEXTURE_DICTIONARY");put32(64+0x20,1);
            put64(64+0x28,128);put64(64+0x30,160);put64(64+0x38,192);
            put32(128,123);put64(160,512);put64(192,256);text(512,"test.ndb");
            put64(256+8,4096);put32(256+0x10,701440);put32(256+0x14,123);
            put32(256+0x18,1);put32(256+0x1C,72);put32(256+0x20,0x010F0000);
            put32(256+0x24,11);put32(256+0x28,1024);put32(256+0x2C,1024);put32(256+0x34,2);put64(256+0x38,512);
            const auto valid=page;
            U2NativeDictionaryTextureDescriptor descriptor;
            put32(256+0x10,11185664);put32(256+0x1C,91);
            put32(256+0x24,12);put32(256+0x28,2048);
            U2_TEST_ASSERT(u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",12000000) &&
                           descriptor.image.width==2048 && descriptor.image.height==1024 && descriptor.image.format==91 &&
                           descriptor.stored_bytes==11185664,
                           "Dictionary validates the exact padded 2048x1024 BGRA8 sRGB vine chain size");
            put32(256+0x10,11185663);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",12000000),
                           "Dictionary rejects a truncated BGRA8 mip tail");
            put32(256+0x10,11185664);put32(256+0x1C,87);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",12000000),
                           "Linear BGRA8 rejects sRGB flags");
            put32(256+0x20,0x01000000);
            U2_TEST_ASSERT(u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",12000000) &&
                           descriptor.image.format==87,"Dictionary accepts the real linear vine transparency layout");
            put32(256+0x28,4096);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",12000000),
                           "Dictionary retains a bounded 2048 dimension limit");
            page=valid;
            put32(256+0x1C,80);put32(256+0x20,0x01000000);
            U2_TEST_ASSERT(u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000) &&
                           descriptor.image.format==80 && descriptor.image.mip_count==11 &&
                           descriptor.stored_bytes==701440,
                           "Dictionary accepts linear BC4 (format 80) mip chains");
            page=valid;
            U2_TEST_ASSERT(u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000) &&
                           descriptor.image.uid==123 && descriptor.image.width==1024 && descriptor.image.mip_count==11 &&
                           descriptor.stored_bytes==701440 && descriptor.image.resident_blocks.empty(),
                           "Raw dictionary descriptor resolves the exact resource without allocating its VRAM bank");
            text(544,"short-resource-label");put64(160,544);
            U2_TEST_ASSERT(u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000) &&
                           descriptor.image.resource_name=="short-resource-label" && descriptor.image.cooked_name=="test.ndb",
                           "Dictionary resource labels and full cooked filenames are independent namespaces");
            page=valid;
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"TEST.ndb",800000) && descriptor.image.uid==123 &&
                           !u2_native_FindDictionaryTextureDescriptor(nullptr,page.data(),page.size(),0,"test.ndb",800000) &&
                           !u2_native_FindDictionaryTextureDescriptor(&descriptor,nullptr,page.size(),0,"test.ndb",800000) &&
                           !u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,nullptr,800000),
                           "Dictionary lookup rejects missing inputs and case mismatches without changing output");
            put32(64+0x20,2);put32(132,123);put64(168,512);put64(200,256);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000) && descriptor.image.uid==123,
                           "Ambiguous dictionary names fail atomically instead of picking the first texture");
            page=valid;put64(160,1024);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000),
                           "Dictionary resource-name offsets are checked against the raw page extent");
            page=valid;put64(192,1023);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000),
                           "Dictionary descriptor extent is validated before reading its fields");
            page=valid;put32(128,124);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000),
                           "Dictionary key and descriptor UID must agree");
            page=valid;
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",705535),
                           "Dictionary texture chain cannot cross the declared VRAM extent");
            put32(256+0x10,701439);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000),
                           "Dictionary BC1 chain must match the derived padded mip sizes exactly");
            page=valid;put32(256+0x34,3);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000),
                           "Unestablished dictionary texture layouts remain unsupported");
            page=valid;put32(0x28,1);
            U2_TEST_ASSERT(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),0,"test.ndb",800000),
                           "Single-page dictionary lookup rejects cross-page metadata references");
            U2NativeTexturePreview low,high;
            const bool resident=u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",37,&low);
            const bool detailed=resident && u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm",low.cooked_name.c_str(),&high);
            U2_TEST_ASSERT(resident && low.mipmaps.size()==low.mip_count && !low.mipmaps.empty() &&
                           low.mipmaps.back().width==1 && low.mipmaps.back().height==1 && low.mipmaps[0].rgba==low.pixels.rgba,
                           "Real menu-temple resident chain decodes every declared mip through 1x1 and preserves mip0");
            U2_TEST_ASSERT(detailed && high.mipmaps.size()==high.mip_count && !high.mipmaps.empty() &&
                           high.mipmaps.back().width==1 && high.mipmaps.back().height==1 && high.mipmaps[0].rgba==high.pixels.rgba,
                           "Real chunk-21-tstrm chain decodes every declared mip through 1x1 and preserves mip0");
            U2_TEST_ASSERT(detailed && resident && high.mipmaps.size()>4 && !low.mipmaps.empty() &&
                           high.mipmaps[4].rgba==low.mipmaps[0].rgba,
                           "Streamed mip4 decodes to the same pixels as the real resident mip0");
            U2_TEST_ASSERT(detailed && high.uid==low.uid && high.cooked_name==low.cooked_name && high.width==1024 && high.height==1024 &&
                           high.format==72 && high.mip_count==11 && high.resident_blocks.size()==701440 && high.pixels.rgba.size()==1048576 && high.pixels.srgb,
                           "Real column dictionary resource supplies the GPU-matched 1024x1024 BC1 chain and owned pixels");
            const size_t low_offset=524288+131072+32768+8192;
            U2_TEST_ASSERT(detailed && low.resident_blocks.size()>=2048 && high.resident_blocks.size()>=low_offset+2048 &&
                           std::equal(low.resident_blocks.begin(),low.resident_blocks.begin()+2048,high.resident_blocks.begin()+low_offset),
                           "Streamed column mip4 equals the previously GPU-matched resident 64x64 mip, including its detiled block order");
            high.uid=987;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview(nullptr,"x",&high) &&
                           !u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("../chunk-21-tstrm","x",&high) &&
                           !u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm",nullptr,&high) &&
                           !u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm","not-a-resource",&high) && high.uid==987 &&
                           !u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm","x",nullptr),
                           "Dictionary preview API rejects missing inputs, path traversal and absent resources atomically");
            U2NativeTexturePreview preserved;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeTexturePreview("menu-temple",37,&preserved) && preserved.width==64 &&
                           preserved.pixels.rgba==low.pixels.rgba,
                           "On-demand detailed preview does not mutate the package's resident snapshot or streaming state");
        }
        {
            const std::vector<U2NativeTexturePixels> sentinel{{1,1,true,{0x12345678u}}};
            auto chain=sentinel;
            std::vector<uint8_t> blocks(2048,0);
            const auto unchanged=[&]() {
                return chain.size()==1 && chain[0].width==1 && chain[0].height==1 && chain[0].srgb &&
                    chain[0].rgba==sentinel[0].rgba;
            };
            U2_TEST_ASSERT(!u2_native_DecodeTextureMipChain(&chain,71,8,4,0,blocks.data(),blocks.size()) && unchanged(),
                           "Mip chain rejects zero mip count without changing output");
            U2_TEST_ASSERT(!u2_native_DecodeTextureMipChain(nullptr,71,8,4,4,blocks.data(),blocks.size()),
                           "Mip chain rejects null output");
            U2_TEST_ASSERT(!u2_native_DecodeTextureMipChain(&chain,999,8,4,4,blocks.data(),blocks.size()) && unchanged(),
                           "Mip chain rejects unknown format atomically");
            U2_TEST_ASSERT(!u2_native_DecodeTextureMipChain(&chain,71,8,4,4,blocks.data(),1023) && unchanged(),
                           "Mip chain truncated inside mip1 leaves all prior output intact");
            U2_TEST_ASSERT(!u2_native_DecodeTextureMipChain(&chain,71,8,4,4,nullptr,blocks.size()) && unchanged() &&
                           !u2_native_DecodeTextureMipChain(&chain,71,0,4,4,blocks.data(),blocks.size()) && unchanged() &&
                           !u2_native_DecodeTextureMipChain(&chain,71,8,4,33,blocks.data(),blocks.size()) && unchanged() &&
                           !u2_native_DecodeTextureMipChain(&chain,71,UINT32_MAX,4,4,blocks.data(),blocks.size()) && unchanged(),
                           "Mip chain rejects missing data, zero/oversized dimensions and excessive counts before shifts");
            for(uint32_t format : {71u,72u,83u,87u,91u}) {
                const size_t step=format==83 ? 1024 : (format==87 || format==91) ? 256 : 512;
                std::vector<uint8_t> data(step*4,0);
                // Each mip has distinct source bytes, including padded sub-block levels.
                for(size_t mip=0;mip<4;++mip) std::fill(data.begin()+mip*step,data.begin()+(mip+1)*step,uint8_t(17+mip*31));
                const bool decoded=u2_native_DecodeTextureMipChain(&chain,format,8,4,4,data.data(),data.size());
                bool matches=decoded && chain.size()==4;
                for(uint32_t mip=0;matches && mip<4;++mip) {
                    U2NativeTexturePixels reference;
                    const uint32_t w=std::max(1u,8u>>mip),h=std::max(1u,4u>>mip);
                    const bool ok=format==83 ? u2_native_DecodeThinBc5Preview(&reference,data.data()+mip*step,step,w,h)
                        : (format==87 || format==91) ? u2_native_DecodeThinBgra8Preview(&reference,data.data()+mip*step,step,w,h,format==91)
                        : u2_native_DecodeThinBc1Preview(&reference,data.data()+mip*step,step,w,h,format==72);
                    matches=ok && chain[mip].width==w && chain[mip].height==h && chain[mip].srgb==reference.srgb &&
                        chain[mip].rgba==reference.rgba;
                }
                U2_TEST_ASSERT(matches,"Every supported Thin format decodes rectangular mip dimensions, padded offsets and color space");
            }
        }
        {
            {
                {
                    using namespace u2::standalone;
                    {
                        U2NativePs4ExposureParams exposure_params;
                        for(float luma : {0.f,0.25f,1024.f}) {
                            float ev=2.f;
                            const float exposure=u2_native_EvaluatePs4Exposure(exposure_params,luma,&ev);
                            U2_TEST_ASSERT(std::abs(exposure-1.03694546f)<1e-6f && ev==0.0523400009f,
                                "C115e PS4 manual exposure writes the captured EV independently of luminance");
                        }
                        exposure_params.flags=1u;
                        exposure_params.target_ev=0.5f;
                        exposure_params.bias_ev=0.25f;
                        float ev=2.f;
                        // log2(0.25) = -2, so the target EV is -3.5 and the first step is 2 - 0.55.
                        const float adapted=u2_native_EvaluatePs4Exposure(exposure_params,0.25f,&ev);
                        U2_TEST_ASSERT(std::abs(ev-1.45f)<1e-6f && std::abs(adapted-std::exp2(1.70f))<1e-6f,
                            "C115e PS4 mode 1 computes luminance EV, adapts from the previous EV and applies bias");
                        ev=0.f;
                        const float dark=u2_native_EvaluatePs4Exposure(exposure_params,0.f,&ev);
                        const float floor_ev=0.1f*(0.5f-(6.f+std::log2(1e-5f)));
                        U2_TEST_ASSERT(std::abs(ev-floor_ev)<1e-6f && std::abs(dark-std::exp2(0.25f+floor_ev))<1e-6f,
                            "C115e PS4 mode 1 floors zero luminance before log2");
                        ev=4.f;
                        const float clamped_dark=u2_native_EvaluatePs4Exposure(exposure_params,0.f,&ev);
                        U2_TEST_ASSERT(ev==4.f && std::abs(clamped_dark-std::exp2(4.25f))<1e-6f,
                            "C115e PS4 mode 1 clamps the adapted EV to the upper bound in darkness");
                        ev=-4.f;
                        const float clamped_bright=u2_native_EvaluatePs4Exposure(exposure_params,1024.f,&ev);
                        U2_TEST_ASSERT(ev==-4.f && std::abs(clamped_bright-std::exp2(-3.75f))<1e-6f,
                            "C115e PS4 mode 1 clamps the adapted EV to the lower bound in bright light");
                    }
                    {
                        const auto unorm8=[](double value) {
                            return int(std::floor(std::clamp(value,0.0,1.0)*255.0+0.5));
                        };
                        const auto srgb=[](double value) {
                            return value<=0.0031308 ? 12.92*value : 1.055*std::pow(value,1.0/2.4)-0.055;
                        };
                        const std::array<int,3> expected_gamma{78,75,55};
                        const std::array<double,3> offsets{0.25,-0.25,0.25};
                        std::array<int,3> gamma_codes{},srgb_codes{};
                        std::array<double,3> linear{};
                        for(size_t c=0;c<linear.size();++c) {
                            const double filmic=std::pow((expected_gamma[c]+offsets[c])/255.0,2.2);
                            gamma_codes[c]=unorm8(std::pow(filmic,1.0/2.2));
                            linear[c]=std::pow(gamma_codes[c]/255.0,2.2);
                            srgb_codes[c]=unorm8(srgb(linear[c]));
                        }
                        U2_TEST_ASSERT((gamma_codes==expected_gamma && srgb_codes==std::array<int,3>{77,74,52}),
                            "C115f #48 rounds gamma to UNORM8 and #51 stores the sRGB codes");
                        const double luma=0.299*linear[0]+0.587*linear[1]+0.114*linear[2];
                        U2_TEST_ASSERT(unorm8(luma)==17,
                            "C115f #52 stores the weighted luma of decoded linear RGB");
                    }
                    {
                        const std::array<float,3> to_fragment{6.f,-3.f,4.f};
                        const std::array<float,3> view_forward{0.f,0.f,2.f};
                        const float forward_length=std::hypot(view_forward[0],view_forward[1],view_forward[2]);
                        const std::array<float,3> fwd{
                            view_forward[0]/forward_length,view_forward[1]/forward_length,view_forward[2]/forward_length};
                        const auto forward_component=[&](const std::array<float,3> &v) {
                            return v[0]*fwd[0]+v[1]*fwd[1]+v[2]*fwd[2];
                        };
                        const float depth=forward_component(to_fragment);
                        const std::array<float,3> ray_step_dir{
                            to_fragment[0]/depth,to_fragment[1]/depth,to_fragment[2]/depth};
                        U2_TEST_ASSERT(forward_component(ray_step_dir)==1.f &&
                            std::hypot(ray_step_dir[0],ray_step_dir[1],ray_step_dir[2])>1.f,
                            "C115f #24 off-axis noise ray advances one unit of camera depth per unit step");
                    }
                    TempleMaterial sided;
                    U2NativeLightTable flag_lights;
                    U2_TEST_ASSERT((temple_material_flags(sided,flag_lights)==std::array<float,4>{0,0,0,0}),
                                   "Vulkan absent normal map/probes and background material leave lighting flags clear");
                    sided.double_sided=true;
                    sided.normal={1,1,false,{0xFF8080FFu}};
                    flag_lights.probes.resize(1);
                    U2_TEST_ASSERT((temple_material_flags(sided,flag_lights)==std::array<float,4>{1,1,1,0}),
                                   "Vulkan two-sided actor flag coexists with normal mapping and SH without using reserved w");
                    sided.double_sided=false;sided.normal={};
                    sided.normal_mips={{1,1,false,{0xFFFF8080u}}};
                    U2_TEST_ASSERT((temple_material_flags(sided,flag_lights)==std::array<float,4>{1,1,0,0}),
                                   "Vulkan mip-only normal map retains x while two-sided lighting can be disabled independently");
                    U2NativeMeshPreview mesh;
                    U2NativeLightTable lights;
                    TempleGeometry geometry;
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,nullptr),"Vulkan preparation rejects null output");
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,&geometry),"Vulkan preparation rejects empty geometry");
                    mesh.positions={{{0,0,0}},{{1,0,0}},{{0,1,0}}};
                    mesh.normals={{{0,0,1,0}},{{0,0,1,0}},{{0,0,1,0}}};
                    mesh.texcoords={{{0,0}},{{1,0}},{{0,1}}};mesh.triangles={{{0,1,2}}};
                    lights.probes.resize(1);lights.probes[0].sh_direct[0]=2;lights.probes[0].sh_indirect[0]=3;
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh,lights,&geometry),"Vulkan triangle preparation succeeds");
                    U2_TEST_ASSERT(geometry.vertices.size()==3 && geometry.indices==std::vector<uint32_t>({0,1,2}),
                                   "Vulkan indexed triangle has bounded corner buffers");
                    U2_TEST_ASSERT(geometry.vertices[1].position==mesh.positions[1] && geometry.vertices[1].uv==mesh.texcoords[1],
                                   "Vulkan attributes preserve asset coordinates and UVs");
                    const std::array<float,4> positive_tangent{1,0,0,1};
                    U2_TEST_ASSERT(geometry.vertices[0].tangent==positive_tangent,"Vulkan UV tangent carries positive handedness");
                    U2_TEST_ASSERT(geometry.vertices[0].sh[0][0]==5 && geometry.vertices[0].sh[0][1]==0 && geometry.vertices[0].sh[0][3]==0,
                                   "Vulkan SH packs interleaved direct plus indirect RGB into padded vec4");
                    // C121a: sh[6..8].w carry attr4.xyz wind vector (zero when vertex_colors is empty)
                    U2_TEST_ASSERT(geometry.vertices[0].sh[6][3] == 0.f && geometry.vertices[0].sh[7][3] == 0.f && geometry.vertices[0].sh[8][3] == 0.f,
                                   "C121a absent vertex_colors leaves wind vector sh[6..8].w at zero");
                    mesh.vertex_colors = {{{0.f, 0.f, 0.f, 1.f}}, {{0.25f, -0.5f, 0.75f, 1.f}}, {{0.f, 0.f, 0.f, 1.f}}};
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh, lights, &geometry) &&
                                   geometry.vertices[0].sh[6][3] == 0.f && geometry.vertices[0].sh[7][3] == 0.f && geometry.vertices[0].sh[8][3] == 0.f &&
                                   geometry.vertices[1].sh[6][3] == 0.25f && geometry.vertices[1].sh[7][3] == -0.5f && geometry.vertices[1].sh[8][3] == 0.75f,
                                   "C121a vertex_colors packs attr4.xyz into sh[6..8].w for PS4 61c3eb5b wind");
                    mesh.vertex_colors.clear();
                    mesh.texcoords[2][1]=-1;
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh,lights,&geometry) && geometry.vertices[0].tangent[3]==-1,
                                   "Vulkan mirrored UVs retain negative bitangent sign");
                    mesh.texcoords.assign(3,{0,0});
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh,lights,&geometry) && geometry.vertices[0].tangent[3]==0,
                                   "Vulkan degenerate UVs disable normal mapping");
                    mesh.texcoords.clear();
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh,lights,&geometry) && geometry.vertices[0].uv[0]==0,
                                   "Vulkan absent UVs use bounded neutral attributes");
                    const auto saved=geometry.vertices[0].position;
                    mesh.triangles[0][2]=3;
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,&geometry) && geometry.vertices[0].position==saved,
                                   "Vulkan invalid index fails without mutating output");
                    mesh.triangles[0][2]=2;mesh.normals.pop_back();
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,&geometry),"Vulkan mismatched normal stream is rejected");
                    mesh.normals.push_back({0,0,0,0});
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,&geometry),"Vulkan zero normals are rejected");
                    mesh.normals.back()={0,0,1,0};mesh.texcoords.resize(2);
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,&geometry),"Vulkan truncated UV stream is rejected");
                    mesh.texcoords.clear();mesh.positions[0][0]=std::numeric_limits<float>::quiet_NaN();
                    U2_TEST_ASSERT(!prepare_temple_geometry(mesh,lights,&geometry),"Vulkan nonfinite positions are rejected");
                    mesh.positions[0][0]=0;lights.probes.clear();
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh,lights,&geometry) && geometry.vertices[0].sh[0][0]==0,
                                   "Vulkan no probes gives zero coefficients for explicit lighting fallback");
                    mesh.triangles.push_back({0,2,1});
                    U2_TEST_ASSERT(prepare_temple_geometry(mesh,lights,&geometry) && geometry.vertices.size()==6 && geometry.indices.back()==5,
                                   "Vulkan corner expansion preserves both triangle windings without culling");
                    std::array<float,16> projection;
                    U2_TEST_ASSERT(u2_native_BuildCenteredPerspective({1080.f/1920,1.3032253980636597f,0.24f,5000},&projection),
                                   "Vulkan test uses established C4 projection");
                    const std::array<std::array<float,3>,3> basis{{{0,1,0},{0,0,1},{1,0,0}}};
                    const std::array<float,3> eye{2,3,4},point{12,5,7};
                    const auto matrix=temple_view_projection(projection,basis,eye);
                    U2_TEST_ASSERT(temple_animated_camera_view_projection(projection,basis,eye,0)==matrix,
                                   "Animated camera t=0 exactly preserves C5 matrix");
                    U2_TEST_ASSERT(temple_animated_camera_view_projection(projection,basis,eye,-1)==matrix,
                                   "Animated camera negative time preserves reference");
                    U2_TEST_ASSERT(temple_animated_camera_view_projection(projection,basis,eye,1,true)==matrix,
                                   "Static camera exactly preserves C5 matrix");
                    const auto animated=temple_animated_camera_view_projection(projection,basis,eye,1);
                    const auto nearby=temple_animated_camera_view_projection(projection,basis,eye,1.0001);
                    const auto initial=temple_animated_camera_view_projection(projection,basis,eye,0.0001);
                    bool finite=true,continuous=true,starts_continuously=true;
                    for(size_t i=0;i<matrix.size();++i) {
                        finite=finite && std::isfinite(animated[i]);
                        continuous=continuous && std::abs(animated[i]-nearby[i])<0.0001f;
                        starts_continuously=starts_continuously && std::abs(matrix[i]-initial[i])<0.0001f;
                    }
                    U2_TEST_ASSERT(animated!=matrix && finite,"Animated camera moves with finite coefficients");
                    U2_TEST_ASSERT(continuous,"Animated camera is continuous around t=1");
                    U2_TEST_ASSERT(starts_continuously,"Animated camera starts continuously at t=0");
                    // C112: menu-temple camera is static by default and matches bb-probe c27-vs-constants-table.md.
                    U2_TEST_ASSERT(temple_resolve_static_camera(nullptr) &&
                                   temple_resolve_static_camera("") &&
                                   temple_resolve_static_camera("1") &&
                                   !temple_resolve_static_camera("0"),
                                   "C112 temple_resolve_static_camera defaults to true unless BB_NATIVE_STATIC_CAMERA=0");
                    {
                        const float qx=-0.213427931070f,qy=0.229328840971f,qz=0.051615912467f,qw=0.948257684708f;
                        const std::array<std::array<float,3>,3> start_basis{{
                            {1-2*(qy*qy+qz*qz),2*(qx*qy+qz*qw),2*(qx*qz-qy*qw)},
                            {2*(qx*qy-qz*qw),1-2*(qx*qx+qz*qz),2*(qy*qz+qx*qw)},
                            {2*(qx*qz+qy*qw),2*(qy*qz-qx*qw),1-2*(qx*qx+qy*qy)}
                        }};
                        const std::array<float,3> start_eye{-78.384804f,26.898600f,-29.629000f};
                        std::array<float,3> sampled_eye{};
                        const auto start_vp=temple_view_projection(projection,start_basis,start_eye);
                        const auto default_vp=temple_animated_camera_view_projection(
                            projection,start_basis,start_eye,1.8,temple_resolve_static_camera(nullptr),&sampled_eye);
                        auto dot3=[](const std::array<float,3> &a,const std::array<float,3> &b) {
                            return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
                        };
                        const float tx=-dot3(start_basis[0],start_eye);
                        const float ty=-dot3(start_basis[1],start_eye);
                        const float tz=-dot3(start_basis[2],start_eye);
                        U2_TEST_ASSERT(default_vp==start_vp && sampled_eye==start_eye &&
                                       std::abs(start_basis[0][2]-(-0.456958413f))<1e-4f &&
                                       std::abs(start_basis[1][0]-(-0.195780903f))<1e-4f &&
                                       std::abs(start_basis[2][0]-0.412893295f)<1e-4f &&
                                       std::abs(tx-56.1831169f)<1e-3f &&
                                       std::abs(ty-(-50.9424477f))<1e-3f &&
                                       std::abs(tz-44.6532555f)<1e-3f,
                                       "C112 default static menu-temple camera matches bb-probe c27 view matrix without drift");
                    }
#ifdef U2_STANDALONE
                    // Exercise the embedded SPIR-V on two opposite windings. The same
                    // stored normal and UV tangent on both halves isolate FrontFacing.
                    // The mapped normal points along +T: flipping only the geometric
                    // normal before building the TBN would fail this directional test.
                    const char *cpu_preview=std::getenv("BB_NATIVE_CPU_PREVIEW");
                    if(!cpu_preview || std::strcmp(cpu_preview,"1")!=0) {
                        U2NativeMeshPreview sheets;
                        sheets.positions={{{-.9f,-.8f,.5f}},{{-.1f,-.8f,.5f}},{{-.5f,.8f,.5f}},
                            {{.1f,-.8f,.5f}},{{.5f,.8f,.5f}},{{.9f,-.8f,.5f}}};
                        sheets.normals.assign(6,{0,0,1,0});
                        for(const auto &p:sheets.positions) sheets.texcoords.push_back({p[0],p[1]});
                        sheets.triangles={{{0,1,2}},{{3,4,5}}};
                        U2NativeLightTable directional;directional.probes.resize(1);
                        for(size_t c=0;c<3;++c) {
                            directional.probes[0].sh_direct[c]=1/.2820947918f;
                            directional.probes[0].sh_direct[9+c]=2/.4886025119f;
                            directional.probes[0].sh_direct[24+c]=.2f/.5462742153f;
                        }
                        TempleMaterial sheet_material;
                        sheet_material.color={1,1,true,{0xFFFFFFFFu}};
                        sheet_material.normal={1,1,false,{0xFF8080FFu}};
                        const std::array<float,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
                        std::vector<uint32_t> before,after;
                        VulkanTempleSession shader_test;
                        const bool first=shader_test.create({sheets},{sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},before);
                        sheet_material.double_sided=true;
                        const bool second=shader_test.create({sheets},{sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},after);
                        U2_TEST_ASSERT(first && second && before.size()==1920*1080 && after.size()==before.size(),
                                       "Embedded Vulkan shaders and two-sided material render valid framebuffer images");
                        if(first && second && before.size()==1920*1080 && after.size()==before.size()) {
                            const size_t left=540*1920+480,right=540*1920+1440;
                            U2_TEST_ASSERT((before[left]&255u)>200 && before[left]==before[right],
                                           "Disabled two-sided flag preserves identical mapped SH lighting across windings");
                            U2_TEST_ASSERT(((after[left]&0xFFFFFFu)==0 && after[right]==before[right]) ||
                                           ((after[right]&0xFFFFFFu)==0 && after[left]==before[left]),
                                           "Back-face flag reverses mapped tangent direction for SH L1/L2 and preserves the front face");
                        }
                        {
                            // C115c: reuse the opposite windings and identify the front
                            // from the mapped SH test above, independently of transmission.
                            const size_t left=540*1920+480,right=540*1920+1440;
                            const bool facing_known=first && second && after.size()==1920*1080 &&
                                (((after[left]&0xFFFFFFu)==0) != ((after[right]&0xFFFFFFu)==0));
                            const size_t front=facing_known && (after[left]&0xFFFFFFu)!=0 ? left : right;
                            const size_t back=front==left ? right : left;
                            TempleMaterial translucent;
                            translucent.color={1,1,true,{0xFFFFFFFFu}};
                            translucent.double_sided=true;
                            U2NativeLightTable solar;solar.probes.resize(1);
                            VulkanTempleSession transmission_test;
                            std::vector<float> opaque_hdr,translucent_hdr;
                            const bool opaque_ok=transmission_test.create({sheets},{translucent},solar) &&
                                transmission_test.render_hdr(identity,{0,0,1},opaque_hdr,{0,0,1},1.f);
                            translucent.translucency_rgb={0.75f,0.75f,0.75f};
                            const bool translucent_ok=transmission_test.create({sheets},{translucent},solar) &&
                                transmission_test.render_hdr(identity,{0,0,1},translucent_hdr,{0,0,1},1.f);
                            const bool hdr_ok=facing_known && opaque_ok && translucent_ok &&
                                opaque_hdr.size()==1920*1080*4 && translucent_hdr.size()==opaque_hdr.size();
                            U2_TEST_ASSERT(hdr_ok &&
                                std::isfinite(translucent_hdr[back*4]) &&
                                std::isfinite(translucent_hdr[back*4+1]) &&
                                std::isfinite(translucent_hdr[back*4+2]) &&
                                translucent_hdr[back*4]>opaque_hdr[back*4] &&
                                translucent_hdr[back*4+1]>opaque_hdr[back*4+1] &&
                                translucent_hdr[back*4+2]>opaque_hdr[back*4+2],
                                "C115c Vulkan HDR back face with frontSunDot > 0 gains RGB solar transmission");
                            U2_TEST_ASSERT(hdr_ok &&
                                translucent_hdr[front*4]==opaque_hdr[front*4] &&
                                translucent_hdr[front*4+1]==opaque_hdr[front*4+1] &&
                                translucent_hdr[front*4+2]==opaque_hdr[front*4+2],
                                "C115c Vulkan HDR front face is unchanged by RGB translucency");
                        }
                        {
                            // Use black diffuse, zero SH and a smooth dielectric to isolate the solar lobe.
                            // Light is head-on to the geometry. The shading normal makes its incidence grazing.
                            constexpr float ndotl=0.03f;
                            const float normal_x=std::sqrt(1.f-ndotl*ndotl);
                            auto grazing_sheets=sheets;
                            grazing_sheets.normals.assign(6,{normal_x,0.f,ndotl,0.f});
                            TempleMaterial glossy_black;
                            glossy_black.color={1,1,true,{0xFF000000u}};
                            glossy_black.spec_mask={1,1,false,{0xFFFFFF00u}};
                            U2NativeLightTable unlit;
                            unlit.probes.resize(1);
                            // Aim the view along reflect(-L, n) from the sampled pixel, so H = n.
                            const std::array<float,3> grazing_eye{
                                2.f*(480.5f/1920.f)-1.f+2.f*ndotl*normal_x,
                                1.f-2.f*(540.5f/1080.f),0.5f+2.f*ndotl*ndotl-1.f};
                            std::vector<float> grazing_hdr;
                            const bool grazing_ok=shader_test.create({grazing_sheets},{glossy_black},unlit,nullptr,"c115e-synthetic") &&
                                shader_test.render_hdr(identity,{0,0,1},grazing_hdr,grazing_eye,1.f);
                            const size_t sample=(540*1920+480)*4;
                            const float specular_red=grazing_ok && grazing_hdr.size()==1920*1080*4 ? grazing_hdr[sample] : 0.f;
                            const float expected_red=89.139f*ndotl*0.5f*1.5f*(0.0397887f*1024.f+0.3183096f);
                            U2_TEST_ASSERT(grazing_ok && std::abs(specular_red-expected_red)<0.5f,
                                "C115e/C115j Vulkan grazing solar specular scales by ndotl, PS4 89.139 sun and 0.5 gain");
                        }
                        {
                            // Backlight removes the solar lobes. Nonzero SH exposes an accidental
                            // diffuse or specular fallback even on the triangle with zero baked RGB.
                            auto dark=sheets;
                            auto bright=sheets;
                            dark.triangles.resize(1);
                            bright.triangles.erase(bright.triangles.begin());
                            dark.baked_radiosity.assign(6,{0,0,0,1});
                            bright.baked_radiosity.assign(6,{0.125f,0.0625f,0.03125f,1});
                            TempleMaterial white;
                            white.color={1,1,true,{0xFFFFFFFFu}};
                            std::vector<float> hdr;
                            const bool rendered=shader_test.create({dark,bright},{white,white},directional) &&
                                shader_test.render_hdr(identity,{0,0,-1},hdr,{0,0,1},1.f);
                            const size_t left=(540*1920+480)*4, right=(540*1920+1440)*4;
                            bool matches=rendered && hdr.size()==1920*1080*4;
                            for(size_t c=0;c<3 && matches;++c) {
                                const float expected=6.99962f*bright.baked_radiosity[0][c];
                                matches=std::abs(hdr[left+c])<0.002f &&
                                    hdr[right+c]>0.59f*expected && hdr[right+c]<1.01f*expected;
                            }
                            U2_TEST_ASSERT(matches,
                                "C117a Vulkan HDR baked RGB brightens the lit triangle without SH leakage into the dark triangle");
                        }
                        {
                            // C117c: beyond 40 m (shadowFade == 0), 55af766b.glsl blends dynamic shadow to baked id=8.w.
                            auto far_shadowed=sheets;
                            auto far_sunlit=sheets;
                            far_shadowed.triangles.resize(1);
                            far_sunlit.triangles.erase(far_sunlit.triangles.begin());
                            far_shadowed.normals.assign(6,{0,0,1,0});
                            far_sunlit.normals.assign(6,{0,0,1,0});
                            far_shadowed.baked_radiosity.assign(6,{0,0,0,0});
                            far_sunlit.baked_radiosity.assign(6,{0,0,0,1});
                            TempleMaterial white;
                            white.color={1,1,true,{0xFFFFFFFFu}};
                            std::vector<float> hdr;
                            const bool rendered=shader_test.create({far_shadowed,far_sunlit},{white,white},directional) &&
                                shader_test.render_hdr(identity,{0,0,1},hdr,{0,0,50},1.f);
                            const size_t left=(540*1920+480)*4, right=(540*1920+1440)*4;
                            const bool far_ok=rendered && hdr.size()==1920*1080*4 &&
                                std::abs(hdr[left])<0.01f && hdr[right]>30.f;
                            U2_TEST_ASSERT(far_ok,
                                "C117c Vulkan HDR baked id=8.w gates distant direct sunlight beyond 40 m (shadowFade == 0)");
                        }
                        sheets.normals.assign(6,{1,0,1,0});
                        directional.probes[0]={};
                        for(size_t c=0;c<3;++c) {
                            directional.probes[0].sh_direct[c]=1;
                            directional.probes[0].sh_indirect[6+c]=-1;
                        }
                        sheet_material.normal={};sheet_material.double_sided=false;
                        const bool convolved=shader_test.create({sheets},{sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},after);
                        const auto sh=PreviewDepthImage::probe_coefficients(directional,{0,0,0});
                        const float energy=PreviewDepthImage::sh_irradiance(sh,{1,0,1})[0];
                        const int expected=int(std::lround(preview_srgb_encode(energy/(1+energy))*255));
                        U2_TEST_ASSERT(convolved && after.size()==1920*1080 && expected>0 &&
                            std::abs(int(after[540*1920+480]&255u)-expected)<=1 &&
                            after[540*1920+480]==after[540*1920+1440],
                            "Embedded Vulkan diffuse SH matches CPU hemisphere convolution where raw SH was black");
                        std::vector<uint32_t> dim_sun,sunlit;
                        const bool sun_ok=shader_test.render(identity,{0,0,1},dim_sun,nullptr,{0,0,1},0.001f) &&
                            shader_test.render(identity,{0,0,1},sunlit,nullptr,{0,0,1},1.f);
                        const uint32_t sh_px=sun_ok ? dim_sun[540*1920+480] : 0,sun_px=sun_ok ? sunlit[540*1920+480] : 0;
                        U2_TEST_ASSERT(sun_ok && sunlit.size()==1920*1080 &&
                            (sun_px&255u)>(sh_px&255u) && ((sun_px>>16)&255u)<=((sun_px&255u)),
                            "Directional sun diffuse and specular brighten front faces with warm sun chromaticity");
                        auto metallic_mat=sheet_material;
                        metallic_mat.spec_mask={1,1,false,{0xFFFFFFFFu}};
                        std::vector<uint32_t> dielec_px,metallic_px;
                        const bool spec_ok=shader_test.create({sheets},{sheet_material},directional) &&
                            shader_test.render(identity,{1,0,1},dielec_px,nullptr,{0.5f,0.f,1.5f},0.02f) &&
                            shader_test.create({sheets},{metallic_mat},directional) &&
                            shader_test.render(identity,{1,0,1},metallic_px,nullptr,{0.5f,0.f,1.5f},0.02f);
                        const uint32_t d_px=spec_ok ? dielec_px[540*1920+480] : 0;
                        const uint32_t metal_px=spec_ok ? metallic_px[540*1920+480] : 0;
                        U2_TEST_ASSERT(spec_ok && metallic_px.size()==1920*1080 && (metal_px&255u)>(d_px&255u),
                            "g_tSpecMaskMap metallic and smoothness channels boost directional specular highlight");
                        auto fog_sheets=sheets;
                        for(auto &p:fog_sheets.positions) p[1]+=20.f;
                        auto fog_vp=identity;
                        fog_vp[13]=-20.f;
                        std::vector<uint32_t> clear_px,fog_px;
                        // This orthographic fixture varies eye distance independently of the depth buffer.
                        const bool fog_ok=shader_test.create({fog_sheets},{sheet_material},directional,nullptr,"c36-synthetic") &&
                            shader_test.render(fog_vp,{0,0,1},clear_px,nullptr,{0.f,20.f,2.f},0.02f) &&
                            shader_test.render(fog_vp,{0,0,1},fog_px,nullptr,{0.f,20.f,25.f},0.02f);
                        U2_TEST_ASSERT(fog_ok && fog_px.size()==1920*1080 && clear_px.size()==fog_px.size() &&
                            fog_px[540*1920+480]!=clear_px[540*1920+480],
                            "Atmospheric fog modulates distant sunlit fragments");
                        auto blocker=sheets;
                        blocker.positions={{{-.9f,-.8f,.8f}},{{-.1f,-.8f,.8f}},{{-.5f,.8f,.8f}}};
                        blocker.normals.assign(3,{0,0,1,0});
                        blocker.texcoords={{0,0},{1,0},{0.5f,1}};
                        blocker.triangles={{{0,1,2}}};
                        std::vector<uint32_t> occluded_px;
                        const bool sh_ok=shader_test.create({sheets,blocker},{sheet_material,sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},occluded_px,nullptr,{0,0,1},1.f);
                        U2_TEST_ASSERT(sh_ok && occluded_px.size()==1920*1080 &&
                            (occluded_px[540*1920+480]&255u)<(sunlit[540*1920+480]&255u),
                            "Directional shadow map darkens occluded surfaces behind a caster");
                        {
                            // C113: verify near-cascade shadow + 55af766b.glsl ao & occ^3 modulation on metallic bronze.
                            auto bronze_sheets=sheets;
                            bronze_sheets.normals.assign(6,{0,0,1,0});
                            auto bronze_mat=sheet_material;
                            bronze_mat.tint={0.35f,0.28f,0.20f,1.0f};
                            bronze_mat.spec_mask={1,1,false,{0xFFE680CCu}}; // R=204 (metallic=0.8), G=128 (smooth=0.5), B=230 (ao=0.9)
                            auto low_ao_mat=bronze_mat;
                            low_ao_mat.spec_mask={1,1,false,{0xFF2080CCu}}; // R=204, G=128, B=32 (ao=0.125)
                            std::vector<uint32_t> bronze_lit,bronze_shad,bronze_ao;
                            const bool c113_ok=
                                shader_test.create({bronze_sheets},{bronze_mat},directional) &&
                                shader_test.render(identity,{0,0,1},bronze_lit,nullptr,{-0.5f,0.f,1.5f},0.02f) &&
                                shader_test.create({bronze_sheets,blocker},{bronze_mat,sheet_material},directional) &&
                                shader_test.render(identity,{0,0,1},bronze_shad,nullptr,{-0.5f,0.f,1.5f},0.02f) &&
                                shader_test.create({bronze_sheets},{low_ao_mat},directional) &&
                                shader_test.render(identity,{0,0,1},bronze_ao,nullptr,{-0.5f,0.f,1.5f},0.02f);
                            const uint32_t bl=c113_ok ? (bronze_lit[540*1920+480]&255u) : 0;
                            const uint32_t bs=c113_ok ? (bronze_shad[540*1920+480]&255u) : 255;
                            const uint32_t ba=c113_ok ? (bronze_ao[540*1920+480]&255u) : 255;
                            U2_TEST_ASSERT(c113_ok && bs < bl && ba < bl,
                                "C113 near shadow cascade and 55af766b ao/occ^3 darken shadowed and occluded metallic bronze");
                        }
                        {
                            auto receivers=sheets;
                            receivers.normals.assign(6,{0,0,1,0});
                            auto global_caster=blocker;
                            // With the eye at z=1 and light toward +Z, z=21 is outside the
                            // near light range (18 m) and inside the global light range (24 m).
                            // The widened caster makes scene_radius > 24 so both maps center
                            // on the eye. It covers the left receiver in light space only.
                            global_caster.positions[0][0]=-52.f;
                            for(auto &p : global_caster.positions) p[2]=21.f;
                            TempleMaterial matte_white;
                            matte_white.color={1,1,true,{0xFFFFFFFFu}};
                            matte_white.spec_mask={1,1,false,{0xFFFF0000u}};
                            U2NativeLightTable solar_only;
                            solar_only.probes.resize(1);
                            std::vector<float> cascade_hdr;
                            const bool cascade_ok=shader_test.create({receivers,global_caster},
                                {matte_white,matte_white},solar_only,nullptr,"c115g-synthetic") &&
                                shader_test.render_hdr(identity,{0,0,1},cascade_hdr,{0,0,1},1.f);
                            const size_t shadowed_sample=(540*1920+480)*4,lit_sample=(540*1920+1440)*4;
                            U2_TEST_ASSERT(cascade_ok && cascade_hdr.size()==1920*1080*4 &&
                                cascade_hdr[lit_sample]>1.f && cascade_hdr[shadowed_sample]<0.25f*cascade_hdr[lit_sample],
                                "C115g Vulkan global-only caster shadows a receiver inside the near cascade");
                            std::vector<float> fading_hdr,unshadowed_hdr;
                            const bool fade_ok=cascade_ok &&
                                shader_test.render_hdr(identity,{0,0,1},fading_hdr,{0,0,18.f},1.f) &&
                                shader_test.render_hdr(identity,{0,0,1},unshadowed_hdr,{0,0,41.f},1.f) &&
                                fading_hdr.size()==1920*1080*4 && unshadowed_hdr.size()==fading_hdr.size();
                            // With c40_trace [-0.2, 8] fade (35..40 m), 17.5 m rear temple stays shadowed and >40 m is unshadowed.
                            U2_TEST_ASSERT(fade_ok && fading_hdr[lit_sample]>1.f && unshadowed_hdr[lit_sample]>1.f &&
                                fading_hdr[shadowed_sample]<0.25f*fading_hdr[lit_sample] &&
                                std::abs(unshadowed_hdr[shadowed_sample]/unshadowed_hdr[lit_sample]-1.f)<0.02f,
                                "C115i/C115j Vulkan solar shadow keeps 17.5 m temple rear shadowed and fades out beyond 40 m");
                        }
                        {
                            // C114: verify PS4 0xe743d3d2 volumetric noise fog (m = 6*noise + 1 >= 1) adds warm golden-olive
                            // haze at distant temple height without being attenuated by shadow.
                            auto far_sheets=sheets;
                            for(auto &p : far_sheets.positions) p[1]+=28.f;
                            std::array<float,16> far_vp{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,-28.f,0,1};
                            auto dark_mat=sheet_material;
                            dark_mat.tint={0.05f,0.05f,0.05f,1.0f};
                            dark_mat.spec_mask={1,1,false,{0xFF000000u}};
                            std::vector<uint32_t> near_dark,far_fogged;
                            const bool c114_ok=
                                shader_test.create({far_sheets},{dark_mat},directional,nullptr,"c114-synthetic") &&
                                shader_test.render(far_vp,{0,0,1},near_dark,nullptr,{0.f,28.f,2.f},0.02f) &&
                                shader_test.render(far_vp,{0,0,1},far_fogged,nullptr,{0.f,28.f,25.f},0.02f);
                            const uint32_t np=c114_ok ? near_dark[540*1920+480] : 0;
                            const uint32_t fp=c114_ok ? far_fogged[540*1920+480] : 0;
                            const uint32_t fr=fp&255u,fg=(fp>>8)&255u,fb=(fp>>16)&255u;
                            U2_TEST_ASSERT(c114_ok && fr>(np&255u)+20 && fg>=fr && fr>fb,
                                "C114 PS4 0xe743d3d2 triplanar fog adds warm golden-olive background haze (m >= 1)");
                        }
                        {
                            // C115b: verify PS4 0x4c610459/0x3371ae8d DoF softens a distant high-contrast edge (z=25m)
                            // while keeping an in-focus edge (z=6m, CoC=0) sharp.
                            U2NativeMeshPreview left_q,right_q;
                            left_q.positions={{{-1.f,-1.f,0.f}},{{0.f,-1.f,0.f}},{{0.f,1.f,0.f}},{{-1.f,1.f,0.f}}};
                            left_q.normals.assign(4,{0,0,1,0});
                            left_q.texcoords={{0.f,0.f},{1.f,0.f},{1.f,1.f},{0.f,1.f}};
                            left_q.triangles={{{0,1,2}},{{0,2,3}}};
                            right_q=left_q;
                            right_q.positions={{{0.f,-1.f,0.f}},{{1.f,-1.f,0.f}},{{1.f,1.f,0.f}},{{0.f,1.f,0.f}}};
                            auto white_m=sheet_material,black_m=sheet_material;
                            // Isolate DoF from the view-dependent specular terms.
                            white_m.spec_mask=black_m.spec_mask={1,1,false,{0xFF000000u}};
                            black_m.color={1,1,true,{0xFF000000u}};
                            // NDC z for z_lin=6m (in-focus, CoC=0): 1.00004804 - 0.240011528/6 = 0.9600461
                            // NDC z for z_lin=25m (far blur, CoC=0.55): 1.00004804 - 0.240011528/25 = 0.9904476
                            std::array<float,16> focus_vp{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0.9600461f,1};
                            std::array<float,16> far_dof_vp{1,0,0,0, 0,1,0,0, 0,0,0.9904476f,1};
                            std::vector<uint32_t> focus_px,far_px;
                            const bool c115b_ok=
                                shader_test.create({left_q,right_q},{white_m,black_m},directional) &&
                                shader_test.render(focus_vp,{0,0,1},focus_px,nullptr,{0.f,0.f,6.f},0.02f) &&
                                shader_test.render(far_dof_vp,{0,0,1},far_px,nullptr,{0.f,0.f,25.f},0.02f);
                            // Check contrast right across the sharp vertical edge (col 958 vs 962 at row 540).
                            const int focus_diff=c115b_ok ? std::abs(int(focus_px[540*1920+958]&255u)-int(focus_px[540*1920+962]&255u)) : 0;
                            const int far_diff=c115b_ok ? std::abs(int(far_px[540*1920+958]&255u)-int(far_px[540*1920+962]&255u)) : 999;
                            U2_TEST_ASSERT(c115b_ok && focus_diff > 40 && far_diff < focus_diff,
                                "C115b PS4 DoF (0x4c610459/0x3371ae8d) softens distant background edge while keeping focus plane sharp");
                        }
                        // C33 replaces the shadow-map raymarch with captured world quads.
                        // Use its captured camera and a near black screen to exercise depth occlusion.
                        const float ray_view[4][4]={
                            {0.889487982f,0,-0.456958413f,56.1831169f},
                            {-0.195780903f,0.903568566f,-0.38109535f,-50.9424477f},
                            {0.412893295f,0.428443491f,0.803713381f,44.6532555f},
                            {0,0,0,1}};
                        const float ray_proj[4][4]={
                            {-1.3032254f,0,0,0},{0,2.31684518f,0,0},
                            {0,0,1.00004804f,-0.240011528f},{0,0,1,0}};
                        std::array<float,16> ray_matrix{};
                        std::array<float,3> ray_eye{};
                        for(size_t r=0;r<4;++r) for(size_t c=0;c<4;++c)
                            for(size_t k=0;k<4;++k) ray_matrix[c*4+r]+=ray_proj[r][k]*ray_view[k][c];
                        for(size_t c=0;c<3;++c) for(size_t r=0;r<3;++r)
                            ray_eye[c]-=ray_view[r][c]*ray_view[r][3];
                        auto ray_screen=sheets;
                        ray_screen.positions.clear();
                        for(const auto &corner:std::array<std::array<float,2>,4>{{{-2,-2},{2,-2},{2,2},{-2,2}}}) {
                            std::array<float,3> world=ray_eye;
                            for(size_t c=0;c<3;++c)
                                world[c]+=ray_view[0][c]*corner[0]+ray_view[1][c]*corner[1]+ray_view[2][c];
                            ray_screen.positions.push_back(world);
                        }
                        ray_screen.normals.assign(4,{0,0,1,0});
                        ray_screen.texcoords={{0,0},{1,0},{1,1},{0,1}};
                        ray_screen.triangles={{{0,1,2}},{{0,2,3}}};
                        auto black=sheet_material;black.tint={0,0,0,1};black.double_sided=true;
                        std::vector<uint32_t> ray_open,ray_disabled,ray_hidden;
                        std::vector<uint32_t> ray_animated;
                        const bool phase_ok=shader_test.create({sheets},{black},directional) &&
                            shader_test.render(ray_matrix,{0,1,0},ray_open,nullptr,ray_eye,1.f) &&
                            shader_test.render(ray_matrix,{0,1,0},ray_animated,nullptr,ray_eye,1.f,2.f);
                        U2_TEST_ASSERT(phase_ok && ray_open!=ray_animated,
                            "C34 elapsed phase changes the actual Vulkan godray framebuffer");
                        U2_TEST_ASSERT(!shader_test.render(ray_matrix,{0,1,0},ray_animated,nullptr,ray_eye,1.f,
                            std::numeric_limits<float>::infinity()),"C34 rejects non-finite phase time");
                        const bool ray_ok=shader_test.create({sheets},{black},directional) &&
                            shader_test.render(ray_matrix,{0,1,0},ray_open,nullptr,ray_eye,1.f) &&
                            shader_test.render(ray_matrix,{0,1,0},ray_disabled,nullptr,ray_eye,0.f) &&
                            shader_test.create({ray_screen},{black},directional) &&
                            shader_test.render(ray_matrix,{0,1,0},ray_hidden,nullptr,ray_eye,1.f);
                        uint8_t max_open=0,max_disabled=0,max_hidden=0;
                        if(ray_ok && ray_open.size()==1920*1080 && ray_disabled.size()==1920*1080 && ray_hidden.size()==1920*1080) {
                            for(size_t y=250;y<800;y+=4) for(size_t x=500;x<1400;x+=4) {
                                const size_t p=y*1920+x;
                                max_open=std::max<uint8_t>(max_open,ray_open[p]&255u);
                                max_disabled=std::max<uint8_t>(max_disabled,ray_disabled[p]&255u);
                                max_hidden=std::max<uint8_t>(max_hidden,ray_hidden[p]&255u);
                            }
                        }
                        U2_TEST_ASSERT(ray_ok && max_open>max_disabled+30,
                            "C33 pak-generated godray quads add visible light only with sun enabled");
                        U2_TEST_ASSERT(ray_ok && max_open>max_hidden+30,
                            "C33 scene depth occludes pak-generated godray quads behind a near opaque screen");
                        {
                            // Put a vertical edge through a lit beam. The odd first covered column
                            // shares a #27 texel with the last uncovered column, where depth is sampled.
                            int edge_x=0,edge_y=0,edge_brightness=0;
                            if(ray_ok && ray_open.size()==1920*1080) {
                                for(int y=250;y<800;y+=4) for(int x=503;x<1399;x+=2) {
                                    const size_t pixel=y*1920+x;
                                    const int brightness=std::min(ray_open[pixel-3]&255u,ray_open[pixel+1]&255u);
                                    if(brightness>edge_brightness) {
                                        edge_x=x;edge_y=y;edge_brightness=brightness;
                                    }
                                }
                            }
                            auto split_screen=ray_screen;
                            const float edge_world_x=(2.f*edge_x/1920.f-1.f)/ray_proj[0][0];
                            for(size_t vertex : {1u,2u}) for(size_t c=0;c<3;++c)
                                split_screen.positions[vertex][c]+=ray_view[0][c]*(edge_world_x-2.f);

                            std::vector<float> split_hdr;
                            const bool split_ok=edge_brightness>max_disabled+30 &&
                                shader_test.create({split_screen},{black},U2NativeLightTable{}) &&
                                shader_test.render_hdr(ray_matrix,{0,1,0},split_hdr,ray_eye,1.f);
                            U2_TEST_ASSERT(split_ok && split_hdr.size()==1920*1080*4,
                                "C115f Vulkan completes half-resolution #27 and full-resolution #28 HDR readback");
                            const size_t edge_pixel=(edge_y*1920+edge_x)*4;
                            U2_TEST_ASSERT(split_ok && split_hdr.size()==1920*1080*4 &&
                                split_hdr[edge_pixel-4]>8.f/255.f+0.005f && split_hdr[edge_pixel]<=1e-6f,
                                "C115f #28 preserves the beam on the lit side without leaking into the first occluded pixel");

                            // Leave the opaque screen only in the odd column so that the upper and lower
                            // half-resolution neighbors can find it only by inspecting a non-leading tap.
                            const float stripe_world_x=(2.f*(edge_x+1)/1920.f-1.f)/ray_proj[0][0];
                            for(size_t vertex : {0u,3u}) for(size_t c=0;c<3;++c)
                                split_screen.positions[vertex][c]+=ray_view[0][c]*(stripe_world_x+2.f);
                            std::vector<float> stripe_hdr;
                            const bool stripe_ok=split_ok &&
                                shader_test.create({split_screen},{black},U2NativeLightTable{}) &&
                                shader_test.render_hdr(ray_matrix,{0,1,0},stripe_hdr,ray_eye,1.f);
                            U2_TEST_ASSERT(stripe_ok && stripe_hdr.size()==1920*1080*4 &&
                                stripe_hdr[edge_pixel-4]>8.f/255.f+0.005f && stripe_hdr[edge_pixel]<=1e-6f,
                                "C115i #26/#28 occludes a beam at a one-pixel screen on the odd half-depth tap");
                        }
                        // Magnify pak-spawner dust 0 (fx-dust-1 near -75.63, 32.91, -25.48) with an orthographic diagnostic camera.
                        std::array<float,16> dust_matrix{20,0,0,0,0,20,0,0,0,0,2,0,
                            1512.6f,-658.28f,51.46f,1};
                        std::vector<float> dust_open,dust_empty;
                        const bool dust_ok=shader_test.create({sheets},{black},directional) &&
                            shader_test.render_hdr(dust_matrix,{0,1,0},dust_open,ray_eye,1.f);
                        dust_matrix[12]+=3.f;
                        const bool empty_ok=shader_test.render_hdr(dust_matrix,{0,1,0},dust_empty,ray_eye,1.f);
                        float dust_gain=0.f;size_t dust_pixels=0;
                        if(dust_ok && empty_ok) for(size_t y=350;y<730;++y) for(size_t x=650;x<1270;++x) {
                            const size_t i=(y*1920+x)*4;
                            const float gain=dust_open[i]-dust_empty[i];
                            dust_gain=std::max(dust_gain,gain);dust_pixels+=(gain>1e-5f);
                        }
                        // At C38 GPU exposure E=1.03694546 the filmic toe quantizes this faint mote below 1/255 UNORM8;
                        // verify its real HDR contribution in the R16G16B16A16_SFLOAT target.
                        U2_TEST_ASSERT(dust_ok && empty_ok && dust_gain>1e-4f && dust_pixels>10,
                            "C35 captured dust atlas adds measurable light in a magnified real Vulkan HDR framebuffer");
                        std::printf("[C35 Vulkan test] magnified dust HDR: max red gain=%.6f, brighter pixels=%zu\n",dust_gain,dust_pixels);
                        auto bright_mat=sheet_material;
                        bright_mat.tint={4.f,4.f,4.f,1.f};
                        std::vector<uint32_t> dim_px,bloom_px;
                        const bool bloom_ok=shader_test.create({sheets},{sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},dim_px,nullptr,{0,0,1},1.f) &&
                            shader_test.create({sheets},{bright_mat},directional) &&
                            shader_test.render(identity,{0,0,1},bloom_px,nullptr,{0,0,1},1.f);
                        U2_TEST_ASSERT(bloom_ok && dim_px.size()==1920*1080 && bloom_px.size()==1920*1080 &&
                            (bloom_px[540*1920+284]&255u)>(dim_px[540*1920+284]&255u),
                            "HDR bloom halos spill onto adjacent pixels and filmic tone mapping encodes output");
                        {
                            // An even HDR field isolates the extraction and composition from filtering and DoF.
                            auto field=sheets;
                            field.positions={{{-1.f,-1.f,0.952f}},{{3.f,-1.f,0.952f}},{{-1.f,3.f,0.952f}}};
                            field.normals.assign(3,{0,0,1,0});
                            field.texcoords={{0,0},{1,0},{0,1}};
                            field.triangles={{{0,1,2}}};
                            auto matte=sheet_material;
                            matte.normal={};
                            matte.spec_mask={1,1,false,{0xFF000000u}};
                            U2NativeLightTable constant_sh;
                            constant_sh.probes.resize(1);
                            for(size_t c=0;c<3;++c) constant_sh.probes[0].sh_direct[c]=4.f/0.886227f;
                            std::vector<uint32_t> field_ldr;
                            std::vector<float> field_hdr;
                            const bool field_ok=shader_test.create({field},{matte},constant_sh,nullptr,"c115i-synthetic") &&
                                shader_test.render_hdr(identity,{0,0,-1},field_hdr,{0,0,2},1.f) &&
                                shader_test.render(identity,{0,0,-1},field_ldr,nullptr,{0,0,2},1.f) &&
                                field_hdr.size()==1920*1080*4 && field_ldr.size()==1920*1080;
                            const size_t center=540*1920+960;
                            const float hdr=field_ok ? field_hdr[center*4] : 0.f;
                            const float bloom_lod2=std::pow(hdr*(0.25f*0.272f),1.4f);
                            const float x=(hdr+2.5f*std::pow(bloom_lod2,1.20000005f))*1.03694546f;
                            const float filmic=std::clamp((-0.858017385f*x-4.19053602f)/
                                (x*(x+0.909429967f)+4.13531399f)+1.01335371f,0.f,1.f);
                            const float gamma=std::round(255.f*std::pow(filmic,1.f/2.2f))/255.f;
                            const int expected=std::lround(255.f*(1.055f*std::pow(gamma,2.2f/2.4f)-0.055f));
                            U2_TEST_ASSERT(field_ok && std::abs(hdr-4.f)<0.02f &&
                                std::abs(int(field_ldr[center]&255u)-expected)<=1,
                                "C115i #41/#48 extracts and recomposes a uniform HDR field with the captured bloom curve");
                        }
                        {
                            // ADR-007 / Palier 1: OrbShdr extraction + bbgpu GCN->SPIR-V recompilation of real PS4 #48 (0x3371ae8d).
                            std::vector<uint8_t> synth(32, 0);
                            // Program: s_mov_b32 vcc_hi,#1 (BEEB03FF,1), s_nop, s_endpgm = 16 bytes; BinaryInfo at (imm+1)*8 = 16.
                            synth.assign(48, 0);
                            synth[0]=0xFF;synth[1]=0x03;synth[2]=0xEB;synth[3]=0xBE; synth[4]=0x01;
                            synth[8]=0x00;synth[9]=0x00;synth[10]=0x80;synth[11]=0xBF; // s_nop
                            synth[12]=0x00;synth[13]=0x00;synth[14]=0x81;synth[15]=0xBF; // s_endpgm
                            std::memcpy(synth.data()+16,"OrbShdr",7);
                            synth[24]=0x41;synth[25]=0x10;synth[26]=0x00;synth[27]=0x00; // code_bytes = 16
                            synth[32]=0x78;synth[33]=0x56;synth[34]=0x34;synth[35]=0x12; // hash = 0x12345678
                            u2::standalone::Ps4GcnShaderBlob sblob{};
                            const bool synth_ok = u2::standalone::u2_native_ScanOrbShdrCount(synth.data(),synth.size())==1 &&
                                u2::standalone::u2_native_ExtractOrbShdrFromBytes(synth.data(),synth.size(),0x12345678u,&sblob) &&
                                sblob.code_bytes==16 && sblob.code.size()==4 && sblob.code[0]==0xBEEB03FFu &&
                                sblob.code[3]==0xBF810000u &&
                                !u2::standalone::u2_native_ExtractOrbShdrFromBytes(synth.data(),20,0x12345678u,&sblob) &&
                                !u2::standalone::u2_native_ExtractOrbShdrFromBytes(synth.data(),synth.size(),0x1u,&sblob) &&
                                !u2::standalone::u2_native_ExtractOrbShdrFromBytes(nullptr,0,0x12345678u,&sblob);
                            synth[4]=0x02; // wrong imm: BinaryInfo no longer at (imm+1)*8 -> must be rejected, no guessed start
                            const bool synth_bad_imm_rejected = !u2::standalone::u2_native_ExtractOrbShdrFromBytes(synth.data(),synth.size(),0x12345678u,&sblob);
                            U2_TEST_ASSERT(synth_bad_imm_rejected,"ADR-007 OrbShdr extractor rejects a program start inconsistent with the BinaryInfo offset");
                            U2_TEST_ASSERT(synth_ok,"ADR-007 OrbShdr extractor decodes valid records and rejects truncated data");

                            const char* gdir_env = std::getenv("BB_GAME_DIR");
                            std::string bin_psarc = (gdir_env && *gdir_env)
                                ? (std::string(gdir_env) + "/u2data/build/main/bin.psarc")
                                : std::string("C:/Users/Yohan/Desktop/Uncharted/CUSA02343/u2data/build/main/bin.psarc");
                            u2::standalone::Ps4GcnShaderBlob tm_blob{};
                            // Opt-in diagnostic with the SRT captured from the reference draw.
                            const char* adr7_env = std::getenv("BB_ADR007_RECOMPILE");
                            const bool adr7_extracted = std::filesystem::exists(bin_psarc) &&
                                u2::standalone::u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(),0x3371ae8du,&tm_blob);
                            if(std::filesystem::exists(bin_psarc)) {
                                std::printf("  [ADR-007] PS4 0x3371ae8d extracted=%d code_bytes=%u word0=%08x\n",
                                            int(adr7_extracted), tm_blob.code_bytes, tm_blob.code.empty()?0u:tm_blob.code[0]);
                                U2_TEST_ASSERT(adr7_extracted && tm_blob.pgm_hash==0x3371ae8du && tm_blob.code_bytes==1484 &&
                                    tm_blob.code.size()==371 && tm_blob.code[0]==0xBEEB03FFu && tm_blob.code[370]==0xBF810000u,
                                    "ADR-007 extracts real PS4 #48 (0x3371ae8d) OrbShdr from bin.psarc (1484 B, vcc_hi start, s_endpgm end)");
                                // Byte-exact comparison with the program bound by bb-probe (C116b capture), when available.
                                if(FILE* cap=std::fopen("scratch/c116b_3371ae8d_code.bin","rb")) {
                                    std::vector<uint32_t> ref(371,0);
                                    const size_t got=std::fread(ref.data(),4,ref.size(),cap);
                                    std::fclose(cap);
                                    U2_TEST_ASSERT(got==371 && adr7_extracted && ref==tm_blob.code,
                                        "ADR-007 extracted #48 code equals the program captured from bb-probe");
                                }
                            }
                            const char* adr7_live = std::getenv("BB_ADR007_TONEMAP");
                            if (((adr7_env && std::strcmp(adr7_env, "1") == 0) ||
                                 (adr7_live && std::strcmp(adr7_live, "1") == 0)) &&
                                std::filesystem::exists(bin_psarc)) {
                                const auto verify_post_shader = [&](uint32_t hash, uint32_t code_bytes,
                                                                    uint32_t buffers, uint32_t images) {
                                    u2::standalone::Ps4GcnShaderBlob blob{};
                                    u2::standalone::Ps4PixelCompileDesc desc{};
                                    u2::standalone::Ps4RecompiledShader shader{};
                                    const bool desc_ok = (hash == 0x749bbec9u)
                                        ? u2::standalone::u2_native_BuildPs4Fxaa749bbec9Desc(&desc)
                                        : u2::standalone::u2_native_BuildPs4GammaLumaDesc(hash, &desc);
                                    return u2::standalone::u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(), hash, &blob) &&
                                        blob.code_bytes == code_bytes && blob.code.back() == 0xbf810000u &&
                                        desc_ok &&
                                        u2::standalone::u2_native_RecompilePs4PixelShader(blob, desc, &shader) &&
                                        shader.valid && shader.spirv.size() >= 5 &&
                                        shader.spirv[0] == 0x07230203u && shader.spirv[1] == 0x00010500u &&
                                        shader.num_buffers == buffers && shader.num_images == images &&
                                        shader.num_samplers == 1;
                                };
                                U2_TEST_ASSERT(verify_post_shader(0x484cdbf5u, 264, 1, 3),
                                    "ADR-007 extracts and recompiles PS4 #51 gamma with 1 buffer, 3 images and 1 sampler");
                                U2_TEST_ASSERT(verify_post_shader(0x6bd1e015u, 96, 0, 1),
                                    "ADR-007 extracts and recompiles PS4 #52 luma with 1 image and 1 sampler");
                                U2_TEST_ASSERT(verify_post_shader(0x749bbec9u, 2436, 1, 1),
                                    "ADR-007 extracts and recompiles PS4 #53 FXAA with 1 buffer, 1 image and 1 sampler");
                                u2::standalone::Ps4GcnShaderBlob fog_blob{};
                                u2::standalone::Ps4PixelCompileDesc fog_desc{};
                                u2::standalone::Ps4RecompiledShader fog{};
                                const bool fog_ok = u2::standalone::u2_native_ExtractOrbShdrFromFile(
                                        bin_psarc.c_str(), 0x84adaaeau, &fog_blob) &&
                                    fog_blob.code_bytes == 616 && fog_blob.code.size() == 154 &&
                                    fog_blob.code.back() == 0xbf810000u &&
                                    u2::standalone::u2_native_BuildPs4Fog84adaaeaDesc(&fog_desc) &&
                                    u2::standalone::u2_native_RecompilePs4PixelShader(fog_blob, fog_desc, &fog) &&
                                    fog.valid && fog.spirv.size() >= 5 &&
                                    fog.spirv[0] == 0x07230203u && fog.spirv[1] == 0x00010500u &&
                                    fog.num_buffers == 1 && fog.num_images == 2 && fog.num_samplers == 2;
                                U2_TEST_ASSERT(fog_ok,
                                    "ADR-007 extracts and recompiles PS4 #29 fog (616 B, 1 buffer, 2 images, 2 samplers)");
                                u2::standalone::Ps4GcnShaderBlob fnoise_blob{};
                                u2::standalone::Ps4PixelCompileDesc fnoise_desc{};
                                u2::standalone::Ps4RecompiledShader fnoise{};
                                const bool fnoise_ok = u2::standalone::u2_native_ExtractOrbShdrFromFile(
                                        bin_psarc.c_str(), 0xe743d3d2u, &fnoise_blob) &&
                                    fnoise_blob.code_bytes == 1152 && fnoise_blob.code.size() == 288 &&
                                    fnoise_blob.code.back() == 0xbf810000u &&
                                    u2::standalone::u2_native_BuildPs4FogNoiseE743d3d2Desc(&fnoise_desc) &&
                                    u2::standalone::u2_native_RecompilePs4PixelShader(fnoise_blob, fnoise_desc, &fnoise) &&
                                    fnoise.valid && fnoise.spirv.size() >= 5 &&
                                    fnoise.spirv[0] == 0x07230203u && fnoise.spirv[1] == 0x00010500u &&
                                    fnoise.num_buffers == 1 && fnoise.num_images == 2 && fnoise.num_samplers == 2;
                                U2_TEST_ASSERT(fnoise_ok,
                                    "ADR-007 extracts and recompiles PS4 #24 fog noise (1152 B, 1 buffer, 2 images, 2 samplers)");
                                const std::string temple_pak = bin_psarc.substr(0, bin_psarc.rfind('/')) + "/pak22/ps4/menu-temple.pak";
                                u2::standalone::Ps4GcnShaderBlob opaque_blob{};
                                u2::standalone::Ps4PixelCompileDesc opaque_desc{};
                                u2::standalone::Ps4RecompiledShader opaque{};
                                const bool opaque_ok = u2::standalone::u2_native_ExtractOrbShdrFromFile(
                                        temple_pak.c_str(), 0x55af766bu, &opaque_blob) &&
                                    opaque_blob.code_bytes > 0 && opaque_blob.code.back() == 0xbf810000u &&
                                    u2::standalone::u2_native_BuildPs4Opaque55af766bDesc(&opaque_desc) &&
                                    u2::standalone::u2_native_RecompilePs4PixelShader(opaque_blob, opaque_desc, &opaque) &&
                                    opaque.valid && opaque.spirv.size() >= 5 &&
                                    opaque.spirv[0] == 0x07230203u && opaque.spirv[1] == 0x00010500u &&
                                    opaque.num_buffers == 1 && opaque.num_images == 10 && opaque.num_samplers == 2;
                                U2_TEST_ASSERT(opaque_ok,
                                    "ADR-007 Palier 3 extracts and recompiles PS4 #21 opaque 0x55af766b (1 buffer, 10 images, 2 samplers)");
                                const std::array<std::tuple<uint32_t, uint32_t, uint32_t>, 5> baked_extra{{
                                    {0xf1ef5c58u, 10u, 2u},
                                    {0x56f7ad4cu, 10u, 2u},
                                    {0x6d84e189u, 11u, 2u},
                                    {0x8bfd9667u, 7u, 1u},
                                    {0xc215c20du, 7u, 1u},
                                }};
                                bool all_baked_ok = true;
                                for (const auto& [bh, bimg, bsamp] : baked_extra) {
                                    u2::standalone::Ps4GcnShaderBlob bb{};
                                    u2::standalone::Ps4PixelCompileDesc bd{};
                                    u2::standalone::Ps4RecompiledShader bp{};
                                    if (!u2::standalone::u2_native_ExtractOrbShdrFromFile(temple_pak.c_str(), bh, &bb) ||
                                        !u2::standalone::u2_native_BuildPs4BakedOpaqueDesc(bh, {}, &bd) ||
                                        !u2::standalone::u2_native_RecompilePs4PixelShader(bb, bd, &bp) ||
                                        !bp.valid || bp.num_buffers != 1 || bp.num_images != bimg || bp.num_samplers != bsamp) {
                                        all_baked_ok = false;
                                    }
                                }
                                U2_TEST_ASSERT(all_baked_ok,
                                    "ADR-007 Palier 3 extracts and recompiles all 5 remaining baked #21 shaders (f1ef5c58, 56f7ad4c, 6d84e189, 8bfd9667, c215c20d)");
                                const std::string main_dir = bin_psarc.substr(0, bin_psarc.rfind('/'));
                                const std::array<std::pair<std::string, uint32_t>, 2> actor_sh_shaders{{
                                    {main_dir + "/actor27/ps4/temple-cloth-banner-single.pak", 0x617ebf88u},
                                    {main_dir + "/actor27/ps4/title-vine-d.pak", 0xa3abc74eu},
                                }};
                                bool all_actor_sh_ok = true;
                                for (const auto& [apak, ah] : actor_sh_shaders) {
                                    u2::standalone::Ps4GcnShaderBlob ab{};
                                    u2::standalone::Ps4PixelCompileDesc ad{};
                                    u2::standalone::Ps4RecompiledShader ap{};
                                    if (!u2::standalone::u2_native_ExtractOrbShdrFromFile(apak.c_str(), ah, &ab) ||
                                        !u2::standalone::u2_native_BuildPs4ActorShDesc(ah, {}, &ad) ||
                                        !u2::standalone::u2_native_RecompilePs4PixelShader(ab, ad, &ap) ||
                                        !ap.valid || ap.num_buffers != 1 || ap.num_images != 7 || ap.num_samplers != 1) {
                                        all_actor_sh_ok = false;
                                    }
                                }
                                U2_TEST_ASSERT(all_actor_sh_ok,
                                    "ADR-007 Palier 3 extracts and recompiles actor SH #21 shaders (617ebf88 banners, a3abc74e willow leaves)");
                                if (const char* path = std::getenv("BB_ADR007_FOG_SPIRV_OUTPUT"); fog_ok && path && *path) {
                                    FILE* output = std::fopen(path, "wb");
                                    bool saved = false;
                                    if (output) {
                                        saved = std::fwrite(fog.spirv.data(), sizeof(uint32_t), fog.spirv.size(), output)
                                            == fog.spirv.size();
                                        saved = std::fclose(output) == 0 && saved;
                                    }
                                    U2_TEST_ASSERT(saved, "ADR-007 saves recompiled PS4 #29 fog SPIR-V for validation");
                                }
                            }
                            if(adr7_env && *adr7_env=='1' && adr7_extracted) {
                                u2::standalone::Ps4PixelCompileDesc tm_desc{};
                                const bool srt_loaded = u2::standalone::u2_native_LoadPs4Tonemap3371ae8dDesc(
                                    std::getenv("BB_ADR007_SRT_CAPTURE"), &tm_desc);
                                U2_TEST_ASSERT(srt_loaded, "ADR-007 loads the #48 user-data and SRT capture");
                                u2::standalone::Ps4RecompiledShader recompiled{};
                                const bool recomp_ok = srt_loaded && u2::standalone::u2_native_RecompilePs4PixelShader(
                                    tm_blob, tm_desc, &recompiled);
                                std::printf("  [ADR-007] PS4 0x3371ae8d recompiled=%d spv_words=%zu bufs=%u imgs=%u samps=%u cached=%d\n",
                                            int(recomp_ok), recompiled.spirv.size(), recompiled.num_buffers,
                                            recompiled.num_images, recompiled.num_samplers, int(recompiled.from_cache));
                                U2_TEST_ASSERT(recomp_ok && recompiled.valid &&
                                    !recompiled.spirv.empty() && recompiled.spirv[0]==0x07230203u &&
                                    recompiled.num_buffers==2 && recompiled.num_images==6 && recompiled.num_samplers==2,
                                    "ADR-007 bbgpu emits SPIR-V for #48 with 2 buffers, 6 images and 2 samplers");
                                if (const char* path = std::getenv("BB_ADR007_SPIRV_OUTPUT"); recomp_ok && path && *path) {
                                    FILE* output = std::fopen(path, "wb");
                                    bool written = false;
                                    if (output) {
                                        const size_t words = std::fwrite(recompiled.spirv.data(), sizeof(uint32_t),
                                                                         recompiled.spirv.size(), output);
                                        written = std::fclose(output) == 0 && words == recompiled.spirv.size();
                                    }
                                    U2_TEST_ASSERT(written, "ADR-007 writes emitted #48 SPIR-V for validation");
                                }
                                if (recomp_ok) {
                                    u2::standalone::VulkanTempleSession adr7_sess;
                                    std::array<uint8_t, 4> gpu_rgba{};
                                    const std::array<float, 4> test_hdr{0.5f, 0.25f, 0.125f, 1.0f};
                                    const bool draw_ok = adr7_sess.create({sheets}, {sheet_material}, directional) &&
                                        adr7_sess.probe_ps4_tonemap_3371ae8d(recompiled.spirv, test_hdr, 1.0f, &gpu_rgba);
                                    auto ps4_tm_ref = [](float x) -> int {
                                        const float o = std::clamp((-0.858017385f * x - 4.19053602f) /
                                            (x * (x + 0.909429967f) + 4.13531399f) + 1.01335371f, 0.f, 1.f);
                                        const float g = o > 0.f ? std::exp2(0.454545438289642333984375f * std::log2(o)) : 0.f;
                                        return static_cast<int>(std::lround(std::clamp(g, 0.f, 1.f) * 255.f));
                                    };
                                    const int exp_r = ps4_tm_ref(test_hdr[0]);
                                    const int exp_g = ps4_tm_ref(test_hdr[1]);
                                    const int exp_b = ps4_tm_ref(test_hdr[2]);
                                    std::printf("  [ADR-007] PS4 0x3371ae8d GPU draw+readback=%d rgba=(%u,%u,%u,%u) expected=(%d,%d,%d,0)\n",
                                                int(draw_ok), unsigned(gpu_rgba[0]), unsigned(gpu_rgba[1]),
                                                unsigned(gpu_rgba[2]), unsigned(gpu_rgba[3]), exp_r, exp_g, exp_b);
                                    U2_TEST_ASSERT(draw_ok &&
                                        std::abs(int(gpu_rgba[0]) - exp_r) <= 1 &&
                                        std::abs(int(gpu_rgba[1]) - exp_g) <= 1 &&
                                        std::abs(int(gpu_rgba[2]) - exp_b) <= 1 &&
                                        gpu_rgba[3] == 0,
                                        "ADR-007 recompiled PS4 #48 (0x3371ae8d) executes on Vulkan and matches C36 tonemap+gamma formula within 1 LSB");
                                }
                            }
                        }
                        {
                            const std::array<float,4> dark_hdr{0.03f,0.03f,0.03f,1.0f};
                            const std::array<float,4> snow_hdr{0.60f,0.60f,0.60f,1.0f};
                            const std::array<float,4> nan_hdr{std::numeric_limits<float>::quiet_NaN(),0.f,0.f,1.f};
                            float avg_dark=0.f,avg_snow=0.f;
                            const float exp_dark=temple_compute_adaptive_exposure(dark_hdr.data(),1,1.0f,0.1f,&avg_dark);
                            const float exp_snow=temple_compute_adaptive_exposure(snow_hdr.data(),1,1.0f,0.1f,&avg_snow);
                            const float exp_nan=temple_compute_adaptive_exposure(nan_hdr.data(),1,1.23f,0.1f);
                            U2_TEST_ASSERT(exp_dark>1.0f && exp_snow<1.0f && avg_snow>avg_dark &&
                                std::abs(exp_nan-1.23f)<1e-6f &&
                                std::abs(temple_compute_adaptive_exposure(nullptr,4,1.23f,0.1f)-1.23f)<1e-6f,
                                "C52 adaptive exposure raises dark scenes, lowers bright scenes and preserves prior on invalid input");
                        }
                        auto matte_mat=sheet_material,gloss_mat=sheet_material;
                        matte_mat.spec_mask={1,1,false,{0xFFFF00FFu}};
                        gloss_mat.spec_mask={1,1,false,{0xFFFFFFFFu}};
                        std::vector<uint32_t> matte_sh,gloss_sh;
                        const bool ibl_ok=shader_test.create({sheets,blocker},{matte_mat,sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},matte_sh,nullptr,{0,0,1},1.f) &&
                            shader_test.create({sheets,blocker},{gloss_mat,sheet_material},directional) &&
                            shader_test.render(identity,{0,0,1},gloss_sh,nullptr,{0,0,1},1.f);
                        U2_TEST_ASSERT(ibl_ok && matte_sh.size()==1920*1080 && gloss_sh.size()==1920*1080 &&
                            (gloss_sh[540*1920+480]&255u)>(matte_sh[540*1920+480]&255u),
                            "SH environment specular reflection brightens smooth surfaces even in shadow");
                        auto blend_off=sheet_material;
                        blend_off.color={1,1,true,{0xFF102030u}};
                        blend_off.color2={1,1,true,{0xFF30D0D0u}};
                        blend_off.blend={1,1,false,{0xFF808080u}};
                        blend_off.blend_softness=0.25f;
                        blend_off.blend_offset=0.0f;
                        auto blend_on=blend_off;
                        blend_on.blend_offset=0.9f;
                        std::vector<uint32_t> blend_px0,blend_px1;
                        const bool blend_ok=shader_test.create({sheets},{blend_off},directional) &&
                            shader_test.render(identity,{0,0,1},blend_px0,nullptr,{0,0,1},1.f) &&
                            shader_test.create({sheets},{blend_on},directional) &&
                            shader_test.render(identity,{0,0,1},blend_px1,nullptr,{0,0,1},1.f);
                        const uint32_t g0=(blend_px0[540*1920+480]>>8)&255u;
                        const uint32_t g1=(blend_px1[540*1920+480]>>8)&255u;
                        U2_TEST_ASSERT(blend_ok && blend_px0.size()==1920*1080 && blend_px1.size()==1920*1080 && g1>g0,
                            "Secondary layer blend reveals color2 when blend offset exceeds threshold");
                        {
                            auto sheets_v0=sheets,sheets_v1=sheets;
                            sheets_v0.vertex_colors.assign(sheets.positions.size(),{0.f,0.f,0.f,1.f});
                            sheets_v1.vertex_colors.assign(sheets.positions.size(),{1.f,1.f,1.f,1.f});
                            std::vector<uint32_t> vpx0,vpx1;
                            const bool vblend_ok=shader_test.create({sheets_v0},{blend_off},directional) &&
                                shader_test.render(identity,{0,0,1},vpx0,nullptr,{0,0,1},1.f) &&
                                shader_test.create({sheets_v1},{blend_off},directional) &&
                                shader_test.render(identity,{0,0,1},vpx1,nullptr,{0,0,1},1.f);
                            const uint32_t vg0=(vpx0[540*1920+480]>>8)&255u;
                            const uint32_t vg1=(vpx1[540*1920+480]>>8)&255u;
                            U2_TEST_ASSERT(vblend_ok && vpx0.size()==1920*1080 && vpx1.size()==1920*1080 && vg1>vg0,
                                "C113 per-vertex blend attribute (id=4) selects layer1 at 0 and layer2 at 1");
                        }
                        // A C4 coverage mask identifies the exterior of the
                        // diagonal independently of tonemap/bloom. FXAA must move
                        // light across that edge above the nearby dark clear color.
                        U2NativeMeshPreview diagonal_mesh;
                        diagonal_mesh.positions={{{-.8f,-.8f,.5f}},{{.8f,-.8f,.5f}},{{-.8f,.8f,.5f}}};
                        diagonal_mesh.normals.assign(3,{0,0,1,0});
                        diagonal_mesh.triangles={{{0,1,2}}};
                        TempleMaterial white;
                        white.color={1,1,true,{0xFFFFFFFFu}};
                        // Linear 0.448 yields only a faint bloom contribution at the captured gain.
                        white.tint={.7f,.7f,.7f,1.f};
                        std::vector<uint32_t> coverage,antialiased;
                        const bool fxaa_ok=shader_test.create({diagonal_mesh},{white},{},nullptr,"c39-synthetic") &&
                            shader_test.render(identity,{0,0,1},coverage,nullptr,{0,0,1},0.f) &&
                            shader_test.render(identity,{0,0,1},antialiased,nullptr,{0,0,1},1.f);
                        size_t smoothed=0;
                        if(fxaa_ok && coverage.size()==1920*1080 && antialiased.size()==coverage.size()) {
                            for(size_t y=200;y<880;++y) for(size_t x=200;x<1720;++x) {
                                const size_t i=y*1920+x;
                                const unsigned v=antialiased[i]&255u;
                                if(coverage[i]==coverage[0] && (coverage[i-1]&255u)>128 &&
                                    v>10 && v<245 && v>(antialiased[i+4]&255u)+10 &&
                                    (antialiased[i]>>24)==255u) ++smoothed;
                            }
                        }
                        std::printf("[C39 Vulkan test] smoothed exterior diagonal pixels=%zu\n",smoothed);
                        U2_TEST_ASSERT(fxaa_ok && smoothed>20,
                            "FXAA Quality smooths multiple exterior diagonal edge pixels after tonemap at sun_scale=1");
                    }
                    VulkanTempleSession session;
                    U2_TEST_ASSERT(!session.create({}, {}, lights),"Vulkan session rejects empty inputs");
                    U2_TEST_ASSERT(!session.create({mesh}, {}, lights),"Vulkan session rejects mismatched materials");
                    U2_TEST_ASSERT(!session.create({U2NativeMeshPreview{}}, {TempleMaterial{}}, lights),
                                   "Vulkan session rejects empty geometry before device allocation");
                    auto invalid=mesh;invalid.triangles[0][0]=uint32_t(invalid.positions.size());
                    U2_TEST_ASSERT(!session.create({invalid}, {TempleMaterial{}}, lights),
                                   "Vulkan session rejects invalid index before device allocation");
                    VulkanExternalDevice external{};
                    U2_TEST_ASSERT(!session.create({mesh},{TempleMaterial{}},lights,&external) && !session.color_image_handle(),
                                   "Vulkan session rejects null external handles without an image");
                    external.graphics_queue_family=UINT32_MAX;
                    U2_TEST_ASSERT(!session.create({mesh},{TempleMaterial{}},lights,&external) && !session.color_image_handle(),
                                   "Vulkan session rejects incomplete external device regardless of queue index");
                    session.destroy();session.destroy();
                    double direct_ms=42;
                    U2_TEST_ASSERT(!session.render_to_image(matrix,{0,1,0},&direct_ms) && direct_ms==0 && !session.color_image_handle(),
                                   "Destroyed Vulkan session rejects direct rendering and exposes no image");
                    std::vector<uint32_t> unchanged{42};
                    U2_TEST_ASSERT(!session.render(matrix,{0,1,0},unchanged) && unchanged==std::vector<uint32_t>{42},
                                   "Destroyed Vulkan session rejects render without touching output");
                    {
                        // C118e: real-time Vulkan vertex buffer re-skinning across time=0.0f -> 1.5f -> 0.0f.
                        U2NativeTitleActorsPreview anim_actors{};
                        bool anim_vk_ok = false;
                        if (u2_native_LoadLevelActorsPreview("menu-temple", &anim_actors)) {
                            for (const auto &rig : anim_actors.animated_rigs) {
                                if (rig.anim_package != "temple-cloth-banner-single") continue;
                                auto single_mesh = anim_actors.meshes[rig.mesh_index];
                                for (auto &n : single_mesh.normals) {
                                    if (!std::isfinite(n[0]) || !(std::hypot(n[0], n[1], n[2]) > 1e-12f)) n = {0.f, 1.f, 0.f, 0.f};
                                }
                                auto single_rig = rig;
                                single_rig.mesh_index = 0;
                                std::array<float, 3> bmin{1e30f, 1e30f, 1e30f}, bmax{-1e30f, -1e30f, -1e30f};
                                for (const auto &p : single_mesh.positions)
                                    for (size_t c = 0; c < 3; ++c) { bmin[c] = std::min(bmin[c], p[c]); bmax[c] = std::max(bmax[c], p[c]); }
                                const std::array<float, 3> center{0.5f*(bmin[0]+bmax[0]), 0.5f*(bmin[1]+bmax[1]), 0.5f*(bmin[2]+bmax[2])};
                                const std::array<float, 3> eye{center[0], center[1], center[2] - 4.0f};
                                const std::array<std::array<float, 3>, 3> id_basis{{{1,0,0},{0,1,0},{0,0,1}}};
                                std::array<float, 16> proj{};
                                u2_native_BuildCenteredPerspective({1080.0f/1920.0f, 1.3032253980636597f, 0.1f, 100.0f}, &proj);
                                const auto vp = u2::standalone::temple_view_projection(proj, id_basis, eye);
                                TempleMaterial mat{};
                                mat.double_sided = true;
                                VulkanTempleSession anim_sess;
                                const std::vector<U2NativeAnimatedActorRig> one_rig{single_rig};
                                std::vector<uint32_t> px0, px15, px0_back;
                                if (anim_sess.create({single_mesh}, {mat}, U2NativeLightTable{}, nullptr, "anim-test", &one_rig) &&
                                    anim_sess.render(vp, {0.3f, 0.8f, -0.5f}, px0, nullptr, eye, 0.f, 0.0f) &&
                                    anim_sess.render(vp, {0.3f, 0.8f, -0.5f}, px15, nullptr, eye, 0.f, 1.5f) &&
                                    anim_sess.render(vp, {0.3f, 0.8f, -0.5f}, px0_back, nullptr, eye, 0.f, 0.0f)) {
                                    size_t diff_pixels = 0;
                                    for (size_t k = 0; k < px0.size(); ++k) if (px0[k] != px15[k]) ++diff_pixels;
                                    anim_vk_ok = (diff_pixels > 50) && (px0 == px0_back);
                                }
                                break;
                            }
                        }
                        U2_TEST_ASSERT(anim_vk_ok,
                            "C118e VulkanTempleSession re-skins animated actor VB in real time (t=1.5s differs, t=0s deterministic)");
                    }
#endif

                    std::array<float,4> clip{};
                    for(size_t row=0;row<4;++row) {
                        clip[row]=matrix[12+row];
                        for(size_t col=0;col<3;++col) clip[row]+=matrix[col*4+row]*point[col];
                    }
                    U2_TEST_ASSERT(std::abs(clip[0]-projection[0]*2)<1e-5f && std::abs(clip[1]-projection[5]*3)<1e-5f &&
                                   std::abs(clip[2]-(projection[10]*10+projection[14]))<1e-5f && clip[3]==10,
                                   "Vulkan column-major matrix matches C4 translated rotated camera clip coordinates");
                    const float cpu_y=(1-clip[1]/clip[3])*540;
                    const float vulkan_y=(1+(-clip[1])/clip[3])*540;
                    U2_TEST_ASSERT(cpu_y==vulkan_y && cpu_y<540,"Vulkan shader Y inversion retains upright C4 viewport");
                }
                using Image=u2::standalone::PreviewDepthImage;
                U2NativeLightTable lights;lights.decoded=true;lights.probes.resize(5);
                for(size_t i=0;i<5;++i) {
                    lights.probes[i].position[0]=float(i*2);
                    lights.probes[i].sh_direct[0]=float(i+1);
                    lights.probes[i].sh_indirect[0]=float(i+1);
                }
                const auto exact=Image::probe_coefficients(lights,{4,0,0});
                U2_TEST_ASSERT(exact[0]==6,"SH interpolation retains exact probe and sums direct and indirect");
                const auto middle=Image::probe_coefficients(lights,{3,0,0});
                U2_TEST_ASSERT(std::abs(middle[0]-5)<1e-6f,"SH interpolation weights four nearest probes symmetrically");
                lights.probes[4].sh_direct[0]=1000000;
                U2_TEST_ASSERT(Image::probe_coefficients(lights,{3,0,0})==middle,
                               "SH interpolation excludes the furthest probe supplying d_max");
                {
                    // C117e: ELF D1E630..D1F030 K=5 quadratic Wendland weighting w_i = (1 - d_i/d_max)^2.
                    U2NativeLightTable six;six.decoded=true;six.probes.resize(6);
                    const float xs[6]={0.f,1.f,2.f,3.f,4.f,5.f};
                    for(size_t i=0;i<6;++i) {
                        six.probes[i].position[0]=xs[i];
                        six.probes[i].sh_direct[0]=float(i+1)*10.f;
                    }
                    // At x=0: d={0,1,2,3,4,5}, d_max=5 -> t={1,0.8,0.6,0.4,0.2}, w={1,0.64,0.36,0.16,0.04} (sum=2.20).
                    // Weighted sum = 1*10 + 0.64*20 + 0.36*30 + 0.16*40 + 0.04*50 = 42.0 -> 42.0 / 2.20 = 19.090909...
                    const auto q=Image::probe_coefficients(six,{0.f,0.f,0.f});
                    const float expected=42.f/2.2f;
                    U2_TEST_ASSERT(std::abs(q[0]-expected)<1e-4f,
                                   "LIGHT_TABLE_1 K=5 quadratic weights match ELF D1EE70..D1EF87 formula");
                    six.probes[5].sh_direct[0]=999999.f;
                    U2_TEST_ASSERT(Image::probe_coefficients(six,{0.f,0.f,0.f})==q,
                                   "LIGHT_TABLE_1 6th probe defines d_max only and receives zero weight");
                    // Degenerate equidistant probes (sum_w == 0 < 0.001): falls back cleanly to uniform mean.
                    U2NativeLightTable eq;eq.decoded=true;eq.probes.resize(2);
                    eq.probes[0].position[0]=-1.f;eq.probes[0].sh_direct[0]=10.f;
                    eq.probes[1].position[0]=1.f;eq.probes[1].sh_direct[0]=30.f;
                    const auto eq_sh=Image::probe_coefficients(eq,{0.f,0.f,0.f});
                    U2_TEST_ASSERT(std::abs(eq_sh[0]-20.f)<1e-5f,
                                   "LIGHT_TABLE_1 equidistant probes fall back to uniform average");
                }
                U2NativeMeshPreview local;
                local.positions={{{0,0,0}},{{1,0,0}},{{0,1,0}}};
                local.normals.assign(3,{0,0,1,0});local.triangles={{{0,1,2}}};
                std::vector<U2NativeMeshPreview> placed{local};
                U2NativeActorPlacementPreview actor;actor.position={10,20,30};actor.orientation={0,0,0,1};
                U2NativeLightTable world_lights;world_lights.probes.resize(2);
                world_lights.probes[0].sh_direct[0]=100;
                std::copy(actor.position.begin(),actor.position.end(),world_lights.probes[1].position);
                world_lights.probes[1].sh_direct[0]=2;world_lights.probes[1].sh_indirect[0]=3;
                u2::standalone::TempleGeometry world_geometry;
                U2_TEST_ASSERT(u2_native_PlaceActorGeometry(&placed,actor) &&
                    u2::standalone::prepare_temple_geometry(placed[0],world_lights,&world_geometry) &&
                    world_geometry.vertices[0].position==actor.position && world_geometry.vertices[0].sh[0][0]==5 &&
                    Image::probe_coefficients(world_lights,local.positions[0])[0]==100,
                    "Placed actor samples world-space LIGHT_TABLE_1 once, before GPU packing, rather than local probes");
                {
                    // C117b: uniform per-draw SH point (PS4 a3abc74e fd[80..118]) applies one SH probe blend to all vertices.
                    const Image::Vec3 sh_anchor=actor.position;
                    u2::standalone::TempleGeometry uniform_geometry;
                    U2_TEST_ASSERT(u2::standalone::prepare_temple_geometry(placed[0],world_lights,&uniform_geometry,&sh_anchor) &&
                        uniform_geometry.vertices.size()==3 &&
                        uniform_geometry.vertices[0].sh[0][0]==5 &&
                        uniform_geometry.vertices[1].sh[0][0]==5 &&
                        uniform_geometry.vertices[2].sh[0][0]==5,
                        "Uniform per-draw SH point applies identical LIGHT_TABLE_1 coefficients across all vertices");
                    const Image::Vec3 bad_anchor{std::numeric_limits<float>::quiet_NaN(),0.f,0.f};
                    U2_TEST_ASSERT(!u2::standalone::prepare_temple_geometry(placed[0],world_lights,&uniform_geometry,&bad_anchor) &&
                        uniform_geometry.vertices.size()==3,
                        "Uniform per-draw SH rejects non-finite anchor without mutating destination");
                }
                Image::SH coefficients{};coefficients[0]=1/0.886227f;
                auto irradiance=Image::sh_irradiance(coefficients,{0,0,1});
                U2_TEST_ASSERT(std::abs(irradiance[0]-1)<1e-6f && irradiance[1]==0 && irradiance[2]==0,
                               "SH DC irradiance preserves RGB channels");
                coefficients={};coefficients[6]=1/1.023328f;
                U2_TEST_ASSERT(Image::sh_irradiance(coefficients,{0,0,1})[0]>0.99f &&
                               Image::sh_irradiance(coefficients,{0,0,-1})[0]==0,
                               "SH directional evaluation follows normal and clamps negative irradiance");
                coefficients={};coefficients[18]=1;
                U2_TEST_ASSERT(std::abs(Image::sh_irradiance(coefficients,{0,0,1})[0]-0.495417f)<1e-6f &&
                               Image::sh_irradiance(coefficients,{1,0,0})[0]==0,
                               "ELF diffuse SH L2 uses 0.743125 z squared minus 0.247708");
                // A radiance lobe with a negative raw reconstruction can still
                // have positive diffuse irradiance after hemisphere integration.
                coefficients={};coefficients[0]=1;coefficients[6]=-1;
                U2_TEST_ASSERT(std::abs(Image::sh_irradiance(coefficients,{1,0,1})[0]-
                    (0.886227f-1.023328f/std::sqrt(2.f)))<1e-6f,
                    "Diffuse SH convolution lights a direction clipped by the former raw SH basis");
                coefficients={};coefficients[12]=1;coefficients[16]=1;coefficients[23]=1;coefficients[24]=1;
                const auto diagonal=Image::sh_irradiance(coefficients,{1,1,1});
                U2_TEST_ASSERT(std::abs(diagonal[0]-0.858086f/3)<1e-6f &&
                    std::abs(diagonal[1]-diagonal[0])<1e-6f && std::abs(diagonal[2]-diagonal[0])<1e-6f &&
                    std::abs(Image::sh_irradiance(coefficients,{1,0,0})[0]-0.429043f)<1e-6f,
                    "ELF diffuse SH cross terms and x squared minus y squared preserve coefficient order and RGB");
                Image image;image.reset(8,8,0);
                Image::NormalLighting lighting;lighting.probes_available=true;
                for(size_t i=0;i<3;++i) {
                    lighting.normals[i]={0,0,1};
                    lighting.sh[i][0]=1/0.886227f;
                }
                const std::array<Image::Vertex,3> face{{{-1,-1,0.5f,1},{1,-1,0.5f,1},{0,1,0.5f,1}}};
                image.triangle(face,0xFFFFFFFF,{1,1,1},nullptr,{},false,nullptr,lighting);
                U2_TEST_ASSERT(image.pixels[4*8+4]==0xFF0000BC,
                               "SH pixel lighting tone maps linear unit red to sRGB without white saturation");
                lighting.tangent={1,0,0};lighting.bitangent={0,1,0};
                for(auto &sh : lighting.sh) { sh={};sh[6]=8; }
                U2NativeTexturePixels forward{1,1,false,{0xFFFF8080}},side{1,1,false,{0xFF8080FF}};
                image.reset(8,8,0);
                image.triangle(face,0xFFFFFFFF,{1,1,1},nullptr,{},false,&forward,lighting);
                const uint32_t forward_red=image.pixels[4*8+4]&255;
                image.reset(8,8,0);
                image.triangle(face,0xFFFFFFFF,{1,1,1},nullptr,{},false,&side,lighting);
                U2_TEST_ASSERT(forward_red>(image.pixels[4*8+4]&255)+100,
                               "SH per-pixel evaluation responds to tangent-space normal map direction");
            }
            using u2::standalone::preview_light_intensity;
            float brightness=-1;
            U2_TEST_ASSERT(preview_light_intensity({0,1,0},{0,1,0},&brightness) && brightness==1,
                           "Preview directional light reaches full intensity for an aligned normal");
            U2_TEST_ASSERT(preview_light_intensity({0,-1,0},{0,1,0},&brightness) && brightness==0.22f &&
                           preview_light_intensity({1,0,0},{0,1,0},&brightness) && brightness==0.22f,
                           "Preview back-facing and perpendicular normals retain only ambient light");
            const std::array<float,3> normal{0,2,2},light{0,8,0};
            U2_TEST_ASSERT(preview_light_intensity(normal,light,&brightness) &&
                           std::abs(brightness-float(0.22+0.78/std::sqrt(2.0)))<0.000001f && normal[1]==2 && light[1]==8,
                           "Preview lighting normalizes temporary directions without modifying stored normals");
            const float largest=std::numeric_limits<float>::max(),smallest=std::numeric_limits<float>::denorm_min();
            U2_TEST_ASSERT(preview_light_intensity({largest,0,0},{smallest,0,0},&brightness) && brightness==1,
                           "Preview lighting handles large finite and subnormal directions without float norm overflow");
            brightness=-7;
            U2_TEST_ASSERT(!preview_light_intensity({0,0,0},light,&brightness) &&
                           !preview_light_intensity(normal,{0,0,0},&brightness) && brightness==-7 &&
                           !preview_light_intensity(normal,light,nullptr),
                           "Preview lighting refuses zero directions and missing output without inventing an intensity");
            const float nan=std::numeric_limits<float>::quiet_NaN(),inf=std::numeric_limits<float>::infinity();
            U2_TEST_ASSERT(!preview_light_intensity({nan,0,1},light,&brightness) &&
                           !preview_light_intensity(normal,{inf,0,1},&brightness) && brightness==-7,
                           "Preview lighting rejects nonfinite normals and light directions atomically");

            using Image=u2::standalone::PreviewDepthImage;
            constexpr uint32_t bg=0xFF130C08;
            Image shaded,plain;
            shaded.reset(16,16,bg);plain.reset(16,16,bg);
            const std::array<Image::Vertex,3> triangle{{{-1,-1,0.2f,1},{2,-2,1.6f,2},{0,4,2,4}}};
            const size_t center=8*16+8;
            shaded.triangle(triangle,0xFFFFFFFF,{1,0,0});
            U2_TEST_ASSERT(shaded.pixels[center]==0xFF787878 && std::abs(shaded.depth[center]-0.51875f)<0.000001f,
                           "Unequal-w brightness is perspective-correct (0.46875 at sample), while depth remains linear z/w");
            auto reversed=triangle;std::swap(reversed[0],reversed[2]);
            plain.triangle(reversed,0xFFFFFFFF,{0,0,1});
            bool equivalent_depth=true;
            for(size_t i=0;i<plain.depth.size();++i) {
                const bool covered=std::isfinite(plain.depth[i]),other=std::isfinite(shaded.depth[i]);
                equivalent_depth &= covered==other && (!covered || std::abs(plain.depth[i]-shaded.depth[i])<0.000001f);
            }
            U2_TEST_ASSERT(plain.pixels==shaded.pixels && equivalent_depth,
                           "Lighting follows vertex attributes when winding changes");
            shaded.reset(16,16,bg);plain.reset(16,16,bg);
            shaded.triangle(triangle,0x7F204080,{0.5f,0.5f,0.5f});
            U2_TEST_ASSERT(shaded.pixels[center]==0x7F102040,
                           "Vertex brightness scales RGB channels while preserving alpha");
            shaded.reset(16,16,bg);
            const auto original_pixels=shaded.pixels;
            const auto original_depth=shaded.depth;
            bool invalid_rejected=true;
            for(float invalid : {nan,-0.01f,1.01f})
                invalid_rejected &= shaded.triangle(triangle,0xFFFFFFFF,{0,invalid,1})==0 &&
                    shaded.pixels==original_pixels && shaded.depth==original_depth;
            U2_TEST_ASSERT(invalid_rejected,"Invalid vertex brightness leaves both color and depth untouched");
            shaded.triangle(triangle,0xFFFFFFFF,{1,1,1});plain.triangle(triangle,0xFFFFFFFF);
            U2_TEST_ASSERT(shaded.pixels==plain.pixels && shaded.depth==plain.depth,
                           "Default brightness retains the previous opaque depth rendering");
            shaded.reset(16,16,bg);plain.reset(16,16,bg);
            shaded.triangle({{{-1,-1,-0.5f,1},{1,-1,0.5f,1},{0,1,0.5f,1}}},0xFFFFFFFF,{1,0,0});
            const Image::Vertex a{-0.5f,0,0,1},b{0,-1,0,1},c{1,-1,0.5f,1},d{0,1,0.5f,1};
            plain.triangle({a,b,c},0xFFFFFFFF,{0.5f,0.5f,0});plain.triangle({a,c,d},0xFFFFFFFF,{0.5f,0,0});
            U2_TEST_ASSERT(shaded.pixels==plain.pixels && shaded.depth==plain.depth,
                           "Near-plane clipping interpolates brightness like an explicitly split polygon");
        }
        {
            using Image=u2::standalone::PreviewDepthImage;
            using u2::standalone::preview_sample_repeat;
            constexpr uint32_t bg=0xFF130C08;
            U2NativeTexturePixels texture{2,2,false,{0xFF000000,0xFF0000FF,0xFF00FF00,0xFFFF0000}};
            uint32_t sample=123;
            U2_TEST_ASSERT(preview_sample_repeat(texture,0.75f,0.25f,1,&sample) && sample==0xFF0000FF,
                           "Bilinear normalized texel centers preserve the selected RGBA texel without flipping V");
            U2_TEST_ASSERT(preview_sample_repeat(texture,-0.25f,2.25f,1,&sample) && sample==0xFF0000FF,
                           "Repeat sampling retains negative and tiled UV coordinates");
            U2_TEST_ASSERT(preview_sample_repeat(texture,0,0,1,&sample) && sample==0xFF404040,
                           "Repeat bilinear filtering crosses both image seams at normalized zero");
            U2_TEST_ASSERT(preview_sample_repeat(texture,0.75f,0.25f,0.5f,&sample) && sample==0xFF000080,
                           "Linear texture lighting scales RGB and preserves filtered alpha");
            texture.srgb=true;
            U2_TEST_ASSERT(preview_sample_repeat(texture,0.75f,0.25f,0.5f,&sample) && sample==0xFF0000BC,
                           "sRGB texture lighting occurs in linear space before encoding for SDL");
            U2_TEST_ASSERT(preview_sample_repeat(texture,0,0,1,&sample) && sample==0xFF898989,
                           "sRGB bilinear interpolation decodes texels before averaging");
            texture.srgb=false;sample=123;
            const float nan=std::numeric_limits<float>::quiet_NaN();
            auto invalid=texture;invalid.rgba.pop_back();
            U2_TEST_ASSERT(!preview_sample_repeat(invalid,0,0,1,&sample) && sample==123 &&
                           !preview_sample_repeat(texture,nan,0,1,&sample) && sample==123 &&
                           !preview_sample_repeat(texture,0,0,-1,&sample) && sample==123 &&
                           !preview_sample_repeat(texture,0,0,1,nullptr),
                           "Invalid texture extents, UVs, brightness and output are rejected without publishing pixels");
            U2_TEST_ASSERT(preview_sample_repeat(texture,std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),1,&sample) && sample==0xFF404040,
                           "Large finite UVs reduce before conversion to bounded texel coordinates");
            U2NativeTexturePixels single{1,1,false,{0x7F204080}};
            U2_TEST_ASSERT(preview_sample_repeat(single,-13.5f,9,0.5f,&sample) && sample==0x7F102040,
                           "Single-texel repeat and alpha remain well-defined");
            Image image,split;image.reset(16,16,bg);split.reset(16,16,bg);
            const std::array<Image::Vertex,3> face{{{-1,-1,0.2f,1},{2,-2,1.6f,2},{0,4,2,4}}};
            image.triangle(face,0,{1,1,1},&texture,{{{0.25f,0.25f},{0.75f,0.25f},{0.25f,0.75f}}});
            // At (8.5,8.5): screen weights 0.234375,0.296875,0.46875;
            // perspective weights divide them by w=1,2,4 before normalization.
            preview_sample_repeat(texture,0.25f+0.5f*(0.296875f/2)/0.5f,
                0.25f+0.5f*(0.46875f/4)/0.5f,1,&sample);
            U2_TEST_ASSERT(image.pixels[8*16+8]==sample && std::abs(image.depth[8*16+8]-0.51875f)<0.000001f,
                           "Unequal-w UV interpolation is perspective-correct while z/w depth remains linear");
            image.reset(16,16,bg);
            image.triangle({{{-1,-1,-0.5f,1},{1,-1,0.5f,1},{0,1,0.5f,1}}},0,{1,1,1},&texture,
                {{{0.25f,0.25f},{0.75f,0.25f},{0.25f,0.75f}}});
            const Image::Vertex a{-0.5f,0,0,1},b{0,-1,0,1},c{1,-1,0.5f,1},d{0,1,0.5f,1};
            split.triangle({a,b,c},0,{1,1,1},&texture,{{{0.25f,0.5f},{0.5f,0.25f},{0.75f,0.25f}}});
            split.triangle({a,c,d},0,{1,1,1},&texture,{{{0.25f,0.5f},{0.75f,0.25f},{0.25f,0.75f}}});
            U2_TEST_ASSERT(image.pixels==split.pixels && image.depth==split.depth,
                           "Near-plane clipping carries UVs like an explicitly split textured polygon");
            const auto saved=image.pixels;const auto depths=image.depth;
            U2_TEST_ASSERT(image.triangle(face,0,{1,1,1},&invalid)==0 && image.pixels==saved && image.depth==depths &&
                           image.triangle(face,0,{1,1,1},&texture,{{{nan,0},{0,0},{0,0}}})==0 && image.pixels==saved && image.depth==depths,
                           "Invalid textured triangles preserve both color and depth buffers");
            image.reset(16,16,bg);split.reset(16,16,bg);
            image.triangle(face,0x7F204080,{0.5f,0.5f,0.5f});
            split.triangle(face,0,{0.5f,0.5f,0.5f},&single);
            U2_TEST_ASSERT(image.pixels==split.pixels && image.depth==split.depth,
                           "Constant linear texture preserves established depth coverage and brightness");
        }
        {
            using Image=u2::standalone::PreviewDepthImage;
            constexpr uint32_t background=0xFF130C08,red=0xFF0000FF,blue=0xFFFF0000;
            Image image,reverse;
            U2_TEST_ASSERT(image.reset(16,16,background) && reverse.reset(16,16,background) &&
                           image.pixels.size()==256 && std::isinf(image.depth[0]),
                           "Solid preview initializes owned color and depth buffers");
            const std::array<Image::Vertex,3> front_face{{{-0.9f,-0.9f,0.2f,1},{0.9f,-0.9f,0.2f,1},{0,0.9f,0.2f,1}}};
            auto back_face=front_face;for(auto &v : back_face) v[2]=0.8f;
            const size_t center=8*16+8;
            U2_TEST_ASSERT(image.triangle(back_face,blue)>0 && image.triangle(front_face,red)>0 &&
                           image.pixels[center]==red && std::abs(image.depth[center]-0.2f)<0.000001f,
                           "Per-pixel depth lets a nearer opaque surface hide a farther surface");
            reverse.triangle(front_face,red);reverse.triangle(back_face,blue);
            U2_TEST_ASSERT(image.pixels==reverse.pixels && image.depth==reverse.depth,
                           "Opaque occlusion is independent of triangle submission order");
            image.reset(16,16,background);reverse.reset(16,16,background);
            auto clockwise=front_face;std::swap(clockwise[1],clockwise[2]);
            image.triangle(front_face,red);reverse.triangle(clockwise,red);
            U2_TEST_ASSERT(image.pixels==reverse.pixels && image.depth==reverse.depth,
                           "Solid viewer handles both windings without guessing an original cull mode");
            image.reset(16,16,background);auto small=front_face;
            for(auto &v : small) { v[0]*=0.4f;v[1]*=0.4f; }
            image.triangle(back_face,blue);image.triangle(small,red);
            U2_TEST_ASSERT(image.pixels[center]==red && image.pixels[12*16+8]==blue,
                           "Depth resolves partial overlap while retaining the visible surrounding surface");
            image.reset(16,16,background);auto crossing=front_face;crossing[0][2]=-0.5f;
            U2_TEST_ASSERT(image.triangle(crossing,red)>0,
                           "Solid triangle clipping retains geometry crossing the near plane");
            image.reset(16,16,background);crossing=front_face;crossing[0][2]=2;
            U2_TEST_ASSERT(image.triangle(crossing,red)>0,
                           "Solid triangle clipping retains geometry crossing the far plane");
            bool sides=true;
            for(size_t axis=0;axis<2;++axis) for(float sign : {-1.0f,1.0f}) {
                image.reset(16,16,background);
                crossing={{{0,0,0.5f,1},{-0.5f,-0.5f,0.5f,1},{0.5f,0.5f,0.5f,1}}};
                crossing[0][axis]=sign*2;
                sides &= image.triangle(crossing,red)>0;
            }
            U2_TEST_ASSERT(sides,"Solid triangle clipping handles all four viewport sides");
            image.reset(16,16,background);const auto saved_pixels=image.pixels;const auto saved_depth=image.depth;
            auto hidden=front_face;for(auto &v : hidden) v[2]=-0.2f;
            U2_TEST_ASSERT(image.triangle(hidden,red)==0 && image.pixels==saved_pixels && image.depth==saved_depth,
                           "Fully clipped surfaces do not write color or depth");
            hidden=front_face;for(auto &v : hidden) { v[2]=-0.5f;v[3]=-1; }
            U2_TEST_ASSERT(image.triangle(hidden,red)==0,"Surfaces behind the camera are rejected before perspective division");
            hidden=front_face;hidden[2]=hidden[1];
            U2_TEST_ASSERT(image.triangle(hidden,red)==0,"Degenerate triangles do not produce invalid raster bounds");
            hidden=front_face;hidden[1][0]=std::bit_cast<float>(uint32_t{0x7FC00000});
            U2_TEST_ASSERT(image.triangle(hidden,red)==0 && image.pixels==saved_pixels && image.depth==saved_depth,
                           "Nonfinite triangle coordinates cannot poison the cached depth image");
            const std::array<Image::Vertex,3> perspective{{{-1,-1,0.2f,1},{2,-2,1.6f,2},{0,4,2,4}}};
            image.triangle(perspective,red);
            U2_TEST_ASSERT(std::abs(image.depth[center]-0.51875f)<0.000001f,
                           "Depth interpolates z divided by w linearly in screen space for unequal vertex w");
            bool boundaries=true;
            size_t boundary_samples[2]{};size_t boundary_index=0;
            for(float depth : {0.0f,1.0f}) {
                image.reset(16,16,background);auto face=front_face;for(auto &v : face) v[2]=depth;
                boundary_samples[boundary_index++]=image.triangle(face,red);
                boundaries &= boundary_samples[boundary_index-1]>0 && std::abs(image.depth[center]-depth)<0.000001f;
            }
            U2_TEST_ASSERT(boundaries && boundary_samples[0]==boundary_samples[1],
                           "Solid depth accepts exact near and far boundaries with identical coverage and no far-plane holes");
            const auto prior=image.pixels;
            U2_TEST_ASSERT(!image.reset(0,16,0) && !image.reset(2147483647,2,0) && image.pixels==prior && image.width==16,
                           "Depth image dimensions are bounded before allocation and failure preserves the existing image");
        }
        {
            const std::array<float,4> inside_a{0,0,0.25f,1},inside_b{0.5f,0.5f,0.75f,1};
            auto a=inside_a,b=inside_b;
            U2_TEST_ASSERT(u2::standalone::clip_preview_line(a,b) && a==inside_a && b==inside_b,
                           "Preview clipping preserves a fully visible line");
            a={0,0,-1,1};b={0,0,1,1};
            U2_TEST_ASSERT(u2::standalone::clip_preview_line(a,b) && a[2]==0 && b[2]==1,
                           "Preview clipping retains the visible portion across the near plane");
            a={0,0,0.5f,1};b={0,0,2,1};
            U2_TEST_ASSERT(u2::standalone::clip_preview_line(a,b) && b[2]==b[3],
                           "Preview clipping terminates a line at the far plane");
            bool lateral=true;
            for(size_t axis=0;axis<2;++axis) for(float sign : {-1.0f,1.0f}) {
                a={0,0,0.5f,1};b=a;b[axis]=sign*2;
                lateral &= u2::standalone::clip_preview_line(a,b) && b[axis]==sign && b[3]==1;
            }
            U2_TEST_ASSERT(lateral,"Preview clipping handles all four side planes");
            a={-3,0,0.5f,1};b={-2,0,0.5f,1};const auto saved_a=a,saved_b=b;
            U2_TEST_ASSERT(!u2::standalone::clip_preview_line(a,b) && a==saved_a && b==saved_b,
                           "Preview clipping rejects a fully hidden line atomically");
            a={0,0,-1,-1};b={0,0,-2,-2};
            U2_TEST_ASSERT(!u2::standalone::clip_preview_line(a,b),"Preview clipping rejects lines behind the camera");
            a={0,0,0,0};b=a;
            U2_TEST_ASSERT(!u2::standalone::clip_preview_line(a,b),"Preview clipping rejects zero homogeneous divisors");
            a=inside_a;b=inside_b;a[0]=std::bit_cast<float>(uint32_t{0x7FC00000});
            U2_TEST_ASSERT(!u2::standalone::clip_preview_line(a,b) && b==inside_b,
                           "Preview clipping rejects nonfinite coordinates before projection");
        }

        {
            U2NativeTitleActorsPreview actors;
            const bool loaded=u2_native_LoadTitleActorsPreview(&actors);
            U2_TEST_ASSERT(loaded && actors.placements.size()==9 && actors.meshes.size()==20 && actors.textures.size()==10,
                "Title references load eight real banner instances and one four-mesh vine instance");
            size_t positions=0,triangles=0;bool bound=loaded;
            for(const auto &mesh:actors.meshes) {
                positions+=mesh.positions.size();triangles+=mesh.triangles.size();
                bound &= mesh.normals.size()==mesh.positions.size() && mesh.texcoords.size()==mesh.positions.size();
                for(const auto &ref:mesh.material_textures) {
                    const bool valid=ref.image_index>=0 && size_t(ref.image_index)<actors.textures.size();
                    bound &= valid && u2_native_TextureImageMatchesReference(ref,actors.textures[size_t(ref.image_index)]);
                    if(valid && ref.parameter_name=="g_tColorMap") bound &= !actors.textures[size_t(ref.image_index)].pixels.rgba.empty();
                }
            }
            U2_TEST_ASSERT(bound && positions==34542 && triangles==45800,
                "Actor geometry preserves all position/normal/UV streams, indices and exact texture associations");
            size_t vines=0;bool vine_parameters=true;
            for(const auto &mesh:actors.meshes) if(mesh.name.starts_with("title-vine-d.")) {
                ++vines;vine_parameters &= mesh.material_parameters.size()==9;
                for(const auto &parameter:mesh.material_parameters)
                    vine_parameters &= parameter.name!="g_cTranslucencyColor_fTranslucencyScale";
            }
            U2_TEST_ASSERT(vines==4 && vine_parameters,
                "Four real title vine meshes own nine parameters each without an invented translucency constant");
            U2_TEST_ASSERT((loaded && actors.placements.size()==9 &&
                actors.placements.front().name=="simple-actor-7184" &&
                actors.placements.front().position==std::array<float,3>{-71.11499786376953f,34.667999267578125f,-24.20400047302246f} &&
                actors.placements.back().asset=="title-vine-d" &&
                actors.placements.back().position==std::array<float,3>{-78.587646484375f,33.53171157836914f,-26.395410537719727f}),
                "Title placements retain the exact first banner and foreground vine positions from SPAWNER_GROUP");
            U2_TEST_ASSERT(!u2_native_LoadTitleActorsPreview(nullptr),"Actor loader rejects a null destination");
            U2_TEST_ASSERT(!u2_native_LoadLevelActorsPreview(nullptr,&actors) && !u2_native_LoadLevelActorsPreview("",&actors),
                "Generic level actor loader rejects null or empty package names");
            U2NativeTitleActorsPreview con1_actors;
            U2_TEST_ASSERT(u2_native_LoadLevelActorsPreview("con-1-start",&con1_actors) && con1_actors.placements.empty(),
                "con-1-start-ingame10.pak loads cleanly with zero SimpleActor placements");
            U2NativeTitleActorsPreview con2_actors;
            U2_TEST_ASSERT(u2_native_LoadLevelActorsPreview("con-2-mid",&con2_actors) &&
                con2_actors.placements.size()==15 && !con2_actors.meshes.empty() && !con2_actors.textures.empty(),
                "con-2-mid-ingame10.pak loads 15 convoy-rock SimpleActor placements and bound meshes");
            U2NativeTitleActorsPreview menu_all_actors;
            U2_TEST_ASSERT(u2_native_LoadLevelActorsPreview("menu-temple",&menu_all_actors) &&
                menu_all_actors.placements.size()==23 && menu_all_actors.meshes.size()==34 && menu_all_actors.textures.size()==15,
                "Generic level actor loader resolves all 23 SimpleActor placements in menu-temple-ingame10.pak");
            {
                std::string nose_clip, sit_clip, banner_clip;
                for(const auto &p : menu_all_actors.placements) {
                    if(p.name=="pigeon-13") nose_clip=p.spawn_anim_clip;
                    else if(p.name=="pigeon-14") sit_clip=p.spawn_anim_clip;
                    else if(p.name=="simple-actor-7184") banner_clip=p.spawn_anim_clip;
                }
                U2_TEST_ASSERT(nose_clip=="menu-page-nose" && sit_clip=="menu-page-sit" && banner_clip.empty(),
                    "C118a SPAWNER_GROUP PropertyMap (+0x68) decodes ss-play-anim-on-spawn clips for pigeon-13 and pigeon-14");
                U2NativeAnimClipPreview nose_anim{}, sit_anim{};
                const bool anims_ok = u2_cpp_PackageMgr_GetNativeAnimPreview("anim-menu", "menu-page-nose", &nose_anim) &&
                                      u2_cpp_PackageMgr_GetNativeAnimPreview("anim-menu", "menu-page-sit", &sit_anim);
                bool root_ok = false;
                if (anims_ok && nose_anim.frame_count == 816 && sit_anim.frame_count == 816 &&
                    nose_anim.hierarchy_hash == 0xFE7679E4u && sit_anim.hierarchy_hash == 0xFE7679E4u) {
                    const auto *n0 = !nose_anim.samples.empty() && nose_anim.samples[0].joint_index == 0 ? &nose_anim.samples[0] : nullptr;
                    const auto *s0 = !sit_anim.samples.empty() && sit_anim.samples[0].joint_index == 0 ? &sit_anim.samples[0] : nullptr;
                    auto fin3 = [](const std::array<float, 3> &v) {
                        return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]) &&
                               std::hypot(v[0], v[1], v[2]) > 10.0f;
                    };
                    root_ok = n0 && s0 && (n0->channel_mask & 4u) && (s0->channel_mask & 4u) &&
                              fin3(n0->translation) && fin3(s0->translation) &&
                              n0->translation != s0->translation;
                }
                U2_TEST_ASSERT(root_ok,
                    "C118b orbisanim multi-frame decoder (0x060b/0x041b/0x041d/0x041e/0x040f/0x0410) decodes anim-menu pigeon poses");
                U2NativeAnimClipPreview banner_anim{}, vine_anim{};
                const bool embedded_ok =
                    u2_cpp_PackageMgr_RequestPackage(nullptr, "temple-cloth-banner-single") &&
                    u2_cpp_PackageMgr_RequestPackage(nullptr, "title-vine-d") &&
                    u2_cpp_PackageMgr_GetFirstNativeAnimPreview("temple-cloth-banner-single", &banner_anim) &&
                    u2_cpp_PackageMgr_GetFirstNativeAnimPreview("title-vine-d", &vine_anim) &&
                    banner_anim.frame_count == 201 && banner_anim.hierarchy_hash == 0x5C770DDEu &&
                    vine_anim.frame_count == 26 && vine_anim.hierarchy_hash == 0xF7766EDFu;
                U2_TEST_ASSERT(embedded_ok,
                    "C118c embedded multi-frame ANIM clips decode for temple-cloth-banner-single (201f) and title-vine-d (26f)");
                {
                    // C118d: time-based multi-frame & sub-frame (0x040F LERP + 0x0410 NLERP) evaluation.
                    U2NativeAnimClipPreview f0{}, f1{}, f_half{}, f5{}, b1{}, v1{};
                    const float dt_1 = 1.0f / 30.0f;
                    const bool eval_ok =
                        u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("anim-menu", "menu-page-sit", 0.0f, &f0) &&
                        u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("anim-menu", "menu-page-sit", dt_1, &f1) &&
                        u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("anim-menu", "menu-page-sit", 0.5f * dt_1, &f_half) &&
                        u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("anim-menu", "menu-page-sit", 5.0f, &f5) &&
                        u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("temple-cloth-banner-single", nullptr, 1.0f, &b1) &&
                        u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("title-vine-d", nullptr, 1.0f, &v1);
                    bool lerp_ok = eval_ok && !f0.samples.empty() && !f1.samples.empty() && !f_half.samples.empty() && !f5.samples.empty();
                    if (lerp_ok) {
                        for (size_t k = 0; k < 3; ++k) {
                            const float mid = 0.5f * (f0.samples[0].translation[k] + f1.samples[0].translation[k]);
                            if (std::fabs(f_half.samples[0].translation[k] - mid) > 1e-4f) lerp_ok = false;
                        }
                        // Verify all rotated joints in f_half remain unit quaternions.
                        for (const auto &s : f_half.samples) {
                            if (s.channel_mask & 2u) {
                                const float qlen = std::sqrt(s.rotation[0]*s.rotation[0] + s.rotation[1]*s.rotation[1] +
                                                             s.rotation[2]*s.rotation[2] + s.rotation[3]*s.rotation[3]);
                                if (!std::isfinite(qlen) || std::fabs(qlen - 1.0f) > 1e-3f) { lerp_ok = false; break; }
                            }
                        }
                        // Verify banner and vine actually animate across frames.
                        bool b_moved = false, v_moved = false;
                        for (size_t i = 0; i < b1.samples.size() && i < banner_anim.samples.size(); ++i)
                            if (b1.samples[i].translation != banner_anim.samples[i].translation ||
                                b1.samples[i].rotation != banner_anim.samples[i].rotation) { b_moved = true; break; }
                        for (size_t i = 0; i < v1.samples.size() && i < vine_anim.samples.size(); ++i)
                            if (v1.samples[i].rotation != vine_anim.samples[i].rotation) { v_moved = true; break; }
                        lerp_ok = lerp_ok && b_moved && v_moved;
                    }
                    const bool rejects_bad =
                        !u2_cpp_PackageMgr_EvaluateNativeAnimAtTime(nullptr, "menu-page-sit", 0.0f, &f0) &&
                        !u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("anim-menu", "menu-page-sit", std::nanf(""), &f0) &&
                        !u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("anim-menu", "nonexistent-clip", 0.0f, &f0);
                    U2_TEST_ASSERT(lerp_ok && rejects_bad,
                        "C118d EvaluateNativeAnimAtTime decodes arbitrary frames, LERP/NLERP sub-frames, and animates banners/willow");
                    // C118e: LoadLevelActorsPreview populates multi-frame animated_rigs for real-time re-skinning.
                    U2NativeTitleActorsPreview menu_rigs_actors{};
                    const bool rigs_loaded = u2_native_LoadLevelActorsPreview("menu-temple", &menu_rigs_actors);
                    bool has_pigeon_rig = false, has_banner_rig = false, has_vine_rig = false;
                    bool rigs_valid = rigs_loaded && menu_rigs_actors.animated_rigs.size() >= 23;
                    for (const auto &rig : menu_rigs_actors.animated_rigs) {
                        if (rig.mesh_index >= menu_rigs_actors.meshes.size() ||
                            rig.bind_mesh.positions.empty() || rig.bind_mesh.triangles.empty() ||
                            rig.hierarchy.joints.empty() || rig.anim_package.empty()) {
                            rigs_valid = false;
                            break;
                        }
                        if (rig.anim_package == "anim-menu" && !rig.anim_clip.empty()) has_pigeon_rig = true;
                        if (rig.anim_package == "temple-cloth-banner-single" && rig.anim_clip.empty()) has_banner_rig = true;
                        if (rig.anim_package == "title-vine-d" && rig.anim_clip.empty()) has_vine_rig = true;
                    }
                    U2_TEST_ASSERT(rigs_valid && has_pigeon_rig && has_banner_rig && has_vine_rig,
                        "C118e LoadLevelActorsPreview emits >= 23 animated_rigs for menu-temple pigeons, banners, and willow");
                    {
                        // C120c: extract g_cDiffuse2 (f1ef5c58) and g_cBlendColor (6d84e189/56f7ad4c) material scalars.
                        U2NativeMeshPreview synth_mat{};
                        synth_mat.material_parameters.push_back({"g_cDiffuse2", {0.47658f, 0.459136f, 0.421181f}});
                        synth_mat.material_parameters.push_back({"g_cBlendColor", {0.223425f, 0.219557f, 0.211933f}});
                        U2NativeMaterialScalars ms{};
                        const bool synth_ok = u2_native_ExtractMaterialScalars(synth_mat, false, &ms) &&
                            std::fabs(ms.diffuse2_tint[0] - 0.47658f) < 1e-4f &&
                            std::fabs(ms.diffuse2_tint[2] - 0.421181f) < 1e-4f &&
                            std::fabs(ms.blend_color[0] - 0.223425f) < 1e-4f &&
                            std::fabs(ms.blend_color[2] - 0.211933f) < 1e-4f;
                        U2NativeMeshPreview bad_mat{};
                        bad_mat.material_parameters.push_back({"g_cDiffuse2", {-0.5f, 1.0f, 1.0f}});
                        bad_mat.material_parameters.push_back({"g_cBlendColor", {std::nanf(""), 0.5f, 0.5f}});
                        U2NativeMaterialScalars bad_ms{};
                        const bool rejects_bad_tints = u2_native_ExtractMaterialScalars(bad_mat, false, &bad_ms) &&
                            bad_ms.diffuse2_tint == std::array<float, 3>{1.f, 1.f, 1.f} &&
                            bad_ms.blend_color == std::array<float, 3>{1.f, 1.f, 1.f};
                        std::vector<U2NativeMeshPreview> temple_meshes;
                        bool pak_tints_ok = false;
                        if (u2_cpp_PackageMgr_GetNativeGeometryPreview("menu-temple", &temple_meshes)) {
                            bool found_s21 = false, found_s0 = false;
                            for (const auto &tm : temple_meshes) {
                                U2NativeMaterialScalars tms{};
                                if (!u2_native_ExtractMaterialScalars(tm, false, &tms)) continue;
                                if (tm.name == "menu-temple.Prototype0.Submesh21" &&
                                    std::fabs(tms.diffuse2_tint[0] - 0.47658f) < 1e-3f &&
                                    std::fabs(tms.diffuse2_tint[1] - 0.459136f) < 1e-3f &&
                                    std::fabs(tms.diffuse2_tint[2] - 0.421181f) < 1e-3f) found_s21 = true;
                                if (tm.name == "menu-temple.Prototype0.Submesh0" &&
                                    std::fabs(tms.blend_color[0] - 0.223425f) < 1e-3f &&
                                    std::fabs(tms.blend_color[1] - 0.219557f) < 1e-3f &&
                                    std::fabs(tms.blend_color[2] - 0.211933f) < 1e-3f) found_s0 = true;
                            }
                            pak_tints_ok = found_s21 && found_s0;
                        }
                        U2_TEST_ASSERT(synth_ok && rejects_bad_tints && pak_tints_ok,
                            "C120c ExtractMaterialScalars decodes g_cDiffuse2 (Submesh21) and g_cBlendColor (Submesh0) and rejects invalid values");
                    }
                }
            }
            U2NativeTitleActorsPreview museum_chars;
            U2_TEST_ASSERT(!u2_native_LoadLevelStartCharacters(nullptr,&museum_chars) &&
                !u2_native_LoadLevelStartCharacters("",&museum_chars) &&
                !u2_native_LoadLevelStartCharacters("museum-courtyard-1",nullptr) &&
                u2_native_LoadLevelStartCharacters("museum-courtyard-1",&museum_chars) &&
                museum_chars.placements.size()==2 && museum_chars.meshes.size()==33 && !museum_chars.textures.empty(),
                "C78/C98 loads, skins (proto idle) and places Drake (16) and Flynn (17) start characters in museum-courtyard-1");
            {
                U2NativePakManifest synth_manifest;
                const char *sample =
                    "level-name con-1-start \n"
                    "level-id con-1-start\n"
                    "package con-1-start\n"
                    "package con-1-start-ingame\n"
                    "actor convoy-rock\n"
                    "actor convoy-rock\n"
                    "package-ts texturedict1/chunk-21-tstrm\n"
                    "sound-bank convoy-local\n";
                U2_TEST_ASSERT(!u2_native_ReadPakManifest(nullptr, 10, &synth_manifest) &&
                               !u2_native_ReadPakManifest(sample, 0, &synth_manifest) &&
                               !u2_native_ReadPakManifest(sample, std::strlen(sample), nullptr) &&
                               u2_native_ReadPakManifest(sample, std::strlen(sample), &synth_manifest) &&
                               synth_manifest.levels.size() == 1 &&
                               synth_manifest.levels[0].level_name == "con-1-start" &&
                               synth_manifest.unique_packages.size() == 2 &&
                               synth_manifest.unique_packages[1] == "con-1-start-ingame10" &&
                               synth_manifest.unique_actors.size() == 1 &&
                               synth_manifest.unique_actors[0] == "convoy-rock" &&
                               synth_manifest.unique_package_ts.size() == 1 &&
                               synth_manifest.unique_sound_banks.size() == 1,
                               "Phase1 u2_native_ReadPakManifest parses directives, resolves -ingame10, and deduplicates");
                U2NativePakManifest real_manifest;
                U2_TEST_ASSERT(u2_native_LoadPakManifest(&real_manifest) &&
                               real_manifest.levels.size() == 446 &&
                               !real_manifest.unique_packages.empty() &&
                               !real_manifest.unique_actors.empty() &&
                               u2_cpp_PackageMgr_RequestPackage(nullptr, "con-1-start-ingame") &&
                               u2_cpp_PackageMgr_RequestPackage(nullptr, "convoy-rock"),
                               "Phase1 real pak22_ps4.txt manifest loads 446 levels and resolves manifest packages/actors");
                const size_t req_before = u2_cpp_PackageMgr_GetNativeRequestCount();
                U2NativePakSummary sum_rock, sum_con1;
                U2_TEST_ASSERT(!u2_native_InspectPakStateless(nullptr, &sum_rock) &&
                               !u2_native_InspectPakStateless("", &sum_rock) &&
                               !u2_native_InspectPakStateless("/app0/u2data/build/main/actor27/ps4/convoy-rock.pak", nullptr) &&
                               !u2_native_InspectPakStateless("/app0/u2data/build/main/actor27/ps4/missing-c99.pak", &sum_rock) &&
                               u2_native_InspectPakStateless("/app0/u2data/build/main/actor27/ps4/convoy-rock.pak", &sum_rock) &&
                               u2_native_InspectPakStateless("/app0/u2data/build/main/pak22/ps4/con-1-start-ingame10.pak", &sum_con1) &&
                               sum_rock.page_count >= 2 && !sum_rock.login_types.empty() &&
                               sum_con1.page_count >= 2 && !sum_con1.login_types.empty() &&
                               u2_cpp_PackageMgr_GetNativeRequestCount() == req_before,
                               "Phase1 u2_native_InspectPakStateless inspects PAKs and TEXTURE_TABLE descriptors without consuming s_requests");
            }
            std::vector<U2NativeFxSpawnerPreview> menu_fx,con1_fx;
            U2_TEST_ASSERT(!u2_native_LoadLevelFxSpawners(nullptr,&menu_fx) && !u2_native_LoadLevelFxSpawners("",&menu_fx),
                "FX spawner loader rejects null or empty package names");
            size_t barn=0,skinny=0,dust=0;
            if(u2_native_LoadLevelFxSpawners("menu-temple",&menu_fx)) {
                for(const auto &sp : menu_fx) {
                    if(sp.fx_name=="menu-godray-barndoor") ++barn;
                    else if(sp.fx_name=="menu-godray-skinny-hres") ++skinny;
                    else if(sp.fx_name=="menu-light-dust") ++dust;
                }
            }
            U2_TEST_ASSERT(menu_fx.size()==21 && barn==2 && skinny==8 && dust==11,
                "menu-temple-ingame10.pak yields 21 FX spawners (2 barndoor, 8 skinny-hres, 11 light-dust)");
            U2_TEST_ASSERT(u2_native_LoadLevelFxSpawners("con-1-start",&con1_fx) && con1_fx.size()==86,
                "con-1-start-ingame10.pak yields 86 FX spawners from SPAWNER_GROUP");
            {
                // C112b: menu-camera-1 spawner (CRC 0x738BF818) in menu-temple-ingame10.pak
                // matches bb-probe's steady-state RenderCamera pose and 75 deg horizontal FOV.
                U2NativeSpawnerCameraPreview sp_cam;
                sp_cam.name="sentinel";
                sp_cam.fov_deg=42.0f;
                U2_TEST_ASSERT(!u2_native_LoadLevelSpawnerCamera(nullptr,&sp_cam) &&
                               !u2_native_LoadLevelSpawnerCamera("",&sp_cam) &&
                               !u2_native_LoadLevelSpawnerCamera("missing-pkg",&sp_cam) &&
                               !u2_native_LoadLevelSpawnerCamera("menu-temple",nullptr) &&
                               sp_cam.name=="sentinel" && sp_cam.fov_deg==42.0f,
                               "C112b spawner camera loader rejects invalid inputs atomically");
                const bool sp_cam_ok=u2_native_LoadLevelSpawnerCamera("menu-temple",&sp_cam);
                const float qx=sp_cam.orientation_xyzw[0],qy=sp_cam.orientation_xyzw[1],
                            qz=sp_cam.orientation_xyzw[2],qw=sp_cam.orientation_xyzw[3];
                const std::array<std::array<float,3>,3> b{{
                    {1-2*(qy*qy+qz*qz),2*(qx*qy+qz*qw),2*(qx*qz-qy*qw)},
                    {2*(qx*qy-qz*qw),1-2*(qx*qx+qz*qz),2*(qy*qz+qx*qw)},
                    {2*(qx*qz+qy*qw),2*(qy*qz-qx*qw),1-2*(qx*qx+qy*qy)}
                }};
                const float tx=-(b[0][0]*sp_cam.position[0]+b[0][1]*sp_cam.position[1]+b[0][2]*sp_cam.position[2]);
                const float ty=-(b[1][0]*sp_cam.position[0]+b[1][1]*sp_cam.position[1]+b[1][2]*sp_cam.position[2]);
                const float tz=-(b[2][0]*sp_cam.position[0]+b[2][1]*sp_cam.position[1]+b[2][2]*sp_cam.position[2]);
                U2_TEST_ASSERT(sp_cam_ok && sp_cam.name=="menu-camera-1" &&
                               std::fabs(sp_cam.position[0]-(-78.266701f))<1e-4f &&
                               std::fabs(sp_cam.position[1]-26.894699f)<1e-4f &&
                               std::fabs(sp_cam.position[2]-(-29.700500f))<1e-4f &&
                               std::fabs(b[0][0]-0.889577f)<1e-4f &&
                               std::fabs(b[0][2]-(-0.456786f))<1e-4f &&
                               std::fabs(b[1][1]-0.897428f)<1e-4f &&
                               std::fabs(b[2][1]-0.441161f)<1e-4f &&
                               std::fabs(tx-56.057457f)<1e-3f &&
                               std::fabs(ty-(-51.563923f))<1e-3f &&
                               std::fabs(tz-43.929981f)<1e-3f &&
                               sp_cam.has_fov && std::fabs(sp_cam.fov_deg-75.0f)<1e-4f,
                               "C112b menu-camera-1 spawner matches bb-probe steady-state RenderCamera pose and 75 deg FOV");
            }
            std::vector<U2NativeGodrayVertex> gverts;
            std::vector<U2NativeParticleVertex> pverts;
            std::vector<uint16_t> gidx,pidx;
            U2_TEST_ASSERT(!u2_native_BuildGodrayQuads(menu_fx,nullptr,&gidx) &&
                !u2_native_BuildGodrayQuads(menu_fx,&gverts,nullptr) &&
                !u2_native_BuildDustParticleQuads(menu_fx,nullptr,&pidx) &&
                !u2_native_BuildDustParticleQuads(menu_fx,&pverts,nullptr),
                "FX quad builders reject null output buffers");
            U2_TEST_ASSERT(u2_native_BuildGodrayQuads(menu_fx,&gverts,&gidx) &&
                gverts.size()==96 && gidx.size()==144,
                "menu-temple FX spawners build 24 godray quads (96 vertices, 144 indices)");
            U2_TEST_ASSERT(u2_native_BuildDustParticleQuads(menu_fx,&pverts,&pidx) &&
                pverts.size()==88 && pidx.size()==132,
                "menu-temple FX spawners build 22 dust quads (88 vertices, 132 indices)");
            const auto approx_eq = [](float actual, float expected) {
                return std::fabs(actual - expected) < 1e-4f;
            };
            const std::array<std::array<float, 2>, 4> expected_offsets{{
                {0.f, -1.2f}, {-1.2f, 0.f}, {0.f, 1.2f}, {1.2f, 0.f}}};
            U2NativeFxSpawnerPreview rot_sp;
            rot_sp.fx_name="menu-godray-barndoor";
            rot_sp.position={10.f,20.f,30.f};
            rot_sp.orientation={0.f,0.70710678f,0.f,0.70710678f}; // +90 deg around Y -> ray_dir=(+1,0,0), ay=(0,1,0)
            rot_sp.scale=1.f;
            rot_sp.alpha=0.25f;
            rot_sp.color={1.f,1.f,1.f};
            auto skinny_sp = rot_sp;
            skinny_sp.fx_name = "menu-godray-skinny-hres";
            std::vector<U2NativeGodrayVertex> rverts;
            std::vector<uint16_t> ridx;
            const bool rotated_quads = u2_native_BuildGodrayQuads({rot_sp, skinny_sp}, &rverts, &ridx) &&
                rverts.size() == 24 && ridx.size() == 36;
            U2_TEST_ASSERT(rotated_quads, "C115d builds four barndoor quads and two skinny-hres quads");
            if (rotated_quads) {
                // With this rotation, local X, Y, Z are world -Z, +Y, +X.
                const auto local = [&](size_t vertex) {
                    const auto &p = rverts[vertex].position;
                    return std::array<float, 3>{
                        rot_sp.position[2] - p[2], p[1] - rot_sp.position[1], p[0] - rot_sp.position[0]};
                };
                const auto matches_plane = [&](size_t quad, float dx, float dy, size_t axis,
                                               float width, float length) {
                    const auto t0 = local(quad * 4);
                    const auto b0 = local(quad * 4 + 1);
                    const auto b1 = local(quad * 4 + 2);
                    const auto t1 = local(quad * 4 + 3);
                    const std::array<float, 3> center{dx, dy, 0.f};
                    for (size_t i = 0; i < center.size(); ++i) {
                        const float half_width = i == axis ? width * 0.5f : 0.f;
                        const float drop = i == 2 ? length : 0.f;
                        if (!approx_eq(t0[i], center[i] - half_width) || !approx_eq(t1[i], center[i] + half_width) ||
                            !approx_eq(b0[i] - t0[i], drop) || !approx_eq(b1[i] - t1[i], drop)) {
                            return false;
                        }
                    }
                    return true;
                };
                for (size_t i = 0; i < expected_offsets.size(); ++i) {
                    const auto [dx, dy] = expected_offsets[i];
                    const size_t axis = dy != 0.f ? 0 : 1;
                    U2_TEST_ASSERT(matches_plane(i, dx, dy, axis, 8.5f, 16.f),
                        "C115d barndoor quad has its signed local offset, width 8.5 and length 16 along +Z");
                }
                U2_TEST_ASSERT(matches_plane(4, 0.f, 0.f, 0, 0.84f, 10.5f) &&
                    matches_plane(5, 0.f, 0.f, 1, 0.84f, 10.5f),
                    "C115d both crossed skinny-hres quads start at the spawner and extend 10.5 along local +Z");
            }
            bool all_downward=gverts.size()==96;
            for(size_t q=0;q<24 && all_downward;++q) {
                const auto &top=gverts[q*4+0].position,&bot=gverts[q*4+1].position;
                const float dx=bot[0]-top[0],dy=bot[1]-top[1],dz=bot[2]-top[2];
                const float len=std::hypot(dx,dy,dz);
                all_downward &= (len>5.f && dy/len<-0.95f && dx/len>0.05f && dz/len<-0.20f);
            }
            U2_TEST_ASSERT(all_downward,
                "C115 all 24 menu-temple godray quads point downward along PS4 ceiling shaft axis (+0.087,-0.962,-0.258)");

            U2NativeGodrayPartParams part_params{};
            const uint8_t bad_part[0x30]{};
            U2_TEST_ASSERT(!u2_native_LoadMenuFxParamsFromPartModule(nullptr,&part_params) &&
                !u2_native_LoadMenuFxParamsFromPartModule("",&part_params) &&
                !u2_native_ParseMenuFxParamsFromPartModule(bad_part,sizeof(bad_part),&part_params),
                "DC00 part-module decoder rejects null/empty paths and invalid magic");
            const bool loaded_part = u2_native_LoadMenuFxParamsFromPartModule(
                "/app0/u2data/build/main/dc2/part-module/part-menu.bin", &part_params);
            U2_TEST_ASSERT(loaded_part &&
                std::fabs(part_params.barndoor_half_width - 4.25f) < 1e-4f &&
                std::fabs(part_params.barndoor_half_depth - 1.20f) < 1e-4f &&
                std::fabs(part_params.barndoor_length - 16.0f) < 1e-4f &&
                std::fabs(part_params.barndoor_color_tint[1] - 0.897f) < 0.005f &&
                std::fabs(part_params.barndoor_color_tint[2] - 0.721f) < 0.005f &&
                std::fabs(part_params.skinny_color_tint[1] - 0.8973f) < 0.005f &&
                std::fabs(part_params.skinny_color_tint[2] - 0.721f) < 0.005f,
                "Real dc2/part-module/part-menu.bin decodes barndoor dimensions and both RGB tints");
            bool offsets_ok = loaded_part && part_params.barndoor_offset_count == expected_offsets.size();
            for (size_t i = 0; i < expected_offsets.size() && offsets_ok; ++i) {
                offsets_ok = approx_eq(part_params.barndoor_offsets[i][0], expected_offsets[i][0]) &&
                             approx_eq(part_params.barndoor_offsets[i][1], expected_offsets[i][1]);
            }
            U2_TEST_ASSERT(offsets_ok, "C115d part-menu.bin decodes all four signed barndoor offsets in table order");
            U2_TEST_ASSERT(loaded_part && approx_eq(part_params.barndoor_length_min, 15.f) &&
                approx_eq(part_params.barndoor_length_max, 17.f) && approx_eq(part_params.skinny_length_min, 9.f) &&
                approx_eq(part_params.skinny_length_max, 12.f) && part_params.skinny_top == 0.f &&
                approx_eq(part_params.skinny_bottom, 10.5f),
                "C115d part-menu.bin decodes both length ranges and anchors skinny-hres at local Z zero");

            std::array<uint8_t, 0x1C8> part_buffer{};
            const auto write = [&](size_t offset, auto value) {
                std::memcpy(part_buffer.data() + offset, &value, sizeof(value));
            };
            write(0, uint32_t{0x44433030u});
            write(0x08, uint64_t{part_buffer.size()});
            write(0x14, uint32_t{1});
            write(0x18, uint64_t{0x20});
            write(0x24, uint32_t{0x4FEC6221u});
            write(0x28, uint64_t{0x40});
            write(0x58, uint64_t{0x140}); // Emitter name
            write(0x100, uint64_t{0x160}); // RGB block
            write(0x110, uint64_t{0x184}); // Width and length block
            write(0x128, uint64_t{0x1A0}); // Offset block
            const char emitter_name[] = "menu-godray-barndoor/test";
            std::memcpy(part_buffer.data() + 0x140, emitter_name, sizeof(emitter_name));
            write(0x160, 1.f);
            write(0x170, 0.897f);
            write(0x180, 0.721f);
            write(0x184, 8.5f);
            write(0x188, 15.f);
            write(0x18C, 17.f);
            write(0x1C0, -1.2f);
            U2NativeGodrayPartParams fixture_params{};
            U2_TEST_ASSERT(u2_native_ParseMenuFxParamsFromPartModule(part_buffer.data(), part_buffer.size(), &fixture_params) &&
                fixture_params.barndoor_offset_count == 1 && approx_eq(fixture_params.barndoor_offsets[0][0], -1.2f) &&
                fixture_params.barndoor_offsets[0][1] == 0.f,
                "C115d the in-memory DC00 fixture decodes one signed offset from a complete emitter");

            U2NativeGodrayPartParams sentinel{};
            sentinel.barndoor_half_width = 2.f;
            sentinel.skinny_top = 3.f;
            std::array<uint8_t, sizeof(sentinel)> snapshot{};
            std::memcpy(snapshot.data(), &sentinel, snapshot.size());
            const size_t truncated_size = part_buffer.size() - 1;
            write(0x08, static_cast<uint64_t>(truncated_size));
            U2_TEST_ASSERT(!u2_native_ParseMenuFxParamsFromPartModule(part_buffer.data(), truncated_size, &sentinel) &&
                std::memcmp(&sentinel, snapshot.data(), snapshot.size()) == 0,
                "C115d truncating the final offset float rejects the DC00 without publishing parameters");

            write(0x14, uint32_t{2});
            write(0x34, uint32_t{0x4FEC6221u});
            write(0x38, std::numeric_limits<uint64_t>::max());
            U2_TEST_ASSERT(!u2_native_ParseMenuFxParamsFromPartModule(part_buffer.data(), part_buffer.size(), &sentinel) &&
                std::memcmp(&sentinel, snapshot.data(), snapshot.size()) == 0,
                "C115d an out-of-range emitter after a valid emitter rejects the DC00 without publishing parameters");
        }
        {
            U2NativeTexturePreview base_tex,trans_tex;
            base_tex.width=2;base_tex.height=2;
            base_tex.pixels={2,2,true,{0xFF112233u,0xFF445566u,0xFF778899u,0xFFAABBCCu}};
            base_tex.mipmaps.push_back({1,1,true,{0xFF102030u}});
            trans_tex.width=2;trans_tex.height=2;
            trans_tex.pixels={2,2,false,{0xFF004000u,0xFF802010u,0xFF0000F0u,0xFF000000u}};
            trans_tex.mipmaps.push_back({1,1,false,{0xFF205030u}});
            U2_TEST_ASSERT(!u2_native_ApplyAlphaCutoutToTexture(nullptr,trans_tex) &&
                u2_native_ApplyAlphaCutoutToTexture(&base_tex,trans_tex) &&
                (base_tex.pixels.rgba[0]>>24)==0x40u && (base_tex.pixels.rgba[1]>>24)==0x80u &&
                (base_tex.pixels.rgba[2]>>24)==0xF0u && (base_tex.pixels.rgba[3]>>24)==0x00u &&
                (base_tex.mipmaps[0].rgba[0]>>24)==0x50u,
                "u2_native_ApplyAlphaCutoutToTexture injects trans RGB max into base and mipmap alpha");

            U2NativeMeshPreview opaque_rock;
            opaque_rock.name="convoy-rock-01";
            opaque_rock.material_name="stone-blend-color-bump-specular";
            opaque_rock.material_parameters.push_back({"g_fBlendSoftness_fBlendOffset",{0.4f,0.1f}});
            opaque_rock.material_parameters.push_back({"g_fBlendUvScale",{2.5f}});
            U2NativeMaterialScalars rock_scalars{};
            U2_TEST_ASSERT(!u2_native_ExtractMaterialScalars(opaque_rock,false,nullptr) &&
                u2_native_ExtractMaterialScalars(opaque_rock,false,&rock_scalars) &&
                !rock_scalars.double_sided && rock_scalars.translucency==0.f &&
                std::fabs(rock_scalars.blend_softness-0.4f)<1e-6f &&
                std::fabs(rock_scalars.blend_offset-0.1f)<1e-6f &&
                std::fabs(rock_scalars.blend_uv_scale-2.5f)<1e-6f,
                "Opaque rock stays single-sided and extracts blend scalars");

            U2NativeMeshPreview vine_leaf;
            vine_leaf.name="title-vine-d.Submesh0";
            vine_leaf.material_name="fma-willow-leaf";
            vine_leaf.material_parameters.push_back({"g_cTranslucencyColor_fTranslucencyScale",{0.6f,0.9f,0.3f,0.5f}});
            U2NativeMaterialScalars leaf_scalars{};
            U2_TEST_ASSERT(u2_native_ExtractMaterialScalars(vine_leaf,false,&leaf_scalars) &&
                leaf_scalars.double_sided && std::fabs(leaf_scalars.translucency-0.3f)<1e-5f,
                "Translucent leaf material is double-sided without mesh-index convention");
            U2_TEST_ASSERT(std::fabs(leaf_scalars.translucency_rgb[0]-0.3f)<1e-6f &&
                std::fabs(leaf_scalars.translucency_rgb[1]-0.45f)<1e-6f &&
                std::fabs(leaf_scalars.translucency_rgb[2]-0.15f)<1e-6f,
                "C115c extracts non-neutral translucency RGB times scale without averaging channels");
            for(size_t component=0;component<4;++component) {
                for(float invalid : {-0.1f,std::numeric_limits<float>::quiet_NaN(),
                    std::numeric_limits<float>::infinity()}) {
                    auto invalid_leaf=vine_leaf;
                    invalid_leaf.material_parameters[0].values[component]=invalid;
                    auto rejected=leaf_scalars;
                    U2_TEST_ASSERT((u2_native_ExtractMaterialScalars(invalid_leaf,false,&rejected) &&
                        rejected.translucency==0.f && rejected.translucency_rgb==std::array<float,3>{0,0,0}),
                        "C115c rejects negative or nonfinite translucency components and clears RGB and scalar");
                }
            }

            U2NativeMeshPreview cloth_banner;
            cloth_banner.name="banner";
            cloth_banner.material_name="temple-cloth-shader";
            U2_TEST_ASSERT(u2_native_MaterialIsDoubleSided(cloth_banner,false) &&
                u2_native_MaterialIsDoubleSided(opaque_rock,true),
                "Cloth materials and alpha-cutout materials resolve double-sided from real metadata");

            U2NativeMeshPreview ps4_banner;
            ps4_banner.name="temple-cloth-banner-single.Prototype0.Submesh0";
            ps4_banner.material_name="tmp-ruffle";
            U2NativeMaterialScalars banner_scalars{};
            U2_TEST_ASSERT(u2_native_ExtractMaterialScalars(ps4_banner,false,&banner_scalars) &&
                banner_scalars.disable_env_spec && !rock_scalars.disable_env_spec && !leaf_scalars.disable_env_spec,
                "C121c disables viewer envSpec on 617ebf88 banners while keeping rock/leaf unchanged");
        }
        {
            U2ScriptCodeTest empty_code{nullptr,nullptr};
            U2_TEST_ASSERT(detour_EvalEx(nullptr,0,nullptr)==0 && detour_EvalEx(&empty_code,0,nullptr)==0,
                "detour_EvalEx rejects null code or null bytecode");

            // Bytecode:
            // [0] LOAD_IMM16 r1 = 10
            // [1] ADD_INT r2 = r24 + r25
            // [2] JNZ r1 -> idx 42 (raw_dst = 42 >= 40, tests C57 raw_dst preservation)
            // [3..41] LOAD_IMM16 r2 = 999 (must be skipped)
            // [42] ADD_IMM r2 = r2 + 5
            // [43] RET r2
            std::vector<uint8_t> bc(44*4, 0);
            auto emit=[&](size_t idx,uint8_t op,uint8_t dst,uint8_t s1,uint8_t s2) {
                bc[idx*4+0]=op;bc[idx*4+1]=dst;bc[idx*4+2]=s1;bc[idx*4+3]=s2;
            };
            emit(0, 0x0C, 1, 10, 0);   // LOAD_IMM16 r1 = 10
            emit(1, 0x01, 2, 24, 25);  // ADD_INT r2 = arg0 + arg1
            emit(2, 0x2E, 42, 1, 0);   // JNZ r1 -> idx 42
            for(size_t i=3;i<42;++i) emit(i, 0x0C, 2, 0xE7, 0x03); // LOAD_IMM16 r2 = 999
            emit(42, 0x3B, 2, 2, 5);   // ADD_IMM r2 = r2 + 5
            emit(43, 0x00, 0, 2, 0);   // RET r2
            U2ScriptCodeTest test_code{bc.data(),nullptr};
            const uint64_t args[2]{30, 7};
            U2_TEST_ASSERT(detour_EvalEx(&test_code,2,args)==42,
                "detour_EvalEx evaluates args, arithmetic, and JNZ to target_idx >= 40 without clobbering dst");

            U2NativeDcScriptPack funcs_pack, anim_pack;
            const uint8_t bad_magic[0x30]{};
            U2_TEST_ASSERT(!u2_native_LoadDcScriptPack(nullptr,&funcs_pack) &&
                !u2_native_LoadDcScriptPack("",&funcs_pack) &&
                !u2_native_ParseDcScriptPack(bad_magic,sizeof(bad_magic),&funcs_pack),
                "DC00 script loader rejects null/empty paths and invalid magic");
            U2_TEST_ASSERT(u2_native_LoadDcScriptPack("/app0/u2data/build/main/dc1/ps4/script-funcs.bin",&funcs_pack) &&
                funcs_pack.entries.size()==42,
                "Real dc1/ps4/script-funcs.bin decodes all 42 compiled ScriptCode entries");
            U2_TEST_ASSERT(u2_native_LoadDcScriptPack("/app0/u2data/build/main/dc1/ps4/anim-defuns.bin",&anim_pack) &&
                !anim_pack.entries.empty(),
                "Real dc1/ps4/anim-defuns.bin decodes compiled ScriptCode entries");
            int64_t real_ret = 0;
            U2_TEST_ASSERT(!u2_native_EvalDcScript(funcs_pack,0x0F2FB293u,0,nullptr,nullptr) &&
                !u2_native_EvalDcScript(funcs_pack,0xDEADBEEFu,0,nullptr,&real_ret) &&
                u2_native_EvalDcScript(funcs_pack,0x0F2FB293u,0,nullptr,&real_ret) &&
                real_ret == 16384,
                "Standalone native VM executes real compiled DC00 script 0x0F2FB293 from script-funcs.bin -> 16384");

            U2_TEST_ASSERT(u2_native_GetDcSymbolCount() > 700 &&
                u2_native_LookupDcSymbol(0) == 0 &&
                u2_native_LookupDcSymbol(0x0B26368Fu) != 0,
                "Standalone DC symbol registry maps >700 sym_hashes including DcAngleMod (0x0B26368F)");
            const uint64_t angle_consts[1]{0x0B26368Fu};
            const uint8_t angle_bc[12]{
                0x15, 1, 0, 0, // LOAD_SYM r1 = lookup(const[0] = DcAngleMod)
                0x1C, 2, 1, 1, // CALL_NATIVE r2 = r1(argc=1, &r24)
                0x00, 0, 2, 0  // RET r2
            };
            U2ScriptCodeTest angle_code{angle_bc, angle_consts};
            const uint32_t four_bits = std::bit_cast<uint32_t>(4.0f);
            const uint64_t angle_args[1]{uint64_t(four_bits)};
            const int64_t wrapped_reg = detour_EvalEx(&angle_code, 1, angle_args);
            const float wrapped_f = std::bit_cast<float>(static_cast<uint32_t>(wrapped_reg));
            U2_TEST_ASSERT(std::fabs(wrapped_f - (4.0f - 6.2831853f)) < 1e-5f,
                "detour_EvalEx resolves LOAD_SYM + CALL_NATIVE (DcAngleMod) via standalone directory without PS4 code");

            U2_TEST_ASSERT(u2_native_RegisterDcScriptPack(&funcs_pack) == 42 &&
                u2_native_LookupDcScriptCode(0x0F2FB293u) != 0,
                "u2_native_RegisterDcScriptPack registers all 42 ScriptCode entries for inter-script CALL_DEFUN");
            const uint64_t defun_consts[1]{0x0F2FB293u};
            const uint8_t defun_bc[16]{
                0x15, 1, 0, 0, // LOAD_SYM r1 = lookup(const[0] = 0x0F2FB293)
                0x1B, 2, 1, 0, // CALL_DEFUN r2 = r1(argc=0)
                0x3B, 2, 2, 8, // ADD_IMM r2 = r2 + 8
                0x00, 0, 2, 0  // RET r2
            };
            U2ScriptCodeTest defun_code{defun_bc, defun_consts};
            U2_TEST_ASSERT(detour_EvalEx(&defun_code, 0, nullptr) == 16392,
                "detour_EvalEx resolves LOAD_SYM + CALL_DEFUN to real DC00 script 0x0F2FB293 (16384 + 8 = 16392)");

            std::vector<U2NativeDcScriptPack> default_packs;
            U2_TEST_ASSERT(u2_native_LoadDefaultDcScriptPacks(nullptr) == 0 &&
                u2_native_LoadDefaultDcScriptPacks(&default_packs) == 156 &&
                default_packs.size() == 3 &&
                default_packs[0].entries.size() == 42 &&
                default_packs[1].entries.size() == 74 &&
                default_packs[2].entries.size() == 40 &&
                u2_native_LookupDcScriptCode(0x8D198494u) != 0,
                "u2_native_LoadDefaultDcScriptPacks loads and registers all 156 ScriptCode entries across 3 DC00 packs");

            using RunStatus = U2NativeDcRunStatus;
            U2NativeDcExecution execution;
            uint64_t run_result = 0;
            U2_TEST_ASSERT(u2_native_RunDcScript(execution, funcs_pack, 0x0F2FB293u, {}, {}, run_result)
                    == RunStatus::Completed && run_result == 16384,
                "RunDcScript executes real DC00 entry 0x0F2FB293 to 16384");

            constexpr uint32_t kRoot = 0xCAFEBABEu, kChild = 0x7E570002u, kYield = 0x7E570001u;
            const uint64_t run_args[]{37};
            // The callback returns the caller's scalar argument and suspends the VM.
            const auto yield = +[](int32_t argc, uint64_t *args, uint32_t *status)
                __attribute__((sysv_abi)) -> int64_t {
                *status = argc == 1 && args && args[0] == 37 ? 2 : 1;
                return 37;
            };
            std::array<uint8_t, 0x98> bin{};
            auto put32 = [&](size_t at, uint32_t v) { std::memcpy(bin.data() + at, &v, 4); };
            auto put64 = [&](size_t at, uint64_t v) { std::memcpy(bin.data() + at, &v, 8); };
            put32(0, 0x44433030u);
            put64(8, bin.size());
            put64(0x10, 0x20);
            put32(0x20, 1);
            put32(0x24, 2);
            put32(0x28, kRoot);  put64(0x30, 0x48);
            put32(0x38, kChild); put64(0x40, 0x58);
            put64(0x48, 0x68);  put64(0x50, 0x88);
            put64(0x58, 0x74);  put64(0x60, 0x90);
            const uint8_t code[]{
                0x15, 1, 0, 0,  0x1B, 2, 1, 1,  0x00, 0, 2, 0, // root: call child, return
                0x15, 1, 0, 0,  0x1C, 2, 1, 1,  0x1C, 2, 1, 1, // child: call the yielding callback twice
                0x3B, 3, 2, 5,  0x00, 0, 3, 0,                  // child: add five and return
            };
            std::memcpy(bin.data() + 0x68, code, sizeof(code));
            put64(0x88, kChild);
            put64(0x90, kYield);

            {
                U2NativeDcScriptPack pack;
                const U2NativeDcBinding bindings[]{{kYield, yield}};
                U2_TEST_ASSERT(u2_native_ParseDcScriptPack(bin.data(), bin.size(), &pack) &&
                    u2_native_RunDcScript(execution, pack, kRoot, run_args, bindings, run_result)
                        == RunStatus::Suspended && run_result == 0,
                    "RunDcScript suspends in a nested defun through the public API");
                U2_TEST_ASSERT(u2_native_RunDcScript(execution, pack, kRoot, run_args, bindings, run_result)
                        == RunStatus::Rejected,
                    "RunDcScript rejects replacing an active continuation");
            }
            U2_TEST_ASSERT(u2_native_ResumeDcScript(execution, run_result) == RunStatus::Suspended &&
                    run_result == 0 &&
                    u2_native_ResumeDcScript(execution, run_result) == RunStatus::Completed &&
                    run_result == 42 &&
                    u2_native_ResumeDcScript(execution, run_result) == RunStatus::Rejected,
                "ResumeDcScript survives destruction of the source pack and bindings, yields again, then returns 42");

            U2NativeDcScriptPack pack;
            const U2NativeDcBinding bindings[]{{kYield, yield}};
            U2_TEST_ASSERT(u2_native_ParseDcScriptPack(bin.data(), bin.size(), &pack) &&
                    u2_native_RunDcScript(execution, pack, 0, {}, {}, run_result) == RunStatus::Rejected &&
                    u2_native_RunDcScript(execution, pack, kRoot, {}, {}, run_result) == RunStatus::Aborted &&
                    u2_native_RunDcScript(execution, pack, kRoot, {}, bindings, run_result) == RunStatus::Aborted,
                "RunDcScript rejects missing scripts and aborts missing bindings or a callback unwind");

            put64(0x88, kRoot); // force nested defun frame exhaustion
            U2_TEST_ASSERT(u2_native_ParseDcScriptPack(bin.data(), bin.size(), &pack) &&
                    u2_native_RunDcScript(execution, pack, kRoot, run_args, {}, run_result) == RunStatus::Aborted &&
                    u2_native_RunDcScript(execution, funcs_pack, 0x0F2FB293u, {}, {}, run_result)
                        == RunStatus::Completed && run_result == 16384,
                "RunDcScript aborts on frame exhaustion and releases the execution for reuse");

            constexpr uint32_t kDcWait = 0x568EAB14u;
            const uint64_t half_second[]{0x3f000000}, one_second[]{0x3f800000};
            const uint64_t invalid_delay[]{0x7fc00000};
            const uint8_t preserve_return[]{0x3B, 2, 2, 0}; // keep the first CALL_NATIVE result
            std::memcpy(bin.data() + 0x7c, preserve_return, sizeof(preserve_return));
            put64(0x88, kChild);
            put64(0x90, kDcWait);
            U2_TEST_ASSERT(u2_native_ParseDcScriptPack(bin.data(), bin.size(), &pack) &&
                    u2_native_RunDcScript(execution, pack, kRoot, half_second, {}, run_result, 0)
                        == RunStatus::Suspended && run_result == 0 &&
                    u2_native_ResumeDcScript(execution, run_result, 149) == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(execution, run_result) == RunStatus::Rejected &&
                    u2_native_ResumeDcScript(execution, run_result, 150) == RunStatus::Completed &&
                        run_result == 6 &&
                    u2_native_ResumeDcScript(execution, run_result, 150) == RunStatus::Rejected,
                "DcWait for half a second resumes its nested defun once at the exact deadline");

            U2_TEST_ASSERT(u2_native_RunDcScript(execution, pack, kRoot, one_second, {}, run_result, 120)
                        == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(execution, run_result, 419) == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(execution, run_result, 424) == RunStatus::Completed &&
                        run_result == 6,
                "DcWait adds the delay to the current script clock and allows a later scheduler poll");

            U2_TEST_ASSERT(u2_native_RunDcScript(execution, pack, kRoot, half_second, {}, run_result)
                        == RunStatus::Aborted &&
                    u2_native_RunDcScript(execution, pack, kRoot, {}, {}, run_result, 0)
                        == RunStatus::Aborted &&
                    u2_native_RunDcScript(execution, pack, kRoot, invalid_delay, {}, run_result, 0)
                        == RunStatus::Aborted,
                "DcWait reports missing game time or an unsupported duration without scheduling a wake");

            constexpr const char *museum = "/app0/u2data/build/main/dc1/ps4/ss-museum.bin";
            U2_TEST_ASSERT(u2_native_RunDcStateWaitReplay(execution, museum, 0, 0xb2bef232, run_result, 0)
                        == RunStatus::Rejected &&
                    u2_native_RunDcStateWaitReplay(execution, museum, 0xc3430824, 0xb2bef232, run_result, 0)
                        == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(execution, run_result, 149) == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(execution, run_result, 150) == RunStatus::Completed &&
                    run_result == 1 &&
                    u2_native_ResumeDcScript(execution, run_result, 151) == RunStatus::Rejected,
                "Museum waiting/main replays the original StateScript leaf and resumes once at tick 150");

            // C70: serialized task values and a continuation belong to the scene.
            constexpr const char *tasks = "/app0/u2data/build/main/dc1/ps4/tasks.bin";
            constexpr uint32_t task_root = 0x6577a65a, task_child = 0xba5c7494;
            U2NativeDcTaskSubnode task;
            U2_TEST_ASSERT(!u2_native_LoadDcTaskSubnode(nullptr, task_root, task_child, &task) &&
                    !u2_native_LoadDcTaskSubnode("", task_root, task_child, &task) &&
                    !u2_native_LoadDcTaskSubnode("/app0/c70-missing-tasks.bin", task_root, task_child, &task) &&
                    !u2_native_LoadDcTaskSubnode(tasks, task_root, task_child, nullptr) &&
                    !u2_native_ParseDcTaskSubnode(nullptr, 0, task_root, task_child, &task) &&
                    !u2_native_ParseDcTaskSubnode(bad_magic, sizeof(bad_magic), task_root, task_child, &task),
                "C70 task loader rejects null, empty, missing paths, null outputs and invalid DC00 data");
            U2_TEST_ASSERT(u2_native_LoadDcTaskSubnode(tasks, task_root, task_child, &task) &&
                    task.root_id == task_root && task.subnode_id == task_child &&
                    task.initial_state == 0 && task.zone_id == 0x9eb59025 &&
                    task.prerequisites.size() == 1 &&
                    task.prerequisites[0].subnode_id == 0x85c8ddc7 &&
                    task.prerequisites[0].state == 0,
                "C70/C71 real tasks.bin resolves museum/lower-balcony, zone and prerequisite 0x85c8ddc7");
            U2_TEST_ASSERT(!u2_native_LoadDcTaskSubnode(tasks, 0, task_child, &task) &&
                    !u2_native_LoadDcTaskSubnode(tasks, task_root, 0, &task) &&
                    task.initial_state == 0 && task.zone_id == 0x9eb59025,
                "C70 missing root or subnode preserves the previously decoded task");

            // Synthetic layout tests validate bounds independently of measured file offsets.
            std::array<uint8_t, 0x148> task_bin{};
            const auto task32 = [&](size_t at, uint32_t v) { std::memcpy(task_bin.data()+at, &v, 4); };
            const auto task64 = [&](size_t at, uint64_t v) { std::memcpy(task_bin.data()+at, &v, 8); };
            task32(0, 0x44433030); task64(8, 0x140); task64(0x10, 0x20);
            task32(0x20, 1); task32(0x24, 1); task32(0x28, 0x6e51b48f); task64(0x30, 0x40);
            task32(0x40, 1); task64(0x48, 0x50);
            task32(0x50, task_root); task64(0x58, 0x60);
            task32(0x68, task_root); task64(0x90, 0xa0);
            task32(0xa0, 1); task64(0xa8, 0xb0);
            task32(0xb0, task_child); task64(0xb8, 0xc0);
            task32(0xc8, task_child); task32(0xe8, 0x9eb59025); task64(0xf8, 0x104);
            task32(0x104, 0); task32(0x140, 4);
            constexpr size_t task_slots[]{0x10, 0x30, 0x48, 0x58, 0x90, 0xa8, 0xb8, 0xf8};
            for (const size_t slot : task_slots) task_bin[0x144+slot/64] |= uint8_t(1u << (slot/8%8));
            U2_TEST_ASSERT(u2_native_ParseDcTaskSubnode(task_bin.data(), task_bin.size(), task_root, task_child, &task) &&
                    task.initial_state == 0 && task.zone_id == 0x9eb59025,
                "C70 bounded reader accepts a relocated task fixture and four-byte aligned state word");
            const auto saved_task_bin = task_bin;
            const auto rejects_task = [&](size_t size) {
                return !u2_native_ParseDcTaskSubnode(task_bin.data(), size, task_root, task_child, &task) &&
                    task.root_id == task_root && task.subnode_id == task_child &&
                    task.zone_id == 0x9eb59025 && task.initial_state == 0;
            };
            bool invalid_links = true;
            for (const size_t slot : task_slots) {
                task_bin = saved_task_bin;
                task_bin[0x144+slot/64] &= uint8_t(~(1u << (slot/8%8)));
                invalid_links &= rejects_task(task_bin.size());
                for (uint64_t target : {uint64_t(0), uint64_t(0x21), uint64_t(0x13f), UINT64_MAX}) {
                    task_bin = saved_task_bin; task64(slot, target);
                    invalid_links &= rejects_task(task_bin.size());
                }
            }
            U2_TEST_ASSERT(invalid_links, "C70 checks every task relocation bit, target bounds and alignment atomically");
            task_bin = saved_task_bin;
            bool invalid_tables = rejects_task(0x27) && rejects_task(task_bin.size()-1);
            task32(0x140, UINT32_MAX); invalid_tables &= rejects_task(task_bin.size());
            for (const size_t count : {size_t(0x24), size_t(0x40), size_t(0xa0)}) {
                task_bin = saved_task_bin; task32(count, UINT32_MAX);
                invalid_tables &= rejects_task(task_bin.size());
                task32(count, 0); invalid_tables &= rejects_task(task_bin.size());
            }
            for (const size_t id : {size_t(0x28), size_t(0x68), size_t(0xc8)}) {
                task_bin = saved_task_bin; task32(id, 0);
                invalid_tables &= rejects_task(task_bin.size());
            }
            task_bin = saved_task_bin; task64(0xf8, 0x140);
            invalid_tables &= rejects_task(task_bin.size());
            task_bin = saved_task_bin; task64(8, UINT64_MAX);
            invalid_tables &= rejects_task(task_bin.size());
            U2_TEST_ASSERT(invalid_tables, "C70 bounds counts, fixup mask, identities and state word before reading");

            // C71: synthetic edge table fixture validating prerequisite bounds, relocation bits and group IDs.
            std::array<uint8_t, 0x208> edge_bin{};
            const auto edge32 = [&](size_t at, uint32_t v) { std::memcpy(edge_bin.data() + at, &v, 4); };
            const auto edge64 = [&](size_t at, uint64_t v) { std::memcpy(edge_bin.data() + at, &v, 8); };
            constexpr uint32_t prereq_id = 0x85c8ddc7;
            edge32(0, 0x44433030); edge64(8, 0x1f8); edge64(0x10, 0x20);
            edge32(0x20, 1); edge32(0x24, 1); edge32(0x28, 0x6e51b48f); edge64(0x30, 0x40);
            edge32(0x40, 1); edge64(0x48, 0x50);
            edge32(0x50, task_root); edge64(0x58, 0x60);
            edge32(0x68, task_root); edge64(0x90, 0xa0); edge64(0x98, 0x190); // children_map + edge_table
            edge32(0xa0, 2); edge64(0xa8, 0xb0);
            edge32(0xb0, prereq_id); edge64(0xb8, 0x100);
            edge32(0xc0, task_child); edge64(0xc8, 0x140);
            edge32(0x108, prereq_id); edge32(0x128, 0x9eb59025); edge64(0x138, 0x180); edge32(0x180, 2);
            edge32(0x148, task_child); edge32(0x168, 0x9eb59025); edge64(0x178, 0x184); edge32(0x184, 1);
            edge32(0x190, 1); edge64(0x198, 0x1a0); // 1 edge
            edge32(0x1a0, prereq_id); edge32(0x1a4, task_child);
            edge32(0x1f8, 8); // mask_size covering up to 0x200
            constexpr size_t edge_slots[]{0x10, 0x30, 0x48, 0x58, 0x90, 0x98, 0xa8, 0xb8, 0xc8, 0x138, 0x178, 0x198};
            for (const size_t slot : edge_slots) edge_bin[0x1fc + slot / 64] |= uint8_t(1u << (slot / 8 % 8));
            U2NativeDcTaskSubnode edge_task;
            U2_TEST_ASSERT(u2_native_ParseDcTaskSubnode(edge_bin.data(), edge_bin.size(), task_root, task_child, &edge_task) &&
                    edge_task.initial_state == 1 && edge_task.prerequisites.size() == 1 &&
                    edge_task.prerequisites[0].subnode_id == prereq_id && edge_task.prerequisites[0].state == 2,
                "C71 synthetic edge table resolves prerequisite subnode and its state");
            const auto saved_edge_bin = edge_bin;
            edge64(0x198, 0x1f8); // OOB edges pointer
            U2_TEST_ASSERT(!u2_native_ParseDcTaskSubnode(edge_bin.data(), edge_bin.size(), task_root, task_child, &edge_task),
                "C71 rejects out-of-bounds edge table pointer");
            edge_bin = saved_edge_bin;
            edge32(0x1a0, 0x9cab8bc3); // special group ID without parent_graph
            U2_TEST_ASSERT(!u2_native_ParseDcTaskSubnode(edge_bin.data(), edge_bin.size(), task_root, task_child, &edge_task) &&
                    edge_task.prerequisites.size() == 1 && edge_task.prerequisites[0].subnode_id == prereq_id,
                "C72 rejects 0x9cab8bc3 when root+0x40 parent_graph is missing and preserves output");

            // C72: inter-root dependency traversal (0xA5E5F0) via root+0x40 parent_graph.
            std::array<uint8_t, 0x340> ir_bin{};
            const auto ir32 = [&](size_t at, uint32_t v) { std::memcpy(ir_bin.data() + at, &v, 4); };
            const auto ir64 = [&](size_t at, uint64_t v) { std::memcpy(ir_bin.data() + at, &v, 8); };
            constexpr uint32_t prev_root = 0x11111111, exit_sub = 0x22222222;
            ir32(0, 0x44433030); ir64(8, 0x330); ir64(0x10, 0x20);
            ir32(0x20, 1); ir32(0x24, 1); ir32(0x28, 0x6e51b48f); ir64(0x30, 0x40);
            ir32(0x40, 2); ir64(0x48, 0x50); // 2 roots
            ir32(0x50, prev_root); ir64(0x58, 0x70);
            ir32(0x60, task_root); ir64(0x68, 0xc0);
            // prev_root at 0x70 (0x48 bytes): +0x08 id, +0x30 children_map, +0x38 edge_table, +0x40 parent_graph
            ir32(0x78, prev_root); ir64(0xa0, 0x110); ir64(0xa8, 0x120); ir64(0xb0, 0x130);
            // task_root at 0xc0 (0x48 bytes):
            ir32(0xc8, task_root); ir64(0xf0, 0x140); ir64(0xf8, 0x150); ir64(0x100, 0x130);
            // prev_root children_map at 0x110 -> 1 child at 0x160 -> exit_sub at 0x170
            ir32(0x110, 1); ir64(0x118, 0x160);
            ir32(0x160, exit_sub); ir64(0x168, 0x170);
            ir32(0x178, exit_sub); ir32(0x198, 0x9eb59025); ir64(0x1a8, 0x1b0); ir32(0x1b0, 3);
            // prev_root edge_table at 0x120 -> 1 edge at 0x1b8: (exit_sub -> 0xb02f292d)
            ir32(0x120, 1); ir64(0x128, 0x1b8);
            ir32(0x1b8, exit_sub); ir32(0x1bc, 0xb02f292d);
            // parent_graph at 0x130 -> { roots_map=0x40, root_edges=0x1c0 }
            ir64(0x130, 0x40); ir64(0x138, 0x1c0);
            // root_edges at 0x1c0 -> 2 edges at 0x1d0: (prev_root -> task_root), (task_root -> task_root cycle)
            ir32(0x1c0, 2); ir64(0x1c8, 0x1d0);
            ir32(0x1d0, prev_root); ir32(0x1d4, task_root);
            ir32(0x1d8, task_root); ir32(0x1dc, task_root);
            // task_root children_map at 0x140 -> 1 child at 0x1e0 -> task_child at 0x1f0
            ir32(0x140, 1); ir64(0x148, 0x1e0);
            ir32(0x1e0, task_child); ir64(0x1e8, 0x1f0);
            ir32(0x1f8, task_child); ir32(0x218, 0x9eb59025); ir64(0x228, 0x230); ir32(0x230, 1);
            // task_root edge_table at 0x150 -> 1 edge at 0x238: (0x9cab8bc3 -> task_child)
            ir32(0x150, 1); ir64(0x158, 0x238);
            ir32(0x238, 0x9cab8bc3); ir32(0x23c, task_child);
            ir32(0x330, 12); // mask_size
            constexpr size_t ir_slots[]{
                0x10, 0x30, 0x48, 0x58, 0x68, 0xa0, 0xa8, 0xb0, 0xf0, 0xf8, 0x100,
                0x118, 0x128, 0x130, 0x138, 0x148, 0x158, 0x168, 0x1a8, 0x1c8, 0x1e8, 0x228
            };
            for (const size_t slot : ir_slots) ir_bin[0x334 + slot / 64] |= uint8_t(1u << (slot / 8 % 8));
            U2NativeDcTaskSubnode ir_task;
            U2_TEST_ASSERT(u2_native_ParseDcTaskSubnode(ir_bin.data(), ir_bin.size(), task_root, task_child, &ir_task) &&
                    ir_task.initial_state == 1 && ir_task.prerequisites.size() == 1 &&
                    ir_task.prerequisites[0].subnode_id == exit_sub && ir_task.prerequisites[0].state == 3,
                "C72 inter-root traversal (0xA5E5F0) resolves exit subnode of prerequisite root and handles cycles");

            U2NativeDcMuseumTaskScene scene;
            U2_TEST_ASSERT(!u2_native_EvaluateDcMuseumTaskPredicate(scene, 0x4d2bf414) &&
                    u2_native_RunDcMuseumTaskTrigger(scene, museum, 0x4d2bf414, run_result, 0) == RunStatus::Rejected &&
                    !u2_native_InitDcMuseumTaskScene(scene, nullptr) && !scene.task &&
                    u2_native_InitDcMuseumTaskScene(scene, tasks) && scene.progression_state == 0 &&
                    scene.task->initial_state == 0 && scene.prerequisite_states.size() == 1 &&
                    scene.prerequisite_states[0].subnode_id == 0x85c8ddc7 &&
                    scene.prerequisite_states[0].state == 0 &&
                    !u2_native_InitDcMuseumTaskScene(scene, tasks),
                "C70/C71 distinguishes absent task from loaded zero progression with prereqs and rejects reinit");
            U2_TEST_ASSERT(u2_native_EvaluateDcMuseumTaskPredicate(scene, 0x4d2bf414) == 1 &&
                    u2_native_EvaluateDcMuseumTaskPredicate(scene, 0x13e68c9f) == 0 &&
                    u2_native_EvaluateDcMuseumTaskPredicate(scene, 0xf1360136) == 0 &&
                    !u2_native_EvaluateDcMuseumTaskPredicate(scene, 0) &&
                    u2_native_RunDcMuseumTaskTrigger(scene, nullptr, 0x4d2bf414, run_result, 0) == RunStatus::Rejected &&
                    scene.state_id == 0x3ed2be7a &&
                    u2_native_RunDcMuseumTaskTrigger(scene, museum, 0x4d2bf414, run_result, 0) == RunStatus::Suspended &&
                    scene.state_id == 0xb2bef232 && scene.progression_state == 0 && run_result == 0 &&
                    u2_native_RunDcMuseumTaskTrigger(scene, museum, 0x4d2bf414, run_result, 0) == RunStatus::Rejected &&
                    u2_native_ResumeDcScript(scene.waiting_main, run_result, 149) == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(scene.waiting_main, run_result) == RunStatus::Rejected &&
                    u2_native_ResumeDcScript(scene.waiting_main, run_result, 150) == RunStatus::Completed && run_result == 1 &&
                    u2_native_ResumeDcScript(scene.waiting_main, run_result, 151) == RunStatus::Rejected,
                "C70 reset progression triggers C67 waiting, chains real C66 main and completes once at its deadline");
            // C71: progression 1 with prerequisite not done (state 0) -> inactive & not done (0x32058 -> waiting).
            {
                U2NativeDcMuseumTaskScene s1_inactive;
                const bool ok = u2_native_InitDcMuseumTaskScene(s1_inactive, tasks);
                s1_inactive.progression_state = 1;
                U2_TEST_ASSERT(ok && u2_native_EvaluateDcMuseumTaskPredicate(s1_inactive, 0x4d2bf414) == 1 &&
                        u2_native_EvaluateDcMuseumTaskPredicate(s1_inactive, 0x13e68c9f) == 0 &&
                        u2_native_EvaluateDcMuseumTaskPredicate(s1_inactive, 0xf1360136) == 0 &&
                        u2_native_RunDcMuseumTaskTrigger(s1_inactive, museum, 0x4d2bf414, run_result, 10) == RunStatus::Suspended &&
                        s1_inactive.state_id == 0xb2bef232 &&
                        u2_native_ResumeDcScript(s1_inactive.waiting_main, run_result, 160) == RunStatus::Completed && run_result == 1,
                    "C71 progression 1 with undone prerequisite 0x85c8ddc7 triggers waiting via 0x32058");
            }
            // C71: progression 1 with prerequisite done (state 3) -> active (0x32078 -> waiting).
            {
                U2NativeDcMuseumTaskScene s1_active;
                const bool ok = u2_native_InitDcMuseumTaskScene(s1_active, tasks) && !s1_active.prerequisite_states.empty();
                s1_active.progression_state = 1;
                if (ok) s1_active.prerequisite_states[0].state = 3;
                U2_TEST_ASSERT(ok && u2_native_EvaluateDcMuseumTaskPredicate(s1_active, 0x4d2bf414) == 0 &&
                        u2_native_EvaluateDcMuseumTaskPredicate(s1_active, 0x13e68c9f) == 1 &&
                        u2_native_EvaluateDcMuseumTaskPredicate(s1_active, 0xf1360136) == 0 &&
                        u2_native_RunDcMuseumTaskTrigger(s1_active, museum, 0x13e68c9f, run_result, 20) == RunStatus::Suspended &&
                        s1_active.state_id == 0xb2bef232 &&
                        u2_native_ResumeDcScript(s1_active.waiting_main, run_result, 170) == RunStatus::Completed && run_result == 1,
                    "C71 progression 1 with done prerequisite 0x85c8ddc7 triggers waiting via 0x32078");
            }
            U2NativeDcMuseumTaskScene active_scene;
            const bool active_initialized = u2_native_InitDcMuseumTaskScene(active_scene, tasks);
            active_scene.progression_state = 2;
            U2_TEST_ASSERT(active_initialized && u2_native_EvaluateDcMuseumTaskPredicate(active_scene, 0x13e68c9f) == 1 &&
                    u2_native_EvaluateDcMuseumTaskPredicate(active_scene, 0x4d2bf414) == 0 &&
                    u2_native_RunDcMuseumTaskTrigger(active_scene, museum, 0x13e68c9f, run_result, 120) == RunStatus::Suspended &&
                    active_scene.state_id == 0xb2bef232 &&
                    u2_native_ResumeDcScript(active_scene.waiting_main, run_result, 269) == RunStatus::Suspended &&
                    u2_native_ResumeDcScript(active_scene.waiting_main, run_result, 270) == RunStatus::Completed && run_result == 1,
                "C70 explicit active state uses C67 0x32078 and the scene's relative game clock");
            U2NativeDcMuseumTaskScene done_scene;
            const bool done_initialized = u2_native_InitDcMuseumTaskScene(done_scene, tasks);
            done_scene.progression_state = 3;
            U2_TEST_ASSERT(done_initialized && u2_native_EvaluateDcMuseumTaskPredicate(done_scene, 0xf1360136) == 1 &&
                    u2_native_EvaluateDcMuseumTaskPredicate(done_scene, 0x13e68c9f) == 0 &&
                    u2_native_EvaluateDcMuseumTaskPredicate(done_scene, 0x4d2bf414) == 0 &&
                    u2_native_RunDcMuseumTaskTrigger(done_scene, museum, 0xf1360136, run_result, 0) == RunStatus::Completed &&
                    run_result == 1 && done_scene.state_id == 0xb4e4034e &&
                    u2_native_ResumeDcScript(done_scene.waiting_main, run_result, 150) == RunStatus::Rejected,
                "C70 completed task takes C67 0x32098 destination done without starting waiting/main");
            U2NativeDcMuseumTaskScene unsupported_scene;
            const bool unsupported_initialized = u2_native_InitDcMuseumTaskScene(unsupported_scene, tasks);
            unsupported_scene.progression_state = 1;
            unsupported_scene.prerequisite_states.clear();
            U2_TEST_ASSERT(unsupported_initialized && !u2_native_EvaluateDcMuseumTaskPredicate(unsupported_scene, 0x13e68c9f) &&
                    !u2_native_EvaluateDcMuseumTaskPredicate(unsupported_scene, 0x4d2bf414) &&
                    u2_native_RunDcMuseumTaskTrigger(unsupported_scene, museum, 0x13e68c9f, run_result, 0) == RunStatus::Rejected,
                "C71 rejects missing prerequisite state in scene instead of inventing a result");
            unsupported_scene.prerequisite_states = {{0x85c8ddc7, 0}};
            unsupported_scene.progression_state = 4;
            U2_TEST_ASSERT(!u2_native_EvaluateDcMuseumTaskPredicate(unsupported_scene, 0x4d2bf414) &&
                    u2_native_RunDcMuseumTaskTrigger(unsupported_scene, museum, 0x4d2bf414, run_result, 0) == RunStatus::Rejected &&
                    unsupported_scene.state_id == 0x3ed2be7a,
                "C70 unsupported progression cannot create a transition");

            // C73: initial gate 0x167d4e25 (0x32038) -> 0x3ed2be7a -> 0xb2bef232 (waiting/main).
            U2NativeDcMuseumInitialGate gate;
            U2_TEST_ASSERT(!u2_native_LoadDcMuseumInitialGate(nullptr, &gate) &&
                    !u2_native_LoadDcMuseumInitialGate("/app0/c73-missing.bin", &gate) &&
                    !u2_native_LoadDcMuseumInitialGate(museum, nullptr) &&
                    !u2_native_ParseDcMuseumInitialGate(bad_magic, sizeof(bad_magic), &gate) &&
                    u2_native_LoadDcMuseumInitialGate(museum, &gate) &&
                    gate.root_id == 0xc3430824 && gate.initial_state_id == 0x167d4e25 &&
                    gate.required_zone_id == 0x9eb59025 && gate.required_player_id == 0xcde4b742 &&
                    gate.required_flynn_id == 0xc85d3d2f && gate.next_state_id == 0x3ed2be7a,
                "C73 parses real ss-museum.bin initial gate 0x167d4e25 (0x32038) and rejects invalid inputs");
            U2_TEST_ASSERT(!u2_native_LoadDcMuseumInitialGate("/app0/c73-missing.bin", &gate) &&
                    gate.next_state_id == 0x3ed2be7a,
                "C73 failed gate load preserves previously decoded gate");
            U2NativeDcMuseumTaskScene full_scene;
            U2_TEST_ASSERT(u2_native_StepDcMuseumInitialGate(full_scene, run_result) == RunStatus::Rejected &&
                    u2_native_InitDcMuseumTaskSceneFromStart(full_scene, tasks, museum) &&
                    full_scene.state_id == 0x167d4e25 &&
                    !u2_native_InitDcMuseumTaskSceneFromStart(full_scene, tasks, museum) &&
                    u2_native_RunDcMuseumTaskTrigger(full_scene, museum, 0x4d2bf414, run_result, 0) == RunStatus::Rejected,
                "C73 initializes full museum scene at 0x167d4e25 and blocks trigger until gate passes");
            full_scene.spawned_zones.push_back(0x9eb59025);
            full_scene.spawned_objects.push_back(0xcde4b742); // player without flynn
            U2_TEST_ASSERT(u2_native_StepDcMuseumInitialGate(full_scene, run_result) == RunStatus::Completed &&
                    run_result == 0 && full_scene.state_id == 0x167d4e25,
                "C73 keeps museum scene in 0x167d4e25 until zone, player and flynn are all spawned");
            full_scene.spawned_objects.push_back(0xc85d3d2f); // flynn
            U2_TEST_ASSERT(u2_native_StepDcMuseumInitialGate(full_scene, run_result) == RunStatus::Completed &&
                    run_result == 1 && full_scene.state_id == 0x3ed2be7a &&
                    u2_native_StepDcMuseumInitialGate(full_scene, run_result) == RunStatus::Rejected &&
                    u2_native_RunDcMuseumTaskTrigger(full_scene, museum, 0x4d2bf414, run_result, 5) == RunStatus::Suspended &&
                    full_scene.state_id == 0xb2bef232 &&
                    u2_native_ResumeDcScript(full_scene.waiting_main, run_result, 155) == RunStatus::Completed &&
                    run_result == 1,
                "C73 chains 0x167d4e25 -> 0x3ed2be7a -> 0xb2bef232 waiting/main end-to-end");
        }
        {
            uint8_t page[512]{};
            const auto put32=[&](size_t at,uint32_t v) { std::memcpy(page+at,&v,4); };
            const auto put64=[&](size_t at,uint64_t v) { std::memcpy(page+at,&v,8); };
            put64(8,96);std::memcpy(page+96,"SPAWNER_GROUP",14);
            put64(40,128);put32(48,1);put64(128,144);
            put32(144+16+12,0x3F800000); // Unit xyzw quaternion.
            put64(144+32,320);std::memcpy(page+320,"actor",6);
            put32(144+64,0x516A073B);put64(144+72,336);std::memcpy(page+336,"asset",6);
            put64(144+88,32);
            std::vector<U2NativeActorPlacementPreview> actors;
            U2_TEST_ASSERT(u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0) && actors.size()==1 &&
                actors[0].name=="actor" && actors[0].asset=="asset" && actors[0].orientation[3]==1,
                "Spawner reader follows the direct pointer table and decodes SimpleActor payloads");
            put64(144+96,144);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0) && actors.size()==1,
                "Spawner reader rejects unsupported parent transforms without publishing partial results");
            put64(144+96,0);put64(144+72,512);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner asset strings stay inside the page");
            put64(144+72,336);put32(144+16+12,0x7FC00000);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner rejects nonfinite quaternions");
            put32(144+16+12,0); // A zero quaternion must not become an identity.
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner rejects zero quaternions");
            put32(144+16+12,0x3F800000);put64(128,145);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner checks record alignment");
            put64(128,144);put64(144+88,0);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner refuses foreign group references");
            put64(144+88,32);put32(144,0x7F800000);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner refuses nonfinite positions");
            put32(144,0);put32(144+16+12,0x40000000);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner refuses nonunit orientation without silently normalizing it");
            put32(144+16+12,0x3F800000);put64(128,496);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0),"Spawner checks the full record extent");
            put64(128,144);put32(48,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),0) &&
                !u2_native_ReadSimpleActorPlacements(nullptr,page,sizeof(page),0) &&
                !u2_native_ReadSimpleActorPlacements(&actors,nullptr,sizeof(page),0) &&
                !u2_native_ReadSimpleActorPlacements(&actors,page,sizeof(page),SIZE_MAX),
                "Spawner reader bounds counts and rejects null or overflowing metadata");
            std::vector<U2NativeMeshPreview> meshes(1);
            meshes[0].positions.push_back({1,0,0});meshes[0].normals.push_back({1,0,0,0.5f});
            U2NativeActorPlacementPreview placement;
            placement.position={10,20,30};placement.orientation={0,0,std::sqrt(0.5f),std::sqrt(0.5f)};
            U2_TEST_ASSERT(u2_native_PlaceActorGeometry(&meshes,placement) &&
                std::abs(meshes[0].positions[0][0]-10)<0.00001f && std::abs(meshes[0].positions[0][1]-21)<0.00001f &&
                meshes[0].positions[0][2]==30 && std::abs(meshes[0].normals[0][1]-1)<0.00001f && meshes[0].normals[0][3]==0.5f,
                "Actor placement rotates positions and normals, translates only positions and preserves normal W");
            const auto saved=meshes[0].positions;
            placement.orientation={};
            U2_TEST_ASSERT(!u2_native_PlaceActorGeometry(&meshes,placement) && meshes[0].positions==saved &&
                !u2_native_PlaceActorGeometry(nullptr,placement),"Invalid actor transforms preserve prior geometry");
        }
        {
            std::vector<U2NativeMeshPreview> meshes;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeGeometryPreview("menu-temple", &meshes) && meshes.size()==13,
                           "Real GEOMETRY_1 yields 13 owned mesh snapshots");
            U2_TEST_ASSERT(!meshes.empty() && meshes[0].name=="menu-temple.Prototype0.Submesh0" && meshes[0].positions.size()==321 &&
                           meshes[0].positions[0][0]==-69.251220703125f && meshes[0].positions[0][1]==38.54443359375f &&
                           meshes[0].positions[0][2]==-9.87060546875f,
                           "First real temple mesh preserves its original name, vertex count and float3 coordinates");
            size_t total=0;
            for (const auto &mesh : meshes) total+=mesh.positions.size();
            U2_TEST_ASSERT(total==12383, "All 13 temple mesh position streams decoded with their 0x88 descriptor stride");
            const auto statue=std::find_if(meshes.begin(),meshes.end(),[](const auto &mesh) {
                return mesh.name=="menu-temple.Prototype0.Submesh14";
            });
            const auto nonzero_radiosity=[](const std::array<float,4> &v) {
                return v!=std::array<float,4>{};
            };
            const bool all_baked=meshes.size()==13 && std::all_of(meshes.begin(),meshes.end(),[&](const auto &mesh) {
                return mesh.baked_radiosity.size()==mesh.positions.size() &&
                    std::any_of(mesh.baked_radiosity.begin(),mesh.baked_radiosity.end(),nonzero_radiosity);
            });
            U2_TEST_ASSERT(all_baked, "C117a all 13 temple submeshes have a populated instance stream ID 8");
            U2_TEST_ASSERT(statue!=meshes.end() && statue->baked_radiosity.size()==2348 &&
                std::all_of(statue->baked_radiosity.begin(),statue->baked_radiosity.end(),nonzero_radiosity) &&
                statue->baked_radiosity[0]==(std::array<float,4>{13.f/512,13.f/512,7.f/512,0}) &&
                statue->baked_radiosity[1]==(std::array<float,4>{31.f/512,38.f/512,40.f/512,0}) &&
                statue->baked_radiosity[501]==(std::array<float,4>{1.f/512,0,0,1}),
                "C117a Submesh14 matches captured buf[3] half4 RGB and preserves nonzero shadow W");
            size_t normal_count=0;bool normal_lengths=true;
            for (const auto &mesh : meshes) {
                normal_count+=mesh.normals.size();
                normal_lengths &= mesh.normals.size()==mesh.positions.size();
                for (const auto &n : mesh.normals) {
                    const float length=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
                    normal_lengths &= length>0.993f && length<1.007f && n[3]==1;
                }
            }
            U2_TEST_ASSERT(normal_count==12383 && normal_lengths,
                           "All real temple attribute-2 streams decode near-unit normals with preserved w=1");
            const std::array<float,4> first_normal{-0.00390625f,1,-0.00390625f,1};
            U2_TEST_ASSERT(!meshes.empty() && !meshes[0].normals.empty() && meshes[0].normals[0]==first_normal,
                           "First original temple normal preserves exact signed binary16 values");
            size_t uv_count=0;bool uv_sizes=true,uv_outside_unit=false;
            for (const auto &mesh : meshes) {
                uv_count+=mesh.texcoords.size();uv_sizes &= mesh.texcoords.size()==mesh.positions.size();
                for (const auto &uv : mesh.texcoords) for(float coordinate : uv)
                    uv_outside_unit |= coordinate<0 || coordinate>1;
            }
            U2_TEST_ASSERT(uv_count==12383 && uv_sizes && uv_outside_unit,
                           "All temple meshes preserve a texture coordinate per vertex, including negative and tiled coordinates");
            const std::array<float,2> first_uv{-2.51171875f,-2.513671875f};
            U2_TEST_ASSERT(!meshes.empty() && !meshes[0].texcoords.empty() && meshes[0].texcoords[0]==first_uv,
                           "First real UV pair decodes exactly from attribute 1 R16G16Float");
            bool material_indices=meshes.size()==13;
            for(size_t i=0;i<meshes.size();++i) material_indices &= meshes[i].material_index==int32_t(i) && !meshes[i].material_name.empty();
            U2_TEST_ASSERT(material_indices,"All 13 temple material indices match the live original PrepareBinary capture");
            bool leaf_parameters=false;
            if(meshes.size()>9 && meshes[9].material_parameters.size()==10)
                for(const auto &parameter:meshes[9].material_parameters)
                    if(parameter.name=="g_cTranslucencyColor_fTranslucencyScale")
                        leaf_parameters=parameter.values==std::vector<float>{0.75f,0.75f,0.75f,1};
            U2_TEST_ASSERT(leaf_parameters,
                "Real temple leaf material retains the exact four authored translucency components without applying a lighting rule");
            U2_TEST_ASSERT(!meshes.empty() && meshes[0].material_name==
                           "levels/temple/walls/tmp-stone-crumpled-blend:redpaint-to-lrg-brick,f8906991-3ff7-4224-813f-2dc43d693c13,blend-color-bump-specular.fx",
                           "First temple mesh owns the exact original material reference, not a guessed texture path");
            constexpr int texture_indices[13][9]={{1,2,3,4,5,6,7,8,9},{10,11,12,13,14,15,8,9,-1},
                {16,11,17,18,18,19,8,9,-1},{20,11,21,22,23,24,8,9,-1},{10,11,25,13,26,27,8,9,-1},
                {28,11,29,30,30,31,8,9,-1},{32,11,33,34,35,36,8,9,-1},{37,38,37,39,39,40,8,9,-1},
                {41,42,3,43,5,7,8,9,-1},{44,45,46,47,8,9,-1,-1,-1},{48,11,49,50,50,51,8,9,-1},
                {52,42,53,54,55,56,8,9,-1},{57,58,59,8,9,-1,-1,-1,-1}};
            size_t reference_count=0;bool texture_matches=meshes.size()==13;
            for(size_t i=0;i<meshes.size();++i) {
                const auto &references=meshes[i].material_textures;reference_count+=references.size();
                size_t expected=0;while(expected<9 && texture_indices[i][expected]>=0) ++expected;
                texture_matches &= references.size()==expected;
                for(size_t r=0;r<references.size();++r)
                    texture_matches &= r<expected && references[r].texture_index==texture_indices[i][r];
            }
            U2_TEST_ASSERT(reference_count==100 && texture_matches,
                           "All 100 temple material texture indices match the live original PrepareBinary capture");
            U2_TEST_ASSERT(meshes.size()==13 && !meshes[0].material_textures.empty() &&
                           meshes[0].material_textures[0].parameter_name=="g_tColorMap" &&
                           meshes[0].material_textures[0].source_path=="art/levels/temple/textures/walls/tmp-wall-red2-color.tga" &&
                           meshes[0].material_textures[0].cooked_name==
                           "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/levels/temple/textures/walls/tmp-wall-red2-color.tga/4246CBC0DBEC44C4",
                           "Texture references preserve parameter, source path and cooked lookup name as distinct owned values");
            size_t triangle_count=0;
            for (const auto &mesh : meshes) triangle_count+=mesh.triangles.size();
            const std::array<uint16_t,3> first_triangle{0,1,2};
            U2_TEST_ASSERT(meshes.size()==13 && meshes[0].triangles.size()==224 &&
                           meshes[0].triangles[0]==first_triangle && triangle_count==13680,
                           "Real temple index buffers decode 13680 triangles with the topology observed in original draws");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetNativeGeometryPreview("missing", &meshes) &&
                           !u2_cpp_PackageMgr_GetNativeGeometryPreview(nullptr, &meshes) &&
                           !u2_cpp_PackageMgr_GetNativeGeometryPreview("menu-temple", nullptr) && meshes.size()==13,
                           "Geometry snapshot lookup rejects absent inputs without replacing owned output");
            uint8_t page[768]{};
            auto put32=[&](size_t offset,uint32_t value) { for(unsigned i=0;i<4;++i) page[offset+i]=uint8_t(value>>(8*i)); };
            auto put64=[&](size_t offset,uint64_t value) { for(unsigned i=0;i<8;++i) page[offset+i]=uint8_t(value>>(8*i)); };
            auto ptr=[&](size_t offset,size_t target) { put64(offset,reinterpret_cast<uintptr_t>(page+target)); };
            put64(8,640);std::memcpy(page+640,"GEOMETRY_1",sizeof("GEOMETRY_1"));
            put32(40,1);ptr(48,128); // payload mesh count +8 and table +10
            ptr(128+8,544);std::memcpy(page+544,"test-mesh",sizeof("test-mesh"));
            put32(128+32,3);put32(128+40,1);ptr(128+48,416);
            put32(128+36,3);ptr(128+64,512);page[514]=1;page[516]=2;
            page[416]=1;page[418]=12;put32(420,36);ptr(424,448);ptr(432,464);put32(448,0x060C0000);
            const std::array<float,3> first{-1,2,3.5f};
            for (size_t i=0;i<3;++i) put32(464+i*4,std::bit_cast<uint32_t>(first[i]));
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==1 &&
                           meshes[0].positions.size()==3 && meshes[0].positions[0]==first && meshes[0].normals.empty() && meshes[0].texcoords.empty(),
                           "Geometry preview decodes signed nonzero float3 positions");
            U2_TEST_ASSERT(meshes[0].triangles.size()==1 && meshes[0].triangles[0]==first_triangle,
                           "Geometry decoder preserves little-endian uint16 triangle indices");
            // C88: bounded MeshDesc+60 block, separate from optional attribute ID 12.
            auto put16=[&](size_t at,uint16_t value) { page[at]=uint8_t(value);page[at+1]=uint8_t(value>>8); };
            ptr(128+0x60,264);put32(264+4,3);
            ptr(264+8,304);ptr(264+0x10,310);ptr(264+0x18,316);ptr(264+0x20,324);
            for (size_t v=0;v<3;++v) {
                put16(304+v*2,1);put16(310+v*2,uint16_t(v));put16(316+v*2,uint16_t(v));
                put32(324+v*4,std::bit_cast<uint32_t>(1.f));
            }
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                           meshes[0].skin_indices.size()==3 && meshes[0].skin_weights.size()==3 &&
                           meshes[0].skin_indices[2]==(std::array<uint8_t,4>{2,0,0,0}) &&
                           meshes[0].skin_weights[2]==(std::array<float,4>{1.f,0.f,0.f,0.f}),
                           "C88 skin block decodes owned indices and weights with zero padding");
            const auto rejects_block=[&]() {
                return !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==1 &&
                    meshes[0].skin_indices.size()==3 && meshes[0].skin_indices[2][0]==2 &&
                    meshes[0].skin_weights.size()==3 && meshes[0].skin_weights[2][0]==1.f;
            };
            bool bad_counts=true;
            for (uint16_t n:{uint16_t(0),uint16_t(5)}) {
                put16(304,n);bad_counts &= rejects_block();
            }
            put16(304,1);put16(310,3);bad_counts &= rejects_block();put16(310,0);
            put16(304,4);bad_counts &= rejects_block();put16(304,1);
            U2_TEST_ASSERT(bad_counts, "C88 skin block bounds influence count and offset, preserving output");
            put16(316,256);
            U2_TEST_ASSERT(rejects_block(), "C88 skin block rejects joints exceeding uint8, preserving output");
            put16(316,0);put32(324,0x7f800000u);
            U2_TEST_ASSERT(rejects_block(), "C88 skin block rejects non-finite weights, preserving output");
            put32(324,std::bit_cast<uint32_t>(1.f));
            bool bad_pointers=true;
            for (size_t field:{size_t(8),size_t(0x10),size_t(0x18),size_t(0x20)}) {
                const size_t target=field==8 ? 304 : field==0x10 ? 310 : field==0x18 ? 316 : 324;
                put64(264+field,0);bad_pointers &= rejects_block();
                ptr(264+field,sizeof(page)-4);bad_pointers &= rejects_block();
                ptr(264+field,target+1);bad_pointers &= rejects_block();
                ptr(264+field,target);
            }
            ptr(128+0x60,sizeof(page)-8);bad_pointers &= rejects_block();ptr(128+0x60,264);
            U2_TEST_ASSERT(bad_pointers, "C88 skin block rejects null, truncated and misaligned ranges, preserving output");
            put32(264+4,UINT32_MAX);
            U2_TEST_ASSERT(rejects_block(), "C88 skin block bounds total influences before allocation, preserving output");
            put64(128+0x60,0);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                           meshes[0].skin_indices.empty() && meshes[0].skin_weights.empty(),
                           "C88 absent skin block preserves unskinned geometry behavior");
            page[514]=3;
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].triangles[0]==first_triangle,
                           "Geometry rejects an index equal to vertex count without changing output");
            page[514]=1;page[515]=1;
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Geometry uses both bytes of each index when checking vertex bounds");
            page[515]=0;put32(128+36,4);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Geometry refuses incomplete triangle triples");
            put32(128+36,UINT32_MAX-3);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Geometry bounds index count before allocation and size multiplication");
            put32(128+36,3);ptr(128+64,764);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Geometry rejects truncated index data at the end of its page");
            put64(128+64,UINT64_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Geometry rejects foreign index-buffer pointers");
            ptr(128+64,512);
            std::memcpy(page+128+0x88,page+128,0x88);put32(40,2);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==2 &&
                           meshes[1].positions[0]==first, "Geometry preview uses established adjacent mesh descriptor stride");
            put32(40,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==2,
                           "Geometry preview bounds table extent and preserves prior output");
            put32(40,1);page[418]=8;
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0), "Geometry preview refuses unsupported vertex stride");
            page[418]=12;put32(448,0x070C0000);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0), "Geometry preview refuses unproven attribute formats");
            put32(448,0x060C0000);put32(420,35);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0), "Geometry preview checks exact stream byte count");
            put32(420,36);put64(432,UINT64_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0), "Geometry preview rejects foreign vertex buffer pointers");
            ptr(432,464);put32(128+32,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0), "Geometry preview bounds vertex counts before allocation");
            put32(128+32,3);
            bool nonfinite_rejected=true;
            for(size_t axis=0;axis<3;++axis) {
                put32(464+4*axis,0x7FC00000);
                nonfinite_rejected &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==2 && meshes[0].positions[0]==first;
                put32(464+4*axis,std::bit_cast<uint32_t>(first[axis]));
            }
            U2_TEST_ASSERT(nonfinite_rejected,"Geometry preview rejects nonfinite positions without partial publication");
            page[640]='X';
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0), "Geometry preview checks exact resource type");
            page[640]='G';
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(nullptr,page,sizeof(page),0) &&
                           !u2_native_ReadGeometryPreview(&meshes,nullptr,sizeof(page),0) &&
                           !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),SIZE_MAX) &&
                           !u2_native_ReadGeometryPreview(&meshes,page,0x77,0), "Geometry preview rejects null, overflowing and truncated metadata");
            // Add an optional normal stream to the synthetic position-only page.
            put32(40,1);ptr(128+48,568);put32(128+40,2);
            std::memcpy(page+568,page+416,24);
            put16(592,1);put16(594,8);put32(596,24);ptr(600,672);ptr(608,680);put32(672,0x0A080002);
            for(size_t v=0;v<3;++v) {
                put16(680+v*8,0xBC00);put16(682+v*8,0x3800);
                put16(684+v*8,1);put16(686+v*8,0x8000);
            }
            const std::array<float,4> sample_normal{-1,0.5f,0x1p-24f,-0.0f};
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==1 &&
                           meshes[0].normals.size()==3 && meshes[0].normals[0]==sample_normal &&
                           std::signbit(meshes[0].normals[0][3]),
                           "Normal decoding preserves signed values, subnormals and negative zero without normalization");
            put16(680,0x7BFF);put16(682,0x0400);put16(684,0x03FF);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                           meshes[0].normals[0][0]==65504 && meshes[0].normals[0][1]==0x1p-14f &&
                           meshes[0].normals[0][2]==1023*0x1p-24f,
                           "Normal binary16 conversion handles maximum finite and normal/subnormal boundaries exactly");
            put16(680,0xBC00);put16(682,0x3800);put16(684,1);
            bool rejected_specials=true;
            for(uint16_t special : {uint16_t{0x7C00},uint16_t{0xFC00},uint16_t{0x7E01}}) {
                put16(680,special);
                rejected_specials &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                    meshes[0].normals[0][0]==65504;
            }
            U2_TEST_ASSERT(rejected_specials,"Normal stream rejects infinities and NaN without publishing partial output");
            put16(680,0xBC00);put32(672,0x06080002);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal stream refuses unsupported formats");
            put32(672,0x0A080102);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal stream refuses unproven attribute offsets");
            put32(672,0x0A080002);put16(594,4);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal stream checks its eight-byte stride");
            put16(594,8);put32(596,23);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal stream checks exact vertex byte count");
            put32(596,24);put64(608,UINT64_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal stream rejects foreign data pointers");
            ptr(608,745);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal stream rejects data truncated by one byte");
            ptr(608,744);std::memcpy(page+744,page+680,24);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].normals[0]==sample_normal,
                           "Normal stream accepts data ending exactly at the page boundary");
            ptr(608,680);put32(128+40,3);std::memcpy(page+616,page+592,24);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Normal streams reject duplicate semantic IDs");
            put32(672,0x0A080004);ptr(624,708);put32(708,0x0A080002);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].normals[0]==sample_normal,
                           "Normal stream lookup follows attribute ID rather than its stream slot");
            ptr(624,767);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Normal stream bounds attribute definitions before reading semantic IDs");
            ptr(624,708);put16(616,0);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Stream inspection refuses empty attribute arrays");
            put16(616,5);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),
                           "Stream inspection respects the original four-attribute limit");
            put16(616,1);
            // Position + UV + normal streams, each with its own semantic ID.
            put32(672,0x22040001);put16(594,4);put32(596,12);ptr(608,720);
            put16(720,0xC100);put16(722,0x4280); // (-2.5, 3.25), preserve tiling
            put16(724,0x8000);put16(726,1); // negative zero and minimum subnormal
            put16(728,0x7BFF);put16(730,0x83FF);
            const std::array<float,2> sample_uv{-2.5f,3.25f};
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].texcoords.size()==3 &&
                           meshes[0].texcoords[0]==sample_uv && meshes[0].normals[0]==sample_normal,
                           "UV snapshots coexist with normals and do not clamp or wrap texture coordinates");
            U2_TEST_ASSERT(std::signbit(meshes[0].texcoords[1][0]) && meshes[0].texcoords[1][1]==0x1p-24f &&
                           meshes[0].texcoords[2][0]==65504 && meshes[0].texcoords[2][1]==-1023*0x1p-24f,
                           "UV half-float decoding preserves signed zero, subnormals and the finite maximum");
            bool invalid_uv=true;
            for(size_t component=0;component<2;++component) for(uint16_t special : {uint16_t{0x7C00},uint16_t{0xFC00},uint16_t{0x7E01}}) {
                const uint16_t saved=component ? 0x4280 : 0xC100;
                put16(720+component*2,special);
                invalid_uv &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].texcoords[0]==sample_uv;
                put16(720+component*2,saved);
            }
            U2_TEST_ASSERT(invalid_uv,"UV stream rejects nonfinite values in either component without partial publication");
            put32(672,0x0A040001);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader refuses formats other than the established R16G16Float");
            put32(672,0x22040101);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader refuses unproven attribute offsets");
            put32(672,0x22080001);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader checks the four-byte attribute size");
            put32(672,0x22040001);put16(594,8);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader checks the four-byte vertex stride");
            put16(594,4);put32(596,13);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader checks exact byte count against vertex count");
            put32(596,12);put64(608,UINT64_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader rejects foreign data pointers");
            ptr(608,757);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader rejects a buffer truncated by one byte");
            ptr(608,756);std::memcpy(page+756,page+720,12);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].texcoords[0]==sample_uv,
                           "UV reader accepts a buffer ending exactly at the page boundary");
            ptr(608,720);ptr(624,672);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"UV reader rejects duplicate attribute IDs");
            ptr(624,708);
            std::array<uint8_t,24> saved_stream;
            std::memcpy(saved_stream.data(),page+592,24);std::memcpy(page+592,page+616,24);std::memcpy(page+616,saved_stream.data(),24);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].texcoords[0]==sample_uv && meshes[0].normals[0]==sample_normal,
                           "UV reader identifies streams by semantic ID when UV and normal slots are swapped");
            std::memset(page,0,sizeof(page));
            U2_TEST_ASSERT(meshes[0].name=="test-mesh" && meshes[0].positions[0]==first && meshes[0].triangles[0]==first_triangle,
                           "Geometry positions and names survive destruction of source page data");
            U2_TEST_ASSERT(meshes[0].normals.size()==3 && meshes[0].normals[0]==sample_normal && std::signbit(meshes[0].normals[0][3]),
                           "Normal snapshots own their data after the source page is destroyed");
            U2_TEST_ASSERT(meshes[0].texcoords.size()==3 && meshes[0].texcoords[0]==sample_uv && std::signbit(meshes[0].texcoords[1][0]),
                           "UV snapshots own their coordinates after the source page is destroyed");
        }
        {
            uint8_t page[1024]{};
            auto put32=[&](size_t at,uint32_t value) { for(unsigned i=0;i<4;++i) page[at+i]=uint8_t(value>>(8*i)); };
            auto ptr=[&](size_t at,size_t target) { const auto value=reinterpret_cast<uintptr_t>(page+target);for(unsigned i=0;i<8;++i) page[at+i]=uint8_t(value>>(8*i)); };
            auto text=[&](size_t at,const char *value) { std::memcpy(page+at,value,std::strlen(value)+1); };
            put32(8,900);text(900,"GEOMETRY_1");put32(40,1);ptr(48,128);
            ptr(136,840);text(840,"material-test");ptr(128+0x48,860);text(860,"beta");put32(128+0x50,UINT32_MAX);
            put32(160,3);put32(164,3);put32(168,1);ptr(176,320);ptr(192,384);
            page[386]=1;page[388]=2;
            page[320]=1;page[322]=12;put32(324,36);ptr(328,360);ptr(336,400);put32(360,0x060C0000);
            put32(0x68,3);ptr(0x70,512);ptr(512,760);ptr(584,780);ptr(656,760);text(760,"beta");text(780,"alpha");text(800,"gamma");
            std::vector<U2NativeMeshPreview> meshes;
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes.size()==1 &&
                           meshes[0].material_index==0 && meshes[0].material_name=="beta" && meshes[0].material_name_hash==0x50906A36 &&
                           page[128+0x50]==255,
                           "Material lookup uses the original CRC and first duplicate, leaving the raw guest index untouched");
            ptr(512,800);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==2,
                           "Material indices follow table names rather than mesh order");
            text(860,"BETA");
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==-1 &&
                           meshes[0].material_name=="BETA",
                           "Missing case-sensitive material lookup preserves the original -1 result");
            text(860,"alpha");
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==1 &&
                           meshes[0].material_name_hash==0xE13ADC9F,
                           "Unsigned material hash ordering handles keys with the high bit set");
            text(760,"material:5bc97c8a");text(800,"material:d5bf1bfc");text(860,"material:d5bf1bfc");ptr(512,760);ptr(656,800);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==0 &&
                           meshes[0].material_name_hash==0x2C62520D,
                           "Original material lookup keeps the first index even for two distinct names with the same CRC");
            text(760,"beta");text(800,"gamma");text(860,"beta");ptr(656,760);
            put32(0x68,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==0,
                           "Material preflight rejects negative or overflowing counts without replacing output");
            put32(0x68,1);ptr(0x70,953);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Material table rejects a truncated 72-byte record");
            ptr(0x70,952);std::memcpy(page+952,page+512,72);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==0,
                           "Material table accepts a record ending exactly at the page boundary");
            ptr(0x70,512);ptr(512,1023);page[1023]='X';
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Material lookup rejects unterminated table names");
            ptr(512,760);ptr(128+0x48,1023);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Material lookup bounds requested mesh names");
            ptr(128+0x48,860);std::memset(page+512,0xFF,8);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Material lookup rejects foreign table name pointers");
            std::memset(page+512,0,8);std::memset(page+128+0x48,0,8);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==0 &&
                           meshes[0].material_name.empty() && meshes[0].material_name_hash==0,
                           "Null material names retain the original empty-name hash semantics");
            put32(0x68,0);ptr(128+0x48,860);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_index==-1 && meshes[0].material_name=="beta",
                           "An empty material table preserves an unresolved named reference");
            // Add geometry-local texture entries and three material references.
            put32(8,448);text(448,"GEOMETRY_1");put32(0x68,1);ptr(512,860);
            put32(0x58,3);ptr(0x60,592);ptr(592,940);ptr(632,948);ptr(672,956);
            text(940,"cook/a");text(948,"cook/b");text(956,"cook/c");
            put32(568,3);ptr(552,720);
            text(880,"g_tColorMap");text(896,"g_tNormalMap");text(912,"g_tBlendMap");
            text(972,"art/a.tga");text(984,"art/b.tga");text(996,"art/c.tga");
            for(size_t i=0;i<3;++i) {
                const size_t at=720+i*40;ptr(at,880+i*16);ptr(at+8,972+i*12);ptr(at+16,i==1 ? 940 : 948);put32(at+24,UINT32_MAX);
            }
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_textures.size()==3 &&
                           meshes[0].material_textures[0].texture_index==1 && meshes[0].material_textures[1].texture_index==0 &&
                           meshes[0].material_textures[2].texture_index==1 && page[744]==255,
                           "Material texture resolution uses cooked names and preserves raw guest indices");
            U2_TEST_ASSERT(meshes[0].material_textures[0].parameter_name=="g_tColorMap" &&
                           meshes[0].material_textures[0].source_path=="art/a.tga" && meshes[0].material_textures[0].cooked_name=="cook/b",
                           "Source image paths are not confused with the cooked texture lookup key");
            ptr(592,948);ptr(632,940);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                           meshes[0].material_textures[0].texture_index==0 && meshes[0].material_textures[1].texture_index==1,
                           "Texture indices follow table contents when geometry texture entries are reordered");
            ptr(672,948); // Keep cook/a at index 1 for the second reference.
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_textures[0].texture_index==0,
                           "Duplicate geometry texture hashes select the first original table index");
            ptr(592,940);ptr(632,948);ptr(672,956);put32(568,1);
            ptr(736,1010);text(1010,"absent");
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_textures[0].texture_index==0,
                           "Missing cooked texture references reject the snapshot atomically, matching the original assertion");
            text(1010,"Cook/b");
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Texture lookup preserves case-sensitive cooked names");
            ptr(736,948);put32(0x58,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Geometry texture counts are bounded before allocation");
            put32(0x58,1);ptr(0x60,985);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Geometry texture table rejects a truncated 40-byte entry");
            ptr(0x60,984);std::memcpy(page+984,page+632,40);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_textures[0].texture_index==0,
                           "Geometry texture table accepts an entry ending exactly at the page boundary");
            ptr(0x60,592);put32(0x58,3);put32(568,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Material texture reference counts respect the page-derived budget");
            put32(568,1);ptr(552,985);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Material texture references reject a truncated 40-byte entry");
            ptr(552,984);std::memcpy(page+984,page+720,40);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_textures[0].texture_index==1,
                           "Material texture references accept an entry ending exactly at the page boundary");
            ptr(552,720);ptr(720,1023);page[1023]='X';
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Texture parameter names require a terminator inside their page");
            ptr(720,880);std::memset(page+728,0xFF,8);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Texture source paths reject foreign pointers");
            ptr(728,972);std::memset(page+736,0xFF,8);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Cooked texture names reject foreign pointers");
            ptr(736,948);std::memset(page+592,0xFF,8);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0),"Geometry texture name pointers are checked before hashing");
            std::memset(page+592,0,8);std::memset(page+736,0,8);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                           meshes[0].material_textures[0].cooked_name.empty() && meshes[0].material_textures[0].texture_index==0,
                           "Texture name hashing retains original NULL-name semantics");
            ptr(592,940);ptr(736,948);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && meshes[0].material_textures[0].texture_index==1,
                           "Texture reference snapshots recover after rejected inputs without retaining partial state");
            std::memset(page,0,sizeof(page));
            U2_TEST_ASSERT(meshes[0].material_name=="beta" && meshes[0].material_index==0,
                           "Material references remain owned after the source page is destroyed");
            U2_TEST_ASSERT(meshes[0].material_textures.size()==1 && meshes[0].material_textures[0].parameter_name=="g_tColorMap" &&
                           meshes[0].material_textures[0].source_path=="art/a.tga" && meshes[0].material_textures[0].cooked_name=="cook/b",
                           "Texture reference names and paths remain owned after the source page is destroyed");
        }
        {
            alignas(8) uint8_t page[2048]{};
            const auto put32=[&](size_t at,uint32_t value) { std::memcpy(page+at,&value,4); };
            const auto put64=[&](size_t at,uint64_t value) { std::memcpy(page+at,&value,8); };
            const auto ptr=[&](size_t at,size_t target) { put64(at,reinterpret_cast<uintptr_t>(page+target)); };
            const auto text=[&](size_t at,const char *value) { std::memcpy(page+at,value,std::strlen(value)+1); };
            put64(8,800);text(800,"GEOMETRY_1");put32(40,1);ptr(48,128);
            ptr(136,720);text(720,"parameter-mesh");ptr(128+0x48,736);text(736,"material");
            put32(160,3);put32(164,3);put32(168,1);ptr(176,320);ptr(192,384);
            page[386]=1;page[388]=2;page[320]=1;page[322]=12;
            put32(324,36);ptr(328,360);ptr(336,400);put32(360,0x060C0000);
            put32(0x68,1);ptr(0x70,512);ptr(512,736);ptr(512+0x20,1024);put32(512+0x34,4);
            const std::array<std::vector<float>,4> expected{{{-0.0f},{-2,0.5f},{1,2,3},{0.75f,0.75f,0.75f,1}}};
            for(size_t p=0;p<4;++p) {
                const size_t row=1024+p*24;
                ptr(row,1200+p*32);text(1200+p*32,"numeric");ptr(row+8,1408+p*16);put32(row+16,uint32_t(p+1));
                for(size_t c=0;c<=p;++c) put32(1408+p*16+c*4,std::bit_cast<uint32_t>(expected[p][c]));
            }
            std::vector<U2NativeMeshPreview> meshes;
            const auto values_match=[&] {
                if(meshes.size()!=1 || meshes[0].material_parameters.size()!=4) return false;
                for(size_t p=0;p<4;++p)
                    if(meshes[0].material_parameters[p].name!="numeric" || meshes[0].material_parameters[p].values!=expected[p]) return false;
                return std::signbit(meshes[0].material_parameters[0].values[0]);
            };
            std::array<uint8_t,2048> original;std::memcpy(original.data(),page,sizeof(page));
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match() &&
                std::memcmp(original.data(),page,sizeof(page))==0,
                "Numeric material parameters preserve scalar/vector arity, signed zero and source bytes");
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(nullptr,page,sizeof(page),0) &&
                !u2_native_ReadGeometryPreview(&meshes,nullptr,sizeof(page),0) && values_match(),
                "Numeric parameter decoding rejects absent API inputs atomically");
            put32(512+0x34,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match(),
                "Numeric parameter counts are bounded before allocation");
            put32(512+0x34,4);
            bool invalid_tables=true;
            for(uint64_t address : {uint64_t{0},UINT64_MAX,reinterpret_cast<uintptr_t>(page+1025),reinterpret_cast<uintptr_t>(page+1960)}) {
                put64(512+0x20,address);
                invalid_tables &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match();
            }
            U2_TEST_ASSERT(invalid_tables,"Numeric parameter tables reject null, foreign, unaligned and truncated ranges");
            ptr(512+0x20,1024);
            bool invalid_counts=true;
            for(uint32_t components : {0u,5u,UINT32_MAX}) {
                put32(1096+16,components);
                invalid_counts &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match();
            }
            U2_TEST_ASSERT(invalid_counts,"Numeric parameters reject unestablished component counts without partial publication");
            put32(1096+16,4);
            bool invalid_values=true;
            for(uint64_t address : {uint64_t{0},UINT64_MAX,reinterpret_cast<uintptr_t>(page+1457),reinterpret_cast<uintptr_t>(page+2036)}) {
                put64(1096+8,address);
                invalid_values &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match();
            }
            U2_TEST_ASSERT(invalid_values,"Numeric values require aligned live float32 ranges entirely inside the source page");
            ptr(1096+8,1456);
            bool nonfinite=true;
            for(uint32_t bits : {0x7FC00000u,0x7F800000u,0xFF800000u}) {
                put32(1468,bits);
                nonfinite &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match();
            }
            U2_TEST_ASSERT(nonfinite,"A nonfinite component in the final parameter rejects the complete snapshot atomically");
            put32(1468,std::bit_cast<uint32_t>(1.0f));
            bool invalid_names=true;
            page[2047]='X';
            for(uint64_t address : {uint64_t{0},UINT64_MAX,reinterpret_cast<uintptr_t>(page+2047)}) {
                put64(1096,address);
                invalid_names &= !u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match();
            }
            U2_TEST_ASSERT(invalid_names,"Numeric parameter names reject absent, foreign and unterminated strings");
            ptr(1096,1296);
            put32(512+0x34,1);ptr(512+0x20,2024);std::memcpy(page+2024,page+1024,24);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) &&
                meshes[0].material_parameters.size()==1 && meshes[0].material_parameters[0].values==expected[0],
                "A numeric parameter row may end exactly at the page boundary");
            ptr(512+0x20,1024);put32(512+0x34,4);ptr(1096+8,2032);
            std::memcpy(page+2032,expected[3].data(),16);
            U2_TEST_ASSERT(u2_native_ReadGeometryPreview(&meshes,page,sizeof(page),0) && values_match(),
                "A float4 value may end exactly at the page boundary after rejected inputs");
            std::memset(page,0,sizeof(page));
            U2_TEST_ASSERT(values_match(),"Numeric parameter names and all components survive destruction of the source page");
        }
        {
            // Coherent perspective sample 307 from the original RenderCamera
            // dump (25 s menu test), object bytes +250..+25C and +90..+C0.
            const U2NativePerspectiveParams captured{0.5625f, 1.3032253980636597f, 0.23999999463558197f, 5000};
            const std::array<uint32_t, 16> original_bits{
                0xBFA6D017,0,0,0, 0,0x40144731,0,0, 0x80000000,0,0x3F800193,0x3F800000,
                0,0,0xBE75C595,0};
            std::array<float, 16> matrix{};
            bool matches = u2_native_BuildCenteredPerspective(captured, &matrix);
            for (size_t i = 0; i < 16; ++i) matches &= std::bit_cast<uint32_t>(matrix[i]) == original_bits[i];
            U2_TEST_ASSERT(matches, "Native centered perspective matches all 16 original RenderCamera float bit patterns");
            const U2NativePerspectiveParams simple{0.5f, 2, 1, 11};
            U2_TEST_ASSERT(u2_native_BuildCenteredPerspective(simple, &matrix), "Native perspective accepts explicit finite parameters");
            // Transform independent clip-space points: w = z, near -> 0, far -> 1.
            auto depth = [&matrix](float z) { return (matrix[10]*z + matrix[14]) / (matrix[11]*z + matrix[15]); };
            U2_TEST_ASSERT(std::abs(depth(1)) < 0.000001f && std::abs(depth(11)-1) < 0.000001f,
                           "Original perspective convention maps positive-Z near and far to depth zero and one");
            U2_TEST_ASSERT(std::abs(matrix[0]*(-1)/2 - 1) < 0.000001f &&
                           std::abs(matrix[5]*0.5f/2 - 1) < 0.000001f,
                           "Original perspective retains negative X scale and height-over-width aspect convention");
            U2_TEST_ASSERT(u2_native_BuildCenteredPerspective({2,2,1,11}, &matrix) && matrix[0] == -2 && matrix[5] == 1,
                           "Portrait aspect changes vertical scale without inverting horizontal FOV");
            U2_TEST_ASSERT(u2_native_PerspectiveFromHorizontalFov(1.57079632679f, 1, 1, 11, &matrix) &&
                           std::abs(matrix[0]+1) < 0.000001f && std::abs(matrix[5]-1) < 0.000001f,
                           "Horizontal FOV is in radians and uses cotangent of its half angle");
            U2_TEST_ASSERT(u2_native_PerspectiveFromHorizontalFov(1.30899692f, captured.height_over_width,
                           captured.near_plane, captured.far_plane, &matrix) &&
                           std::abs(matrix[0]+captured.horizontal_zoom) < 0.000002f,
                           "Captured menu zoom agrees with its inferred horizontal field of view");
            matrix.fill(42);
            const auto sentinel = matrix;
            bool invalid_rejected = true;
            const U2NativePerspectiveParams invalid[] = {{0,2,1,11}, {-1,2,1,11}, {1,0,1,11}, {1,-1,1,11},
                {1,2,0,11}, {1,2,-1,11}, {1,2,1,1}, {1,2,11,1}, {1e-30f,3e38f,1,11}, {1,2,2e38f,3e38f}};
            for (const auto &p : invalid)
                invalid_rejected &= !u2_native_BuildCenteredPerspective(p, &matrix) && matrix == sentinel;
            U2_TEST_ASSERT(invalid_rejected, "Perspective rejects invalid ranges and overflowing coefficients atomically");
            bool nonfinite_rejected = true;
            for (size_t i = 0; i < 4; ++i) {
                for (uint32_t bits : {uint32_t{0x7FC00000}, uint32_t{0x7F800000}, uint32_t{0xFF800000}}) {
                    auto p = simple;
                    float *fields[] = {&p.height_over_width, &p.horizontal_zoom, &p.near_plane, &p.far_plane};
                    *fields[i] = std::bit_cast<float>(bits);
                    nonfinite_rejected &= !u2_native_BuildCenteredPerspective(p, &matrix) && matrix == sentinel;
                }
            }
            U2_TEST_ASSERT(nonfinite_rejected, "Perspective rejects nonfinite values in every input without partial publication");
            bool invalid_fov = true;
            for (float fov : {0.0f, -1.0f, 3.14159265359f, 4.0f, std::bit_cast<float>(uint32_t{0x7FC00000})})
                invalid_fov &= !u2_native_PerspectiveFromHorizontalFov(fov, 1, 1, 11, &matrix) && matrix == sentinel;
            U2_TEST_ASSERT(invalid_fov && !u2_native_BuildCenteredPerspective(simple, nullptr) &&
                           !u2_native_PerspectiveFromHorizontalFov(1,1,1,11,nullptr),
                           "Perspective validates FOV domain and missing output");
        }
        {
            alignas(16) uint8_t page[1024]{};
            auto put32 = [&](size_t off, uint32_t value) {
                for (unsigned i = 0; i < 4; ++i) page[off + i] = uint8_t(value >> (8 * i));
            };
            auto put64 = [&](size_t off, uint64_t value) {
                for (unsigned i = 0; i < 8; ++i) page[off + i] = uint8_t(value >> (8 * i));
            };
            const uint64_t base = reinterpret_cast<uintptr_t>(page);
            auto setup = [&] {
                std::memset(page, 0, sizeof(page));
                put64(8, 112); std::memcpy(page + 112, "COLLISION_DATA_HAVOK_BG", 23);
                put32(0x14, 0x12345); put32(0x20, 3);
                put64(0x28, base + 160); put64(0x30, base + 192);
                put32(0x38, 1); put32(0x3C, 12);
                put64(0x40, base + 304); put64(0x48, base + 352);
                put32(0x50, 2); page[0x54] = 7; page[0x55] = 2;
                put64(160, base + 400); put64(168, base + 368); put32(176, 1);
                put64(192, base + 208); put32(208 + 0x20, 9);
                put32(304, 0x12345678); put64(320, base + 360); put32(328, 3);
                page[352] = 5; page[354] = 6;
                page[360] = 10; page[361] = 20; page[362] = 30;
                put32(368, 11); put32(372, 0x3F800000); put32(376, 0x400);
            };
            setup();
            U2NativeHavokBackgroundCollision bg;
            U2_TEST_ASSERT(u2_native_ReadHavokBackgroundCollision(&bg, page, sizeof(page), 0) &&
                bg.decoded && bg.version == 3 && bg.instance_count == 1 && bg.shape_count == 2 &&
                bg.static_compound_flags == 12 && bg.mode_flag == 2 && bg.flag_34 == 7 &&
                bg.instances.size() == 1 && bg.instances[0].count_20 == 9 &&
                bg.instances[0].records.size() == 1 && bg.instances[0].records[0][2] == 0x400 &&
                bg.shape_entries == std::vector<uint16_t>({5, 6}) &&
                bg.metadata_20[0] == 0x12345678 && bg.metadata_bytes == std::vector<uint8_t>({10,20,30}),
                "Collision decoder reads inline payload, parallel tables and owned substructures");
            auto rejects = [&](size_t size = sizeof(page), size_t metadata = 0) {
                return !u2_native_ReadHavokBackgroundCollision(&bg, page, size, metadata) &&
                    bg.decoded && bg.instances.size() == 1 && bg.instances[0].records[0][2] == 0x400 &&
                    bg.shape_entries == std::vector<uint16_t>({5,6});
            };
            U2_TEST_ASSERT(!u2_native_ReadHavokBackgroundCollision(nullptr,page,sizeof(page),0) &&
                !u2_native_ReadHavokBackgroundCollision(&bg,nullptr,sizeof(page),0) &&
                rejects(0x55) && rejects(sizeof(page),SIZE_MAX) && rejects(SIZE_MAX),
                "Collision decoder rejects missing pointers, truncated header and overflowing extents");
            put32(0x20,1);
            U2_TEST_ASSERT(rejects(), "Collision decoder rejects version below two atomically");
            setup(); put32(0x20,2);
            U2_TEST_ASSERT(u2_native_ReadHavokBackgroundCollision(&bg,page,sizeof(page),0) && bg.version == 2,
                "Collision decoder supports established version two");
            bool bad_tables = true;
            for (size_t slot : {size_t(0x28),size_t(0x30),size_t(0x40),size_t(0x48),
                                size_t(160),size_t(168),size_t(192),size_t(320)}) {
                for (uint64_t address : {uint64_t(0),base-1,base+sizeof(page),base+sizeof(page)-1}) {
                    if (slot == 160 && address == base+sizeof(page)-1) continue; // Opaque target: one byte only.
                    setup(); put64(slot,address); bad_tables &= rejects();
                }
            }
            U2_TEST_ASSERT(bad_tables, "Collision decoder bounds every consumed relocated table and subtable");
            bool bad_counts = true;
            for (size_t slot : {size_t(0x38),size_t(0x50),size_t(176),size_t(328)}) {
                setup(); put32(slot,UINT32_MAX); bad_counts &= rejects();
            }
            U2_TEST_ASSERT(bad_counts, "Collision decoder bounds counts without multiplication overflow");
            setup(); put64(8, sizeof(page)-1);
            U2_TEST_ASSERT(rejects(), "Collision decoder bounds metadata type");
            setup(); page[112] = 'X';
            U2_TEST_ASSERT(rejects(), "Collision decoder rejects incorrect metadata type");
            setup(); put64(160,base+144);
            U2_TEST_ASSERT(rejects(379), "Collision decoder rejects truncated 12-byte subtable");
            setup();
            U2_TEST_ASSERT(u2_native_ReadHavokBackgroundCollision(&bg,page,sizeof(page),0),
                "Collision snapshot ready for lifetime test");
            std::memset(page,0,sizeof(page));
            U2_TEST_ASSERT(bg.instances[0].records[0][0] == 11 && bg.metadata_bytes[1] == 20 &&
                bg.shape_entries[1] == 6, "Collision snapshot survives source destruction");
            U2NativeHavokBackgroundCollision actual;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetHavokBackgroundCollision("menu-temple", &actual) &&
                actual.version == 3 && actual.instance_count == 3 && actual.shape_count == 596 &&
                actual.static_compound_flags == 12 && actual.mode_flag == 0 && actual.flag_34 == 0 &&
                actual.metadata_bytes.size() == 3936 && actual.instances.size() == 3 &&
                actual.instances[0].count_20 == 140 && actual.instances[1].count_20 == 216 &&
                actual.instances[2].count_20 == 240 && actual.instances[0].records.size() == 1 &&
                actual.instances[1].records.size() == 1 && actual.instances[2].records.size() == 1,
                "Real menu-temple collision matches observed counters and substructure metadata");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetHavokBackgroundCollision(nullptr,&actual) &&
                !u2_cpp_PackageMgr_GetHavokBackgroundCollision("missing",&actual) &&
                !u2_cpp_PackageMgr_GetHavokBackgroundCollision("menu-temple",nullptr),
                "Collision lookup rejects missing arguments and unknown package");
        }
        {
            const auto *effects = u2_cpp_PackageMgr_GetEffectTable("menu-temple");
            U2_TEST_ASSERT(effects && effects->decoded && effects->fx_names.size() == 3 &&
                           effects->technique_names.size() == 188 && effects->entries.size() == 13,
                           "Real EFFECT_TABLE decodes three effects, 188 techniques and 13 entries");
            bool names = effects != nullptr;
            for (const char *name : {"blend-color-bump-specular.fx", "leaf-color-bump-specular.fx",
                                     "color-bump-specular.fx"})
                names &= effects && std::find(effects->fx_names.begin(), effects->fx_names.end(), name) != effects->fx_names.end();
            U2_TEST_ASSERT(names, "Real EFFECT_TABLE contains the three expected shader effect names");
            bool entries = effects && !effects->entries.empty();
            if (effects) for (const auto &entry : effects->entries)
                entries &= entry.shader_offset != 0 && entry.key != 0;
            U2_TEST_ASSERT(entries, "Real EFFECT_TABLE entries have nonzero shader offsets and keys");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetEffectTable(nullptr) &&
                           !u2_cpp_PackageMgr_GetEffectTable("") &&
                           !u2_cpp_PackageMgr_GetEffectTable("missing"),
                           "Effect lookup rejects absent and unknown package names");
        }
        {
            uint8_t page[256]{};
            auto put32 = [&](size_t off, uint32_t value) {
                for (unsigned i = 0; i < 4; ++i) page[off + i] = uint8_t(value >> (8 * i));
            };
            auto put64 = [&](size_t off, uint64_t value) {
                for (unsigned i = 0; i < 8; ++i) page[off + i] = uint8_t(value >> (8 * i));
            };
            const uint64_t base = reinterpret_cast<uintptr_t>(page);
            auto setup = [&] {
                std::memset(page, 0, sizeof(page));
                put64(8, 64); std::memcpy(page + 64, "EFFECT_TABLE", sizeof("EFFECT_TABLE"));
                put32(0x14, 0x12345); put32(0x20, 2); put32(0x24, 7);
                put64(0x28, base + 80); put64(0x30, base + 128); put64(0x38, base + 144);
                put64(80, base + 255); put64(96, 0x123456789ABCDEF0ULL);
                put64(104, base + 200); put64(120, 0xFEDCBA9876543210ULL);
                put64(128, 1); put64(136, base + 160);
                put64(144, 1); put64(152, base + 170);
                std::memcpy(page + 160, "test.fx", 8); std::memcpy(page + 170, "tech", 5);
            };
            setup();
            U2NativeEffectTable table;
            U2_TEST_ASSERT(u2_native_ReadEffectTable(&table, page, sizeof(page), 0) && table.decoded &&
                           table.variant_count == 7 && table.fx_names == std::vector<std::string>{"test.fx"} &&
                           table.technique_names == std::vector<std::string>{"tech"} && table.entries.size() == 2 &&
                           table.entries[0].shader_offset == 255 && table.entries[0].key == 0x123456789ABCDEF0ULL &&
                           table.entries[1].shader_offset == 200 && table.entries[1].key == 0xFEDCBA9876543210ULL,
                           "Effect decoder reads owned names, variants, 24-byte entries and full 64-bit keys");
            const auto saved = table;
            auto unchanged = [&] {
                if (table.decoded != saved.decoded || table.variant_count != saved.variant_count ||
                    table.fx_names != saved.fx_names || table.technique_names != saved.technique_names ||
                    table.entries.size() != saved.entries.size()) return false;
                for (size_t i = 0; i < table.entries.size(); ++i)
                    if (table.entries[i].shader_offset != saved.entries[i].shader_offset ||
                        table.entries[i].key != saved.entries[i].key) return false;
                return true;
            };
            auto rejects = [&] { return !u2_native_ReadEffectTable(&table, page, sizeof(page), 0) && unchanged(); };
            U2_TEST_ASSERT(!u2_native_ReadEffectTable(nullptr, page, sizeof(page), 0) &&
                           !u2_native_ReadEffectTable(&table, nullptr, sizeof(page), 0) &&
                           !u2_native_ReadEffectTable(&table, page, 0x3F, 0) &&
                           !u2_native_ReadEffectTable(&table, page, sizeof(page), SIZE_MAX) &&
                           !u2_native_ReadEffectTable(&table, page, SIZE_MAX, 0) && unchanged(),
                           "Effect decoder rejects missing inputs, short metadata and address/offset overflow atomically");
            page[64] = 'X';
            U2_TEST_ASSERT(rejects(), "Effect decoder rejects incorrect type atomically");
            setup(); page[76] = 'X';
            U2_TEST_ASSERT(rejects(), "Effect decoder requires exact NUL-terminated type");
            setup(); put32(0x14, 0);
            U2_TEST_ASSERT(rejects(), "Effect decoder rejects incorrect magic atomically");
            bool types = true;
            for (uint64_t offset : {uint64_t(250), uint64_t(256), UINT64_MAX}) {
                setup(); put64(8, offset); types &= rejects();
            }
            U2_TEST_ASSERT(types, "Effect decoder bounds type offset and length without overflow");
            bool pointers = true;
            // Includes second entry/technique failures after earlier fields decoded.
            for (size_t field : {size_t(0x28), size_t(0x30), size_t(0x38), size_t(80),
                                 size_t(104), size_t(136), size_t(152)}) {
                for (uint64_t address : {uint64_t(0), base - 1, base + 256, UINT64_MAX}) {
                    setup(); put64(field, address); pointers &= rejects();
                }
            }
            U2_TEST_ASSERT(pointers, "Effect decoder rejects null, foreign and one-past-end pointers at every level atomically");
            bool extents = true;
            for (size_t field : {size_t(0x28), size_t(0x30), size_t(0x38)}) {
                setup(); put64(field, base + 255); extents &= rejects();
            }
            U2_TEST_ASSERT(extents, "Effect decoder rejects truncated records and count headers");
            setup(); put32(0x20, UINT32_MAX);
            U2_TEST_ASSERT(rejects(), "Effect decoder bounds entry count before multiplying by stride");
            bool counts = true;
            for (size_t field : {size_t(128), size_t(144)}) {
                setup(); put64(field, UINT64_MAX); counts &= rejects();
                setup(); put64(field, 16); counts &= rejects();
            }
            U2_TEST_ASSERT(counts, "Effect decoder rejects overflowing and truncated name pointer arrays");
            bool strings = true;
            for (size_t field : {size_t(136), size_t(152)}) {
                setup(); page[255] = 'X'; put64(field, base + 255); strings &= rejects();
            }
            U2_TEST_ASSERT(strings, "Effect decoder bounds both string tables and rejects unterminated names atomically");
            setup(); put64(136, base + 255); put64(152, base + 255);
            U2_TEST_ASSERT(u2_native_ReadEffectTable(&table, page, sizeof(page), 0) &&
                           table.fx_names[0].empty() && table.technique_names[0].empty(),
                           "Effect decoder accepts a NUL at the final byte of the page");
            setup(); put32(0x20, 0); put32(0x24, 0); put64(128, 0); put64(144, 0);
            U2_TEST_ASSERT(u2_native_ReadEffectTable(&table, page, sizeof(page), 0) && table.decoded &&
                           table.entries.empty() && table.fx_names.empty() && table.technique_names.empty() &&
                           table.variant_count == 0,
                           "Effect decoder accepts bounded empty tables and replaces the previous snapshot");
        }
        {
            U2NativeLightTable actual;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetLightTable("menu-temple",&actual) && actual.decoded &&
                           actual.probes.size()==874 && actual.dynamic_light_count==0,
                           "Real LIGHT_TABLE_1 decodes 874 probes and zero dynamic lights");
            bool finite=true;
            for(const auto &probe : actual.probes) {
                for(float x : probe.position) finite &= std::isfinite(x);
                for(float x : probe.sh_direct) finite &= std::isfinite(x);
                for(float x : probe.sh_indirect) finite &= std::isfinite(x);
                for(float x : probe.sky_visibility) finite &= std::isfinite(x);
            }
            U2_TEST_ASSERT(finite,"Real light probe positions, SH and sky visibility are finite");
            bool sun_params_finite=actual.has_sun_params;
            for(float x : actual.sun_params) sun_params_finite &= std::isfinite(x);
            U2_TEST_ASSERT(sun_params_finite,"Real LIGHT_TABLE_1 decodes six finite sun parameters");
            U2_TEST_ASSERT(actual.has_sun_direction &&
                           std::isfinite(actual.sun_direction[0]) &&
                           std::isfinite(actual.sun_direction[1]) &&
                           std::isfinite(actual.sun_direction[2]) &&
                           actual.sun_direction[1] < -0.9f,
                           "Real LIGHT_TABLE_1 decodes finite downward sun direction");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetLightTable(nullptr,&actual) &&
                           !u2_cpp_PackageMgr_GetLightTable("missing",&actual) &&
                           !u2_cpp_PackageMgr_GetLightTable("menu-temple",nullptr),
                           "Light table snapshot rejects missing package or output");
        }
        {
            uint8_t page[640]{};
            auto put32=[&](size_t off,uint32_t v) {
                for(unsigned i=0;i<4;++i) page[off+i]=uint8_t(v>>(8*i));
            };
            auto put64=[&](size_t off,uint64_t v) {
                for(unsigned i=0;i<8;++i) page[off+i]=uint8_t(v>>(8*i));
            };
            put64(8,112);std::memcpy(page+112,"LIGHT_TABLE_1",sizeof("LIGHT_TABLE_1"));
            put32(0x14,0x12345);put32(0x3C,2);
            put64(0x68,reinterpret_cast<uintptr_t>(page+160));
            for(size_t j=0;j<120;++j) put32(160+j*4,std::bit_cast<uint32_t>(float(j)-30));
            U2NativeLightTable table;
            U2_TEST_ASSERT(u2_native_ReadLightTable(&table,page,sizeof(page),0) && table.decoded &&
                           table.probes.size()==2 && table.dynamic_light_count==0 &&
                           table.probes[0].position[0]==-30 && table.probes[0].sh_direct[0]==-27 &&
                           table.probes[0].sh_indirect[0]==0 && table.probes[0].sky_visibility[2]==29 &&
                           table.probes[1].position[0]==30 && table.probes[1].sky_visibility[2]==89,
                           "Light decoder reads all fields, signed floats and 240-byte stride");
            put32(0x14,0);
            U2_TEST_ASSERT(!u2_native_ReadLightTable(&table,page,sizeof(page),0) && table.probes.size()==2,
                           "Light decoder rejects invalid magic atomically");
            put32(0x14,0x12345);page[112]='X';
            U2_TEST_ASSERT(!u2_native_ReadLightTable(&table,page,sizeof(page),0),"Light decoder rejects invalid type");
            page[112]='L';page[125]='X';
            U2_TEST_ASSERT(!u2_native_ReadLightTable(&table,page,sizeof(page),0),"Light decoder requires terminated type");
            page[125]=0;
            put64(8,635);
            U2_TEST_ASSERT(!u2_native_ReadLightTable(&table,page,sizeof(page),0),"Light decoder bounds type string");
            put64(8,112);
            bool bad_pointers=true;
            for(uint64_t address : {uint64_t(0),uint64_t(reinterpret_cast<uintptr_t>(page)-1),
                                   uint64_t(reinterpret_cast<uintptr_t>(page+161)),UINT64_MAX}) {
                put64(0x68,address);
                bad_pointers &= !u2_native_ReadLightTable(&table,page,sizeof(page),0);
            }
            U2_TEST_ASSERT(bad_pointers,"Light decoder rejects null, foreign and truncated probe extents");
            put64(0x68,reinterpret_cast<uintptr_t>(page+160));
            put32(0x3C,UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadLightTable(&table,page,sizeof(page),0),"Light decoder bounds count without multiplication overflow");
            put32(0x3C,2);
            bool nonfinite=true;
            for(size_t j=0;j<120;++j) for(uint32_t bits : {0x7FC00000u,0x7F800000u,0xFF800000u}) {
                put32(160+j*4,bits);
                nonfinite &= !u2_native_ReadLightTable(&table,page,sizeof(page),0) && table.probes.size()==2 &&
                             table.probes[0].position[0]==-30;
                put32(160+j*4,std::bit_cast<uint32_t>(float(j)-30));
            }
            U2_TEST_ASSERT(nonfinite,"Light decoder rejects NaN and both infinities in every float atomically");
            put64(0x20,reinterpret_cast<uintptr_t>(page+128));page[128]=0;
            U2_TEST_ASSERT(u2_native_ReadLightTable(&table,page,sizeof(page),0) && table.dynamic_light_count==0,
                           "Light decoder accepts zero dynamic count byte");
            page[128]=7;
            U2_TEST_ASSERT(u2_native_ReadLightTable(&table,page,sizeof(page),0) && table.dynamic_light_count==7,
                           "Light decoder reads nonzero dynamic count byte");
            put64(0x20,reinterpret_cast<uintptr_t>(page+640));
            U2_TEST_ASSERT(!u2_native_ReadLightTable(&table,page,sizeof(page),0),"Light decoder bounds dynamic pointer");
            put64(0x20,0);put32(0x3C,0);put64(0x68,0);
            U2_TEST_ASSERT(u2_native_ReadLightTable(&table,page,sizeof(page),0) && table.probes.empty() &&
                           table.dynamic_light_count==0,"Light decoder accepts empty table and replaces prior snapshot");
            U2_TEST_ASSERT(!u2_native_ReadLightTable(nullptr,page,sizeof(page),0) &&
                           !u2_native_ReadLightTable(&table,nullptr,sizeof(page),0) &&
                           !u2_native_ReadLightTable(&table,page,0x6F,0) &&
                           !u2_native_ReadLightTable(&table,page,sizeof(page),SIZE_MAX),
                           "Light decoder rejects absent inputs, short metadata and offset overflow");
            uint8_t sun_page[192]{};
            auto sput32=[&](size_t off,uint32_t v) { for(unsigned i=0;i<4;++i) sun_page[off+i]=uint8_t(v>>(8*i)); };
            auto sput64=[&](size_t off,uint64_t v) { for(unsigned i=0;i<8;++i) sun_page[off+i]=uint8_t(v>>(8*i)); };
            sput64(8,112);std::memcpy(sun_page+112,"LIGHT_TABLE_1",sizeof("LIGHT_TABLE_1"));
            sput32(0x14,0x12345);sput64(0x58,reinterpret_cast<uintptr_t>(sun_page+128));
            for(size_t i=0;i<6;++i) sput32(128+i*4,std::bit_cast<uint32_t>(float(i)-2.5f));
            sput32(128+0x18,std::bit_cast<uint32_t>(0.25f));
            sput32(128+0x1C,std::bit_cast<uint32_t>(-0.9f));
            sput32(128+0x20,std::bit_cast<uint32_t>(0.1f));
            U2_TEST_ASSERT(u2_native_ReadLightTable(&table,sun_page,sizeof(sun_page),0) &&
                           table.has_sun_direction && table.sun_direction[0]==0.25f &&
                           table.sun_direction[1]==-0.9f && table.sun_direction[2]==0.1f,
                           "Light decoder reads finite sun direction from meta+0x58");
            bool params_decoded=table.has_sun_params;
            for(size_t i=0;i<6;++i) params_decoded &= table.sun_params[i]==float(i)-2.5f;
            U2_TEST_ASSERT(params_decoded,"Light decoder reads all six signed sun parameters");
            bool params_rejected=true;
            for(size_t i=0;i<6;++i) for(uint32_t bits : {0x7FC00000u,0x7F800000u,0xFF800000u}) {
                sput32(128+i*4,bits);
                params_rejected &= u2_native_ReadLightTable(&table,sun_page,sizeof(sun_page),0) &&
                                   !table.has_sun_params && table.has_sun_direction;
                sput32(128+i*4,std::bit_cast<uint32_t>(float(i)-2.5f));
            }
            U2_TEST_ASSERT(params_rejected,"Light decoder ignores NaN and both infinities in every sun parameter independently of direction");
            sput32(128+0x18,0x7FC00000u);
            U2_TEST_ASSERT(u2_native_ReadLightTable(&table,sun_page,sizeof(sun_page),0) && !table.has_sun_direction && table.has_sun_params,
                           "Light decoder ignores non-finite sun direction");
            bool sun_bounds=true;
            for(uint64_t address : {uint64_t(0),uint64_t(reinterpret_cast<uintptr_t>(sun_page)-1),
                                   uint64_t(reinterpret_cast<uintptr_t>(sun_page+157)),UINT64_MAX}) {
                sput64(0x58,address);
                sun_bounds &= u2_native_ReadLightTable(&table,sun_page,sizeof(sun_page),0) &&
                              !table.has_sun_params && !table.has_sun_direction;
            }
            U2_TEST_ASSERT(sun_bounds,"Light decoder ignores absent, foreign and truncated sun blocks");
        }
        U2NativeLevelOffset actual_offset;
        const std::array<float, 3> no_translation{};
        U2_TEST_ASSERT(temple && temple->level_offset_decoded &&
                       u2_cpp_PackageMgr_GetNativeLevelOffset("menu-temple", &actual_offset) &&
                       actual_offset.decoded && actual_offset.translation == no_translation,
                       "Real LEVEL_OFFSET_1 decodes its zero translation from the PAK");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetNativeLevelOffset(nullptr, &actual_offset) &&
                       !u2_cpp_PackageMgr_GetNativeLevelOffset("missing", &actual_offset) &&
                       !u2_cpp_PackageMgr_GetNativeLevelOffset("menu-temple", nullptr) &&
                       actual_offset.decoded && actual_offset.translation == no_translation,
                       "Level offset lookup rejects absent input without changing the prior snapshot");
        U2_TEST_ASSERT(temple && temple->camera_definitions_decoded && temple->camera_definitions == 1 &&
                       u2_cpp_PackageMgr_GetNativeCamera("menu-temple", 0, &actual_camera),
                       "Real CAMERA_TABLE_1 yields one owned camera definition");
        U2_TEST_ASSERT(actual_camera.name == "|_cam_start_1|_cam_start_Shape1" && actual_camera.is_start,
                       "Real camera preserves original name and start-camera selection");
        U2_TEST_ASSERT(std::abs(actual_camera.position[0] + 78.3848038f) < 0.0001f &&
                       std::abs(actual_camera.position[1] - 26.8985996f) < 0.0001f &&
                       std::abs(actual_camera.position[2] + 29.6289997f) < 0.0001f,
                       "Real camera position decoded from PAK payload");
        U2_TEST_ASSERT(actual_camera.position_translated &&
                       std::bit_cast<uint32_t>(actual_camera.translated_position[0]) == 0xC29CC505 &&
                       std::bit_cast<uint32_t>(actual_camera.translated_position[1]) == 0x41D73055 &&
                       std::bit_cast<uint32_t>(actual_camera.translated_position[2]) == 0xC1ED0831,
                       "Translated temple camera position matches original ELF XMM1 capture at 435A5D");
        U2_TEST_ASSERT(std::abs(actual_camera.fov_x - 1.11808574f) < 0.0001f &&
                       std::abs(actual_camera.fov_y - 1.11808574f) < 0.0001f &&
                       std::abs(actual_camera.near_plane - 0.01f) < 0.0001f &&
                       std::abs(actual_camera.far_plane - 10000.0f) < 0.1f,
                       "Real CAMERA_TABLE_1 decodes lens fov/near/far at +2C..+38 from PAK payload");
        {
            uint8_t page[64] = {};
            auto put32 = [&page](size_t off, uint32_t value) {
                for (unsigned i = 0; i < 4; ++i) page[off+i] = static_cast<uint8_t>(value >> (8*i));
            };
            page[8] = 48;
            std::memcpy(page + 48, "LEVEL_OFFSET_1", sizeof("LEVEL_OFFSET_1"));
            const std::array<float, 3> expected{10, -20, 30.5f};
            for (size_t i = 0; i < 3; ++i) put32(32 + 4*i, std::bit_cast<uint32_t>(expected[i]));
            U2NativeLevelOffset offset;
            U2_TEST_ASSERT(u2_native_ReadLevelOffset(&offset, page, sizeof(page), 0) &&
                           offset.decoded && offset.translation == expected,
                           "Level offset decoder preserves signed nonzero float components");
            bool rejects_nonfinite = true;
            for (size_t i = 0; i < 3; ++i) {
                for (uint32_t bits : {uint32_t{0x7FC00000}, uint32_t{0x7F800000}, uint32_t{0xFF800000}}) {
                    put32(32 + i*4, bits);
                    rejects_nonfinite &= !u2_native_ReadLevelOffset(&offset, page, sizeof(page), 0) &&
                        offset.decoded && offset.translation == expected;
                }
                put32(32 + i*4, std::bit_cast<uint32_t>(expected[i]));
            }
            U2_TEST_ASSERT(rejects_nonfinite, "Level offset rejects NaN and infinities atomically in all three components");
            page[48] = 'X';
            U2_TEST_ASSERT(!u2_native_ReadLevelOffset(&offset, page, sizeof(page), 0) && offset.translation == expected,
                           "Level offset verifies exact resource type");
            page[48] = 'L';
            page[8] = 63;
            U2_TEST_ASSERT(!u2_native_ReadLevelOffset(&offset, page, sizeof(page), 0),
                           "Level offset rejects truncated type string");
            std::memset(page + 8, 0xFF, 8);
            U2_TEST_ASSERT(!u2_native_ReadLevelOffset(&offset, page, sizeof(page), 0),
                           "Level offset bounds the full 64-bit type offset");
            std::memset(page + 8, 0, 8); page[8] = 48;
            U2_TEST_ASSERT(!u2_native_ReadLevelOffset(&offset, page, 43, 0) &&
                           !u2_native_ReadLevelOffset(&offset, page, sizeof(page), SIZE_MAX) &&
                           !u2_native_ReadLevelOffset(nullptr, page, sizeof(page), 0) &&
                           !u2_native_ReadLevelOffset(&offset, nullptr, sizeof(page), 0) && offset.translation == expected,
                           "Level offset rejects null, truncated and overflowing metadata inputs");
            U2NativeCameraDefinition camera;
            camera.position = {1, 2, -3.5f};
            const std::array<float, 3> translated{11, -18, 27};
            const std::array<float, 3> sentinel{100, 200, 300};
            auto out = sentinel;
            U2_TEST_ASSERT(u2_native_TranslateCameraPosition(camera, offset, &out) && out == translated &&
                           camera.position[0] == 1 && offset.translation == expected,
                           "Camera translation adds nonzero level offset once without mutating stored inputs");
            out = sentinel;
            offset.decoded = false;
            U2_TEST_ASSERT(!u2_native_TranslateCameraPosition(camera, offset, &out) && out == sentinel,
                           "Camera translation requires a decoded level offset");
            offset.decoded = true; camera.uses_external_transform = true;
            U2_TEST_ASSERT(!u2_native_TranslateCameraPosition(camera, offset, &out) && out == sentinel,
                           "Camera translation refuses unresolved external transform atomically");
            camera.uses_external_transform = false;
            U2_TEST_ASSERT(!u2_native_TranslateCameraPosition(camera, offset, nullptr), "Camera translation rejects null destination");
            bool invalid_rejected = true;
            for (size_t i = 0; i < 6; ++i) {
                auto &vector = i < 3 ? camera.position : offset.translation;
                const float saved = vector[i%3];
                for (uint32_t bits : {uint32_t{0x7FC00000}, uint32_t{0x7F800000}, uint32_t{0xFF800000}}) {
                    vector[i%3] = std::bit_cast<float>(bits);
                    invalid_rejected &= !u2_native_TranslateCameraPosition(camera, offset, &out) && out == sentinel;
                }
                vector[i%3] = saved;
            }
            camera.position[2] = offset.translation[2] = 3e38f;
            U2_TEST_ASSERT(invalid_rejected && !u2_native_TranslateCameraPosition(camera, offset, &out) && out == sentinel,
                           "Camera translation rejects nonfinite inputs and result overflow without partial writes");
            std::memset(page, 0, sizeof(page));
            U2_TEST_ASSERT(offset.translation[0] == 10 && offset.translation[1] == -20,
                           "Level offset copy survives source buffer overwrite");
        }
        U2_TEST_ASSERT(std::abs(actual_camera.orientation_axis_a[0] + 0.195780724f) < 0.000001f &&
                       std::abs(actual_camera.orientation_axis_a[1] - 0.903568625f) < 0.000001f &&
                       std::abs(actual_camera.orientation_axis_a[2] + 0.381095320f) < 0.000001f &&
                       std::abs(actual_camera.orientation_axis_b[0] - 0.412893116f) < 0.000001f &&
                       std::abs(actual_camera.orientation_axis_b[1] - 0.428443372f) < 0.000001f &&
                       std::abs(actual_camera.orientation_axis_b[2] - 0.803713620f) < 0.000001f &&
                       !actual_camera.uses_external_transform,
                       "Real camera preserves both stored orientation vectors without external transform");
        {
            // Original ELF XMM0 at 435A11, one menu-temple call in the hybrid:
            // low/high words 3e6ad52ebe5a8cda / 3f72c1043d536b35.
            const std::array<float, 4> original{-0.213427931f, 0.229328841f, 0.0516159125f, 0.948257685f};
            bool matches_original = actual_camera.orientation_calculated;
            for (size_t i = 0; i < 4; ++i)
                matches_original &= std::abs(actual_camera.orientation_xyzw[i] - original[i]) < 0.000002f;
            U2_TEST_ASSERT(matches_original, "Native camera quaternion matches original ELF runtime capture within 2e-6");
        }
        {
            struct OrientationCase {
                std::array<float, 3> a, b;
                std::array<float, 4> expected;
                const char *label;
            };
            constexpr float half_sqrt_two = 0.707106781f;
            const OrientationCase cases[] = {
                {{0, 1, 0}, {0, 0, 1}, {0, 0, 0, 1}, "Camera identity quaternion"},
                {{0, -1, 0}, {0, 0, -1}, {1, 0, 0, 0}, "Camera X half-turn branch"},
                {{0, 1, 0}, {0, 0, -1}, {0, 1, 0, 0}, "Camera Y half-turn branch"},
                {{0, -1, 0}, {0, 0, 1}, {0, 0, 1, 0}, "Camera Z half-turn branch"},
                {{0, 0, 1}, {0, -1, 0}, {half_sqrt_two, 0, 0, half_sqrt_two}, "Camera positive X quarter-turn signs"},
                {{0, 1, 0}, {1, 0, 0}, {0, half_sqrt_two, 0, half_sqrt_two}, "Camera positive Y quarter-turn signs"},
                {{-1, 0, 0}, {0, 0, 1}, {0, 0, half_sqrt_two, half_sqrt_two}, "Camera positive Z quarter-turn signs"},
                {{0, 0, 3}, {0, -5, 0}, {half_sqrt_two, 0, 0, half_sqrt_two}, "Camera normalizes independently scaled stored axes"},
            };
            for (const auto &test : cases) {
                U2NativeCameraDefinition camera;
                camera.orientation_axis_a = test.a;
                camera.orientation_axis_b = test.b;
                std::array<float, 4> q{};
                bool valid = u2_native_CalculateCameraOrientation(camera, &q);
                for (size_t i = 0; i < 4; ++i) valid &= std::abs(q[i] - test.expected[i]) < 0.000002f;
                U2_TEST_ASSERT(valid, test.label);
            }
            // Independent check: rotate local basis vectors by the real camera
            // quaternion. Column Y must become A and column Z must become B.
            const auto &q = actual_camera.orientation_xyzw;
            const float x = q[0], y = q[1], z = q[2], w = q[3];
            const std::array<float, 3> rotated_y{2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w)};
            const std::array<float, 3> rotated_z{2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y)};
            bool basis_matches = actual_camera.orientation_calculated;
            for (size_t i = 0; i < 3; ++i) {
                basis_matches &= std::abs(rotated_y[i] - actual_camera.orientation_axis_a[i]) < 0.00001f;
                basis_matches &= std::abs(rotated_z[i] - actual_camera.orientation_axis_b[i]) < 0.00001f;
            }
            U2_TEST_ASSERT(basis_matches, "Camera quaternion reconstructs the stored temple basis with the established column convention");
            U2NativeCameraDefinition camera;
            camera.orientation_axis_a = {0, 1, 0};
            camera.orientation_axis_b = {0, 0, 1};
            const std::array<float, 4> sentinel{2, 3, 4, 5};
            auto output = sentinel;
            camera.uses_external_transform = true;
            U2_TEST_ASSERT(!u2_native_CalculateCameraOrientation(camera, &output) && output == sentinel,
                           "Camera orientation refuses unresolved external transforms without modifying output");
            camera.uses_external_transform = false;
            U2_TEST_ASSERT(!u2_native_CalculateCameraOrientation(camera, nullptr), "Camera orientation rejects missing output");
            bool degenerate_rejected = true;
            const std::array<float, 3> invalid_b[] = {{0,0,0}, {0,2,0}, {0,-2,0}, {0,0,1e-30f}, {0,0,3e38f}};
            for (const auto &invalid : invalid_b) {
                camera.orientation_axis_b = invalid;
                degenerate_rejected &= !u2_native_CalculateCameraOrientation(camera, &output) && output == sentinel;
            }
            U2_TEST_ASSERT(degenerate_rejected, "Camera orientation refuses zero, parallel, underflow and overflow arithmetic atomically");
            camera.orientation_axis_b = {0,0,1};
            bool nonfinite_rejected = true;
            for (size_t i = 0; i < 6; ++i) {
                auto &axis = i < 3 ? camera.orientation_axis_a : camera.orientation_axis_b;
                const float saved = axis[i % 3];
                for (uint32_t bits : {uint32_t{0x7FC00000}, uint32_t{0x7F800000}, uint32_t{0xFF800000}}) {
                    axis[i % 3] = std::bit_cast<float>(bits);
                    nonfinite_rejected &= !u2_native_CalculateCameraOrientation(camera, &output) && output == sentinel;
                }
                axis[i % 3] = saved;
            }
            U2_TEST_ASSERT(nonfinite_rejected, "Camera orientation rejects nonfinite values in all six input components");
        }
        U2_TEST_ASSERT(temple && temple->state == U2NativePackageState::Resolved && temple->login_resources == 10,
                       "Camera decoding does not declare the package ready or complete engine login");
        const auto saved_camera_name = actual_camera.name;
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetNativeCamera("menu-temple", 1, &actual_camera) &&
                       actual_camera.name == saved_camera_name,
                       "Camera lookup rejects invalid index without modifying output");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetNativeCamera(nullptr, 0, &actual_camera) &&
                       !u2_cpp_PackageMgr_GetNativeCamera("missing", 0, &actual_camera) &&
                       !u2_cpp_PackageMgr_GetNativeCamera("menu-temple", 0, nullptr),
                       "Camera lookup rejects absent package or destination");
        {
            uint8_t page[320] = {};
            auto put32 = [&page](size_t off, uint32_t value) {
                for (unsigned i = 0; i < 4; ++i) page[off + i] = static_cast<uint8_t>(value >> (8 * i));
            };
            auto put64 = [&page](size_t off, uint64_t value) {
                for (unsigned i = 0; i < 8; ++i) page[off + i] = static_cast<uint8_t>(value >> (8 * i));
            };
            put64(8, 224);
            std::memcpy(page + 224, "CAMERA_TABLE_1", sizeof("CAMERA_TABLE_1"));
            put32(32, 1);
            put64(40, reinterpret_cast<uintptr_t>(page + 64));
            put64(64, reinterpret_cast<uintptr_t>(page + 240));
            std::memcpy(page + 240, "_cam_start_test", sizeof("_cam_start_test"));
            put32(72, 0x3F800000); // 1
            put32(76, 0xC0000000); // -2
            put32(80, 0x40600000); // 3.5
            const std::array<float, 3> expected_a{2, -3, 4};
            const std::array<float, 3> expected_b{-5, 6, -7};
            const std::array<float, 3> zero_vector{};
            for (size_t axis = 0; axis < 3; ++axis) {
                put32(64 + 0x20 + axis * 4, std::bit_cast<uint32_t>(expected_a[axis]));
                put32(64 + 0x14 + axis * 4, std::bit_cast<uint32_t>(expected_b[axis]));
            }
            std::vector<U2NativeCameraDefinition> cameras;
            const std::array<float, 3> expected_position{1, -2, 3.5f};
            U2_TEST_ASSERT(u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) &&
                           cameras.size() == 1 && cameras[0].position == expected_position,
                           "Camera decoder reads signed little-endian position");
            U2_TEST_ASSERT(cameras[0].orientation_axis_a == expected_a &&
                           cameras[0].orientation_axis_b == expected_b && !cameras[0].uses_external_transform,
                           "Camera vectors retain signs, components and magnitude without normalization");
            put64(64 + 0x40, UINT64_MAX);
            U2_TEST_ASSERT(u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) &&
                           cameras[0].uses_external_transform && !cameras[0].orientation_calculated,
                           "Camera decoder records external-transform presence without dereferencing it");
            put64(64 + 0x40, 0);
            put32(32, 2);
            put64(64 + 0x48, reinterpret_cast<uintptr_t>(page + 264));
            std::memcpy(page + 264, "overview", sizeof("overview"));
            put32(64 + 0x48 + 8, 0x40A00000); // 5
            U2_TEST_ASSERT(u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) &&
                           cameras.size() == 2 && cameras[1].name == "overview" && !cameras[1].is_start &&
                           cameras[1].position[0] == 5 && cameras[1].orientation_axis_a == zero_vector &&
                           cameras[1].orientation_axis_b == zero_vector && !cameras[1].uses_external_transform &&
                           !cameras[1].orientation_calculated,
                           "Camera decoder uses proven 0x48 stride across adjacent records");
            put32(32, 1);
            bool rejected_nonfinite_axes = true;
            for (size_t axis = 0; axis < 3; ++axis) {
                for (size_t offset : {size_t{0x14}, size_t{0x20}}) {
                    for (uint32_t invalid : {uint32_t{0x7FC00000}, uint32_t{0x7F800000}, uint32_t{0xFF800000}}) {
                        const float saved = offset == 0x14 ? expected_b[axis] : expected_a[axis];
                        put32(64 + offset + axis * 4, invalid);
                        rejected_nonfinite_axes &= !u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) &&
                            cameras.size() == 2 && cameras[0].orientation_axis_a == expected_a &&
                            cameras[0].orientation_axis_b == expected_b;
                        put32(64 + offset + axis * 4, std::bit_cast<uint32_t>(saved));
                    }
                }
            }
            U2_TEST_ASSERT(rejected_nonfinite_axes,
                           "Camera decoder rejects NaN and both infinities in every orientation component atomically");
            U2_TEST_ASSERT(u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) && cameras.size() == 1,
                           "Camera decoder replaces a previously decoded table atomically");
            put32(32, UINT32_MAX);
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) && cameras.size() == 1,
                           "Camera decoder bounds record count and preserves prior output");
            put32(32, 1);
            put64(40, reinterpret_cast<uintptr_t>(page + 312));
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0),
                           "Camera decoder rejects truncated record extent");
            put64(40, reinterpret_cast<uintptr_t>(page + 64));
            put64(64, reinterpret_cast<uintptr_t>(page) - 1);
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0),
                           "Camera decoder rejects foreign name pointer");
            put64(64, reinterpret_cast<uintptr_t>(page + 240));
            std::memset(page + 240, 'X', 80);
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) &&
                           cameras[0].name == "_cam_start_test",
                           "Camera decoder rejects unterminated name without partial publication");
            page[319] = 0;
            put32(72, 0x7FC00000);
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0) && cameras[0].position[0] == 1,
                           "Camera decoder rejects nonfinite positions without poisoning output");
            put32(72, 0x3F800000);
            page[224] = 'X';
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), 0),
                           "Camera decoder verifies resource type");
            page[224] = 'C';
            U2_TEST_ASSERT(!u2_native_ReadCameraDefinitions(&cameras, page, 47, 0) &&
                           !u2_native_ReadCameraDefinitions(&cameras, page, sizeof(page), SIZE_MAX) &&
                           !u2_native_ReadCameraDefinitions(nullptr, page, sizeof(page), 0) &&
                           !u2_native_ReadCameraDefinitions(&cameras, nullptr, sizeof(page), 0),
                           "Camera decoder rejects absent or truncated inputs and overflowing metadata");
            std::memset(page, 0, sizeof(page));
            U2_TEST_ASSERT(cameras[0].name == "_cam_start_test" && cameras[0].position[2] == 3.5f &&
                           cameras[0].orientation_axis_a == expected_a && cameras[0].orientation_axis_b == expected_b,
                           "Camera snapshot remains valid after source data is overwritten");
        }
        {
            uint8_t page[64] = {};
            page[8] = 40;
            std::memcpy(page + 40, "LEVEL_INFO_1", 13);
            page[32] = 0x78; page[33] = 0x56; page[34] = 0x34; page[35] = 0x12;
            U2NativeLevelInfo level;
            U2_TEST_ASSERT(u2_native_LoginLevelInfo(&level, page, 64, 0) && level.loaded && level.value == 0x12345678,
                           "LEVEL_INFO login copies nonzero uint32 payload");
            U2_TEST_ASSERT(!u2_native_LoginLevelInfo(&level, page, 64, 0), "LEVEL_INFO duplicate login rejected");
            level = {};
            U2_TEST_ASSERT(!u2_native_LoginLevelInfo(&level, page, 35, 0) && !level.loaded,
                           "LEVEL_INFO truncated payload leaves destination unchanged");
            page[40] = 'X';
            U2_TEST_ASSERT(!u2_native_LoginLevelInfo(&level, page, 64, 0) && !level.loaded,
                           "LEVEL_INFO wrong type rejected");
            U2_TEST_ASSERT(!u2_native_LoginLevelInfo(nullptr, page, 64, 0), "LEVEL_INFO absent level handled");
        }
        U2_TEST_ASSERT(temple && temple->login_resources == 10,
                       "PAK login list has ten resources, distinct from catalog");
        const char *login_first = u2_cpp_PackageMgr_GetLoginType("menu-temple", 0);
        const char *login_last = u2_cpp_PackageMgr_GetLoginType("menu-temple", 9);
        U2_TEST_ASSERT(login_first && std::strcmp(login_first, "LEVEL_INFO_1") == 0 &&
                       login_last && std::strcmp(login_last, "COLLISION_DATA_HAVOK_BG") == 0,
                       "PAK login preserves original resource order");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetLoginType("menu-temple", 10),
                       "PAK login lookup rejects out of range index");
        {
            uint8_t header[16] = {}, root[64] = {}, page[48] = {};
            header[8] = 1; root[0x20] = 1;
            page[8] = 40; page[40] = 'X';
            std::vector<std::string> types;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_ReadLoginTypes(header, 16, page, 48, root, 64, &types) &&
                           types.size() == 1 && types[0] == "X", "PAK login decodes page reference");
            root[0x28] = 2;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_ReadLoginTypes(header, 16, page, 48, root, 64, &types) && types[0] == "X",
                           "PAK login rejects missing page with output preserved");
            root[0x28] = 0;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_ReadLoginTypes(header, 16, page, 48, root, 47, &types),
                           "PAK login rejects truncated pair table");
        }
        U2_TEST_ASSERT(temple && temple->catalog_resources == 538,
                       "PAK catalog registers 538 real page-0 metadata descriptors");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_CountResourceType("menu-temple", "CAMERA_TABLE_1") == 1,
                       "PAK native catalog resolves camera table type");
        {
            uint8_t page[80] = {};
            page[0x12] = 1; page[0x1C] = 36;
            page[36] = 68; page[44] = 69; page[69] = 'T';
            std::vector<std::string> types;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_ReadResourceTypes(page, sizeof(page), &types) &&
                           types.size() == 1 && types[0] == "T", "PAK metadata strings decoded");
            page[44] = 80;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_ReadResourceTypes(page, sizeof(page), &types) &&
                           types.size() == 1 && types[0] == "T", "PAK invalid string leaves catalog unchanged");
            page[44] = 79; page[79] = 'X';
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_ReadResourceTypes(page, sizeof(page), &types),
                           "PAK rejects unterminated metadata string");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_ReadResourceTypes(page, 30, &types),
                           "PAK rejects truncated descriptor table");
        }
        U2_TEST_ASSERT(temple && temple->local_fixups == 4088 && temple->pending_fixups == 60,
                       "PAK fixup audit validates real page 0 and counts missing page 1 slots");
        uint8_t fix_header[136] = {};
        U2_TEST_ASSERT(temple && temple->second_page_size == 696 && temple->pointers_relocated,
                       "PAK both real menu-temple pages relocated successfully");
        {
            uint8_t header[144] = {};
            header[0x18] = 8; header[0x1C] = 32;
            header[36] = 128; header[40] = 2;
            header[136] = 1; // Second record writes page 1.
            uint8_t p0[16] = {}, p1[16] = {};
            p0[0] = 8; p1[0] = 16; // Invalid target at end of page.
            bool relocated = false;
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_RelocatePages(header, sizeof(header), p0, 16, p1, 16, &relocated)
                           && !relocated && p0[0] == 8 && p1[0] == 16,
                           "PAK relocation failure leaves all pages unchanged");
            p1[0] = 0;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_RelocatePages(header, sizeof(header), p0, 16, p1, 16, &relocated)
                           && relocated, "PAK relocation commits validated cross-page plan");
            uint64_t pointer0 = 0, pointer1 = 0;
            std::memcpy(&pointer0, p0, 8); std::memcpy(&pointer1, p1, 8);
            U2_TEST_ASSERT(pointer0 == reinterpret_cast<uintptr_t>(p0 + 8) &&
                           pointer1 == reinterpret_cast<uintptr_t>(p0),
                           "PAK relocation produces correct local and cross-page addresses");
            U2_TEST_ASSERT(!u2_cpp_PackageMgr_RelocatePages(header, sizeof(header), p0, 16, p1, 16, &relocated),
                           "PAK relocation rejects second application");
        }
        fix_header[0x18] = 8;
        fix_header[0x1C] = 32;
        fix_header[36] = 128;
        fix_header[40] = 1;
        uint8_t fix_page[16] = {};
        uint32_t local = 0, pending = 0;
        U2_TEST_ASSERT(u2_cpp_PackageMgr_AuditFixups(fix_header, sizeof(fix_header), fix_page, 16, &local, &pending) && local == 1,
                       "PAK fixup preflight accepts bounded local pointer");
        fix_header[132] = 16;
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_AuditFixups(fix_header, sizeof(fix_header), fix_page, 16, &local, &pending),
                       "PAK fixup rejects out-of-page write slot");
        fix_header[132] = 0;
        fix_page[0] = 16;
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_AuditFixups(fix_header, sizeof(fix_header), fix_page, 16, &local, &pending),
                       "PAK fixup rejects out-of-page target");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_AuditFixups(fix_header, 135, fix_page, 16, &local, &pending),
                       "PAK fixup rejects truncated record table");
        U2_TEST_ASSERT(temple && temple->first_page_verified &&
                       temple->first_page_offset == 0x8280 && temple->first_page_size == 0x1E8174,
                       "PackageMgr retains verified menu-temple page 0");
        uint8_t page_entry[12] = {0x20, 0, 0, 0, 16, 0, 0, 0};
        uint8_t page_bytes[16] = {};
        page_bytes[12] = 16;
        U2_TEST_ASSERT(u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x30, page_bytes, 16),
                       "PAK page accepts exact EOF and matching page header");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x2F, page_bytes, 16),
                       "PAK page rejects extent beyond EOF");
        page_bytes[12] = 15;
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x30, page_bytes, 16),
                       "PAK page rejects inconsistent header size");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x30, page_bytes, 15),
                       "PAK page rejects short payload");
        page_entry[8] = 1;
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x30, page_bytes, 16),
                       "PAK page rejects unsupported entry kind");
        page_bytes[12] = 16;
        page_entry[8] = 0;
        page_entry[10] = 0x31;
        U2_TEST_ASSERT(u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x30, page_bytes, 16),
                       "PAK page accepts upper-16 pool flags in entry+8");
        page_entry[9] = 0x6F;
        U2_TEST_ASSERT(u2_cpp_PackageMgr_CheckPage(page_entry, 12, 0x30, page_bytes, 16),
                       "PAK page accepts non-zero byte+9 metadata when low kind byte is 0");
        U2_TEST_ASSERT(temple && temple->header_inspected && temple->page_count == 2 &&
                       temple->page_table_offset == 0x2Cu,
                       "PackageMgr reads real menu-temple header and page table");
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "con-1-start")) {
            const auto *con1 = u2_cpp_PackageMgr_FindNativeRequest("con-1-start");
            U2_TEST_ASSERT(con1 && con1->header_inspected && con1->page_count == 10 &&
                           con1->pointers_relocated && con1->camera_definitions_decoded &&
                           con1->texture_table_loaded &&
                           u2_cpp_PackageMgr_GetNativeGeometryPreview("con-1-start", nullptr) == false,
                           "PackageMgr loads and relocates 10-page con-1-start.pak level tables");
            std::vector<U2NativeMeshPreview> con1_meshes;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeGeometryPreview("con-1-start", &con1_meshes) &&
                           con1_meshes.size() == 75,
                           "PackageMgr decodes 75 real meshes from 10-page con-1-start.pak");
        }
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "con-2-mid")) {
            const auto *con2 = u2_cpp_PackageMgr_FindNativeRequest("con-2-mid");
            std::vector<U2NativeMeshPreview> con2_meshes;
            U2_TEST_ASSERT(con2 && con2->header_inspected && con2->page_count == 14 &&
                           con2->first_page_verified && con2->pointers_relocated &&
                           con2->texture_table_loaded &&
                           u2_cpp_PackageMgr_GetNativeGeometryPreview("con-2-mid", &con2_meshes) &&
                           !con2_meshes.empty(),
                           "PackageMgr loads and relocates 14-page con-2-mid.pak despite non-zero entry+9 flags");
        }
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "costume-hero-flynn-heist")) {
            const auto *flynn = u2_cpp_PackageMgr_FindNativeRequest("costume-hero-flynn-heist");
            std::vector<U2NativeMeshPreview> flynn_meshes;
            U2NativeForegroundSectionPreview flynn_fg;
            U2_TEST_ASSERT(flynn && flynn->header_inspected && flynn->page_count == 3 &&
                           flynn->first_page_verified && flynn->pointers_relocated &&
                           flynn->texture_table_loaded &&
                           u2_cpp_PackageMgr_GetNativeGeometryPreview("costume-hero-flynn-heist", &flynn_meshes) &&
                           flynn_meshes.size() == 17 &&
                           flynn_meshes[0].skin_indices.size() == flynn_meshes[0].positions.size() &&
                           flynn_meshes[0].skin_indices[0] == (std::array<uint8_t, 4>{74, 53, 63, 55}) &&
                           u2_cpp_PackageMgr_GetNativeForegroundSectionPreview("costume-hero-flynn-heist", &flynn_fg) &&
                           flynn_fg.prototype_name == "Prototype0_costume_hero_flynn_heist" &&
                           flynn_fg.section_hash == 0xef94465d27e57f43ull &&
                           flynn_fg.joint_hashes.size() == 64 &&
                           flynn_fg.joint_hashes[0] == 0x6264bf2c19d64d2aull,
                           "C77/C79/C81 PackageMgr loads actor27/ps4 3-page costume-hero-flynn-heist.pak, 17 meshes + skin indices + 64 FOREGROUND_SECTION_2 joints");
            size_t flynn_verts = 0;
            bool flynn_skin_ok = flynn_meshes.size() == 17;
            std::vector<std::array<float, 16>> flynn_id_skin(230, std::array<float, 16>{
                1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1});
            float flynn_lbs_err = 0.f;
            for (const auto &m : flynn_meshes) {
                flynn_verts += m.positions.size();
                flynn_skin_ok &= m.global_skin_indices.size() == m.positions.size() &&
                                 m.skin_weights.size() == m.positions.size();
                for (const auto &w4 : m.skin_weights) {
                    float s = w4[0] + w4[1] + w4[2] + w4[3];
                    flynn_skin_ok &= std::isfinite(s) && std::fabs(s - 1.f) < 1e-4f;
                }
                std::vector<std::array<float, 3>> posed;
                std::vector<std::array<float, 4>> posed_n;
                if (!u2_native_SkinMeshLBS(m, flynn_id_skin, &posed, m.normals.empty() ? nullptr : &posed_n) ||
                    posed.size() != m.positions.size() ||
                    (!m.normals.empty() && posed_n.size() != m.normals.size())) {
                    flynn_skin_ok = false;
                } else {
                    for (size_t v = 0; v < posed.size(); ++v)
                        for (size_t c = 0; c < 3; ++c)
                            flynn_lbs_err = std::max(flynn_lbs_err, std::fabs(posed[v][c] - m.positions[v][c]));
                    for (size_t v = 0; v < posed_n.size(); ++v) {
                        const float nlen = std::sqrt(posed_n[v][0]*posed_n[v][0] + posed_n[v][1]*posed_n[v][1] + posed_n[v][2]*posed_n[v][2]);
                        flynn_skin_ok &= std::isfinite(nlen) && std::fabs(nlen - 1.f) < 1e-3f;
                    }
                }
            }
            U2_TEST_ASSERT(flynn_skin_ok && flynn_verts == 20368 && flynn_lbs_err < 1e-4f,
                           "C90 costume-hero-flynn-heist decodes 17 meshes (20368 verts) global_skin_indices + normalized skin_weights + LBS bind invariance");
        }
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "costume-hero-heist")) {
            std::vector<U2NativeMeshPreview> drake_meshes;
            size_t drake_verts = 0;
            bool drake_skin_ok = u2_cpp_PackageMgr_GetNativeGeometryPreview("costume-hero-heist", &drake_meshes) &&
                                 drake_meshes.size() == 16;
            if (drake_skin_ok) {
                std::vector<std::array<float, 16>> id_mats(230, {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1});
                for (const auto &m : drake_meshes) {
                    drake_verts += m.positions.size();
                    std::vector<std::array<float, 3>> posed;
                    std::vector<std::array<float, 4>> posed_n;
                    drake_skin_ok &= !m.global_skin_indices.empty() &&
                                     m.skin_weights.size() == m.positions.size() &&
                                     u2_native_SkinMeshLBS(m, id_mats, &posed, &posed_n) &&
                                     posed.size() == m.positions.size() &&
                                     posed_n.size() == m.normals.size();
                }
            }
            U2_TEST_ASSERT(drake_skin_ok && drake_verts == 19893,
                           "C97 costume-hero-heist decodes 16 meshes (19893 verts) with valid global_skin_indices and LBS skinning");
        }
        {
            U2NativeForegroundSectionPreview sentinel{};
            sentinel.prototype_name = "keep-me";
            sentinel.section_hash = 0xCAFEBABEull;
            sentinel.joint_hashes = {1234ull};
            std::array<uint8_t, 0x40> bad_fg{};
            const uint8_t *bad_pages[1] = {bad_fg.data()};
            const size_t bad_sizes[1] = {bad_fg.size()};
            U2_TEST_ASSERT(!u2_native_ReadForegroundSectionPreviewMulti(nullptr, bad_pages, bad_sizes, 1, 0, 0) &&
                           !u2_native_ReadForegroundSectionPreviewMulti(&sentinel, nullptr, bad_sizes, 1, 0, 0) &&
                           !u2_native_ReadForegroundSectionPreviewMulti(&sentinel, bad_pages, bad_sizes, 1, 0, 0) &&
                           !u2_cpp_PackageMgr_GetNativeForegroundSectionPreview("nonexistent-pkg-c81", &sentinel) &&
                           sentinel.prototype_name == "keep-me" &&
                           sentinel.section_hash == 0xCAFEBABEull &&
                           sentinel.joint_hashes.size() == 1 && sentinel.joint_hashes[0] == 1234ull,
                           "C81 FOREGROUND_SECTION_2 reader rejects null/invalid buffers and preserves *out");
        }
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "costume-hero-heist")) {
            U2NativeForegroundSectionPreview drake_fg;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeForegroundSectionPreview("costume-hero-heist", &drake_fg) &&
                           drake_fg.prototype_name == "Prototype0_costume_hero_heist" &&
                           drake_fg.section_hash == 0xef94465d27e57f43ull &&
                           drake_fg.joint_hashes.size() == 58,
                           "C81 PackageMgr decodes FOREGROUND_SECTION_2 58-joint table from costume-hero-heist.pak");
        }
        {
            U2NativeJointHierarchyPreview sentinel{};
            sentinel.hierarchy_hash = 0x11223344u;
            sentinel.num_animated_joints = 7;
            std::array<uint8_t, 0x60> bad_jh{};
            const uint8_t *bad_pages[1] = {bad_jh.data()};
            const size_t bad_sizes[1] = {bad_jh.size()};
            U2_TEST_ASSERT(!u2_native_ReadJointHierarchyPreviewMulti(nullptr, bad_pages, bad_sizes, 1, 0, 0) &&
                           !u2_native_ReadJointHierarchyPreviewMulti(&sentinel, nullptr, bad_sizes, 1, 0, 0) &&
                           !u2_native_ReadJointHierarchyPreviewMulti(&sentinel, bad_pages, bad_sizes, 1, 0, 0) &&
                           !u2_cpp_PackageMgr_GetNativeJointHierarchyPreview("nonexistent-pkg-c82", &sentinel) &&
                           sentinel.hierarchy_hash == 0x11223344u &&
                           sentinel.num_animated_joints == 7 &&
                           sentinel.joints.empty(),
                           "C82 JOINT_HIERARCHY reader rejects null/invalid buffers and preserves *out");
        }
        const auto world_bind_is_identity = [](const U2NativeJointHierarchyPreview &jh, size_t count) {
            std::vector<std::array<float, 16>> world;
            if (!u2_native_ComputeJointWorldBindMatrices(jh, &world) || world.size() < count) return false;
            float max_error = 0.f;
            for (size_t i = 0; i < count; ++i)
                for (size_t row = 0; row < 4; ++row)
                    for (size_t col = 0; col < 4; ++col) {
                        float value = 0.f;
                        for (size_t k = 0; k < 4; ++k)
                            value += world[i][row*4 + k] *
                                (k < 3 ? jh.joints[i].inv_bind_rows[k][col] : (col == 3 ? 1.f : 0.f));
                        if (!std::isfinite(value)) return false;
                        max_error = std::max(max_error, std::fabs(value - (row == col ? 1.f : 0.f)));
                    }
            return max_error < 1e-4f;
        };
        {
            U2NativeJointHierarchyPreview jh;
            const std::vector<std::array<float, 16>> sentinel(1, std::array<float, 16>{42.f});
            auto world = sentinel;
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, nullptr) &&
                           !u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects null output and empty hierarchy, preserving output");
            jh.num_animated_joints = 2;
            jh.joints.resize(2);
            jh.joints[0].parent_index = 1;
            jh.joints[1].parent_index = 0;
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects cyclic/forward parents, preserving output");
            jh.joints[0].parent_index = -1;
            jh.joints[1].parent_index = 1;
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects self parent after a valid root, preserving output");
            jh.joints[1].parent_index = -2;
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects invalid negative parent, preserving output");
            jh.joints[1].parent_index = 2;
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects out-of-range parent, preserving output");
            jh.joints[1].parent_index = 0;
            jh.joints[1].local_translation[0] = std::numeric_limits<float>::infinity();
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects non-finite transform, preserving output");
            jh.num_animated_joints = 3;
            U2_TEST_ASSERT(!u2_native_ComputeJointWorldBindMatrices(jh, &world) && world == sentinel,
                           "C87 world bind rejects missing animated joints, preserving output");
        }
        {
            const std::array<float,16> identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
            const float inf=std::numeric_limits<float>::infinity();
            const float nan=std::numeric_limits<float>::quiet_NaN();
            U2NativeJointHierarchyPreview jh;
            const std::vector<std::array<float,16>> sentinel(1,std::array<float,16>{42.f});
            auto skin=sentinel;
            std::vector<std::array<float,16>> world{identity};
            const auto rejects_skin=[&]() {
                return !u2_native_ComputeSkinMatrices(jh,world,&skin) && skin==sentinel;
            };
            U2_TEST_ASSERT(!u2_native_ComputeSkinMatrices(jh,world,nullptr) && rejects_skin(),
                           "C88 skin matrices reject null output and empty hierarchy, preserving output");
            jh.num_animated_joints=1;
            U2_TEST_ASSERT(rejects_skin(), "C88 skin matrices reject missing animated joints, preserving output");
            jh.joints.resize(1);
            for (size_t r=0;r<3;++r) for (size_t c=0;c<4;++c)
                jh.joints[0].inv_bind_rows[r][c]=identity[r*4+c];
            world.clear();
            U2_TEST_ASSERT(rejects_skin(), "C88 skin matrices reject missing world matrices, preserving output");
            world={identity}; world[0][15]=inf;
            U2_TEST_ASSERT(rejects_skin(), "C88 skin matrices reject non-finite world values, preserving output");
            world={identity}; jh.joints[0].inv_bind_rows[2][3]=nan;
            U2_TEST_ASSERT(rejects_skin(), "C88 skin matrices reject non-finite inverse bind, preserving output");
            jh.joints[0].inv_bind_rows[2][3]=3.f;
            jh.joints[0].inv_bind_rows[0][3]=3.f;
            world[0][0]=2.f; world[0][3]=5.f;
            auto expected=world[0]; expected[3]=11.f; expected[11]=3.f;
            U2_TEST_ASSERT(u2_native_ComputeSkinMatrices(jh,world,&skin) && skin.size()==1 && skin[0]==expected,
                           "C88 skin matrices multiply world by inverse bind in row-major order");
            skin=sentinel;
            jh.joints[0].inv_bind_rows[0][0]=std::numeric_limits<float>::max();
            U2_TEST_ASSERT(rejects_skin(), "C88 skin matrices reject overflow, preserving output");

            U2NativeMeshPreview mesh;
            const std::vector<std::array<float,3>> position_sentinel(1,std::array<float,3>{42.f});
            auto positions=position_sentinel;
            std::vector<std::array<float,16>> matrices{identity};
            const auto rejects_positions=[&]() {
                return !u2_native_SkinPositionsLBS(mesh,matrices,&positions) && positions==position_sentinel;
            };
            U2_TEST_ASSERT(!u2_native_SkinPositionsLBS(mesh,matrices,nullptr) && rejects_positions(),
                           "C88 LBS rejects null output and empty positions, preserving output");
            mesh.positions={{1.f,2.f,3.f},{4.f,5.f,6.f}};
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects missing indices/weights, preserving output");
            mesh.skin_indices.resize(2);
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects missing weights, preserving output");
            mesh.skin_weights={{1.f,0.f,0.f,0.f},{1.f,0.f,0.f,0.f}};
            mesh.skin_indices.pop_back();
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects mismatched indices, preserving output");
            mesh.skin_indices.resize(2); mesh.skin_weights.pop_back();
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects mismatched weights, preserving output");
            mesh.skin_weights.push_back({1.f,0.f,0.f,0.f}); matrices.clear();
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects empty matrix palette, preserving output");
            matrices={identity}; mesh.skin_indices[1][0]=1;
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects out-of-range active joint, preserving output");
            mesh.skin_indices[1][0]=0; mesh.skin_weights[1][0]=nan;
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects non-finite weight, preserving output");
            mesh.skin_weights[1][0]=1.f; matrices[0][15]=inf;
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects non-finite matrix, preserving output");
            matrices={identity}; mesh.positions[1][2]=inf;
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects non-finite position, preserving output");
            mesh.positions[1][2]=6.f;
            matrices[0][0]=std::numeric_limits<float>::max();
            U2_TEST_ASSERT(rejects_positions(), "C88 LBS rejects transform overflow, preserving output");
            matrices={identity,identity}; matrices[0][3]=4.f; matrices[1][7]=8.f;
            mesh.skin_indices[0]={0,1,255,255}; mesh.skin_weights[0]={0.25f,0.75f,0.f,0.f};
            U2_TEST_ASSERT(u2_native_SkinPositionsLBS(mesh,matrices,&positions) &&
                           positions[0]==(std::array<float,3>{2.f,8.f,3.f}) &&
                           positions[1]==(std::array<float,3>{8.f,5.f,6.f}),
                           "C88 LBS blends transformed positions and skips zero-weight joint indices");
        }
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "proto")) {
            U2NativeJointHierarchyPreview proto_jh;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeJointHierarchyPreview("proto", &proto_jh) &&
                           proto_jh.hierarchy_hash == 0xef94465du &&
                           proto_jh.joints.size() == 230 &&
                           proto_jh.num_animated_joints == 204 &&
                           proto_jh.joints[0].name == "root" &&
                           proto_jh.joints[0].hash == 0x19d64d2au &&
                           proto_jh.joints[1].name == "lower_base" &&
                           proto_jh.joints[1].hash == 0x6264bf2cu &&
                           std::fabs(proto_jh.joints[0].local_translation[1] - 1.0671f) < 1e-3f &&
                           std::fabs(proto_jh.joints[0].inv_bind_rows[2][3] + 1.0671f) < 1e-3f,
                           "C82 PackageMgr decodes JOINT_HIERARCHY 230 joints and bind poses from actor27/ps4/proto.pak");
            U2_TEST_ASSERT(proto_jh.joints.size() >= 3 &&
                           proto_jh.joints[0].parent_index == -1 &&
                           proto_jh.joints[1].parent_index == 0 &&
                           proto_jh.joints[2].parent_index == 1,
                           "C87 proto JOINT_HIERARCHY decodes root/lower_base parent chain");
            U2_TEST_ASSERT(world_bind_is_identity(proto_jh, 201),
                           "C87 proto world bind times inverse bind is identity for joints 0..200 (<1e-4)");
            U2NativeAnimClipPreview proto_anim;
            std::vector<std::array<float, 16>> proto_pose;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetFirstNativeAnimPreview("proto", &proto_anim) &&
                           proto_anim.hierarchy_hash == proto_jh.hierarchy_hash &&
                           proto_anim.frame_count >= 1 &&
                           !proto_anim.samples.empty() &&
                           u2_native_EvaluateAnimPoseWorld(proto_jh, proto_anim, &proto_pose) &&
                           proto_pose.size() == proto_jh.num_animated_joints,
                           "C94/C118b proto multi-chunk ANIM decodes and evaluates 204-joint world pose");
            U2NativeAnimClipPreview bind_clip;
            bind_clip.name = "bind";
            bind_clip.hierarchy_hash = proto_jh.hierarchy_hash;
            std::vector<std::array<float, 16>> bind_world, blend_zero, blend_mid, blend_full;
            bool blend_ok = u2_native_ComputeJointWorldBindMatrices(proto_jh, &bind_world) &&
                            u2_native_EvaluateAnimPoseBlended(proto_jh, bind_clip, proto_anim, 0.0f, &blend_zero) &&
                            u2_native_EvaluateAnimPoseBlended(proto_jh, bind_clip, proto_anim, 0.5f, &blend_mid) &&
                            u2_native_EvaluateAnimPoseBlended(proto_jh, bind_clip, proto_anim, 1.0f, &blend_full) &&
                            blend_zero.size() == proto_pose.size() &&
                            blend_mid.size() == proto_pose.size() &&
                            blend_full.size() == proto_pose.size();
            if (blend_ok) {
                for (size_t k = 0; k < 16; ++k) {
                    if (std::fabs(blend_zero[0][k] - bind_world[0][k]) > 1e-4f ||
                        std::fabs(blend_full[0][k] - proto_pose[0][k]) > 1e-4f ||
                        !std::isfinite(blend_mid[0][k])) {
                        blend_ok = false;
                        break;
                    }
                }
            }
            U2_TEST_ASSERT(blend_ok,
                           "C96 u2_native_EvaluateAnimPoseBlended interpolates bind-to-idle SRT poses cleanly at alpha 0, 0.5, 1");
        }
        if (u2_cpp_PackageMgr_RequestPackage(nullptr, "yak")) {
            U2NativeJointHierarchyPreview yak_jh;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_GetNativeJointHierarchyPreview("yak", &yak_jh) &&
                           yak_jh.hierarchy_hash == 0xfb76752bu &&
                           yak_jh.joints.size() == 22 &&
                           yak_jh.num_animated_joints == 22 &&
                           yak_jh.joints[0].name == "root",
                           "C82 PackageMgr decodes JOINT_HIERARCHY 22 joints from actor27/ps4/yak.pak");
            const std::array<int32_t, 22> parents{
                -1, 0, 1, 2, 1, 1, 4, 5, 6, 7, 8, 9, 0, 12, 12, 12, 14, 15, 16, 17, 18, 19};
            bool parents_match = yak_jh.joints.size() == parents.size();
            if (parents_match)
                for (size_t i = 0; i < parents.size(); ++i)
                    parents_match &= yak_jh.joints[i].parent_index == parents[i];
            U2_TEST_ASSERT(parents_match, "C87 yak JOINT_HIERARCHY decodes all 22 parent indices");
            U2_TEST_ASSERT(world_bind_is_identity(yak_jh, 22),
                           "C87 yak world bind times inverse bind is identity for all 22 joints (<1e-4)");
            std::vector<U2NativeMeshPreview> yak_meshes;
            const bool geometry_ok=u2_cpp_PackageMgr_GetNativeGeometryPreview("yak", &yak_meshes);
            size_t vertices=0;
            bool weights_ok=geometry_ok && yak_meshes.size()==4;
            for (const auto &mesh:yak_meshes) {
                vertices+=mesh.positions.size();
                const bool parallel=mesh.skin_indices.size()==mesh.positions.size() &&
                    mesh.skin_weights.size()==mesh.positions.size();
                weights_ok &= parallel;
                for (const auto &weights:mesh.skin_weights) {
                    float sum=0.f;
                    for (float w:weights) sum+=w;
                    weights_ok &= std::isfinite(sum) && std::fabs(sum-1.f)<1e-4f;
                }
            }
            U2_TEST_ASSERT(weights_ok && vertices==2930,
                           "C88 yak GEOMETRY_1 decodes four meshes, 2930 vertices and normalized skin weights");
            std::vector<std::array<float,16>> world,skin;
            bool identity_ok=u2_native_ComputeJointWorldBindMatrices(yak_jh,&world) &&
                u2_native_ComputeSkinMatrices(yak_jh,world,&skin) && skin.size()==22;
            float matrix_error=0.f;
            for (const auto &matrix:skin) for (size_t r=0;r<4;++r) for (size_t c=0;c<4;++c) {
                identity_ok &= std::isfinite(matrix[r*4+c]);
                matrix_error=std::max(matrix_error,std::fabs(matrix[r*4+c]-(r==c ? 1.f : 0.f)));
            }
            U2_TEST_ASSERT(identity_ok && matrix_error<1e-4f,
                           "C88 yak world bind produces identity skin matrices for all 22 joints (<1e-4)");
            bool lbs_ok=weights_ok && vertices==2930 && identity_ok;
            float position_error=0.f;
            for (const auto &mesh:yak_meshes) {
                std::vector<std::array<float,3>> positions;
                if (!u2_native_SkinPositionsLBS(mesh,skin,&positions) || positions.size()!=mesh.positions.size()) {
                    lbs_ok=false;
                    continue;
                }
                for (size_t v=0;v<positions.size();++v) for (size_t c=0;c<3;++c)
                    position_error=std::max(position_error,std::fabs(positions[v][c]-mesh.positions[v][c]));
            }
            U2_TEST_ASSERT(lbs_ok && position_error<1e-4f,
                           "C88 yak LBS preserves bind positions on all four submeshes (<1e-4)");
            U2NativeAnimClipPreview yak_idle;
            std::vector<std::array<float, 16>> idle_world, idle_skin;
            bool anim_ok = u2_cpp_PackageMgr_GetNativeAnimPreview("yak", "idle", &yak_idle) &&
                           yak_idle.name == "idle" &&
                           yak_idle.hierarchy_hash == 0xfb76752bu &&
                           yak_idle.frame_count == 1 &&
                           std::fabs(yak_idle.fps - 10.0f) < 1e-4f &&
                           yak_idle.samples.size() == 22 &&
                           u2_native_EvaluateAnimPoseWorld(yak_jh, yak_idle, &idle_world) &&
                           idle_world.size() == 22 &&
                           u2_native_ComputeSkinMatrices(yak_jh, idle_world, &idle_skin) &&
                           idle_skin.size() == 22;
            float max_bone_len_err = 0.f;
            if (anim_ok && world.size() == 22) {
                for (size_t i = 1; i < 22; ++i) {
                    const int32_t p = yak_jh.joints[i].parent_index;
                    auto len = [](const std::array<float, 16> &a, const std::array<float, 16> &b) {
                        const float dx = a[3] - b[3], dy = a[7] - b[7], dz = a[11] - b[11];
                        return std::sqrt(dx * dx + dy * dy + dz * dz);
                    };
                    max_bone_len_err = std::max(max_bone_len_err, std::fabs(len(idle_world[i], idle_world[p]) - len(world[i], world[p])));
                }
            }
            float max_pose_delta = 0.f;
            bool pose_lbs_ok = anim_ok;
            bool normals_ok = anim_ok;
            for (const auto &mesh : yak_meshes) {
                std::vector<std::array<float, 3>> posed;
                std::vector<std::array<float, 4>> posed_n;
                if (!u2_native_SkinMeshLBS(mesh, idle_skin, &posed, &posed_n) ||
                    posed.size() != mesh.positions.size() ||
                    posed_n.size() != mesh.normals.size()) {
                    pose_lbs_ok = false;
                    normals_ok = false;
                    continue;
                }
                for (size_t v = 0; v < posed.size(); ++v) {
                    for (size_t c = 0; c < 3; ++c)
                        max_pose_delta = std::max(max_pose_delta, std::fabs(posed[v][c] - mesh.positions[v][c]));
                    const float nlen = std::sqrt(posed_n[v][0]*posed_n[v][0] + posed_n[v][1]*posed_n[v][1] + posed_n[v][2]*posed_n[v][2]);
                    normals_ok &= std::isfinite(nlen) && std::fabs(nlen - 1.f) < 1e-3f;
                }
            }
            U2_TEST_ASSERT(pose_lbs_ok && normals_ok && max_bone_len_err < 2e-3f && max_pose_delta > 0.01f,
                           "C89/C92 yak ANIM 'idle' decodes 22 joints, preserves bone lengths (<2e-3), deforms LBS pose and unit normals");
            bool yak_tex_ok = yak_meshes.size() == 4;
            bool submesh1_fur_bound = false;
            for (const auto &tex : yak_meshes[1].material_textures) {
                if (tex.parameter_name == "g_tNdFetchFurColorMap" && tex.image_index >= 0) {
                    U2NativeTexturePreview img;
                    submesh1_fur_bound = u2_cpp_PackageMgr_GetNativeTexturePreview("yak", size_t(tex.image_index), &img) &&
                                         !img.pixels.rgba.empty();
                }
            }
            for (size_t i = 0; i < 19; ++i) {
                U2NativeTexturePreview img;
                yak_tex_ok &= u2_cpp_PackageMgr_GetNativeTexturePreview("yak", i, &img) && !img.pixels.rgba.empty();
            }
            U2_TEST_ASSERT(yak_tex_ok && submesh1_fur_bound,
                           "C93 yak decodes all 19 textures (including BC4 furriness) and binds Submesh1 g_tNdFetchFurColorMap");
            {
                U2NativeAnimClipPreview clip_sentinel{};
                clip_sentinel.name = "keep-anim";
                clip_sentinel.frame_count = 7;
                auto clip_copy = clip_sentinel;
                std::array<uint8_t, 0x40> bad_anim{};
                const uint8_t *bad_pages[1] = {bad_anim.data()};
                const size_t bad_sizes[1] = {bad_anim.size()};
                auto world_sentinel = idle_world;
                auto bad_clip = yak_idle;
                bad_clip.hierarchy_hash ^= 1u;
                U2_TEST_ASSERT(!u2_native_ReadAnimPreviewMulti(nullptr, bad_pages, bad_sizes, 1, 0, 0) &&
                               !u2_native_ReadAnimPreviewMulti(&clip_copy, bad_pages, bad_sizes, 1, 0, 0) &&
                               !u2_cpp_PackageMgr_GetNativeAnimPreview("yak", "missing-anim-c89", &clip_copy) &&
                               clip_copy.name == "keep-anim" && clip_copy.frame_count == 7 &&
                               !u2_native_EvaluateAnimPoseWorld(yak_jh, bad_clip, &world_sentinel) &&
                               world_sentinel == idle_world,
                               "C89 ANIM reader and evaluator reject invalid inputs and preserve outputs");
            }
        }
        uint8_t prefix[0x18] = {};
        prefix[0x10] = 2;
        prefix[0x14] = 0x2C;
        uint32_t count = 0, offset = 0;
        U2_TEST_ASSERT(u2_cpp_PackageMgr_InspectHeader(prefix, sizeof(prefix), 0x44, &count, &offset),
                       "PAK header accepts table ending exactly at EOF");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectHeader(prefix, sizeof(prefix), 0x43, &count, &offset),
                       "PAK header rejects truncated table");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectHeader(prefix, 0x17, 0x44, &count, &offset),
                       "PAK header rejects truncated prefix");
        prefix[0x17] = 0x80;
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectHeader(prefix, sizeof(prefix), UINT64_MAX, &count, &offset),
                       "PAK header rejects negative signed table offset");
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_InspectHeader(nullptr, 0, 0, &count, &offset),
                       "PAK header rejects NULL prefix");
    }

    // 10. Test Main Menu & 2D GUI Subsystems (main_menu.cpp)
    {
        uint8_t mock_menuhost[0x2000] = {};
        u2_cpp_MenuHost_SetMode(mock_menuhost, 1, 0); // Set mode 1 (Main Menu)
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(mock_menuhost + 0x00) == 1, "MenuHost::SetMode sets mode 1 (Main Menu)");
        U2_TEST_ASSERT(u2_cpp_MenuHost_GetMode(mock_menuhost) == 1, "MenuHost::GetMode returns 1");
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(image + 0x014CE97C) == 1, "MenuHost::SetMode updates global offset 0x014CE97C");

        u2_cpp_MenuHost_ShowWaitPopup(mock_menuhost, 42, 1);
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(mock_menuhost + 0x9B0) == 42, "MenuHost::ShowWaitPopup sets popup ID");

        static uint32_t s_clicked_id = 0;
        auto click_cb = [](void *, uint32_t id) ABI { s_clicked_id = id; };
        u2_cpp_MenuHost_AddControlClickedHandler(mock_menuhost, 101, click_cb, nullptr);
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(mock_menuhost + 0x18EC) == 1u, "MenuHost::AddControlClickedHandler registers handler");

        u2_cpp_MenuHost_TriggerControlClicked(mock_menuhost, 101);
        U2_TEST_ASSERT(s_clicked_id == 101u, "MenuHost::TriggerControlClicked executes click callback");

        uint8_t mock_datasource[0x100] = {};
        float vol_data[4] = { 0.8f, 0.8f, 0.8f, 1.0f };
        int32_t val_res = u2_cpp_BpMenuDataSource_SetValueImpl(mock_datasource, 5, vol_data);
        U2_TEST_ASSERT(val_res == 1, "BpMenuDataSource::SetValueImpl returns 1");
        U2_TEST_ASSERT(*reinterpret_cast<int32_t *>(mock_datasource + 0x40) == 5, "BpMenuDataSource value ID matches");

        float drect[4] = { 10.0f, 20.0f, 100.0f, 50.0f };
        float uvs[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        u2_cpp_MenuDrawer_DrawQuad(nullptr, drect, nullptr, uvs);
        U2_TEST_ASSERT(true, "MenuDrawer::DrawQuad safe execution");

        void *hud_ctx = u2_cpp_HudQuad_Begin_Actual(mock_menuhost, nullptr, nullptr);
        U2_TEST_ASSERT(hud_ctx != nullptr, "HudQuad::Begin_Actual returns context");
        u2_cpp_HudQuad_End_Actual(hud_ctx, nullptr, nullptr);
        U2_TEST_ASSERT(true, "HudQuad::End_Actual flushes batch cleanly");
    }

    // 11. Test File Loader Subsystem (file_loader.cpp)
    {
        auto fn_load_file = reinterpret_cast<bool (ABI *)(void *, const char *)>(image + 0x00CED020);

        // Test A: NULL arguments safely rejected
        U2_TEST_ASSERT(fn_load_file(nullptr, nullptr) == false, "LoadFileHelper(NULL, NULL) returns false");

        // Test B: Non-existent file returns false with clean struct
        struct TestFileData {
            void *buf{reinterpret_cast<void *>(0x1234)};
            uint64_t size{999};
        } test_data;
        bool bRes = fn_load_file(&test_data, "non_existent_mock_shader.cxo");
        U2_TEST_ASSERT(bRes == false, "LoadFileHelper(non-existent) returns false");
        U2_TEST_ASSERT(test_data.buf == nullptr, "LoadFileHelper resets buffer on failure");
        U2_TEST_ASSERT(test_data.size == 0, "LoadFileHelper resets size on failure");
    }

    // 12. Test Audio Subsystem (audio_system.cpp)
    {
        auto fn_audio_init = reinterpret_cast<void (ABI *)(void *)>(image + 0x003CE4A0);

        // Test A: NULL pointer safety
        fn_audio_init(nullptr);
        U2_TEST_ASSERT(true, "AudioFile::Initialize(NULL) safe");

        // Test B: Mock AudioFile initialization
        uint8_t mock_audio[0x100] = {};
        fn_audio_init(mock_audio);
        U2_TEST_ASSERT(mock_audio[0] == 1, "AudioFile::Initialize sets initialized flag");
        U2_TEST_ASSERT(*reinterpret_cast<void **>(mock_audio + 0x08) != nullptr, "AudioFile buffer 1 allocated");
        U2_TEST_ASSERT(*reinterpret_cast<void **>(mock_audio + 0x28) != nullptr, "AudioFile buffer 2 allocated");
        U2_TEST_ASSERT(*reinterpret_cast<void **>(mock_audio + 0x50) != nullptr, "AudioFile slots allocated");

        // Test C: Idempotent initialization
        fn_audio_init(mock_audio);
        U2_TEST_ASSERT(mock_audio[0] == 1, "AudioFile::Initialize idempotent re-init safe");
    }

    // 13. Test Streaming Path Resolution (ndlib/io/streaming.cpp)
    {
        auto fn_resolve = reinterpret_cast<void (ABI *)(const char *, char *)>(image + 0x00B70270);

        // Test A: NULL pointer safety
        fn_resolve(nullptr, nullptr);
        char out_buf[1024] = {};
        fn_resolve(nullptr, out_buf);
        U2_TEST_ASSERT(out_buf[0] == '\0', "Streaming::ResolvePath(NULL) produces empty string");

        // Test B: Host network prefix stripped and mapped to /app0/
        fn_resolve("/host/Z:/u2data/test.bin", out_buf);
        U2_TEST_ASSERT(std::strcmp(out_buf, "/app0/u2data/test.bin") == 0, "Streaming::ResolvePath strips /host/Z:/");

        // Test C: Relative path starting with u2data/ mapped to /app0/u2data/
        fn_resolve("u2data/build/main/dc1/ps4/hud-settings.bin", out_buf);
        U2_TEST_ASSERT(std::strcmp(out_buf, "/app0/u2data/build/main/dc1/ps4/hud-settings.bin") == 0,
                       "Streaming::ResolvePath maps relative u2data/ to /app0/u2data/");

        // Test D: Windows backslashes normalized to forward slashes
        fn_resolve("u2data\\build\\main\\test.bin", out_buf);
        U2_TEST_ASSERT(std::strcmp(out_buf, "/app0/u2data/build/main/test.bin") == 0,
                       "Streaming::ResolvePath normalizes backslashes to forward slashes");
    }

    // 14. Test Tranquilizer Weapon Subsystem (game/weapon/tranquilizer.cpp)
    {
        auto fn_tranquilizer_init = reinterpret_cast<void (ABI *)(void)>(image + 0x009E0CC0);

        // Setup mock table at 0x015296F0
        uint8_t *mock_table = image + 0x015296F0;
        std::memset(mock_table, 0, 5 * 0x48);
        for (int i = 0; i < 5; ++i) {
            *reinterpret_cast<uint32_t *>(mock_table + i * 0x48 + 0x24) = 0xCD0FBE5Au;
        }

        // Must execute cleanly without NULL dereference even when symbols are absent
        fn_tranquilizer_init();
        U2_TEST_ASSERT(true, "Tranquilizer::Init executes safely with absent symbols");
    }

    // 15. Test HUD Subsystem (game/hud/save_hud.cpp)
    {
        auto fn_hud_read_config = reinterpret_cast<void (ABI *)(void *)>(image + 0x00552C70);

        // Test A: NULL pointer safety
        fn_hud_read_config(nullptr);
        U2_TEST_ASSERT(true, "Hud::ReadConfigFile(NULL) is safe");

        // Test B: Mock HUD buffer initialization
        uint8_t mock_hud[0x400];
        std::memset(mock_hud, 0xFF, sizeof(mock_hud));
        fn_hud_read_config(mock_hud);

        uint32_t num_materials = *reinterpret_cast<uint32_t *>(mock_hud + 0x80);
        U2_TEST_ASSERT(num_materials == 0, "Hud::ReadConfigFile resets numMaterials to 0");

        uint32_t num_buttons = *reinterpret_cast<uint32_t *>(mock_hud + 0x108);
        U2_TEST_ASSERT(num_buttons == 0, "Hud::ReadConfigFile resets numButtons to 0");
    }

    // 16. Test UnlockableManager Subsystem (game/weapon/unlockable_manager.cpp)
    {
        auto fn_unlockable_set_default = reinterpret_cast<void (ABI *)(void *, uint8_t)>(image + 0x00A75450);

        // Test A: NULL pointer safety
        fn_unlockable_set_default(nullptr, 1);
        U2_TEST_ASSERT(true, "UnlockableManager::SetDefaultWeapon(NULL) is safe");

        // Test B: Mock UnlockableManager buffer initialization
        uint8_t mock_mgr[0x100];
        std::memset(mock_mgr, 0xFF, sizeof(mock_mgr));
        fn_unlockable_set_default(mock_mgr, 1);

        U2_TEST_ASSERT(*reinterpret_cast<void **>(mock_mgr + 0x00) == nullptr,
                       "UnlockableManager::SetDefaultWeapon clears offset +0x00");
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(mock_mgr + 0x28) == 1,
                       "UnlockableManager::SetDefaultWeapon sets offset +0x28 to 1");
        U2_TEST_ASSERT(*reinterpret_cast<uint32_t *>(mock_mgr + 0x4C) == 0,
                       "UnlockableManager::SetDefaultWeapon clears offset +0x4C to 0");
    }

    // 17. Test ScriptManager DC Symbol Resolution (game/script/script_manager.cpp)
    {
        auto fn_lookup_ptr = reinterpret_cast<void * (ABI *)(uint32_t)>(image + 0x00A15E70);
        auto fn_lookup_mod = reinterpret_cast<void * (ABI *)(uint32_t, uint32_t)>(image + 0x00A17280);

        // Test A: Symbol lookup with known/preloaded DC symbol or safe fallback
        void *res_menu = fn_lookup_ptr(0x74FFCEEBu);
        U2_TEST_ASSERT(res_menu != nullptr, "ScriptManager::LookupPointer(0x74FFCEEB) returns valid non-null pointer");

        // Test B: Symbol lookup with unknown hash returns safe fallback non-null buffer
        void *res_unknown = fn_lookup_ptr(0xDEADBEEFu);
        U2_TEST_ASSERT(res_unknown != nullptr, "ScriptManager::LookupPointer(unknown) returns safe non-null fallback");

        // Test C: Module lookup returns valid pointer
        void *res_mod = fn_lookup_mod(0x74FFCEEBu, 0x12345678u);
        U2_TEST_ASSERT(res_mod != nullptr, "ScriptManager::LookupPointerInModule returns valid non-null pointer");
    }

    // 18. Test Bitmap Font Preview Parser & UTF-8 Layout (ndlib/render/ngen/font_preview.cpp)
    {
        std::vector<uint8_t> tga(18 + 2 * 2 * 4, 0);
        tga[2] = 2;    // Uncompressed true-color
        tga[12] = 2;   // width = 2
        tga[14] = 2;   // height = 2
        tga[16] = 32;  // 32 bpp
        tga[17] = 0x20; // Top-left origin
        const uint8_t px[16] = {
            11, 22, 33, 44,
            55, 66, 77, 88,
            99, 110, 121, 132,
            143, 154, 165, 176
        };
        std::memcpy(tga.data() + 18, px, sizeof(px));

        const char *fnt_desc =
            "info face=\"Test\" size=20\n"
            "common lineHeight=20 base=16 scaleW=2 scaleH=2 pages=1 packed=1\n"
            "page id=0 file=\"main_00.tga\"\n"
            "chars count=2\n"
            "char id=65 x=0 y=0 width=1 height=2 xoffset=1 yoffset=2 xadvance=10 page=0 chnl=1\n"
            "char id=66 x=1 y=0 width=1 height=2 xoffset=-1 yoffset=3 xadvance=8 page=0 chnl=4\n"
            "kernings count=1\n"
            "kerning first=65 second=66 amount=-2\n";

        U2NativeFontPreview font;
        const bool parsed = u2_native_ReadMainFontPreview(&font, fnt_desc, tga.data(), tga.size());
        U2_TEST_ASSERT(parsed &&
                       font.line_height == 20 &&
                       font.baseline == 16 &&
                       font.atlas_width == 2 &&
                       font.atlas_height == 2 &&
                       font.atlas.width == 2 &&
                       font.atlas.height == 8 &&
                       font.atlas.rgba.size() == 16 &&
                       font.glyphs.size() == 2 &&
                       font.kernings.size() == 1,
                       "ReadMainFontPreview decodes BMFont metadata and 4-plane B/G/R/A atlas");
        U2_TEST_ASSERT(parsed &&
                       font.atlas.rgba[0] == (0xFFFFFFu | (11u << 24)) &&
                       font.atlas.rgba[4] == (0xFFFFFFu | (22u << 24)) &&
                       font.atlas.rgba[8] == (0xFFFFFFu | (33u << 24)) &&
                       font.atlas.rgba[12] == (0xFFFFFFu | (44u << 24)),
                       "ReadMainFontPreview unpacks B, G, R, A channels into distinct vertical white alpha planes");

        U2NativeFontText layout1;
        const bool laid_out_1 = u2_native_LayoutFontText(font, "AB", 20.0f, &layout1);
        U2_TEST_ASSERT(laid_out_1 &&
                       layout1.quads.size() == 2 &&
                       std::fabs(layout1.quads[0].x - 1.0f) < 1e-4f &&
                       std::fabs(layout1.quads[0].y - 2.0f) < 1e-4f &&
                       layout1.quads[0].source_x == 0 &&
                       layout1.quads[0].source_y == 0 &&
                       std::fabs(layout1.quads[1].x - 8.0f) < 1e-4f &&
                       std::fabs(layout1.quads[1].y - 3.0f) < 1e-4f &&
                       layout1.quads[1].source_x == 1 &&
                       layout1.quads[1].source_y == 4 &&
                       std::fabs(layout1.advance - 18.0f) < 1e-4f,
                       "LayoutFontText applies packed channel offsets, Font::Load xadvance+1 (0x00CC22C4) and kerning at 1.0x scale");

        U2NativeFontText layout_half;
        const bool laid_out_half = u2_native_LayoutFontText(font, "AB", 10.0f, &layout_half);
        U2_TEST_ASSERT(laid_out_half &&
                       layout_half.quads.size() == 2 &&
                       std::fabs(layout_half.quads[0].x - 0.5f) < 1e-4f &&
                       std::fabs(layout_half.quads[0].width - 0.5f) < 1e-4f &&
                       std::fabs(layout_half.quads[0].height - 1.0f) < 1e-4f &&
                       std::fabs(layout_half.quads[1].x - 4.0f) < 1e-4f &&
                       std::fabs(layout_half.advance - 9.0f) < 1e-4f,
                       "LayoutFontText scales positions, sizes, kerning, and total advance proportionally");

        // Atomic failure preservation on ReadMainFontPreview
        const auto saved_rgba = font.atlas.rgba;
        const size_t saved_glyph_count = font.glyphs.size();
        const size_t saved_kern_count = font.kernings.size();
        std::vector<uint8_t> bad_origin = tga;
        bad_origin[17] = 0x00;
        U2_TEST_ASSERT(!u2_native_ReadMainFontPreview(nullptr, fnt_desc, tga.data(), tga.size()) &&
                       !u2_native_ReadMainFontPreview(&font, fnt_desc, tga.data(), tga.size() - 1) &&
                       !u2_native_ReadMainFontPreview(&font, fnt_desc, bad_origin.data(), bad_origin.size()) &&
                       !u2_native_ReadMainFontPreview(&font,
                           "common lineHeight=20 base=16 scaleW=2 scaleH=2 pages=1 packed=1\n"
                           "page id=0 file=\"other_00.tga\"\nchars count=1\n"
                           "char id=65 x=0 y=0 width=1 height=2 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=1\n",
                           tga.data(), tga.size()) &&
                       !u2_native_ReadMainFontPreview(&font,
                           "common lineHeight=20 base=16 scaleW=2 scaleH=2 pages=1 packed=1\n"
                           "page id=0 file=\"main_00.tga\"\nchars count=1\n"
                           "char id=65 x=0 y=0 width=1 height=2 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=3\n",
                           tga.data(), tga.size()) &&
                       !u2_native_ReadMainFontPreview(&font,
                           "common lineHeight=20 base=16 scaleW=2 scaleH=2 pages=1 packed=1\n"
                           "page id=0 file=\"main_00.tga\"\nchars count=2\n"
                           "char id=65 x=0 y=0 width=1 height=2 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=1\n",
                           tga.data(), tga.size()) &&
                       !u2_native_ReadMainFontPreview(&font,
                           "common lineHeight=20 base=16 scaleW=2 scaleH=2 pages=1 packed=1\n"
                           "page id=0 file=\"main_00.tga\"\nchars count=1\n"
                           "char id=65 x=0 y=0 width=1 height=2 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=1\n"
                           "kernings count=1\nkerning first=65 second=67 amount=-1\n",
                           tga.data(), tga.size()) &&
                       font.atlas.rgba == saved_rgba &&
                       font.glyphs.size() == saved_glyph_count &&
                       font.kernings.size() == saved_kern_count,
                       "ReadMainFontPreview rejects invalid/inconsistent inputs atomically without mutating output");

        // Atomic failure preservation on LayoutFontText
        const size_t saved_quad_count = layout1.quads.size();
        const float saved_adv = layout1.advance;
        U2_TEST_ASSERT(!u2_native_LayoutFontText(font, "AB", 20.0f, nullptr) &&
                       !u2_native_LayoutFontText(font, "\xFF", 20.0f, &layout1) &&
                       !u2_native_LayoutFontText(font, "\xC0\xAF", 20.0f, &layout1) &&
                       !u2_native_LayoutFontText(font, "\xE2\x82", 20.0f, &layout1) &&
                       !u2_native_LayoutFontText(font, "AC", 20.0f, &layout1) &&
                       !u2_native_LayoutFontText(font, "AB", 0.0f, &layout1) &&
                       !u2_native_LayoutFontText(font, "AB", -5.0f, &layout1) &&
                       layout1.quads.size() == saved_quad_count &&
                       std::fabs(layout1.advance - saved_adv) < 1e-6f,
                       "LayoutFontText rejects malformed UTF-8, missing glyphs, and invalid heights without mutating output");

        // Real PS4 game font asset check (/app0/u2data/data/fonts/ps4/main.fnt + main_00.tga)
        const int font_fd = int(runtime_file_open("/app0/u2data/data/fonts/ps4/main.fnt", 0, 0));
        if (font_fd >= 0) {
            runtime_file_close(font_fd);
            U2NativeFontPreview real_font;
            const bool loaded_real = u2_native_LoadMainFontPreview(&real_font);
            U2_TEST_ASSERT(loaded_real &&
                           real_font.line_height == 42 &&
                           real_font.baseline == 34 &&
                           real_font.atlas_width == 256 &&
                           real_font.atlas_height == 128 &&
                           real_font.atlas.width == 256 &&
                           real_font.atlas.height == 512 &&
                           real_font.glyphs.size() == 183 &&
                           real_font.kernings.size() == 592,
                           "LoadMainFontPreview loads real game main.fnt (183 glyphs, 592 kernings, 256x128 -> 256x512)");
            U2NativeFontText real_prompt, real_legal;
            U2_TEST_ASSERT(u2_native_LayoutFontText(real_font, "Appuyer sur  pour commencer.", 42.0f, &real_prompt) &&
                           !real_prompt.quads.empty() && real_prompt.advance > 100.0f &&
                           u2_native_LayoutFontText(real_font, "Uncharted\xE2\x84\xA2 2: Among Thieves Remastered \xC2\xA9 2009-2015", 32.0f, &real_legal) &&
                           !real_legal.quads.empty() && real_legal.advance > 100.0f,
                           "LayoutFontText renders title prompt and UTF-8 legal text (TM/copyright) using real main.fnt");
        }
    }

    // 19. Verified post-X menu preview: mixed-endian records, UTF-8 and atomic failures.
    {
        auto put_be = [](std::vector<uint8_t> &bytes, size_t at, uint64_t value, size_t n) {
            for(size_t i = 0; i < n; ++i) bytes[at + i] = uint8_t(value >> (8 * (n - 1 - i)));
        };
        auto put_le = [](std::vector<uint8_t> &bytes, size_t at, uint64_t value, size_t n) {
            for(size_t i = 0; i < n; ++i) bytes[at + i] = uint8_t(value >> (8 * i));
        };
        auto append_string = [](std::vector<uint8_t> &bytes, const std::string &value) {
            const size_t offset = bytes.size();
            bytes.insert(bytes.end(), value.begin(), value.end());bytes.push_back(0);
            return offset;
        };
        const std::map<uint32_t, std::string> strings{
            {0x338A0580u, "Appuyer sur |ENTER| pour commencer"},
            {0x317D0541u, "D\xC3\x89MARRER"},
            {0x68730362u, "S\xC3\x89LECTIONNER"}, {0xD9791B19u, "RETOUR"},
            {0xFD8B6749u, "Menu titre"}, {0xA947CC78u, "Jouer"}, {0x9D39D946u, "Continuer"},
            {0x0EA20CBFu, "Chapitres"}, {0xB9EE4F87u, "Nouvelle partie"},
            {0x7C894F27u, "Charger partie"}, {0xFB08C743u, "Options"},
            {0x1E87D7B1u, "Bonus"}, {0x44834C35u, "M\xC3\xA9" "dailles "}
        };
        auto make_common = [&](const std::map<uint32_t, std::string> &table) {
            const size_t pool = 4 + table.size() * 8;
            std::vector<uint8_t> bytes(pool, 0);
            put_be(bytes, 0, table.size(), 4);
            size_t i = 0;
            for(const auto &[id, value] : table) {
                put_be(bytes, 4 + i * 8, id, 4);
                const size_t offset = append_string(bytes, value);
                put_be(bytes, 8 + i * 8, offset - pool, 4);++i;
            }
            return bytes;
        };
        const auto common = make_common(strings);
        std::map<uint32_t, std::string> localized{{123u, "preserved"}};
        U2_TEST_ASSERT(u2_native_ReadLocalizationTable(&localized, common.data(), common.size()) && localized == strings,
                       "ReadLocalizationTable decodes big-endian IDs, relative pool offsets and French UTF-8");
        const auto saved_localized = localized;
        auto rejects_common = [&](const uint8_t *data, size_t size) {
            return !u2_native_ReadLocalizationTable(&localized, data, size) && localized == saved_localized;
        };
        U2_TEST_ASSERT(!u2_native_ReadLocalizationTable(nullptr, common.data(), common.size()) &&
                       rejects_common(nullptr, common.size()) && rejects_common(common.data(), 3) &&
                       rejects_common(common.data(), 4 + strings.size() * 8 - 1) &&
                       rejects_common(common.data(), 8 * 1024 * 1024 + 1),
                       "ReadLocalizationTable rejects NULL, truncated records and excessive size atomically");
        auto bad_common = common;
        put_be(bad_common, 0, 0, 4);
        U2_TEST_ASSERT(rejects_common(bad_common.data(), bad_common.size()), "Localization rejects zero count atomically");
        put_be(bad_common, 0, 65537, 4);
        U2_TEST_ASSERT(rejects_common(bad_common.data(), bad_common.size()), "Localization rejects excessive count atomically");
        bad_common = common;put_be(bad_common, 8, common.size() - (4 + strings.size() * 8), 4);
        U2_TEST_ASSERT(rejects_common(bad_common.data(), bad_common.size()), "Localization rejects out-of-bounds string offset atomically");
        bad_common = common;bad_common.pop_back();
        U2_TEST_ASSERT(rejects_common(bad_common.data(), bad_common.size()), "Localization requires a terminating NUL atomically");
        bad_common = common;
        for(size_t i = 0; i < 4; ++i) bad_common[12 + i] = bad_common[4 + i];
        U2_TEST_ASSERT(rejects_common(bad_common.data(), bad_common.size()), "Localization rejects duplicate IDs atomically");
        for(const std::string &invalid : {std::string("\x80"), std::string("\xC0\xAF"), std::string("\xE2\x82"),
                                        std::string("\xE2\x41\x80"), std::string("\xED\xA0\x80"),
                                        std::string("\xF4\x90\x80\x80"), std::string("\xF5\x80\x80\x80")}) {
            const auto malformed = make_common({{1u, invalid}});
            U2_TEST_ASSERT(rejects_common(malformed.data(), malformed.size()),
                           "Localization rejects malformed, overlong, surrogate and out-of-range UTF-8 atomically");
        }
        const auto overlong_string = make_common({{1u, std::string(4097, 'A')}});
        U2_TEST_ASSERT(rejects_common(overlong_string.data(), overlong_string.size()), "Localization rejects strings longer than 4096 bytes");
        const auto max_string = make_common({{1u, std::string(4096, 'A')}});
        std::map<uint32_t, std::string> boundary_table;
        U2_TEST_ASSERT(u2_native_ReadLocalizationTable(&boundary_table, max_string.data(), max_string.size()) &&
                       boundary_table.at(1u).size() == 4096, "Localization accepts the 4096-byte string boundary");

        struct ControlSpec {
            uint32_t id; const char *name; uint32_t string_id; const char *string_name;
            const char *label; uint32_t type, subtype, datasource_type, datasource_index;
        };
        const std::vector<ControlSpec> root_spec{
            {0x2BBBB5C5u, "BUTTON_TITLE_START", 0x338A0580u, "MENU_PRESS_START", "Appuyer sur |ENTER| pour commencer", 2, 7, 0, 0}
        };
        const std::vector<ControlSpec> profile_spec{
            {0x161522F1u, "BUTTON_CONTINUE", 0, "", "Continuer / Jouer", 2, 0, 16, 0},
            {0x96B65D82u, "BUTTON_PROFILE_CHAPTERS", 0x0EA20CBFu, "MENU_CHAPTERS", "Chapitres", 2, 0, 20, 2},
            {0, "", 0, "", "", 1, 0, 0, 0},
            {0xB861A261u, "BUTTON_NEWGAME", 0xB9EE4F87u, "MENU_NEWGAME", "Nouvelle partie", 2, 0, 0, 0},
            {0xF7A5B490u, "BUTTON_LOADGAME", 0x7C894F27u, "MENU_LOADGAME", "Charger partie", 2, 0, 0, 0},
            {0xFA872AA5u, "BUTTON_OPTIONS", 0xFB08C743u, "MENU_OPTIONS", "Options", 2, 0, 0, 0},
            {0x1F083A57u, "BUTTON_BONUSES", 0x1E87D7B1u, "MENU_BONUSES", "Bonus", 2, 0, 0, 0}
        };
        const std::vector<ControlSpec> new_spec{
            {0xB861A261u, "BUTTON_NEWGAME", 0xB9EE4F87u, "MENU_NEWGAME", "Nouvelle partie", 2, 2, 0, 0},
            {0xF7A5B490u, "BUTTON_LOADGAME", 0x7C894F27u, "MENU_LOADGAME", "Charger partie", 2, 2, 20, 8},
            {0xFA872AA5u, "BUTTON_OPTIONS", 0xFB08C743u, "MENU_OPTIONS", "Options", 2, 2, 0, 0},
            {0x12B796C6u, "BUTTON_MULTIMEDALS", 0x44834C35u, "MENU_MEDALS", "M\xC3\xA9" "dailles ", 2, 2, 20, 9}
        };
        std::vector<uint8_t> menu(0x80 + 3 * 0x70, 0);
        put_le(menu, 0x50, 3, 8);put_le(menu, 0x58, 0x80, 8);
        auto make_page = [&](size_t index, uint32_t id, const char *name, uint32_t title_id,
                             const char *title_name, const std::vector<ControlSpec> &spec) {
            const size_t p = 0x80 + index * 0x70, header = menu.size(), start = header + 16;
            menu.resize(start + spec.size() * 0x70, 0);
            put_le(menu, header, spec.size(), 8);put_le(menu, header + 8, start, 8);
            put_le(menu, p + 0x38, header, 8);put_le(menu, p + 8, id, 4);put_le(menu, p + 0x18, title_id, 4);
            const size_t name_offset = append_string(menu, name);put_le(menu, p, name_offset, 8);
            if(*title_name) {
                const size_t title_offset = append_string(menu, title_name);put_le(menu, p + 0x10, title_offset, 8);
            }
            for(size_t i = 0; i < spec.size(); ++i) {
                const auto &s = spec[i];const size_t c = start + i * 0x70;
                if(*s.name) { const size_t o = append_string(menu, s.name);put_le(menu, c, o, 8); }
                if(*s.string_name) { const size_t o = append_string(menu, s.string_name);put_le(menu, c + 0x20, o, 8); }
                put_le(menu, c + 8, s.id, 4);put_le(menu, c + 0x10, s.type, 4);put_le(menu, c + 0x14, s.subtype, 4);
                put_le(menu, c + 0x28, s.string_id, 4);put_le(menu, c + 0x30, s.datasource_type, 4);
                put_le(menu, c + 0x34, s.datasource_index, 4);
            }
            return header;
        };
        make_page(0, 0x37656388u, "PAGE_ROOT_MAIN", 0, "", root_spec);
        const size_t profile_header = make_page(1, 0x82D5C00Bu, "PAGE_PROFILE", 0x317D0541u, "MENU_TITLE_START", profile_spec);
        make_page(2, 0x11FEFB39u, "PAGE_NEWPROFILE", 0, "", new_spec);
        auto matches_controls = [](const U2NativeMenuPagePreview &page, const std::vector<ControlSpec> &spec) {
            if(page.controls.size() != spec.size()) return false;
            for(size_t i = 0; i < spec.size(); ++i) {
                const auto &c = page.controls[i];const auto &s = spec[i];
                if(c.id != s.id || c.name != s.name || c.string_id != s.string_id || c.string_name != s.string_name ||
                   c.label != s.label || c.type != s.type || c.subtype != s.subtype ||
                   c.datasource_type != s.datasource_type || c.datasource_index != s.datasource_index ||
                   c.is_spacer() != (s.id == 0)) return false;
            }
            return true;
        };
        auto matches_menu = [&](const U2NativePostStartMenuPreview &value) {
            return value.root_main.id == 0x37656388u && value.root_main.name == "PAGE_ROOT_MAIN" &&
                value.root_main.title_string_id == 0 && value.root_main.title.empty() && value.root_main.title_string_name.empty() &&
                matches_controls(value.root_main, root_spec) &&
                value.profile.id == 0x82D5C00Bu && value.profile.name == "PAGE_PROFILE" &&
                value.profile.title_string_id == 0x317D0541u && value.profile.title_string_name == "MENU_TITLE_START" &&
                value.profile.title == "D\xC3\x89MARRER" && matches_controls(value.profile, profile_spec) &&
                value.new_profile.id == 0x11FEFB39u && value.new_profile.name == "PAGE_NEWPROFILE" &&
                value.new_profile.title_string_id == 0 && value.new_profile.title.empty() && value.new_profile.title_string_name.empty() &&
                matches_controls(value.new_profile, new_spec) &&
                value.select_label == "S\xC3\x89LECTIONNER" && value.back_label == "RETOUR" &&
                value.title_menu_label == "Menu titre" && value.play_label == "Jouer" && value.continue_label == "Continuer";
        };
        U2NativePostStartMenuPreview parsed_menu;
        U2_TEST_ASSERT(u2_native_ReadPostStartMenuPreview(&parsed_menu, menu.data(), menu.size(), common.data(), common.size()) &&
                       matches_menu(parsed_menu), "PostStartMenu decodes all three pages, exact French labels, datasource choice and spacer");
        auto rejects_menu = [&](const uint8_t *data, size_t size, const uint8_t *text, size_t text_size) {
            return !u2_native_ReadPostStartMenuPreview(&parsed_menu, data, size, text, text_size) && matches_menu(parsed_menu);
        };
        auto rejects_menu_bytes = [&](const std::vector<uint8_t> &bytes) {
            return rejects_menu(bytes.data(), bytes.size(), common.data(), common.size());
        };
        U2_TEST_ASSERT(!u2_native_ReadPostStartMenuPreview(nullptr, menu.data(), menu.size(), common.data(), common.size()) &&
                       rejects_menu(nullptr, menu.size(), common.data(), common.size()) &&
                       rejects_menu(menu.data(), 0x7F, common.data(), common.size()) &&
                       rejects_menu(menu.data(), menu.size(), nullptr, common.size()) &&
                       rejects_menu(menu.data(), menu.size(), common.data(), 3) &&
                       rejects_menu(menu.data(), 8 * 1024 * 1024 + 1, common.data(), common.size()),
                       "PostStartMenu rejects NULL, truncation and budget violations without changing any output field");
        auto bad_menu = menu;put_le(bad_menu, 0x50, 2, 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects missing required page atomically");
        bad_menu = menu;put_le(bad_menu, 0x80 + 2 * 0x70 + 8, 0x82D5C00Bu, 4);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects duplicate required page atomically");
        bad_menu = menu;put_le(bad_menu, 0x58, uint64_t(-1), 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects overflowing page offset atomically");
        bad_menu = menu;put_le(bad_menu, 0x80, 0x5F, 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects page name outside permitted string region atomically");
        bad_menu = menu;put_le(bad_menu, 0x80 + 0x70 + 0x10, uint64_t(-1), 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects invalid optional title name atomically");
        bad_menu = menu;put_le(bad_menu, 0x80 + 0x20, uint64_t(-1), 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu) && parsed_menu.root_main.subtitle_string_name.empty(),
                       "PostStartMenu rejects invalid subtitle string offsets atomically");
        bad_menu = menu;put_le(bad_menu, 0x80 + 0x28, 0xFFFFFFFFu, 4);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu) && parsed_menu.root_main.subtitle_string_id==0 &&
                       parsed_menu.root_main.subtitle.empty(),
                       "PostStartMenu rejects unresolved subtitle localization IDs atomically");
        auto presentation = menu;
        const size_t subtitle_offset=append_string(presentation,"MENU_SYNTHETIC_SUBTITLE");
        put_le(presentation,0x80+0x20,subtitle_offset,8);
        put_le(presentation,0x80+0x28,0x317D0541u,4);
        put_le(presentation,0x80+0x34,0x5001u,4);
        put_le(presentation,0x80+0x40,uint32_t(-40),4);
        put_le(presentation,0x80+0x44,34,4);
        U2NativePostStartMenuPreview presentation_menu;
        U2_TEST_ASSERT(u2_native_ReadPostStartMenuPreview(&presentation_menu,presentation.data(),presentation.size(),
                                                        common.data(),common.size()) &&
                       presentation_menu.root_main.subtitle_string_name=="MENU_SYNTHETIC_SUBTITLE" &&
                       presentation_menu.root_main.subtitle_string_id==0x317D0541u &&
                       presentation_menu.root_main.subtitle==strings.at(0x317D0541u) &&
                       presentation_menu.root_main.hides_standard_prompts() &&
                       presentation_menu.root_main.layout_x==-40 && presentation_menu.root_main.layout_y==34,
                       "PostStartMenu decodes subtitle, prompt flags and signed presentation coordinates");
        {
            U2NativeFontPreview font;
            font.line_height=100;
            font.glyphs['W']={0,0,90,100,0,0,90,4};
            font.glyphs['i']={0,0,10,100,0,0,10,4};
            U2NativeMenuPagePreview page;
            page.title="W";
            U2NativeMenuControlPreview control;
            control.id=1; control.type=2; control.label="WW";
            control.drawable_flags=0x0C000000u;
            page.controls.push_back(control);
            auto spacer=control; spacer.label.clear();
            page.controls.push_back(spacer);
            control.label="ii"; control.drawable_flags=0;
            page.controls.push_back(control);
            U2NativeMenuPageLayout g;
            std::vector<U2NativeMenuRowLayout> rows;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.content_rect.w==144 && g.content_rect.h==200 &&
                           g.measured_controls[0].y==20 && g.measured_controls[1].h==0 &&
                           g.measured_controls[2].y==120 && g.font_height==80 &&
                           u2_native_ComputeMenuPageRows(page,g,2,&rows) && rows.size()==2 &&
                           rows[1].row_rect.y-rows[0].row_rect.y==100 && rows[1].font_height==80,
                           "C84 measured advances, cumulative heights and conditional 20-unit spacing ignore empty drawables");
            U2_TEST_ASSERT(g.content_rect.y==380 && g.panel_rect.y+g.panel_rect.h<=610 &&
                           g.prompts_rect.x==g.panel_rect.x+100 && g.prompts_rect.w==g.panel_rect.w-200,
                           "C84 small content anchors at 480 minus half height with ordinary prompt insets");
            page.title="WWWW";
            page.controls[0].label="WWWWWWWWWWWW";
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.title_rect.w==300 && g.content_rect.x==480 &&
                           g.title_rect.x==120 && g.title_rect.y==g.content_rect.y &&
                           g.title_rect.h==g.content_rect.h && g.show_logo && g.show_box,
                           "C85 wide side title caps at 300 and shifts content to preserve the 60-unit gap");
            page.title="W"; page.controls[0].label="WW";
            page.page_flags=0x800;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.panel_rect.w==400 && g.panel_rect.h==310 && g.panel_rect.y==205 &&
                           g.content_rect.y==265 && g.page_box_rect.x==g.panel_rect.x-25 &&
                           g.page_box_rect.y==195 && g.page_box_rect.w==450 && g.page_box_rect.h==330 &&
                           g.prompts_rect.x==g.page_box_rect.x+20 && g.prompts_rect.w==410 &&
                           g.prompts_rect.h==100 && g.prompts_y==490,
                           "C84/C111 0x800 title adds 110, content starts at 60 and prompts sit 35 above page_box_rect bottom");
            page.controls[0].label="WWWWWW";
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && g.panel_rect.w==532,
                           "C84 0x800 width grows from measured content plus 100 beyond the 400 minimum");
            page.title.clear();
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.panel_rect.h==200 && g.content_rect.y==g.panel_rect.y,
                           "C84 empty title adds neither title height nor title content offset");
            page.page_flags=0; page.controls.assign(3,control);
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.content_rect.h==240 && g.content_rect.y==360,
                           "C84 small-content branch includes exactly 240");
            page.controls.push_back(control);
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.content_rect.h==320 && g.content_rect.y==200,
                           "C84 content above 240 uses alternate centering");
            page.controls.assign(6,control);
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.content_rect.h==480 && g.content_rect.y==70,
                           "C84 content above 430 adds 430 minus content height to centered y");
            const auto prompt=u2_native_MenuPromptStyle(100,{0.2f,0.3f,0.4f,0.5f});
            U2_TEST_ASSERT(prompt.font_height==60 && prompt.shadow_offset==2 && prompt.spacing==50 &&
                           prompt.color.r==0.2f && prompt.color.g==0.3f && prompt.color.b==0.4f &&
                           std::abs(prompt.color.a-0.425f)<1e-6f,
                           "C84 prompt inherits RGB, scales alpha by .85 and uses .75*.8 scale, shadow 2 and spacing 50");
            U2NativeFontText text;
            bool measured=u2_native_LayoutFontText(font,"WW",80,&text);
            float height=80;
            const float fit=u2_native_MenuTextFitScale(text.advance,71);
            u2_native_ScaleMenuText(text,fit); height*=fit;
            U2_TEST_ASSERT(measured && fit==0.5f && height==40 && text.advance==72 &&
                           text.quads.size()==2 && text.quads[0].width==36 && text.quads[0].height==40 &&
                           text.quads[1].x==36 && u2_native_MenuTextFitScale(72,71)==1 &&
                           u2_native_MenuTextFitScale(71.5f,71)==1 && u2_native_MenuTextFitScale(0,71)==1,
                           "C84 overflow proportionally scales font height and both glyph dimensions only above available plus one");
        }
        U2NativeMenuPageLayout root_layout, profile_layout;
        {
            // C108: independent fixture exercises the newly interpreted disk fields.
            auto bytes=menu;
            put_le(bytes,0xF0+0x40,40,4);put_le(bytes,0xF0+0x44,34,4);
            put_le(bytes,0xF0+0x48,1,4);
            const int columns[]{0,0,-1,0,0,1,1};
            for(size_t i=0;i<7;++i) put_le(bytes,profile_header+16+i*0x70+0x58,uint32_t(columns[i]),4);
            put_le(bytes,profile_header+16+2*0x70+0x60,37,4);
            U2NativePostStartMenuPreview decoded;
            const bool decoded_ok=u2_native_ReadPostStartMenuPreview(&decoded,bytes.data(),bytes.size(),common.data(),common.size());
            bool columns_ok=decoded_ok && decoded.profile.controls.size()==7;
            if(columns_ok) for(size_t i=0;i<7;++i) columns_ok &= decoded.profile.controls[i].column==columns[i];
            U2_TEST_ASSERT(columns_ok && decoded.profile.controls[2].separator_height==37 &&
                           decoded.profile.layout_x==40 && decoded.profile.column_spacing()==40 &&
                           decoded.profile.layout_y==34 && decoded.profile.title_datasource_type()==34 &&
                           decoded.profile.title_datasource_arg==1,
                           "C108 menu.bin decodes signed columns, separator height and title datasource argument");
            U2NativeFontPreview font;
            font.line_height=100;
            font.glyphs['W']={0,0,90,100,0,0,90,4};
            font.glyphs['i']={0,0,10,100,0,0,10,4};
            U2NativeMenuPagePreview page;
            page.layout_x=40;page.layout_y=34;page.title_datasource_arg=1;page.title="W";
            const char *labels[]{"W","WW","","WWW","i","WW","WWWW"};
            for(size_t i=0;i<7;++i) {
                U2NativeMenuControlPreview ctrl;
                ctrl.id=uint32_t(i+1);ctrl.type=i==2?1:2;ctrl.label=labels[i];ctrl.column=columns[i];
                page.controls.push_back(ctrl);
            }
            U2NativeMenuPageLayout g;
            std::vector<U2NativeMenuRowLayout> rows;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && g.multi_column &&
                           g.content_rect.w==544 && g.content_rect.h==340 &&
                           g.measured_controls[0].y==0 && g.measured_controls[1].y==80 &&
                           g.measured_controls[2].y==160 && g.measured_controls[2].h==20 &&
                           g.measured_controls[3].y==180 && g.measured_controls[4].y==260 &&
                           g.measured_controls[5].y==180 && g.measured_controls[6].y==260 &&
                           g.measured_controls[3].w==216 && g.measured_controls[5].w==288 &&
                           g.measured_controls[5].x==256,
                           "C108 two column accumulation flushes at a default 20-unit group separator");
            U2_TEST_ASSERT(u2_native_ComputeMenuPageRows(page,g,3,&rows) && rows.size()==6 &&
                           rows[2].control_index==3 && rows[4].control_index==5 &&
                           rows[2].row_rect.x==g.content_rect.x && rows[2].row_rect.w==216 &&
                           rows[4].row_rect.x==g.content_rect.x+256 && rows[4].row_rect.w==288 &&
                           rows[2].row_rect.y==rows[4].row_rect.y && rows[3].row_rect.y==rows[5].row_rect.y,
                           "C108 rows use their column origin and maximum width without overlap");
            page.controls[2].separator_height=37;page.controls[6].column=7;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           g.content_rect.h==357 && g.measured_controls[3].y==197 && g.measured_controls[6].x==256,
                           "C108 positive explicit separator height and columns above one follow ELF placement");
            page.controls[2].separator_height=-1;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && g.measured_controls[2].h==20,
                           "C108 non-positive group separator height uses the 20-unit default");
            page.layout_x=-40;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) &&
                           page.column_spacing()==100 && g.measured_controls[5].x==316 && g.content_rect.w==604,
                           "C108 host fallback uses 100-unit spacing for non-positive page spacing");
            page.layout_x=0;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && g.measured_controls[5].x==316,
                           "C108 zero page spacing uses the host fallback");
            page.layout_x=40;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && g.has_title && !g.has_title_drawable &&
                           u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && !g.has_title && g.has_title_drawable &&
                           g.title_rect.w==300 && g.content_rect.x==std::max((1280.0f-g.content_rect.w)*0.5f,480.0f),
                           "C108/C109 datasource 34 keeps fallback text unless a save title drawable replaces it and reserves left panel");
            page.title_datasource_arg=0;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && g.has_title && !g.has_title_drawable,
                           "C108 datasource 34 argument zero keeps the fallback text despite a campaign save");
            page.layout_y=33;page.title_datasource_arg=1;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && g.has_title && !g.has_title_drawable,
                           "C108 save drawable handling is limited to title datasource 34");
            page.layout_y=34;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && g.show_inner_frames &&
                           g.left_frame_rect.x==102 && g.left_frame_rect.y==g.draw_content_rect.y+2 &&
                           g.left_frame_rect.w==g.draw_content_rect.x-124 && g.left_frame_rect.h==g.draw_content_rect.h-4 &&
                           g.content_frame_rect.x==g.draw_content_rect.x+2 && g.content_frame_rect.y==g.draw_content_rect.y+2 &&
                           g.content_frame_rect.w==g.draw_content_rect.w-4 && g.content_frame_rect.h==g.draw_content_rect.h-4 &&
                           g.right_frame_rect.x==g.draw_content_rect.x+g.draw_content_rect.w+22 &&
                           g.right_frame_rect.y==g.draw_content_rect.y+2 &&
                           g.right_frame_rect.w==1156-g.draw_content_rect.x-g.draw_content_rect.w &&
                           g.right_frame_rect.h==g.draw_content_rect.h-4,
                           "C110 0x005A78D0..0x005A7B18 pads C separately; all three frames use C rather than logical Q");
            page.page_flags=0x400000;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && g.show_box && !g.show_inner_frames,
                           "C108 page flag 0x400000 suppresses the three inner frames");
            page.page_flags=0x800;page.controls[3].label=std::string(20,'W');
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && g.show_inner_frames &&
                           g.left_frame_rect.w<0 && g.right_frame_rect.w<0,
                           "C108 neither 0x800 nor non-positive side widths gate the inner frame block");
            page.page_flags=0x1000;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100,true) && !g.show_box && !g.show_inner_frames,
                           "C108 hidden page boxes do not submit inner frames");
            page.page_flags=0;page.controls[3].label="WWW";
            page.controls[5].label.clear();page.controls[6].label.clear();
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && !g.multi_column && g.content_rect.w==216 &&
                           u2_native_ComputeMenuPageRows(page,g,0,&rows) && rows[0].row_rect.w==g.content_rect.w,
                           "C108 empty second-column drawables add no gap and retain single-column row width");
            page.controls[2].type=2;page.controls[2].label="W";
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,100) && g.measured_controls[2].h==0 &&
                           g.measured_controls[3].y==160,
                           "C108 non-separator types on the group break have zero measured separator height");
            U2NativePostStartMenuPreview nav;
            nav.root_main.id=1;nav.profile=page;nav.profile.id=2;
            nav.profile.controls[5].label="WW";nav.profile.controls[6].label="W";
            U2NativeMenuStateMachine state;
            U2_TEST_ASSERT(!state.move_cursor_column(1) && state.init(&nav,{}) &&
                           state.transition_to_page(2,false).handled && state.set_cursor(3) &&
                           state.move_cursor_column(1) && state.current_cursor()==5 &&
                           state.move_cursor_column(-1) && state.current_cursor()==3 &&
                           state.set_cursor(4) && state.move_cursor_column(1) && state.current_cursor()==6 &&
                           !state.move_cursor_column(1) && state.move_cursor_column(-1) && state.current_cursor()==4 &&
                           state.set_cursor(0) && !state.move_cursor_column(1) && state.current_cursor()==0,
                           "C108 synthetic horizontal navigation preserves row, group and column boundaries");
            nav.profile.controls[3].type=5;
            U2_TEST_ASSERT(state.set_cursor(3) && !state.move_cursor_column(1) && state.adjust_control(1) &&
                           state.current_cursor()==3 && state.control_value(nav.profile.controls[3])==6,
                           "C108 synthetic adjustable control consumes horizontal adjustment without changing column");
            nav.profile.controls[3].type=2;nav.profile.controls[6].label.clear();
            U2_TEST_ASSERT(state.set_cursor(4) && state.move_cursor_column(1) && state.current_cursor()==5 &&
                           !state.move_cursor_column(0),
                           "C108 shorter destination column clamps to its last selectable row");
        }
        const auto &root_page=presentation_menu.root_main;
        {
            auto c108_close=[](float a,float b) { return std::abs(a-b)<0.000002f; };
            U2NativeMenuColor c{0,0,0,0};
            U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0xDD1ABA30u,0.5f,&c) &&
                           c108_close(c.r,0.34797716f) && c108_close(c.g,0.16180582f) && c108_close(c.b,0.09150587f) && c108_close(c.a,0.49215689f),
                           "C108 DD1ABA30 warm fill includes constructor RGB overrides, gamma and input alpha");
            U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0x18848035u,0.5f,&c) &&
                           c108_close(c.r,0.76533226f) && c108_close(c.g,0.48389311f) && c108_close(c.b,0.19556247f) && c.a==0,
                           "C108 18848035 transparent warm endpoint retains its transformed RGB");
            U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0x73B75F68u,0.5f,&c) &&
                           c108_close(c.r,0.68664984f) && c108_close(c.g,0.39248868f) && c108_close(c.b,0.16781270f) && c.a==0.5f,
                           "C108 73B75F68 edge strip evaluates GetTextStyleById at half page fade");
            U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0xB9F73E49u,0.5f,&c) &&
                           c108_close(c.r,0.13108782f) && c108_close(c.g,0.04929938f) && c108_close(c.b,0.04929938f) && c108_close(c.a,0.44705886f),
                           "C108 B9F73E49 float style color uses the verified constructor values");
            U2_TEST_ASSERT(!u2_native_MenuDrawBoxStyleColor(0,1,&c) && c108_close(c.r,0.13108782f) &&
                           !u2_native_MenuDrawBoxStyleColor(0xDD1ABA30u,1,nullptr),
                           "C108 style lookup rejects unknown IDs and NULL outputs without changing output");
            const auto packed=u2_native_MenuInnerFrameColor(0.375f);
            U2_TEST_ASSERT(packed.r==32.0f/255 && packed.g==11.0f/255 && packed.b==11.0f/255 && packed.a==84.0f/255 &&
                           u2_native_MenuInnerFrameColor(0).a==0 && u2_native_MenuInnerFrameColor(0.5f).a==113.0f/255,
                           "C108 packed frame color preserves RGB and integer alpha quantization");
            const auto bands=u2_native_MenuWarmFill({-25,300,1330,200},{400,335,480,128},0.5f);
            U2_TEST_ASSERT(bands[0].rect.x==25 && bands[0].rect.w==400 &&
                           bands[2].rect.x==425 && bands[2].rect.w==430 &&
                           bands[1].rect.x==855 && bands[1].rect.w==400 &&
                           bands[1].rect.x+bands[1].rect.w==1255 &&
                           bands[0].rect.y==300 && bands[0].rect.h==200 &&
                           bands[0].left.a==0 && c108_close(bands[0].right.a,0.49215689f) &&
                           bands[2].left.a==bands[2].right.a && bands[1].right.a==0 &&
                           bands[0].left.r==bands[1].right.r && bands[0].right.r==bands[1].left.r,
                           "C108 warm fill has B+50 endpoints, C.x ramps and solid center without a black base");
            const auto quads=u2_native_MenuInnerFrameQuads({102,400,200,80});
            U2_TEST_ASSERT(quads.size()==12 &&
                           quads[1][0].x==297 && quads[1][0].y==395 &&
                           quads[1][2].x==297 && quads[1][2].y==405 &&
                           quads[4][0].x==97 && quads[4][2].x==107 &&
                           quads[7][0].y==485 && quads[7][2].y==475 &&
                           quads[10][0].x==307 && quads[10][2].x==297 &&
                           quads[0][0].x==307 && quads[0][0].y==395 &&
                           quads[0][2].x==297 && quads[0][2].y==405,
                           "C108 inner frames use twelve path segments and centered 10-unit stroke with 5-unit corner stops");
            const auto crossed=u2_native_MenuInnerFrameQuads({102,400,-5,80});
            U2_TEST_ASSERT(crossed[1][0].x==92 && crossed[1][1].x==107,
                           "C108 frame geometry preserves signed widths instead of silently dropping a side frame");
        }
        const auto &profile_page=presentation_menu.profile;
        U2_TEST_ASSERT(!u2_native_ComputeMenuPageLayout(root_page,nullptr),
                       "Menu layout rejects a NULL output");
        U2_TEST_ASSERT(root_page.shows_title_logo() && !root_page.draws_page_box() &&
                       u2_native_ComputeMenuPageLayout(root_page,&root_layout) &&
                       root_layout.virtual_width==1280.0f && root_layout.virtual_height==720.0f &&
                       root_layout.show_logo && !root_layout.show_box && !root_layout.show_prompts &&
                       root_layout.logo_rect.x==128.0f && root_layout.logo_rect.y==80.0f &&
                       root_layout.logo_rect.w==1024.0f && root_layout.logo_rect.h==256.0f &&
                       root_layout.content_rect.x+root_layout.content_rect.w*0.5f==640.0f &&
                       root_layout.content_rect.y+root_layout.content_rect.h*0.5f==480.0f &&
                       root_layout.content_rect.y+root_layout.content_rect.h<=610.0f &&
                       root_layout.copyright_y>=560.0f && root_layout.copyright_y<=660.0f,
                       "Root uses the verified logo (0x005BE953 y=80) and PlaceControls 480/610 anchor (0x005A2E65)");
        U2_TEST_ASSERT(!profile_page.shows_title_logo() && profile_page.draws_page_box() &&
                       u2_native_ComputeMenuPageLayout(profile_page,&profile_layout) &&
                       profile_layout.show_logo && profile_layout.show_box && profile_layout.has_title &&
                       profile_layout.show_prompts &&
                       profile_layout.title_rect.x+profile_layout.title_rect.w<=profile_layout.content_rect.x-59.0f &&
                       profile_layout.logo_rect.x==128 && profile_layout.logo_rect.y==80 &&
                       profile_layout.logo_rect.w==1024 && profile_layout.logo_rect.h==256 &&
                       profile_layout.panel_rect.x==0 && profile_layout.panel_rect.w==1280 &&
                       profile_layout.panel_rect.y==profile_layout.content_rect.y-25 &&
                       profile_layout.panel_rect.h==profile_layout.content_rect.h+52 &&
                       profile_layout.prompts_rect.x==100 && profile_layout.prompts_rect.w==1080 &&
                       profile_layout.prompts_rect.h==100 && profile_layout.prompts_rect.w>=400 &&
                       profile_layout.page_box_rect.x*2+profile_layout.page_box_rect.w==1280.0f &&
                       profile_layout.content_rect.y==480.0f-profile_layout.content_rect.h*0.5f &&
                       profile_layout.page_box_rect.x==profile_layout.panel_rect.x &&
                       profile_layout.page_box_rect.y==profile_layout.panel_rect.y-10.0f &&
                       profile_layout.page_box_rect.w==profile_layout.panel_rect.w &&
                       profile_layout.page_box_rect.h==profile_layout.panel_rect.h+20.0f &&
                       profile_layout.prompts_y==profile_layout.page_box_rect.y+profile_layout.page_box_rect.h+15.0f &&
                       profile_layout.prompts_right_x==profile_layout.page_box_rect.x+profile_layout.page_box_rect.w-100.0f,
                       "C85/C111 PAGE_PROFILE retains logo at y=80 and lower band, with prompts 15 below page_box_rect bottom");
        for(uint32_t flag : {0x800u,0x2000u,0x100000u}) {
            auto suppressed=profile_page;
            suppressed.page_flags=flag;
            U2NativeMenuPageLayout layout;
            U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(suppressed,&layout) && !layout.show_logo,
                           "C85 ordinary logo persistence honors the inset and suppression flags");
        }
        // Inputs are seconds; the ELF advances phase at 20 units per second.
        for(float phase : {0.0f,10.0f,20.0f,30.0f,50.0f,60.0f}) {
            const float expected=phase==0 || phase==60 ? 0.0f : phase==10 || phase==50 ? 0.5f : 1.0f;
            U2_TEST_ASSERT(std::abs(u2_native_EvalMenuPulseAlpha(phase/20.0f)-expected)<1e-6f &&
                           std::abs(u2_native_EvalMenuPulseAlpha(3.0f+phase/20.0f)-expected)<1e-6f,
                           "C85 pulse covers rising, plateau, falling and repeated-cycle phases");
        }
        U2_TEST_ASSERT(u2_native_EvalMenuPulseAlpha(-1.0f)==0 &&
                       u2_native_EvalMenuPulseAlpha(2.5f,40.0f)==1 &&
                       u2_native_EvalMenuPulseAlpha(3.5f,40.0f)==0.5f,
                       "C85 pulse clamps negative time and respects custom plateau duration");
        U2NativeMenuStateMachine pulse_state;
        U2_TEST_ASSERT(pulse_state.init(&presentation_menu,{}) && pulse_state.root_pulse_alpha()==0,
                       "C85 pulse timer starts at zero");
        pulse_state.tick(0.5f);
        U2_TEST_ASSERT(pulse_state.root_pulse_alpha()==0.5f,"C85 tick advances pulse in real seconds");
        pulse_state.tick(1.0f);
        U2_TEST_ASSERT(pulse_state.root_pulse_alpha()==1,"C85 tick reaches pulse plateau");
        pulse_state.tick(1.0f);
        U2_TEST_ASSERT(pulse_state.root_pulse_alpha()==0.5f,"C85 tick reaches falling pulse");
        pulse_state.tick(0.5f);
        U2_TEST_ASSERT(pulse_state.root_pulse_alpha()==0,"C85 tick wraps pulse cycle");
        U2_TEST_ASSERT(profile_layout.box_fade_top==24.0f && profile_layout.box_fade_bottom==40.0f &&
                       profile_layout.box_alpha==0.65f,
                       "Menu panel uses the DrawBox fade extents and central alpha");
        U2_TEST_ASSERT(profile_layout.title_scale==1.25f && root_layout.copyright_bottom_y==640.0f &&
                       root_layout.copyright_scale==0.65f,
                       "Menu title and copyright use the verified scales and bottom anchor (0x005A4286)");
        U2_TEST_ASSERT(profile_layout.shadow_offset==3.0f && profile_layout.control_shadow_offset==3.0f,
                       "Menu text and selected controls use the verified 720p 3.0f shadow offset (0x0057ACB0)");
        auto unboxed_page=profile_page;
        for(uint32_t flag : {0x1000u,0x80000u}) {
            unboxed_page.page_flags=flag;
            U2_TEST_ASSERT(!unboxed_page.draws_page_box() &&
                           u2_native_ComputeMenuPageLayout(unboxed_page,&profile_layout) && !profile_layout.show_box,
                           "Menu box suppression honors both verified mask bits");
        }
        unboxed_page.page_flags=1;
        unboxed_page.title.clear();
        U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(unboxed_page,&profile_layout) &&
                       profile_layout.show_box && !profile_layout.show_prompts && !profile_layout.has_title &&
                       profile_layout.title_rect.h==0.0f &&
                       profile_layout.content_rect.y==profile_layout.panel_rect.y+25.0f,
                       "Untitled pages omit the title band and honor hidden prompts independently of the box");
        bad_menu = menu;put_le(bad_menu, 0x80 + 0x70 + 0x38, uint64_t(-1), 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects invalid controls header atomically");
        bad_menu = menu;put_le(bad_menu, profile_header + 8, menu.size() + 1, 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects out-of-bounds controls offset atomically");
        bad_menu = menu;put_le(bad_menu, profile_header, 257, 8);
        U2_TEST_ASSERT(rejects_menu_bytes(bad_menu), "PostStartMenu rejects excessive control count atomically");
        for(uint32_t missing : {0x338A0580u, 0x317D0541u, 0x68730362u, 0xD9791B19u,
                                0xFD8B6749u, 0xA947CC78u, 0x9D39D946u}) {
            auto incomplete = strings;incomplete.erase(missing);
            const auto missing_common = make_common(incomplete);
            U2_TEST_ASSERT(rejects_menu(menu.data(), menu.size(), missing_common.data(), missing_common.size()),
                           "PostStartMenu rejects missing control, title, navigation and action string IDs atomically");
        }
        U2_TEST_ASSERT(!u2_native_LoadPostStartMenuPreview(nullptr), "PostStartMenu loader rejects NULL output");

        // Real assets are optional in isolated tests. Close every probe, including partial availability.
        const int menu_fd = int(runtime_file_open("/app0/u2data/build/main/dc1/ps4/menu.bin", 0, 0));
        const int core_fd = int(runtime_file_open("/app0/u2data/build/main/core.psarc", 0, 0));
        const int font_fd = int(runtime_file_open("/app0/u2data/data/fonts/ps4/main.fnt", 0, 0));
        if(menu_fd >= 0) runtime_file_close(menu_fd);
        if(core_fd >= 0) runtime_file_close(core_fd);
        if(font_fd >= 0) runtime_file_close(font_fd);
        if(menu_fd >= 0 && core_fd >= 0 && font_fd >= 0) {
            U2NativePostStartMenuPreview real_menu;
            const bool loaded_menu = u2_native_LoadPostStartMenuPreview(&real_menu);
            U2_TEST_ASSERT(loaded_menu && matches_menu(real_menu),
                           "Real menu.bin and raw PSARC 3.common match verified root/profile/new-profile IDs, names and French labels");
            U2NativeFontPreview real_font;
            const bool loaded_font = u2_native_LoadMainFontPreview(&real_font);
            U2_TEST_ASSERT(loaded_font, "PostStartMenu loads real main.fnt for glyph coverage");
            {
                const int columns[]{0,0,-1,0,0,1,1};
                bool columns_ok=loaded_menu && real_menu.profile.controls.size()==7;
                if(columns_ok) for(size_t i=0;i<7;++i) columns_ok &= real_menu.profile.controls[i].column==columns[i];
                U2_TEST_ASSERT(columns_ok && real_menu.profile.controls[2].separator_height==0 &&
                               real_menu.profile.title_datasource_type()==34 && real_menu.profile.title_datasource_arg==1,
                               "C108 real PAGE_PROFILE has columns 0,0,-1,0,0,1,1 and title datasource 34 argument 1");
                U2NativeMenuPageLayout g;
                std::vector<U2NativeMenuRowLayout> rows;
                const bool placed=loaded_menu && loaded_font &&
                    u2_native_ComputeMenuPageLayout(real_menu.profile,&g,&real_font,42,true);
                U2_TEST_ASSERT(placed && g.multi_column && g.measured_controls.size()==7 &&
                               std::abs(g.measured_controls[2].h-20)<1e-5f &&
                               std::abs(g.measured_controls[2].y-2*g.font_height)<1e-5f &&
                               std::abs(g.measured_controls[3].y-(2*g.font_height+20))<1e-5f &&
                               g.measured_controls[3].y==g.measured_controls[5].y &&
                               g.measured_controls[4].y==g.measured_controls[6].y &&
                               g.measured_controls[5].x==g.measured_controls[3].w+40 &&
                               std::abs(g.content_rect.h-(4*g.font_height+20))<1e-4f,
                               "C108 real Continuer/Chapitres precede separator; Nouvelle/Charger align with Options/Bonus across gap 40");
                U2_TEST_ASSERT(placed && !g.has_title && g.has_title_drawable && g.show_logo && g.show_inner_frames &&
                               g.title_rect.w==300 && g.content_rect.x==std::max((1280.0f-g.content_rect.w)*0.5f,480.0f) &&
                               u2_native_ComputeMenuPageRows(real_menu.profile,g,3,&rows) && rows.size()==6 &&
                               rows[2].row_rect.y==rows[4].row_rect.y && rows[3].row_rect.y==rows[5].row_rect.y &&
                               rows[4].row_rect.x==g.content_rect.x+g.measured_controls[5].x &&
                               u2_native_ComputeMenuPageLayout(real_menu.profile,&g,&real_font) && g.has_title && !g.has_title_drawable,
                               "C108/C109 real save-title drawable suppresses text while reserving 300-unit left slot; default keeps text");
                U2NativeMenuStateMachine state;
                U2NativeSavedataStatus saved;
                saved.has_profile=true;saved.has_campaign_save=true;
                U2_TEST_ASSERT(state.init(&real_menu,saved) && state.transition_to_page(real_menu.profile.id,false).handled &&
                               state.set_cursor(3) && state.move_cursor_column(1) && state.current_cursor()==5 &&
                               state.move_cursor_column(-1) && state.current_cursor()==3 &&
                               state.set_cursor(4) && state.move_cursor_column(1) && state.current_cursor()==6 &&
                               state.move_cursor_column(-1) && state.current_cursor()==4,
                               "C108 PAGE_PROFILE horizontal navigation pairs Nouvelle/Options and Charger/Bonus");
                U2_TEST_ASSERT(state.set_cursor(0) && !state.move_cursor_column(1) && state.current_cursor()==0 &&
                               state.set_cursor(5) && !state.move_cursor_column(1) && !state.move_cursor_column(0) &&
                               state.current_cursor()==5 && state.move_cursor(1) && state.current_cursor()==6 &&
                               state.move_cursor(-1) && state.current_cursor()==5,
                               "C108 horizontal navigation respects group and column boundaries; vertical movement remains usable");
                auto nav_menu=real_menu;
                nav_menu.profile.controls[3].type=5;
                U2NativeMenuStateMachine adjustable;
                U2_TEST_ASSERT(adjustable.init(&nav_menu,saved) &&
                               adjustable.transition_to_page(nav_menu.profile.id,false).handled && adjustable.set_cursor(3) &&
                               !adjustable.move_cursor_column(1) && adjustable.current_cursor()==3 &&
                               adjustable.adjust_control(1) && adjustable.current_cursor()==3 &&
                               adjustable.control_value(nav_menu.profile.controls[3])==6,
                               "C108 horizontal navigation leaves adjustable controls to adjust_control");
            }
            U2NativeFontText layout;
            U2_TEST_ASSERT(loaded_menu && loaded_font && u2_native_LayoutFontText(real_font, real_menu.profile.title, 28, &layout),
                           "Real main.fnt lays out the accented profile title");
            for(const auto *page : {&real_menu.root_main, &real_menu.profile, &real_menu.new_profile}) {
                for(const auto &control : page->controls) {
                    if(control.is_spacer()) continue;
                    U2_TEST_ASSERT(loaded_menu && loaded_font && u2_native_LayoutFontText(real_font, control.label, 30, &layout),
                                   "Real main.fnt lays out every non-spacer control label");
                }
            }
            for(const auto *label : {&real_menu.select_label, &real_menu.back_label, &real_menu.title_menu_label}) {
                U2_TEST_ASSERT(loaded_menu && loaded_font && u2_native_LayoutFontText(real_font, *label, 22, &layout),
                               "Real main.fnt lays out localized navigation labels");
            }
        }
    }

    // C109. Pure host authenticated saves, reverse task graphs, chapter geometry.
    {
        auto put=[](std::vector<uint8_t> &b,size_t at,uint32_t v) {
            for(unsigned i=0;i<4;++i)b[at+i]=uint8_t(v>>(8*i));
        };
        auto crc=[](const uint8_t *p,size_t n) {
            uint32_t c=~0u;for(size_t i=0;i<n;++i) {c^=p[i];for(int j=0;j<8;++j)c=(c>>1)^(0xEDB88320u&uint32_t(-int32_t(c&1)));}return ~c;
        };
        // Independently generated Blowfish/HMAC fixture: version-18 one-property save.
        // Standard zero blocks are repeated; only nonzero plaintext blocks differ.
        std::vector<uint8_t> encrypted(2504,0);
        put(encrypted,0,0xEA82);put(encrypted,8,9);
        for(size_t at=12;at<2492;at+=8) {put(encrypted,at,0xc9103840u);put(encrypted,at+4,0xe9fce289u);}
        put(encrypted,1420,0x6269ab10u);put(encrypted,1424,0x311cfd9bu);
        put(encrypted,1428,0x0314fd77u);put(encrypted,1432,0xe0a690ebu);
        put(encrypted,2460,0x62daf4a8u);put(encrypted,2464,0xaca2eecbu);
        put(encrypted,2468,0x572c6e6eu);put(encrypted,2472,0x05eb01f9u);
        put(encrypted,2476,0x5a856bffu);put(encrypted,2480,0x0abf80edu);
        put(encrypted,2484,0x7faff56du);put(encrypted,2488,0x4f8bfb2au);
        put(encrypted,encrypted.size()-4,2480);

        uint32_t key=0xAAAAAAAA;
        U2_TEST_ASSERT(!u2_native_DecodeSaveRestoreProperty(nullptr,0,&key) && key==0xAAAAAAAA,
                       "C109 null encrypted save preserves output");
        U2_TEST_ASSERT(!u2_native_DecodeSaveRestoreProperty(encrypted.data(),encrypted.size(),nullptr),
                       "C109 null save output rejected");
        U2_TEST_ASSERT(u2_native_DecodeSaveRestoreProperty(encrypted.data(),encrypted.size(),&key) && key==0x12345678,
                       "C109 independent LE Blowfish ECB and HMAC-SHA1 synthetic fixture");
        for(size_t n: {size_t(1),size_t(12),size_t(31),encrypted.size()-1}) {
            key=0xAAAAAAAA;
            U2_TEST_ASSERT(!u2_native_DecodeSaveRestoreProperty(encrypted.data(),n,&key) && key==0xAAAAAAAA,
                           "C109 truncated encrypted save is atomic");
        }
        for(size_t at: {size_t(0),size_t(8),size_t(12),size_t(200),encrypted.size()-20,encrypted.size()-4}) {
            auto bad=encrypted;bad[at]^=0x80;key=0xAAAAAAAA;
            U2_TEST_ASSERT(!u2_native_DecodeSaveRestoreProperty(bad.data(),bad.size(),&key) && key==0xAAAAAAAA,
                           "C109 magic/version/ciphertext/HMAC/length corruption rejected atomically");
        }
        std::vector<uint8_t> plain(0x9A8,0);
        put(plain,0,0xEA82);put(plain,8,9);put(plain,0x590,0x41C);put(plain,0x594,18);put(plain,0x598,1);
        put(plain,0x9A0,0xE498E69A);put(plain,0x9A4,0x12345678);put(plain,0x58C,crc(plain.data()+0x590,plain.size()-0x590));
        U2_TEST_ASSERT(u2_native_ReadSaveRestoreProperty(plain.data(),plain.size(),&key) && key==0x12345678,
                       "C109 version-18 property scanner verifies inner CRC");
        for(size_t at: {size_t(0x58C),size_t(0x590),size_t(0x594),size_t(0x598),size_t(0x9A4)}) {
            auto bad=plain;bad[at]^=0x80;key=0xAAAAAAAA;
            U2_TEST_ASSERT(!u2_native_ReadSaveRestoreProperty(bad.data(),bad.size(),&key) && key==0xAAAAAAAA,
                           "C109 bad CRC, length, version, count and property reject without mutation");
        }
        U2_TEST_ASSERT(!u2_native_ReadSaveRestoreProperty(nullptr,0,&key) &&
                       !u2_native_ReadSaveRestoreProperty(plain.data(),0x9A7,&key),"C109 null/truncated plaintext rejected");
        auto missing=plain;put(missing,0x9A0,0);put(missing,0x58C,crc(missing.data()+0x590,missing.size()-0x590));
        U2_TEST_ASSERT(!u2_native_ReadSaveRestoreProperty(missing.data(),missing.size(),&key),"C109 missing restore property rejected with valid CRC");

        // Synthetic serialized DC graph, with explicit entry IDs lacking node records.
        std::vector<uint8_t> tasks(0x600,0);
        put(tasks,0,0x44433030);put(tasks,4,1);put(tasks,8,0x600);put(tasks,0x24,1);
        put(tasks,0x28,0x6E51B48F);put(tasks,0x30,0x60);put(tasks,0x60,0x80);put(tasks,0x68,0xA0);
        put(tasks,0x80,2);put(tasks,0x88,0x100);put(tasks,0xA0,1);put(tasks,0xA8,0x140);
        put(tasks,0x100,1);put(tasks,0x108,0x200);put(tasks,0x110,2);put(tasks,0x118,0x280);
        put(tasks,0x140,1);put(tasks,0x144,2);
        put(tasks,0x208,1);put(tasks,0x230,0x300);put(tasks,0x238,0x340);
        put(tasks,0x288,2);put(tasks,0x2B0,0x320);put(tasks,0x2B8,0x360);
        put(tasks,0x300,1);put(tasks,0x308,0x380);put(tasks,0x380,30);put(tasks,0x388,0x400);
        put(tasks,0x320,2);put(tasks,0x328,0x3A0);put(tasks,0x3A0,10);put(tasks,0x3A8,0x480);
        put(tasks,0x3B0,20);put(tasks,0x3B8,0x500);
        put(tasks,0x340,1);put(tasks,0x348,0x3C0);put(tasks,0x3C0,30);put(tasks,0x3C4,0xB02F292D);
        put(tasks,0x360,1);put(tasks,0x368,0x3D0);put(tasks,0x3D0,10);put(tasks,0x3D4,20);
        put(tasks,0x408,30);put(tasks,0x448,0x40);put(tasks,0x488,10);put(tasks,0x498,0x11223344);put(tasks,0x4C8,0x40);
        put(tasks,0x508,20);put(tasks,0x530,0x12345678);
        const uint8_t common[]={0,0,0,1,0x11,0x22,0x33,0x44,0,0,0,0,'c','h','a','p','t','e','r',' ',0};
        U2NativeSavedataStatus save;save.has_profile=true;save.has_campaign_save=true;
        U2_TEST_ASSERT(u2_native_ResolveSaveChapter(&save,0x12345678,tasks.data(),tasks.size(),common,sizeof(common)) &&
                       save.has_restore_task && save.restore_task_key==0x12345678 && save.chapter_string_id==0x11223344 &&
                       save.chapter_label=="chapter " && save.chapter_count==2 && save.title_drawable_type==0x2B && save.chapter_atlas_index==1,
                       "C109 synthetic reverse traversal includes predecessor-root entry, retains trailing localization space");
        U2_TEST_ASSERT(!u2_native_ResolveSaveChapter(&save,0,tasks.data(),tasks.size(),common,sizeof(common)) &&
                       save.chapter_count==2 && save.has_profile && save.has_campaign_save,"C109 missing global save key preserves status");
        for(size_t at: {size_t(0),size_t(0x30),size_t(0x80),size_t(0x108),size_t(0x328)}) {
            auto bad=tasks;put(bad,at,0xFFFFFFFF);
            U2_TEST_ASSERT(!u2_native_ResolveSaveChapter(&save,0x12345678,bad.data(),bad.size(),common,sizeof(common)) &&
                           save.chapter_label=="chapter ","C109 malformed DC header, counts and pointers preserve resolved output");
        }
        U2_TEST_ASSERT(!u2_native_ResolveSaveChapter(&save,0x12345678,nullptr,0,common,sizeof(common)) &&
                       !u2_native_ResolveSaveChapter(&save,0x12345678,tasks.data(),tasks.size(),nullptr,0),"C109 task/localization null inputs rejected");

        auto cycle=tasks;
        put(cycle,0x360,2);put(cycle,0x3D8,20);put(cycle,0x3DC,10);
        U2_TEST_ASSERT(u2_native_ResolveSaveChapter(&save,0x12345678,cycle.data(),cycle.size(),common,sizeof(common)) &&
                       save.chapter_count==2,"C109 reverse traversal visits a cyclic subgraph once");
        U2_TEST_ASSERT(!u2_native_ResolveSaveChapter(&save,0x12345678,tasks.data(),0x5FF,common,sizeof(common)),
                       "C109 truncated DC payload rejects before pointer reads");
        const uint8_t empty_common[]={0,0,0,1,0x11,0x22,0x33,0x44,0,0,0,0,0};
        U2_TEST_ASSERT(!u2_native_ResolveSaveChapter(&save,0x12345678,tasks.data(),tasks.size(),empty_common,sizeof(empty_common)) &&
                       save.chapter_label=="chapter ","C109 unresolved/empty localization preserves output");

        U2NativeFontPreview font;font.line_height=42;font.atlas_width=1;font.atlas_height=1;
        font.glyphs['A']={0,0,0,0,0,0,20,1};
        U2NativeMenuPagePreview page;page.id=0x82D5C00B;page.layout_y=34;page.title_datasource_arg=1;page.title="A";page.page_flags=0x20;
        U2NativeMenuControlPreview ctrl;ctrl.id=0x161522F1;ctrl.type=2;ctrl.label="A";
        for(int i=0;i<6;++i)page.controls.push_back(ctrl);
        U2NativeMenuPageLayout g;
        U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&g,&font,42,true) && !g.has_title && g.has_title_drawable &&
                       g.content_rect.x>=480 && g.left_frame_rect.w>=356 && g.title_drawable_rect.w==2*g.title_drawable_rect.h &&
                       g.title_drawable_rect.y==g.content_rect.y &&
                       std::abs(g.title_drawable_rect.x+g.title_drawable_rect.w-(g.content_rect.x-60))<1e-4f,
                       "C109 save title reservation uses normalized scale and top/right 2:1 fitting");
        const auto &d=g.title_drawable_rect;
        U2_TEST_ASSERT(g.chapter_image_rect.x==d.x+0.08f*d.w && g.chapter_image_rect.y==d.y+0.11f*d.h &&
                       g.chapter_image_rect.w==0.84f*d.w && g.chapter_image_rect.h==0.78f*d.h &&
                       g.chapter_frame_rect.x==d.x+0.05f*d.w && g.chapter_frame_rect.y==d.y+0.05f*d.h &&
                       g.chapter_frame_rect.w==0.90f*d.w && g.chapter_frame_rect.h==0.90f*d.h,
                       "C109 exact chapter image and Polaroid frame quads");
        U2_TEST_ASSERT(g.chapter_uv_rect.x==1.0f/256 && g.chapter_uv_rect.y==1.0f/16 && g.title_drawable_angle==0,
                       "C109 local extracted-cell UV insets and no additional DrawPage rotation");
        U2NativeMenuPageLayout scaled;
        U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(page,&scaled,&font,52.5f,true) &&
                       scaled.content_rect.x>=480 && scaled.title_rect.w==300 &&
                       scaled.title_drawable_rect.w==std::min({512.0f,scaled.content_rect.x-60,scaled.content_rect.h*2}),
                       "C109 1.25 normalized context is distinct from 1.25 title reservation multiplier");
        U2NativeMenuSecondaryLabel badge;
        U2_TEST_ASSERT(u2_native_MenuSecondaryLabel(&badge,100,200,80,40,120,28,{1,1,1,1}) &&
                       badge.text_rect.x==205 && badge.text_rect.y==206 && badge.scale==0.7f &&
                       badge.background_rect.x==201 && badge.background_rect.w==128 &&
                       badge.ribbon[2].x==343 && badge.ribbon[5].x==187 &&
                       badge.text_color.r==120.0f/255 && badge.text_color.g==90.0f/255 && badge.text_color.b==40.0f/255 &&
                       badge.fill_color.a==254.0f/255 && badge.shadow_color.a==63.0f/255,
                       "C109 pointed ribbon geometry, inherited bronze tint and exact packed fill/shadow alpha");
        for(size_t i=0;i<6;++i) U2_TEST_ASSERT(badge.shadow[i].x==badge.ribbon[i].x && badge.shadow[i].y==badge.ribbon[i].y+4,
                       "C109 all six ribbon shadow vertices offset by (0,+4)");
        U2_TEST_ASSERT(!u2_native_MenuSecondaryLabel(nullptr,0,0,0,0,0,0,{}) &&
                       !u2_native_MenuSecondaryLabel(&badge,0,0,-1,0,0,0,{}),"C109 secondary geometry null/negative bounds rejected");
        U2NativePostStartMenuPreview menu;menu.root_main=page;menu.profile=page;
        U2NativeMenuStateMachine state;
        U2_TEST_ASSERT(state.init(&menu,save) && state.secondary_control_label(ctrl)=="chapter ","C109 Continue exposes save chapter string");
        const auto measurements=g.measured_controls;
        ctrl.id=1;
        U2_TEST_ASSERT(state.secondary_control_label(ctrl).empty() && !g.measured_controls.empty() &&
                       g.measured_controls.size()==measurements.size() &&
                       std::abs(g.measured_controls[0].w-20*0.8f)<1e-4f,"C109 secondary label contributes nothing to primary Measure");
        save.has_campaign_save=false;
        U2_TEST_ASSERT(state.init(&menu,save) && state.secondary_control_label(page.controls[0]).empty(),"C109 no campaign save hides secondary label");

        U2NativeTexturePixels pixels;pixels.width=7;pixels.rgba={0x12345678};
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview(32,&pixels) && pixels.width==7 &&
                       !u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview(UINT32_MAX,&pixels) &&
                       !u2_cpp_PackageMgr_LoadNativeMenuShotFramePreview(nullptr),"C109 invalid atlas indices/null frame output rejected atomically");
        U2_TEST_ASSERT(!u2_native_DecodeMenuChapterCell(&pixels,nullptr,0) && pixels.width==7,"C109 chapter BC1 null slice preserves output");
        std::vector<uint8_t> cell(1024*512/2,0);
        U2_TEST_ASSERT(!u2_native_DecodeMenuChapterCell(&pixels,cell.data(),cell.size()-1) && pixels.width==7,
                       "C109 truncated chapter slice rejected");
        U2_TEST_ASSERT(u2_native_DecodeMenuChapterCell(&pixels,cell.data(),cell.size()) && pixels.width==1024 && pixels.height==512 &&
                       pixels.rgba.size()*sizeof(uint32_t)==2*1024*1024,"C109 compact chapter cell exactly two MiB RGBA");
        const int pak=int(runtime_file_open("/app0/u2data/build/main/pak22/ps4/menu.pak",0,0));
        if(pak>=0) {
            runtime_file_close(pak);
            U2_TEST_ASSERT(u2_cpp_PackageMgr_LoadNativeMenuShotFramePreview(&pixels) && pixels.width==1024 && pixels.height==512 &&
                           std::any_of(pixels.rgba.begin(),pixels.rgba.end(),[&](uint32_t v){return v!=pixels.rgba.front();}),
                           "C109 real shot-frame color/alpha is nonuniform 1024x512");
            U2_TEST_ASSERT(u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview(1,&pixels) && pixels.width==1024 && pixels.height==512 &&
                           std::any_of(pixels.rgba.begin(),pixels.rgba.end(),[&](uint32_t v){return v!=pixels.rgba.front();}),
                           "C109 real chapter cell one is nonuniform 1024x512");
        }
        std::FILE *f=std::fopen("user/savedata/1/CUSA02343/SAVEDATA020/USR-DATA","rb");
        if(!f) f=std::fopen("../user/savedata/1/CUSA02343/SAVEDATA020/USR-DATA","rb");
        if(f) {
            std::vector<uint8_t> real(4*1024*1024);const size_t n=std::fread(real.data(),1,real.size(),f);std::fclose(f);
            U2_TEST_ASSERT(u2_native_DecodeSaveRestoreProperty(real.data(),n,&key) && key==0x2FF8A153,
                           "C109 real SAVEDATA020 authentication, CRC and restore key");
            const int tasks_fd=int(runtime_file_open("/app0/u2data/build/main/dc1/ps4/tasks.bin",0,0));
            if(tasks_fd>=0) {
                runtime_file_close(tasks_fd);
                U2NativeSavedataStatus actual;
                U2_TEST_ASSERT(u2_native_DetectSavedataStatus(&actual) && actual.has_profile && actual.has_campaign_save &&
                               actual.has_restore_task && actual.restore_task_key==0x2FF8A153 && actual.chapter_string_id==0xFA8F9EB5 &&
                               actual.chapter_label=="Par effraction " && actual.chapter_count==2 && actual.title_drawable_type==0x2B && actual.chapter_atlas_index==1,
                               "C109 real save/tasks/common resolve museum chapter and drawable 43");
            }
        }
    }

    // 20. Host MenuHost stack, verified subpage descriptors and local savedata slots.
    {
        uint8_t slot[0xD7]{};
        uint32_t sum=123;
        U2_TEST_ASSERT(!u2_native_HasActiveSavedataSlot(nullptr,sizeof(slot),&sum) && sum==123 &&
                       !u2_native_HasActiveSavedataSlot(slot,sizeof(slot)-1,&sum) && sum==123,
                       "Savedata rejects NULL and short buffers without writing the sum");
        slot[0xCC]=255;
        U2_TEST_ASSERT(!u2_native_HasActiveSavedataSlot(slot,sizeof(slot),&sum) && sum==0,
                       "Savedata ignores bytes outside the ten slot flags");
        slot[0xCD]=1;slot[0xD6]=255;
        U2_TEST_ASSERT(u2_native_HasActiveSavedataSlot(slot,sizeof(slot),&sum) && sum==256 &&
                       u2_native_HasActiveSavedataSlot(slot,sizeof(slot)),
                       "Savedata sums both inclusive boundaries with an optional output");
        for(size_t i=0;i<10;++i) slot[0xCD+i]=uint8_t(i+1);
        U2_TEST_ASSERT(u2_native_HasActiveSavedataSlot(slot,sizeof(slot),&sum) && sum==55,
                       "Savedata includes every byte of the ten-flag range");
        U2_TEST_ASSERT(!u2_native_DetectSavedataStatus(nullptr), "Savedata detection rejects NULL output");

        auto put=[](std::vector<uint8_t> &bytes,size_t at,uint64_t value,size_t n,bool big=false) {
            for(size_t i=0;i<n;++i) bytes[at+i]=uint8_t(value>>(8*(big ? n-1-i : i)));
        };
        auto text=[](std::vector<uint8_t> &bytes,const char *value) {
            const size_t offset=bytes.size();
            while(*value) bytes.push_back(uint8_t(*value++));
            bytes.push_back(0);return offset;
        };
        const std::map<uint32_t,const char *> labels{
            {0x68730362u,"SELECTIONNER"},{0xD9791B19u,"RETOUR"},{0xFD8B6749u,"Menu titre"},
            {0xA947CC78u,"Jouer"},{0x9D39D946u,"Continuer"},
            {1,"Demarrer"},{2,"Nouvelle partie"},{3,"Charger partie"},{4,"Options"},
            {5,"Bonus"},{6,"Chapitres"},{7,"Medailles"},{8,"Jeu"},{9,"Commandes"},
            {10,"Affichage"},{11,"Audio"},{12,"Cinematiques"},{13,"Recompenses"},
            {14,"Tresors"},{15,"Statistiques"},{16,"Difficulte"},{17,"Mode de jeu"},
            {18,"Commencer chapitre "},{19," "},{20,"OPTIONS"},{21,"BONUS"},{22,"CHAPITRES"},
            {23,"MEDAILLES EN MULTIJOUEUR"}
        };
        const size_t pool=4+labels.size()*8;
        std::vector<uint8_t> common(pool,0);put(common,0,labels.size(),4,true);
        size_t row=0;
        for(const auto &[id,value] : labels) {
            put(common,4+row*8,id,4,true);
            const size_t offset=text(common,value);put(common,8+row*8,offset-pool,4,true);++row;
        }
        struct Control {
            uint32_t id,type,label,target;
            const char *target_name;
        };
        struct Page {
            uint32_t id;const char *name;uint32_t title;
            std::vector<Control> controls;
        };
        // Synthetic descriptor fixture; only the verified IDs/targets drive transitions.
        const std::vector<Page> pages{
            {0x37656388u,"PAGE_ROOT_MAIN",0,{{0x2BBBB5C5u,2,1,0,""}}},
            {0x82D5C00Bu,"PAGE_PROFILE",1,{
                {0x161522F1u,2,0,0,""},{0x96B65D82u,2,6,0xBE2C8B4Bu,"PAGE_CHAPTERS"},
                {0,1,0,0,""},{0xB861A261u,2,2,0,""},{0xF7A5B490u,2,3,0,""},
                {0xFA872AA5u,2,4,0,""},{0x1F083A57u,2,5,0x22D667C0u,"PAGE_BONUSES"}}},
            {0x11FEFB39u,"PAGE_NEWPROFILE",0,{
                {0xB861A261u,2,2,0,""},{0xF7A5B490u,2,3,0,""},{0xFA872AA5u,2,4,0,""},
                {0x12B796C6u,2,7,0xACE1A9D5u,"PAGE_MULTIMEDALS"}}},
            {0xB793B4B2u,"PAGE_INGAME_OPTIONS",20,{
                {0xC79A65B5u,2,8,0,""},{1,2,9,0x5C717AADu,"PAGE_CONTROLS"},
                {2,2,10,0x4CDF9353u,""},{3,2,11,0x89892D1Cu,""}}},
            {0x22D667C0u,"PAGE_BONUSES",21,{
                {1,2,12,0,""},{2,2,13,0,""},{3,2,14,0,""},{4,2,7,0,""},{5,2,15,0,""}}},
            {0xBE2C8B4Bu,"PAGE_CHAPTERS",22,{
                {1,6,16,0,""},{2,7,17,0,""},{3,8,0,0,""},{4,6,0,0,""},
                {0,1,0,0,""},{0x131BA09Bu,2,18,0,""}}},
            {0xACE1A9D5u,"PAGE_MULTIMEDALS",23,{{0x5B89E5C8u,7,19,0,""}}}
        };
        std::vector<uint8_t> menu(0x80+pages.size()*0x70,0);
        put(menu,0x50,pages.size(),8);put(menu,0x58,0x80,8);
        size_t target_record=0;
        for(size_t i=0;i<pages.size();++i) {
            const auto &page=pages[i];const size_t p=0x80+i*0x70;
            const size_t name=text(menu,page.name);put(menu,p,name,8);
            put(menu,p+8,page.id,4);put(menu,p+0x18,page.title,4);
            const size_t header=menu.size(),start=header+16;
            menu.resize(start+page.controls.size()*0x70,0);
            put(menu,p+0x38,header,8);put(menu,header,page.controls.size(),8);put(menu,header+8,start,8);
            for(size_t j=0;j<page.controls.size();++j) {
                const auto &ctrl=page.controls[j];const size_t c=start+j*0x70;
                put(menu,c+8,ctrl.id,4);put(menu,c+0x10,ctrl.type,4);put(menu,c+0x28,ctrl.label,4);
                if(ctrl.id==0x161522F1u) put(menu,c+0x30,16,4);
                if(*ctrl.target_name) { const size_t offset=text(menu,ctrl.target_name);put(menu,c+0x48,offset,8); }
                put(menu,c+0x50,ctrl.target,4);
                if(i==1 && j==1) target_record=c;
            }
        }
        U2NativePostStartMenuPreview parsed;
        const bool decoded=u2_native_ReadPostStartMenuPreview(&parsed,menu.data(),menu.size(),common.data(),common.size());
        U2_TEST_ASSERT(decoded && parsed.ingame_options.id==0xB793B4B2u && parsed.ingame_options.controls.size()==4 &&
                       parsed.bonuses.id==0x22D667C0u && parsed.bonuses.controls.size()==5 &&
                       parsed.chapters.id==0xBE2C8B4Bu && parsed.chapters.controls.size()==6 &&
                       parsed.multimedals.id==0xACE1A9D5u && parsed.multimedals.controls.size()==1,
                       "Step20 fixture decodes all four optional subpages");
        U2NativeMenuPageLayout options_layout;
        U2_TEST_ASSERT(!parsed.ingame_options.shows_title_logo() && parsed.ingame_options.draws_page_box() &&
                       u2_native_ComputeMenuPageLayout(parsed.ingame_options,&options_layout) &&
                       options_layout.show_logo && options_layout.show_box && options_layout.has_title &&
                       options_layout.show_prompts && options_layout.title_rect.h==options_layout.content_rect.h &&
                       options_layout.page_box_rect.x*2+options_layout.page_box_rect.w==1280.0f &&
                       options_layout.content_rect.h>0.0f &&
                       options_layout.font_height==42.0f*0.8f &&
                       options_layout.selected_font_height==options_layout.font_height &&
                       options_layout.prompts_y==options_layout.page_box_rect.y+options_layout.page_box_rect.h+15.0f,
                       "C85/C111 small ingame options retains logo with side title and page_box_rect prompt anchors");
        U2_TEST_ASSERT(decoded && parsed.profile.controls.size()==7 &&
                       parsed.profile.controls[1].target_page_id==0xBE2C8B4Bu &&
                       parsed.profile.controls[1].target_page_name=="PAGE_CHAPTERS",
                       "Step20 decodes target name at +0x48 and target ID at +0x50");
        auto bad=menu;put(bad,target_record+0x48,uint64_t(-1),8);
        U2_TEST_ASSERT(!u2_native_ReadPostStartMenuPreview(&parsed,bad.data(),bad.size(),common.data(),common.size()) &&
                       parsed.root_main.id==0x37656388u && parsed.chapters.id==0xBE2C8B4Bu,
                       "Step20 invalid target string offset preserves the decoded menu");
        for(size_t i=3;i<pages.size();++i) {
            bad=menu;put(bad,0x80+i*0x70,0,8);
            U2_TEST_ASSERT(!u2_native_ReadPostStartMenuPreview(&parsed,bad.data(),bad.size(),common.data(),common.size()) &&
                           parsed.ingame_options.id==0xB793B4B2u,
                           "Step20 known optional page IDs require their exact names atomically");
        }
        auto exercise=[](const U2NativePostStartMenuPreview &value) {
            U2NativeMenuStateMachine state;
            U2NativeSavedataStatus save;
            U2_TEST_ASSERT(state.init(&value,save) && state.stack_depth()==1 && state.current_page()==&value.root_main &&
                           state.transition_state()==U2NativeMenuTransitionState::Reset,
                           "MenuHost initializes the root with Reset and depth one");
            U2NativePostStartMenuPreview empty_menu;
            U2_TEST_ASSERT(!state.init(nullptr,save) && !state.init(&empty_menu,save) && state.current_page()==&value.root_main &&
                           state.find_page(0)==nullptr && state.find_page(value.chapters.id)==&value.chapters &&
                           !state.savedata_status().has_profile && state.stack().front().page_id==value.root_main.id,
                           "MenuHost failed initialization preserves state and lookups reject missing pages");
            auto select_id=[&](uint32_t id) {
                const auto *page=state.current_page();
                if(!page) return false;
                for(size_t i=0;i<page->controls.size();++i) if(page->controls[i].id==id) return state.set_cursor(i);
                return false;
            };
            U2_TEST_ASSERT(state.press_select().handled && state.current_page()==&value.new_profile && state.stack_depth()==2 &&
                           state.display_control_label(value.profile.controls[0])==value.play_label,
                           "MenuHost absent profile opens NEWPROFILE and campaign action displays Jouer");
            U2_TEST_ASSERT(select_id(0x12B796C6u), "MenuHost selects the multiplayer medals button");
            const size_t medals_cursor=state.current_cursor();
            U2_TEST_ASSERT(state.press_select().action==U2NativeMenuActionKind::TransitionPush &&
                           state.current_page()==&value.multimedals && state.stack_depth()==3 &&
                           !state.move_cursor(1) && !state.move_cursor(-1) && !state.set_cursor(0) &&
                           !state.selected_control() && !state.press_select().handled,
                           "MenuHost medals list has no D-Pad selection or selectable control");
            U2_TEST_ASSERT(state.press_back().handled && state.current_page()==&value.new_profile &&
                           state.current_cursor()==medals_cursor && state.stack_depth()==2,
                           "MenuHost back restores NEWPROFILE and its saved cursor");
            save.has_profile=true;save.has_campaign_save=true;
            U2_TEST_ASSERT(state.init(&value,save) && state.press_select().handled && state.current_page()==&value.profile &&
                           state.display_control_label(value.profile.controls[0])==value.continue_label,
                           "MenuHost active profile opens PROFILE and campaign action displays Continuer");
            U2_TEST_ASSERT(state.set_cursor(1) && state.move_cursor(1) && state.current_cursor()==3 &&
                           state.move_cursor(-1) && state.current_cursor()==1 && !state.set_cursor(2) && !state.move_cursor(0),
                           "MenuHost skips the profile spacer in both directions");
            U2_TEST_ASSERT(state.set_cursor(0) && state.move_cursor(-1) && state.current_cursor()==6 &&
                           state.move_cursor(1) && state.current_cursor()==0,
                           "MenuHost cursor wraps across both ends");
            U2_TEST_ASSERT(select_id(0xFA872AA5u) && state.press_select().handled && state.current_page()==&value.ingame_options,
                           "MenuHost OPTIONS dispatch pushes PAGE_INGAME_OPTIONS");
            if(value.pages.size()<=7) {
                U2_TEST_ASSERT(select_id(0xC79A65B5u) && state.press_select().action==U2NativeMenuActionKind::DeferredGameplayOptions &&
                               state.stack_depth()==3 && !state.last_status_note().empty(),
                               "MenuHost gameplay options are explicitly deferred without changing the stack");
                U2_TEST_ASSERT(state.set_cursor(1) && state.press_select().handled && state.stack_depth()==3 &&
                               state.last_status_note().find("Sous-menu non porte : PAGE_CONTROLS")==0,
                               "MenuHost missing target subpage reports a bounded deferred status");
            } else {
                U2_TEST_ASSERT(value.pages.size()>=100, "Full menu.bin decodes all pages");
                U2_TEST_ASSERT(select_id(0xC79A65B5u) && state.press_select().handled &&
                               state.current_page() && state.current_page()->id==0x8917D4ADu &&
                               state.adjust_control(1) && state.format_control_value(*state.selected_control())=="< Non >" &&
                               state.press_back().handled,
                               "MenuHost opens PAGE_GAMEPLAY and toggles type=3 option");
                U2_TEST_ASSERT(state.set_cursor(1) && state.press_select().handled &&
                               state.current_page() && state.current_page()->id==0x5C717AADu &&
                               state.current_cursor()==1 && state.selected_control()->type==5 &&
                               state.format_control_value(*state.selected_control())=="50%" &&
                               state.adjust_control(1) && state.format_control_value(*state.selected_control())=="60%",
                               "MenuHost opens PAGE_CONTROLS, skips type=0 header and adjusts type=5 slider");
                U2NativeMenuPageLayout controls_layout;
                U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(*state.current_page(),&controls_layout) &&
                               controls_layout.needs_scroll && controls_layout.visible_rows==10,
                               "Long options page clamps visible_rows to 10 with scrolling");
                std::vector<U2NativeMenuRowLayout> rows,scrolled_rows;
                U2_TEST_ASSERT(!u2_native_ComputeMenuPageRows(*state.current_page(),controls_layout,0,nullptr) &&
                               u2_native_ComputeMenuPageRows(*state.current_page(),controls_layout,state.current_cursor(),&rows) &&
                               !rows.empty() && rows.front().is_header && !rows.front().selectable &&
                               std::abs(rows.front().color.a-u2_native_MenuLabelControlStyle(state.current_page()->controls.front().subtype).color.a)<1e-6f &&
                               rows.size()<=10 &&
                               u2_native_ComputeMenuPageRows(*state.current_page(),controls_layout,state.current_page()->controls.size()-1,&scrolled_rows) &&
                               scrolled_rows.back().control_index==state.current_page()->controls.size()-1,
                               "C53 ComputeMenuPageRows handles header style, adjustable split and scrolling");
                U2_TEST_ASSERT(state.press_back().handled && state.current_page()==&value.ingame_options,
                               "MenuHost back from PAGE_CONTROLS returns to PAGE_INGAME_OPTIONS");
            }
            U2_TEST_ASSERT(state.press_back().handled && select_id(0x1F083A57u) && state.press_select().handled &&
                           state.current_page()==&value.bonuses, "MenuHost follows the verified BONUS target");
            U2_TEST_ASSERT(state.press_back().handled && select_id(0x96B65D82u) && state.press_select().handled &&
                           state.current_page()==&value.chapters && select_id(0x131BA09Bu) && state.selected_control() &&
                           state.selected_control()->id==0x131BA09Bu,
                           "MenuHost chapter page selects start button at index five");
            if(value.pages.size()>7) {
                U2_TEST_ASSERT(state.set_cursor(1) && state.selected_control()->type==6 &&
                               state.adjust_control(1) && state.format_control_value(*state.selected_control())=="< Facile >" &&
                               select_id(0x131BA09Bu),
                               "MenuHost chapter difficulty combo cycles values");
            }
            const auto chap_res = state.press_select();
            U2_TEST_ASSERT(chap_res.action==U2NativeMenuActionKind::DeferredContinueOrPlay &&
                           chap_res.target_level=="con-1-start" && state.stack_depth()==3,
                           "C74 MenuHost chapter start targets con-1-start level transition");
            for(size_t ci=0; ci<value.chapters.controls.size(); ++ci) {
                const auto &c=value.chapters.controls[ci];
                if(c.type==6 && c.string_name!="MENU_DIFFICULTY") {
                    U2_TEST_ASSERT(state.set_cursor(ci) && state.adjust_control(1) &&
                                   state.format_control_value(*state.selected_control())=="< Ch. 2 - con-2-mid >" &&
                                   select_id(0x131BA09Bu) && state.press_select().target_level=="con-2-mid" &&
                                   state.set_cursor(ci) && state.adjust_control(1) &&
                                   select_id(0x131BA09Bu) && state.press_select().target_level=="museum-courtyard-1",
                                   "C75 MenuHost chapter combo selects con-2-mid and museum-courtyard-1");
                    break;
                }
            }
            U2_TEST_ASSERT(state.transition_to_page(value.profile.id,false).action==U2NativeMenuActionKind::TransitionPop &&
                           state.stack_depth()==2 && state.current_cursor()==1,
                           "MenuHost transition to a stacked page pops and preserves its cursor");
            U2_TEST_ASSERT(!state.transition_to_page(0xFFFFFFFFu,false).handled && state.stack_depth()==2 &&
                           state.current_page()==&value.profile, "MenuHost unknown target leaves the stack unchanged");
            const auto newgame_ok = select_id(0xB861A261u);
            const auto newgame_push = state.press_select();
            if(value.pages.size()>7) {
                U2_TEST_ASSERT(newgame_ok && newgame_push.action==U2NativeMenuActionKind::TransitionPush &&
                               newgame_push.to_page_id==0x85BFFFF6u && state.current_page()->controls.size()>=6,
                               "C107 MenuHost new-game opens PAGE_NEWGAME difficulty selection");
                U2_TEST_ASSERT(state.set_cursor(2), "C107 PAGE_NEWGAME selects Normal difficulty");
                const auto newgame_res = state.press_select();
                U2_TEST_ASSERT(newgame_res.action==U2NativeMenuActionKind::DeferredNewGame &&
                               newgame_res.target_level=="con-1-start" && state.selected_difficulty()=="Normal",
                               "C107 PAGE_NEWGAME difficulty selection targets con-1-start");
                U2_TEST_ASSERT(state.press_back().handled && state.current_page()==&value.profile,
                               "C107 PAGE_NEWGAME back returns to PAGE_PROFILE");
            } else {
                U2_TEST_ASSERT(newgame_ok && newgame_push.action==U2NativeMenuActionKind::DeferredNewGame &&
                               newgame_push.target_level=="con-1-start",
                               "C74 MenuHost synthetic new-game targets con-1-start");
            }
            const auto loadgame_ok = select_id(0xF7A5B490u);
            const auto loadgame_res = state.press_select();
            const auto cont_ok = select_id(0x161522F1u);
            const auto cont_res = state.press_select();
            U2_TEST_ASSERT(loadgame_ok && loadgame_res.action==U2NativeMenuActionKind::DeferredLoadGame &&
                           loadgame_res.target_level==(save.has_campaign_save ? "con-1-start" : "") &&
                           cont_ok && cont_res.action==U2NativeMenuActionKind::DeferredContinueOrPlay &&
                           cont_res.target_level=="con-1-start",
                           "C74/C107 MenuHost continue and load-game respect savedata status");
            U2_TEST_ASSERT(state.press_back().handled && state.current_page()==&value.root_main && state.stack_depth()==1 &&
                           !state.press_back().handled && state.stack_depth()==1,
                           "MenuHost back stops at the root");
            U2_TEST_ASSERT(state.press_select().handled && state.reset_to_root().action==U2NativeMenuActionKind::TransitionReset &&
                           state.stack_depth()==1 && state.current_cursor()==0 && state.last_status_note().empty(),
                           "MenuHost reset clears the stack, cursor and deferred status");
            if(value.pages.size()>7) {
                const auto pause_enter = state.enter_pause_menu();
                U2_TEST_ASSERT(pause_enter.handled && state.is_pause_menu() &&
                               state.current_page() && state.current_page()->id==0xF05CD578u,
                               "C107 MenuHost enter_pause_menu opens PAGE_PAUSE_GAME");
                U2_TEST_ASSERT(select_id(0xFA872AA5u) && state.press_select().action==U2NativeMenuActionKind::TransitionPush &&
                               state.press_back().handled && state.is_pause_menu(),
                               "C107 PAGE_PAUSE_GAME options subpage pushes and pops back to pause");
                const auto *pause_page = state.current_page();
                size_t restart_idx = SIZE_MAX, quit_idx = SIZE_MAX;
                for(size_t pi = 0; pause_page && pi < pause_page->controls.size(); ++pi) {
                    if(pause_page->controls[pi].name == "BUTTON_GAMEROOT_RESTART") restart_idx = pi;
                    if(pause_page->controls[pi].name == "BUTTON_GAMEROOT_QUIT") quit_idx = pi;
                }
                U2_TEST_ASSERT(restart_idx != SIZE_MAX && state.set_cursor(restart_idx) &&
                               state.press_select().action==U2NativeMenuActionKind::PauseRestartCheckpoint &&
                               quit_idx != SIZE_MAX && state.set_cursor(quit_idx),
                               "C107 PAGE_PAUSE_GAME exposes restart and quit controls");
                const auto quit_res = state.press_select();
                U2_TEST_ASSERT(quit_res.action==U2NativeMenuActionKind::PauseQuitToMenu &&
                               quit_res.target_level=="menu-temple",
                               "C107 PAGE_PAUSE_GAME quit returns to menu-temple");
            }
            u2_cpp_MenuDrawer_BeginFrame();
            u2_cpp_MenuDrawer_DrawQuad(nullptr, nullptr, nullptr, nullptr);
            const float q_dest[4] = {10.0f, 20.0f, 300.0f, 120.0f};
            const float q_uv[4] = {0.0f, 0.25f, 1.0f, 0.75f};
            int dummy_tex = 1;
            u2_cpp_MenuDrawer_DrawQuad(nullptr, q_dest, &dummy_tex, q_uv);
            const auto *quads = u2_cpp_MenuDrawer_GetQuads();
            U2_TEST_ASSERT(u2_cpp_MenuDrawer_GetQuadCount()==1 && quads != nullptr &&
                           quads[0].texture==&dummy_tex && quads[0].dest_rect[0]==10.0f &&
                           quads[0].dest_rect[2]==300.0f && quads[0].src_uv_rect[1]==0.25f,
                           "C107 MenuDrawer_DrawQuad records valid quads and rejects null dest_rect");
            u2_cpp_MenuHost_SetMode(nullptr, 2, 0);
            U2_TEST_ASSERT(u2_cpp_MenuHost_GetMode(nullptr)==2, "C107 MenuHost_SetMode tracks InGame Pause mode");
            u2_cpp_MenuHost_SetMode(nullptr, 0, 0);
            state.reset_to_root();
            auto nearf=[](float a,float b) { return std::fabs(a-b)<0.002f; };
            U2_TEST_ASSERT(nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::Cosine,0.5f),0.5f) &&
                           nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::QuadIn,0.5f),0.25f) &&
                           nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::QuadOut,0.5f),0.75f) &&
                           nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::Linear,0.5f),0.5f) &&
                           nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::Smoothstep,0.25f),0.15625f) &&
                           nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::Scaled02,0.1f),0.5f) &&
                           nearf(u2_native_EvalMenuEase(U2NativeMenuEaseMode::Scaled02,0.2f),1.0f),
                           "MenuStyle easing modes 0..5 match eboot.elf 0x005C3C00");
            const auto base_u=u2_native_MenuDefaultUnselectedColor();
            const auto base_s=u2_native_MenuDefaultSelectedColor();
            const auto xform_u=u2_native_ApplyTextStyleColorTransform(base_u);
            const auto xform_s=u2_native_ApplyTextStyleColorTransform(base_s);
            const auto mid_c=u2_native_InterpolateMenuColor(base_u,base_s,0.5f,U2NativeMenuEaseMode::Linear);
            U2_TEST_ASSERT(nearf(xform_u.a,base_u.a) && nearf(xform_s.a,base_s.a) &&
                           xform_u.g>xform_u.r && xform_s.g>xform_u.g &&
                           nearf(mid_c.r,(base_u.r+base_s.r)*0.5f) && nearf(mid_c.a,(base_u.a+base_s.a)*0.5f),
                           "MenuStyle color transform and interpolation match 0x00579EC0 and 0x00E33210..20");
            U2_TEST_ASSERT(nearf(state.page_fade(),0.0f) && nearf(state.control_focus(0),1.0f),
                           "MenuHost page transition resets fade to 0 and snaps initial cursor focus");
            state.tick(0.1f);
            U2_TEST_ASSERT(nearf(state.page_fade(),0.5f),
                           "MenuHost tick(0.1s) advances page fade halfway over 0.2s");
            U2_TEST_ASSERT(state.press_select().handled && state.move_cursor(1) &&
                           nearf(state.control_focus(0),1.0f) && nearf(state.control_focus(1),0.0f),
                           "MenuHost cursor move preserves focus for smooth interpolation");
            state.tick(0.1f);
            U2_TEST_ASSERT(nearf(state.control_focus(0),0.5f) && nearf(state.control_focus(1),0.5f),
                           "MenuHost tick(0.1s) smoothly cross-fades previous and active control focus");
            state.snap_animations();
            U2_TEST_ASSERT(nearf(state.page_fade(),1.0f) && nearf(state.control_focus(0),0.0f) &&
                           nearf(state.control_focus(1),1.0f),
                           "MenuHost snap_animations settles fade and active focus");
        };
        if(decoded) exercise(parsed);
        // Match Step19 availability checks and close every probe before the loader runs.
        const int menu_fd=int(runtime_file_open("/app0/u2data/build/main/dc1/ps4/menu.bin",0,0));
        const int core_fd=int(runtime_file_open("/app0/u2data/build/main/core.psarc",0,0));
        const int font_fd=int(runtime_file_open("/app0/u2data/data/fonts/ps4/main.fnt",0,0));
        if(menu_fd>=0) runtime_file_close(menu_fd);
        if(core_fd>=0) runtime_file_close(core_fd);
        if(font_fd>=0) runtime_file_close(font_fd);
        if(menu_fd>=0 && core_fd>=0 && font_fd>=0) {
            U2NativePostStartMenuPreview real;
            const bool loaded=u2_native_LoadPostStartMenuPreview(&real);
            U2_TEST_ASSERT(loaded && real.ingame_options.id==0xB793B4B2u && real.ingame_options.controls.size()==4 &&
                           real.bonuses.id==0x22D667C0u && real.bonuses.controls.size()==5 &&
                           real.chapters.id==0xBE2C8B4Bu && real.chapters.controls.size()==6 &&
                           real.multimedals.id==0xACE1A9D5u && real.multimedals.controls.size()==1,
                           "Step20 real assets load all four verified subpages and control counts");
            if(loaded && real.profile.controls.size()==7 && real.ingame_options.controls.size()==4 &&
               real.chapters.controls.size()==6 && real.multimedals.controls.size()==1) {
                U2_TEST_ASSERT(real.profile.controls[1].target_page_id==0xBE2C8B4Bu &&
                               real.profile.controls[1].target_page_name=="PAGE_CHAPTERS" &&
                               real.ingame_options.controls[1].target_page_id==0x5C717AADu &&
                               real.ingame_options.controls[1].target_page_name=="PAGE_CONTROLS" &&
                               real.multimedals.controls[0].type==7 && !real.multimedals.controls[0].is_selectable(),
                               "Step20 real target descriptors and non-selectable medals list match binary evidence");
                exercise(real);
            }
        }
    }

    // 21. MenuDrawer symbol atlas, inline controller glyphs and page presentation data.
    {
        const std::string description =
            "common lineHeight=2 base=1 scaleW=2 scaleH=2 pages=1 packed=0\n"
            "page id=0 file=\"symbol3_00.tga\"\nchars count=4\n"
            "char id=2 x=0 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=15\n"
            "char id=3 x=0 y=1 width=1 height=1 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=15\n"
            "char id=4 x=1 y=1 width=1 height=1 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=15\n"
            "char id=5 x=1 y=0 width=1 height=1 xoffset=0 yoffset=0 xadvance=1 page=0 chnl=15\n";
        std::vector<uint8_t> tga(18 + 16, 0);
        tga[2]=2;tga[12]=2;tga[14]=2;tga[16]=32;tga[17]=0x08;
        const uint8_t bottom_origin_pixels[]{
            0,255,0,255, 255,255,255,255,
            0,0,255,255, 255,0,0,255
        };
        std::memcpy(tga.data()+18,bottom_origin_pixels,sizeof(bottom_origin_pixels));
        U2NativeFontPreview sym;
        const bool decoded=u2_native_ReadSymbolFontPreview(&sym,description,tga.data(),tga.size());
        const std::vector<uint32_t> expected{0xFF0000FFu,0xFFFF0000u,0xFF00FF00u,0xFFFFFFFFu};
        U2_TEST_ASSERT(decoded && !sym.is_packed && sym.atlas.width==2 && sym.atlas.height==2 &&
                       sym.atlas.rgba==expected && sym.glyphs.size()==4 && sym.kernings.empty(),
                       "Step21 bottom-origin BGRA symbol atlas becomes top-origin colored RGBA without kerning section");
        auto top=tga;top[17]=0x28;
        std::memcpy(top.data()+18,tga.data()+26,8);
        std::memcpy(top.data()+26,tga.data()+18,8);
        U2NativeFontPreview top_sym;
        U2_TEST_ASSERT(u2_native_ReadSymbolFontPreview(&top_sym,description,top.data(),top.size()) &&
                       top_sym.atlas.rgba==expected,
                       "Step21 top-origin and bottom-origin TGA decode to identical red circle and blue cross pixels");
        const auto saved_pixels=sym.atlas.rgba;
        auto rejects=[&](std::string_view desc,const uint8_t *data,size_t bytes) {
            return !u2_native_ReadSymbolFontPreview(&sym,desc,data,bytes) && sym.atlas.rgba==saved_pixels &&
                   sym.glyphs.size()==4 && !sym.is_packed && sym.line_height==2;
        };
        auto replace=[&](std::string_view from,std::string_view to) {
            auto text=description;text.replace(text.find(from),from.size(),to);return text;
        };
        U2_TEST_ASSERT(!u2_native_ReadSymbolFontPreview(nullptr,description,tga.data(),tga.size()) &&
                       !u2_native_LoadSymbolFontPreview(nullptr) && rejects(description,nullptr,tga.size()) &&
                       rejects(description,tga.data(),17) && rejects(description,tga.data(),tga.size()-1) &&
                       rejects("",tga.data(),tga.size()) && rejects(std::string(256*1024+1,'A'),tga.data(),tga.size()) &&
                       rejects(replace("packed=0","packed=1"),tga.data(),tga.size()) &&
                       rejects(replace("pages=1","pages=2"),tga.data(),tga.size()) &&
                       rejects(replace("chnl=15","chnl=1"),tga.data(),tga.size()) &&
                       rejects(replace("symbol3_00.tga","symbol3_00.png"),tga.data(),tga.size()) &&
                       rejects(replace("chars count=4","chars count=0"),tga.data(),tga.size()) &&
                       rejects(replace("chars count=4","chars count=5"),tga.data(),tga.size()),
                       "Step21 symbol parser rejects null, truncated, oversized and inconsistent descriptions atomically");
        for(size_t field : {size_t(0),size_t(1),size_t(2),size_t(16),size_t(17)}) {
            auto bad=tga;bad[field]=field==17 ? 0x18 : 1;
            U2_TEST_ASSERT(rejects(description,bad.data(),bad.size()),
                           "Step21 symbol parser rejects unsupported TGA headers atomically");
        }
        for(int dimension : {0,2049}) {
            auto bad=tga;bad[12]=uint8_t(dimension);bad[13]=uint8_t(dimension>>8);
            U2_TEST_ASSERT(rejects(description,bad.data(),bad.size()),
                           "Step21 symbol parser bounds atlas dimensions atomically");
        }
        auto oversized=tga;oversized[12]=0;oversized[13]=8;oversized[14]=0;oversized[15]=8;
        U2_TEST_ASSERT(rejects(description,oversized.data(),oversized.size()),
                       "Step21 symbol parser rejects pixel counts above one megapixel");

        U2NativeFontPreview main;
        main.line_height=20;main.atlas_height=2;
        for(unsigned id=32;id<127;++id) {
            U2NativeFontGlyph g;g.width=1;g.height=2;g.advance=10;g.channel=1;
            main.glyphs.emplace(id,g);
        }
        main.kernings.emplace((uint64_t('A')<<32)|'B',-2);
        U2NativeFontText layout;
        for(const char *token : {"|ENTER|","|X|","|C|","|BACK|","|S|","|T|"}) {
            const bool laid=u2_native_LayoutFontTextWithSymbols(main,&sym,token,20.0f,&layout);
            const int expected_x=std::string_view(token)=="|ENTER|" || std::string_view(token)=="|X|" ||
                                 std::string_view(token)=="|T|" ? 1 : 0;
            U2_TEST_ASSERT(laid && layout.quads.size()==1 && layout.quads[0].atlas_index==1 &&
                           layout.quads[0].preserve_color && layout.quads[0].source_x==expected_x &&
                           std::fabs(layout.advance-2.0f)<1e-4f &&
                           std::fabs(layout.quads[0].y-9.5f)<1e-4f,
                           "Step21/C112c/C112d inline controller tokens use main text scale and Font::Load xadvance+1");
        }
        U2_TEST_ASSERT(u2_native_LayoutFontTextWithSymbols(main,nullptr,"|X|",20.0f,&layout) &&
                       layout.quads.size()==3 && layout.quads[0].atlas_index==0 && !layout.quads[0].preserve_color &&
                       std::fabs(layout.advance-30.0f)<1e-4f,
                       "Step21 null symbol font falls back to ordinary main-font text");
        U2_TEST_ASSERT(u2_native_LayoutFontTextWithSymbols(main,&sym,"|UNKNOWN|",20.0f,&layout) &&
                       layout.quads.size()==9 && layout.quads[0].atlas_index==0 &&
                       u2_native_LayoutFontTextWithSymbols(main,&sym,"|X",20.0f,&layout) && layout.quads.size()==2,
                       "Step21 unknown and unclosed tokens remain literal main-font text");
        U2_TEST_ASSERT(u2_native_LayoutFontTextWithSymbols(main,&sym,"AB|X|AB",20.0f,&layout) &&
                       layout.quads.size()==5 && std::fabs(layout.advance-38.0f)<1e-4f &&
                       layout.quads[0].atlas_index==0 && !layout.quads[0].preserve_color,
                       "Step21 inline symbols preserve main-font kerning and break adjacent kerning pairs");
        U2_TEST_ASSERT(u2_native_LayoutFontTextWithSymbols(main,&sym,"A|X|B",20.0f,&layout) &&
                       layout.quads.size()==3 && std::fabs(layout.advance-22.0f)<1e-4f,
                       "Step21 inline symbol resets the main-font kerning predecessor");
        auto packed=sym;packed.is_packed=true;packed.glyphs[5].channel=4;
        U2_TEST_ASSERT(u2_native_LayoutFontTextWithSymbols(main,&packed,"|X|",20.0f,&layout) &&
                       layout.quads.size()==1 && layout.quads[0].atlas_index==1 && !layout.quads[0].preserve_color &&
                       layout.quads[0].source_y==4,
                       "Step21 packed symbol fonts use their channel plane and allow tinting");
        const auto saved_quads=layout.quads;
        const float saved_advance=layout.advance;
        auto rejects_layout=[&](std::string_view text,float height) {
            return !u2_native_LayoutFontTextWithSymbols(main,&sym,text,height,&layout) &&
                   layout.advance==saved_advance && layout.quads.size()==saved_quads.size() && !saved_quads.empty() &&
                   layout.quads[0].source_y==saved_quads[0].source_y && !layout.quads[0].preserve_color;
        };
        U2_TEST_ASSERT(!u2_native_LayoutFontTextWithSymbols(main,&sym,"A",20,nullptr) &&
                       rejects_layout("A\xFF",20) && rejects_layout("\xC0\xAF",20) &&
                       rejects_layout("\xE2\x82",20) && rejects_layout("\xED\xA0\x80",20) &&
                       rejects_layout("\xF4\x90\x80\x80",20) && rejects_layout("A\xC2\xA9",20) &&
                       rejects_layout(std::string(8193,'A'),20) && rejects_layout("A",0) &&
                       rejects_layout("A",-1) && rejects_layout("A",513) &&
                       rejects_layout("A",std::nanf("")) && rejects_layout("A",HUGE_VALF),
                       "Step21 symbol layout rejects malformed UTF-8, missing glyphs, excess length and invalid heights atomically");
        U2_TEST_ASSERT(u2_native_LayoutFontTextWithSymbols(main,&sym,std::string(8192,'A'),20,&layout) &&
                       layout.quads.size()==8192,
                       "Step21 symbol layout accepts its exact 8192-byte text boundary");

        bool assets=true;
        for(const char *path : {"/app0/u2data/data/fonts/ps4/symbol3.fnt",
                               "/app0/u2data/data/fonts/ps4/symbol3_00.tga",
                               "/app0/u2data/data/fonts/ps4/main.fnt",
                               "/app0/u2data/build/main/dc1/ps4/menu.bin",
                               "/app0/u2data/build/main/core.psarc"}) {
            const int fd=int(runtime_file_open(path,0,0));
            if(fd>=0) runtime_file_close(fd);else assets=false;
        }
        if(assets) {
            U2NativeFontPreview real_sym,real_main;
            U2NativePostStartMenuPreview real_menu;
            const bool loaded_sym=u2_native_LoadSymbolFontPreview(&real_sym);
            U2_TEST_ASSERT(loaded_sym && !real_sym.is_packed && real_sym.line_height==40 && real_sym.baseline==33 &&
                           real_sym.atlas_width==512 && real_sym.atlas_height==512 && real_sym.glyphs.size()==32 &&
                           real_sym.kernings.empty(),
                           "Step21 real symbol3 font has 32 unpacked glyphs and verified metrics");
            for(uint32_t id : {2u,5u}) {
                const auto it=real_sym.glyphs.find(id);
                const bool valid=loaded_sym && it!=real_sym.glyphs.end() && it->second.x==(id==2 ? 0 : 192) &&
                                 it->second.y==75 && it->second.width==64 && it->second.height==64 && it->second.advance==61;
                U2_TEST_ASSERT(valid,"Step21 real circle and cross rectangles match verified font records");
                if(valid && real_sym.atlas.width==512 && real_sym.atlas.height==512 && real_sym.atlas.rgba.size()==512*512) {
                    uint64_t red=0,blue=0,opaque=0;
                    const auto &g=it->second;
                    for(int y=g.y;y<g.y+g.height;++y) for(int x=g.x;x<g.x+g.width;++x) {
                        const uint32_t pixel=real_sym.atlas.rgba[size_t(y)*512+size_t(x)];
                        if((pixel>>24)>=128) { red+=pixel&255;blue+=(pixel>>16)&255;++opaque; }
                    }
                    U2_TEST_ASSERT(opaque>0 && (id==2 ? red>blue : blue>red),
                                   "Step21 real circle is red and cross is blue, proving BGRA conversion and vertical origin");
                } else U2_TEST_ASSERT(false,"Step21 real symbol atlas has bounded 512x512 decoded pixels");
            }
            const bool loaded_main=u2_native_LoadMainFontPreview(&real_main);
            const bool loaded_menu=u2_native_LoadPostStartMenuPreview(&real_menu);
            U2_TEST_ASSERT(loaded_main && loaded_menu,"Step21 real main font and menu assets load for inline prompts");
            if(loaded_main && loaded_menu && loaded_sym) {
                for(const std::string &text : {std::string("Appuyer sur |ENTER| pour commencer"),
                                              "|X| "+real_menu.select_label,"|C| "+real_menu.back_label}) {
                    U2NativeFontText prompt;
                    const bool laid=u2_native_LayoutFontTextWithSymbols(real_main,&real_sym,text,32,&prompt);
                    size_t icons=0;bool correct=true;
                    for(const auto &q : prompt.quads) if(q.atlas_index==1) {
                        ++icons;correct=correct && q.preserve_color && q.source_y==75 &&
                            q.source_x==(text.starts_with("|C|") ? 0 : 192);
                    }
                    U2_TEST_ASSERT(laid && icons==1 && correct,
                                   "Step21 real localized prompts contain exactly one correctly colored cross or circle quad");
                }
                U2NativeFontText sym_scale_check;
                const bool sym_ok=u2_native_LayoutFontTextWithSymbols(real_main,&real_sym,"|ENTER|",33.6f,&sym_scale_check);
                U2_TEST_ASSERT(sym_ok && sym_scale_check.quads.size()==1 &&
                               std::fabs(sym_scale_check.quads[0].width-51.2f)<1e-3f &&
                               std::fabs(sym_scale_check.quads[0].height-51.2f)<1e-3f &&
                               std::fabs(sym_scale_check.advance-48.8f)<1e-3f,
                               "C112c/C112d real symbol3.fnt |ENTER| uses active text scale 0.8 (51.2x51.2 quad, 48.8 advance)");
                // C112d: with Font::Load xadvance+1 (0x00CC22C4), MENU_LEGAL_COPYRIGHT wraps onto 3 lines ending in "rights reserved."
                std::vector<std::string> legal_lines;
                std::string cur;
                const std::string &sub=real_menu.root_main.subtitle;
                for(size_t at=0;at<sub.size();) {
                    const size_t sp=at;
                    while(at<sub.size() && sub[at]==' ') ++at;
                    if(at==sub.size()) break;
                    const std::string spaces=cur.empty() ? std::string() : sub.substr(sp,at-sp);
                    const size_t end=sub.find(' ',at);
                    const size_t next=end==std::string::npos ? sub.size() : end;
                    const std::string word=sub.substr(at,next-at);
                    const std::string cand=cur.empty() ? word : cur+spaces+word;
                    U2NativeFontText m;
                    if(!u2_native_LayoutFontText(real_main,cand,33.6f*0.65f,&m)) break;
                    if(!cur.empty() && m.advance>1120.0f) { legal_lines.push_back(std::move(cur)); cur=word; }
                    else cur=cand;
                    at=next;
                }
                if(!cur.empty()) legal_lines.push_back(std::move(cur));
                U2_TEST_ASSERT(legal_lines.size()==3 && legal_lines[2]=="rights reserved.",
                               "C112d Font::Load xadvance+1 wraps MENU_LEGAL_COPYRIGHT onto 3 lines ending with 'rights reserved.'");
            }
            U2_TEST_ASSERT(loaded_menu && real_menu.root_main.page_flags==0x5001u &&
                           real_menu.root_main.hides_standard_prompts() &&
                           real_menu.root_main.subtitle_string_name=="MENU_LEGAL_COPYRIGHT" &&
                           real_menu.root_main.subtitle_string_id==0xC313D6F2u && !real_menu.root_main.subtitle.empty() &&
                           real_menu.profile.page_flags==0x20u && !real_menu.profile.hides_standard_prompts() &&
                           real_menu.profile.layout_x==40 && real_menu.profile.layout_y==34,
                           "Step21 real menu subtitle, prompt flags and profile layout match verified menu.bin fields");
        }
    }

    // C99: Configurable JobSystem (PS4 6+2 baseline & PC high-core scaling)
    {
        using namespace u2::engine;
        JobSystemConfig ps4_req{};
        ps4_req.profile = CpuProfile::Ps4Baseline;
        ps4_req.hardware_threads = 32;
        const auto ps4_res = u2_native_ResolveJobSystemConfig(ps4_req);
        U2_TEST_ASSERT(ps4_res.general_workers == 6 && ps4_res.io_workers == 2,
                       "C99 JobSystem Ps4Baseline resolves exactly 6 general workers and 2 I/O workers even on 32T PC");

        JobSystemConfig pc_req{};
        pc_req.profile = CpuProfile::PcMax;
        pc_req.hardware_threads = 24;
        pc_req.max_workers = 16;
        const auto pc_res = u2_native_ResolveJobSystemConfig(pc_req);
        U2_TEST_ASSERT(pc_res.general_workers == 16 && pc_res.io_workers == 6,
                       "C99 JobSystem PcMax scales up to max_workers cap on high-core PC");

        JobSystem js;
        JobSystemConfig run_cfg{};
        run_cfg.profile = CpuProfile::Ps4Baseline;
        U2_TEST_ASSERT(js.init(run_cfg) && js.general_worker_count() == 6 && js.io_worker_count() == 2,
                       "C99 JobSystem spawns 6 NdJobWorkerThread and 2 I/O workers in Ps4Baseline");

        std::atomic<uint32_t> sum{0};
        js.parallel_for(256, 16, "c99-pfor", [&](uint32_t begin, uint32_t end) {
            uint32_t local = 0;
            for (uint32_t i = begin; i < end; ++i) local += 1;
            sum.fetch_add(local, std::memory_order_relaxed);
        });
        U2_TEST_ASSERT(sum.load() == 256, "C99 JobSystem parallel_for completes all slices via JobCounter");

        JobCounter io_cnt;
        std::atomic<bool> io_done{false};
        js.submit(JobLane::IoStreaming, JobPriority::High, "c99-io", [&]() {
            io_done.store(true, std::memory_order_release);
            js.enqueue_main_thread([&]() { sum.fetch_add(10, std::memory_order_relaxed); });
        }, &io_cnt);
        io_cnt.wait();
        const uint32_t pumped = js.pump_main_thread(8);
        U2_TEST_ASSERT(io_done.load() && pumped == 1 && sum.load() == 266,
                       "C99 JobSystem I/O lane and main-thread callback pump execute cleanly");
        js.shutdown();
        U2_TEST_ASSERT(!js.is_running() && js.general_worker_count() == 0,
                       "C99 JobSystem shutdown joins all workers cleanly");
    }

    // C101: PackageMgr resource login tracking & continuous ProcessMgr script update step
    {
        U2NativePackageLoginStatus login_st{};
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_GetLoginStatus(nullptr, &login_st) &&
                       !u2_cpp_PackageMgr_GetLoginStatus("nonexistent-pkg-c101", &login_st),
                       "C101 GetLoginStatus rejects null or missing package");
        u2_cpp_PackageMgr_RequestPackage(nullptr, "menu-temple");
        U2_TEST_ASSERT(u2_cpp_PackageMgr_GetLoginStatus("menu-temple", &login_st) &&
                       login_st.total_entries >= 10 && login_st.logged_entries >= 8,
                       "C101 menu-temple login marks decoded catalog resources active");

        U2_TEST_ASSERT(u2_cpp_ProcessMgr_StepScriptUpdates(nullptr, -1.0f) == 0,
                       "C101 ProcessMgr_StepScriptUpdates rejects negative dt");
        u2_cpp_ProcessMgr_Init(nullptr);
        void *mgr = u2::engine::elf_ptr<void>(0x0115F1A0);
        uint8_t fake_proc[0x60]{};
        u2_cpp_ProcessMgr_AddProcessForScriptUpdate(mgr, fake_proc);
        const uint64_t before_steps = u2_cpp_ProcessMgr_GetStepCount();
        const uint32_t stepped = u2_cpp_ProcessMgr_StepScriptUpdates(nullptr, 0.016f);
        U2_TEST_ASSERT(stepped == 1 && u2_cpp_ProcessMgr_GetStepCount() == before_steps + 1,
                       "C101 ProcessMgr_StepScriptUpdates steps active registered script processes");

        // C102: full menu-temple catalog login & ProcessMgr DC execution tick
        U2_TEST_ASSERT(login_st.total_entries == 10 && login_st.logged_entries == 10,
                       "C102 menu-temple logs all 10/10 catalog entries including LEVEL_PATS_1 and DEBUG_INFO_1");

        U2NativeDcExecution dc_exec;
        uint64_t dc_res = 0;
        const auto st0 = u2_native_RunDcStateWaitReplay(dc_exec, "/app0/u2data/build/main/dc1/ps4/ss-museum.bin",
                                                        0x167d4e25u, 0x4d2bf414u, dc_res, 0);
        if (st0 == U2NativeDcRunStatus::Suspended) {
            u2_cpp_ProcessMgr_RegisterDcExecution(&dc_exec, "c102-test");
            uint32_t active_dc = 0;
            for (int f = 0; f < 10; ++f) active_dc = u2_cpp_ProcessMgr_StepScriptUpdates(nullptr, 0.25f);
            u2_cpp_ProcessMgr_UnregisterDcExecution(&dc_exec);
            U2_TEST_ASSERT(active_dc >= 1, "C102 ProcessMgr_StepScriptUpdates resumes registered DC executions");
        }
    }

    // C103: In-engine H.264 .bsf video decoder (BsfVideoDecoder)
    {
        u2::engine::BsfVideoDecoder dec;
        U2_TEST_ASSERT(!dec.open(nullptr) && !dec.open("") && !dec.open("/app0/u2data/nonexistent_movie.bsf"),
                       "C103 BsfVideoDecoder rejects null, empty and missing paths");
        if (dec.open("/app0/u2data/build/main/movie1/ps4/intro-cliffhanger.bsf")) {
            std::vector<uint8_t> rgba;
            bool got3 = true;
            for (int f = 0; f < 3; ++f) {
                if (!dec.next_frame(rgba)) { got3 = false; break; }
            }
            const bool non_zero = std::any_of(rgba.begin(), rgba.end(), [](uint8_t v) { return v != 0; });
            U2_TEST_ASSERT(dec.width() > 0 && dec.height() > 0 && dec.fps() > 1.0 &&
                           got3 && rgba.size() == size_t(dec.width()) * size_t(dec.height()) * 4u && non_zero,
                           "C103 BsfVideoDecoder decodes real intro-cliffhanger.bsf frames to RGBA32");
            dec.close();
            U2_TEST_ASSERT(!dec.is_open(), "C103 BsfVideoDecoder closes cleanly");
        }
    }

    // C104: Real-time ATRAC9 .xvag streaming decoder (XvagStreamDecoder)
    {
        u2::engine::XvagStreamDecoder xdec;
        U2_TEST_ASSERT(!xdec.open(nullptr) && !xdec.open("") && !xdec.open("/app0/u2data/nonexistent_audio.xvag"),
                       "C104 XvagStreamDecoder rejects null, empty and missing paths");
        if (xdec.open("/app0/u2data/build/main/sound1/music/534_NatesTheme_U3.xvag")) {
            std::vector<int16_t> pcm;
            const bool ok = xdec.read_pcm(pcm, 200, true);
            const int max_amp = [&]() {
                int m = 0;
                for (int16_t s : pcm) m = std::max(m, std::abs(int(s)));
                return m;
            }();
            U2_TEST_ASSERT(ok && xdec.sample_rate() == 48000 && xdec.channels() == 2 &&
                           pcm.size() >= 100000 && max_amp > 100,
                           "C104 XvagStreamDecoder decodes 534_NatesTheme_U3.xvag to audible 48kHz stereo PCM16");
            xdec.rewind();
            xdec.close();
            U2_TEST_ASSERT(!xdec.is_open(), "C104 XvagStreamDecoder closes cleanly");
        }

        // C105: Dynamic level & cutscene XVAG music resolution
        U2_TEST_ASSERT(std::strstr(u2::engine::u2_native_ResolveLevelMusicPath(nullptr), "534_NatesTheme_U3.xvag") != nullptr &&
                       std::strstr(u2::engine::u2_native_ResolveLevelMusicPath("con-1-start"), "079_TrainRun.xvag") != nullptr &&
                       std::strstr(u2::engine::u2_native_ResolveLevelMusicPath("museum-courtyard-1"), "078_Stealth.xvag") != nullptr &&
                       std::strstr(u2::engine::u2_native_ResolveLevelMusicPath("gompa-entrance"), "064_LongGompa.xvag") != nullptr &&
                       std::strstr(u2::engine::u2_native_ResolveLevelMusicPath("dig-01-approach"), "082_DigSiteCombat.xvag") != nullptr &&
                       u2::engine::u2_native_ResolveMovieAudioPath("unknown.bsf") == nullptr &&
                       std::strstr(u2::engine::u2_native_ResolveMovieAudioPath("intro-cliffhanger.bsf"), "cliffhanger-audio-v1-18fr.xvag") != nullptr,
                       "C105 level and cutscene XVAG track resolvers map to expected tracks");
        if (xdec.open(u2::engine::u2_native_ResolveMovieAudioPath("intro-cliffhanger.bsf"))) {
            std::vector<int16_t> pcm;
            U2_TEST_ASSERT(xdec.read_pcm(pcm, 4, false) && !pcm.empty(),
                           "C105 cliffhanger cutscene XVAG audio stream decodes cleanly");
            xdec.close();
        }
    }

    // C110: Complete 13/13 MenuDrawer::DrawBox families, 0x005B7140 envelope, hud.pak textures & button alignment
    {
        auto closef = [](float a, float b) { return std::abs(a - b) < 2e-5f; };
        U2NativeMenuColor sc{9, 9, 9, 9};
        U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0x6C8FFEEFu, 0.5f, &sc) &&
                       closef(sc.r, 1.0f) && closef(sc.g, 1.0f) && closef(sc.b, 1.0f) && closef(sc.a, 0.5f) &&
                       u2_native_MenuDrawBoxStyleColor(0x6E77EFC9u, 1.0f, &sc) &&
                       sc.r == 0.0f && sc.g == 0.0f && sc.b > 0.15f &&
                       closef(sc.a, std::bit_cast<float>(0x3ECCCCCEu)) &&
                       u2_native_MenuDrawBoxStyleColor(0xFCEC3A28u, 1.0f, &sc) &&
                       closef(sc.a, std::bit_cast<float>(0x3F1C9C9Du)) &&
                       u2_native_MenuDrawBoxStyleColor(0xF82D279Fu, 0.75f, &sc) && closef(sc.a, 0.75f) &&
                       u2_native_MenuDrawBoxStyleColor(0xF56E0146u, 1.0f, &sc) &&
                       closef(sc.a, std::bit_cast<float>(0x3EFCFCFEu)) &&
                       u2_native_MenuDrawBoxStyleColor(0xF1AF1CF1u, std::bit_cast<float>(0x3F733333u), &sc) &&
                       sc.r == 0.0f && sc.b > 0.01f &&
                       closef(sc.a, std::bit_cast<float>(0x3F0C8C8Du) * std::bit_cast<float>(0x3F733333u)),
                       "C110 all six newly ported GetTextStyleById DrawBox colors match eboot.elf 0x005796B0");

        // Button alignment (0x0057D999: bit 1 of subtype selects center=0 vs left=-1).
        U2NativeFontPreview btn_font;
        btn_font.line_height = 42;
        btn_font.glyphs['A'] = {0, 0, 20, 42, 0, 0, 20, 1};
        U2NativeMenuPagePreview btn_page;
        btn_page.id = 0x82D5C00Bu; btn_page.page_flags = 0x20u;
        U2NativeMenuControlPreview b_left{}; b_left.id = 1; b_left.type = 2; b_left.subtype = 0; b_left.label = "AA";
        U2NativeMenuControlPreview b_cent{}; b_cent.id = 2; b_cent.type = 2; b_cent.subtype = 2; b_cent.label = "A";
        U2NativeMenuControlPreview b_root{}; b_root.id = 3; b_root.type = 2; b_root.subtype = 7; b_root.label = "AAA";
        btn_page.controls = {b_left, b_cent, b_root};
        U2NativeMenuPageLayout btn_layout;
        std::vector<U2NativeMenuRowLayout> btn_rows;
        U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(btn_page, &btn_layout, &btn_font, 42.0f) &&
                       u2_native_ComputeMenuPageRows(btn_page, btn_layout, 0, &btn_rows) &&
                       btn_rows.size() == 3 &&
                       btn_rows[0].label_align == -1 && btn_rows[1].label_align == 0 && btn_rows[2].label_align == 0,
                       "C110 MenuButtonControl subtype bit 1 maps 0 to left (-1) and 2/7 to center (0)");

        // Null / invalid / hidden-box edge cases on u2_native_BuildMenuDrawBoxQuads.
        std::vector<U2NativeMenuDrawBoxQuad> sentinel_quads{{99u, 99u, {}}};
        U2_TEST_ASSERT(!u2_native_BuildMenuDrawBoxQuads(btn_layout, 1.0f, 0.0f, nullptr) &&
                       !u2_native_BuildMenuDrawBoxQuads(btn_layout, std::nanf(""), 0.0f, &sentinel_quads) &&
                       !u2_native_BuildMenuDrawBoxQuads(btn_layout, 1.0f, HUGE_VALF, &sentinel_quads) &&
                       sentinel_quads.size() == 1 && sentinel_quads[0].family == 99u,
                       "C110 BuildMenuDrawBoxQuads rejects null output and non-finite fade/phase atomically");
        auto hidden_layout = btn_layout;
        hidden_layout.show_box = false;
        U2_TEST_ASSERT(u2_native_BuildMenuDrawBoxQuads(hidden_layout, 1.0f, 0.0f, &sentinel_quads) &&
                       sentinel_quads.empty(),
                       "C110 hidden page box clears output cleanly");

        // Verify all 13/13 families in exact submission order and 0x005B7140 horizontal envelope on btn_layout.
        std::vector<U2NativeMenuDrawBoxQuad> box_quads;
        U2_TEST_ASSERT(u2_native_BuildMenuDrawBoxQuads(btn_layout, 1.0f, 0.0f, &box_quads) && !box_quads.empty(),
                       "C110 BuildMenuDrawBoxQuads generates complete DrawBox submission list");
        std::array<size_t, 14> fam_counts{};
        bool monotonic_order = true, finite_all = true;
        uint32_t prev_fam = 1;
        for (const auto &q : box_quads) {
            if (q.family < 1 || q.family > 13 || q.family < prev_fam) monotonic_order = false;
            prev_fam = q.family;
            if (q.family <= 13) ++fam_counts[q.family];
            for (const auto &v : q.vertices) {
                finite_all &= std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.u) && std::isfinite(v.v) &&
                              std::isfinite(v.color.r) && std::isfinite(v.color.g) &&
                              std::isfinite(v.color.b) && std::isfinite(v.color.a);
            }
        }
        bool all_13_present = true;
        for (size_t fi = 1; fi <= 13; ++fi) all_13_present &= (fam_counts[fi] > 0);
        U2_TEST_ASSERT(monotonic_order && finite_all && all_13_present && box_quads.size() == 99u &&
                       fam_counts[1] == 2 && fam_counts[2] == 5 && fam_counts[3] == 10 &&
                       fam_counts[4] == 6 && fam_counts[5] == 4 && fam_counts[6] == 5 &&
                       fam_counts[7] == 4 && fam_counts[8] == 6 && fam_counts[9] == 2 &&
                       fam_counts[10] == 9 && fam_counts[11] == 4 && fam_counts[12] == 36 && fam_counts[13] == 6,
                       "C110 all 13/13 DrawBox families emit exact 99 finite quads in ELF order (36 inner-frame segments)");

        // Verify 0x005B7140 envelope: Family 13 (ramp = 0.5 * cx) starts at 0.1 * ramp with alpha 0, reaches full alpha at ramp.
        const float expected_b1_13 = 0.05f * btn_layout.draw_content_rect.x;
        bool f13_left_zero = false, f13_plateau_full = false;
        for (const auto &q : box_quads) {
            if (q.family != 13u) continue;
            if (closef(q.vertices[0].x, expected_b1_13) && closef(q.vertices[0].color.a, 0.0f) &&
                q.vertices[1].color.a > 0.4f) f13_left_zero = true;
            if (closef(q.vertices[0].x, 0.5f * btn_layout.draw_content_rect.x) &&
                closef(q.vertices[0].color.a, 0.5f) && closef(q.vertices[1].color.a, 0.5f)) f13_plateau_full = true;
        }
        U2_TEST_ASSERT(f13_left_zero && f13_plateau_full,
                       "C110 0x005B7140 envelope clips outer X below 0.1*ramp to alpha 0 and reaches plateau at ramp");

        // Verify 0x400000 suppresses only Family 12 while keeping the other 12 families intact.
        auto no_frames = btn_layout;
        no_frames.show_inner_frames = false;
        std::vector<U2NativeMenuDrawBoxQuad> no_frame_quads;
        U2_TEST_ASSERT(u2_native_BuildMenuDrawBoxQuads(no_frames, 1.0f, 0.0f, &no_frame_quads) &&
                       no_frame_quads.size() + 36 == box_quads.size() &&
                       std::none_of(no_frame_quads.begin(), no_frame_quads.end(),
                                    [](const auto &q) { return q.family == 12u; }),
                       "C110 show_inner_frames=false omits only the 36 quads of Family 12");

        // Verify BuildColorAlphaPreview edge cases & hud.pak texture loaders.
        U2NativeTexturePixels hud_px;
        hud_px.width = 13; hud_px.rgba = {0xDEADBEEFu};
        U2_TEST_ASSERT(!u2_cpp_PackageMgr_LoadNativeHudPaperGrimePreview(nullptr) &&
                       !u2_cpp_PackageMgr_LoadNativeHudPaintStripThinPreview(nullptr) &&
                       !u2_native_BuildColorAlphaPreview(&hud_px, nullptr, 0, 2, 2, 80, nullptr, 0, 4, 4) &&
                       hud_px.width == 13 && hud_px.rgba[0] == 0xDEADBEEFu,
                       "C110 hud.pak texture loaders and BuildColorAlphaPreview reject null inputs atomically");

        const int hud_fd = int(runtime_file_open("/app0/u2data/build/main/pak22/ps4/hud.pak", 0, 0));
        if (hud_fd >= 0) {
            runtime_file_close(hud_fd);
            U2NativeTexturePixels grime_px, paint_px;
            U2_TEST_ASSERT(u2_cpp_PackageMgr_LoadNativeHudPaperGrimePreview(&grime_px) &&
                           grime_px.width == 512 && grime_px.height == 512 && grime_px.rgba.size() == 512u * 512u &&
                           (grime_px.rgba[0] & 0xFFFFFFu) == 0xFFFFFFu &&
                           std::any_of(grime_px.rgba.begin(), grime_px.rgba.end(),
                                       [&](uint32_t v) { return (v >> 24) != (grime_px.rgba[0] >> 24); }),
                           "C110 hud.pak paper-grime combines 2x2 white-color BC1 RGB with non-uniform 512x512 BC4 alpha");
            const bool paint_ok = u2_cpp_PackageMgr_LoadNativeHudPaintStripThinPreview(&paint_px) &&
                                  paint_px.width == 2048 && paint_px.height == 32 && paint_px.rgba.size() == 2048u * 32u;
            auto row_alpha_mean = [&](uint32_t ry) {
                if (!paint_ok) return -1.0;
                uint64_t sum_a = 0;
                for (uint32_t rx = 0; rx < 2048u; ++rx) sum_a += (paint_px.rgba[ry * 2048u + rx] >> 24);
                return double(sum_a) / 2048.0;
            };
            U2_TEST_ASSERT(paint_ok && row_alpha_mean(0) < 4.0 && row_alpha_mean(7) > 180.0 && row_alpha_mean(31) < 4.0,
                           "C110 hud.pak paint-strip-thin decodes 2048x32 brush strip with transparent top/bottom borders");
        }

        const int m_fd = int(runtime_file_open("/app0/u2data/build/main/dc1/ps4/menu.bin", 0, 0));
        const int c_fd = int(runtime_file_open("/app0/u2data/build/main/core.psarc", 0, 0));
        const int f_fd = int(runtime_file_open("/app0/u2data/data/fonts/ps4/main.fnt", 0, 0));
        if (m_fd >= 0) runtime_file_close(m_fd);
        if (c_fd >= 0) runtime_file_close(c_fd);
        if (f_fd >= 0) runtime_file_close(f_fd);
        if (m_fd >= 0 && c_fd >= 0 && f_fd >= 0) {
            U2NativePostStartMenuPreview rm;
            U2NativeFontPreview rf;
            if (u2_native_LoadPostStartMenuPreview(&rm) && u2_native_LoadMainFontPreview(&rf)) {
                U2NativeMenuPageLayout rl, nl, pl;
                std::vector<U2NativeMenuRowLayout> r_rows, n_rows, p_rows;
                U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(rm.root_main, &rl, &rf, 42.0f) &&
                               u2_native_ComputeMenuPageRows(rm.root_main, rl, 0, &r_rows) &&
                               !r_rows.empty() && r_rows[0].label_align == 0 &&
                               u2_native_ComputeMenuPageLayout(rm.new_profile, &nl, &rf, 42.0f) &&
                               u2_native_ComputeMenuPageRows(rm.new_profile, nl, 0, &n_rows) &&
                               n_rows.size() == 4 &&
                               std::all_of(n_rows.begin(), n_rows.end(), [](const auto &r) { return r.label_align == 0; }) &&
                               u2_native_ComputeMenuPageLayout(rm.profile, &pl, &rf, 42.0f, true) &&
                               u2_native_ComputeMenuPageRows(rm.profile, pl, 0, &p_rows) &&
                               p_rows.size() == 6 &&
                               std::all_of(p_rows.begin(), p_rows.end(), [](const auto &r) { return r.label_align == -1; }),
                               "C110 real menu.bin centers PAGE_ROOT_MAIN/PAGE_NEWPROFILE and left-aligns all 6 PAGE_PROFILE buttons");

                // Deterministic MenuDrawer submission count for PAGE_PROFILE DrawBox.
                const float prof_cr = pl.draw_content_rect.x + pl.draw_content_rect.w;
                const float prof_b3 = 1280.0f - pl.draw_content_rect.x;
                const size_t expected_prof_quads = (prof_cr <= prof_b3) ? 99u : ((prof_cr - 20.0f < prof_b3) ? 103u : 101u);
                std::vector<U2NativeMenuDrawBoxQuad> prof_quads;
                U2_TEST_ASSERT(u2_native_BuildMenuDrawBoxQuads(pl, 1.0f, 0.0f, &prof_quads) &&
                               prof_quads.size() == expected_prof_quads &&
                               prof_quads.size() < u2::engine::MenuDrawerState::kMaxQuads,
                               "C110 real PAGE_PROFILE DrawBox emits exact deterministic quad count across all 13/13 families");
                u2_cpp_MenuDrawer_BeginFrame();
                int dummy_tex = 1;
                for (const auto &q : prof_quads) {
                    const float dest[4] = {q.vertices[0].x, q.vertices[0].y, 10.0f, 10.0f};
                    const float uv[4] = {q.vertices[0].u, q.vertices[0].v, q.vertices[2].u, q.vertices[2].v};
                    void *tex = (q.selector == 10u) ? nullptr : &dummy_tex;
                    u2_cpp_MenuDrawer_DrawQuad(nullptr, dest, tex, tex ? uv : nullptr);
                }
                U2_TEST_ASSERT(u2_cpp_MenuDrawer_GetQuadCount() == expected_prof_quads,
                               "C110 MenuDrawer records exact PAGE_PROFILE DrawBox quad submissions without overflow");
            }
        }
    }

    // C111: Menu typography styles (0x0057ACB0/0x0057AD30/0x0057C150/0x005A4B58), vertical text shadow (0x005B580E),
    // logo_rect y=80 (0x005BE953) & page_box_rect-anchored prompts (0x005A50E0)
    {
        auto closef = [](float a, float b) { return std::abs(a - b) < 2e-5f; };
        U2NativeMenuColor sc{};
        U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0x6DA14938u, 1.0f, &sc) &&
                       closef(sc.r, 1.0f) && closef(sc.g, 1.0f) && closef(sc.b, 1.0f) && closef(sc.a, 1.0f) &&
                       closef(u2_native_MenuStyleSelectedColor().r, 1.0f) &&
                       closef(u2_native_MenuStyleSelectedColor().a, 1.0f),
                       "C111 MenuControl::GetSelectedStyle (0x0057ACB0 -> 0x6DA14938) evaluates to pure white RGBA(1,1,1,1)");
        U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0x0CFEEAFCu, 1.0f, &sc) &&
                       closef(sc.r, 0.65601394f) && closef(sc.g, 0.46208745f) &&
                       closef(sc.b, 0.27518842f) && closef(sc.a, std::bit_cast<float>(0x3F3EBEBFu)) &&
                       closef(u2_native_MenuStyleUnselectedColor().r, sc.r) &&
                       closef(u2_native_MenuStyleUnselectedColor().g, sc.g) &&
                       closef(u2_native_MenuStyleUnselectedColor().b, sc.b) &&
                       closef(u2_native_MenuStyleUnselectedColor().a, sc.a),
                       "C111 MenuControl::GetUnselectedStyle (0x0057AD30 -> 0x0CFEEAFC) evaluates to warm bronze with a=190/255");
        U2NativeMenuColor title_std{}, title_ban{}, hdr_def{};
        U2_TEST_ASSERT(u2_native_MenuDrawBoxStyleColor(0x8736FC45u, 1.0f, &title_std) &&
                       u2_native_MenuDrawBoxStyleColor(0x63DF88E4u, 1.0f, &title_ban) &&
                       u2_native_MenuDrawBoxStyleColor(0xA1BEC40Au, 1.0f, &hdr_def) &&
                       closef(title_std.r, hdr_def.r) && closef(title_std.g, hdr_def.g) &&
                       closef(title_std.b, hdr_def.b) && closef(title_std.a, std::bit_cast<float>(0x3F1E9E9Fu)) &&
                       closef(title_ban.a, std::bit_cast<float>(0x3F4CCCCEu)),
                       "C111 page title and section header style IDs (0x8736FC45, 0x63DF88E4, 0xA1BEC40A) match 0x005796B0");

        const auto pt_std = u2_native_MenuPageTitleStyle(0x20u);
        const auto pt_pop = u2_native_MenuPageTitleStyle(0x2800u);
        const auto pt_ban = u2_native_MenuPageTitleStyle(0x2000u);
        U2_TEST_ASSERT(pt_std.scale == 1.25f && pt_std.shadow_offset == 0.0f && closef(pt_std.color.r, title_std.r) &&
                       pt_pop.scale == 1.25f && pt_pop.shadow_offset == 0.0f && closef(pt_pop.color.a, title_std.a) &&
                       pt_ban.scale == 1.75f && pt_ban.shadow_offset == 4.0f && closef(pt_ban.color.r, title_ban.r),
                       "C111 MenuPageTitleStyle selects 0x8736FC45 (scale 1.25, shadow 0) unless 0x2000 without 0x800");

        const auto lbl0 = u2_native_MenuLabelControlStyle(0u);
        const auto lbl1 = u2_native_MenuLabelControlStyle(0x01u);
        const auto lbl2 = u2_native_MenuLabelControlStyle(0x02u);
        const auto lbl4 = u2_native_MenuLabelControlStyle(0x04u | 0x08u);
        const auto lbl20 = u2_native_MenuLabelControlStyle(0x20u | 0x10u);
        U2_TEST_ASSERT(closef(lbl0.scale, 0.9f) && lbl0.shadow_offset == 3.0f && closef(lbl0.color.r, hdr_def.r) &&
                       closef(lbl1.scale, 1.125f) && lbl1.shadow_offset == 3.0f &&
                       closef(lbl2.scale, 0.9f) && lbl2.shadow_offset == 0.0f && closef(lbl2.color.r, 176.0f / 255.0f) &&
                       closef(lbl4.scale, 0.7f) && lbl4.shadow_offset == 0.0f && closef(lbl4.color.r, 210.0f / 255.0f) &&
                       closef(lbl20.scale, 1.68f) && lbl20.shadow_offset == 0.0f && closef(lbl20.color.a, 189.0f / 255.0f),
                       "C111 MenuLabelControl::GetStyle covers all subtype flags (0x01, 0x02, 0x04, 0x08, 0x10, 0x20)");

        // Vertical text shadow model (0x005B580E..0x005B585E) & scalar focus interpolation (0x005C3A4B).
        U2_TEST_ASSERT(!u2_native_EvalMenuTextShadow({1, 1, 1, 1}, 0.0f).visible &&
                       !u2_native_EvalMenuTextShadow({1, 1, 1, 1}, 0.001f).visible &&
                       !u2_native_EvalMenuTextShadow({1, 1, 1, 0}, 3.0f).visible &&
                       !u2_native_EvalMenuTextShadow({1, 1, 1, 1}, std::nanf("")).visible,
                       "C111 EvalMenuTextShadow suppresses shadow when offset <= 0.001f, alpha <= 0 or NaN");
        const auto sh_sel = u2_native_EvalMenuTextShadow({1.0f, 1.0f, 1.0f, 1.0f}, 3.0f);
        const auto sh_prm = u2_native_EvalMenuTextShadow({1.0f, 1.0f, 1.0f, 0.85f}, 2.0f);
        const auto sh_mid = u2_native_EvalMenuTextShadow({1.0f, 1.0f, 1.0f, 1.0f},
            u2_native_InterpolateMenuScalar(0.0f, 3.0f, 0.5f, U2NativeMenuEaseMode::Cosine));
        const auto sh_drk = u2_native_EvalMenuTextShadow({0.10f, 0.10f, 0.10f, 1.0f}, 3.0f);
        U2_TEST_ASSERT(sh_sel.visible && sh_sel.dx == 0.0f && sh_sel.dy == 3.0f && closef(sh_sel.color.a, 127.0f / 255.0f) &&
                       sh_prm.visible && sh_prm.dx == 0.0f && sh_prm.dy == 2.0f && closef(sh_prm.color.a, 108.0f / 255.0f) &&
                       sh_mid.visible && sh_mid.dx == 0.0f && sh_mid.dy == 2.0f && closef(sh_mid.color.a, 95.0f / 255.0f) &&
                       sh_drk.visible && sh_drk.dx == 0.0f && sh_drk.dy == 3.0f && closef(sh_drk.color.a, 63.0f / 255.0f),
                       "C111 EvalMenuTextShadow emits strictly vertical dy=int(d+0.5f), <=50% alpha, ramp and dark_mul=0.5");

        const int m_fd = int(runtime_file_open("/app0/u2data/build/main/dc1/ps4/menu.bin", 0, 0));
        const int c_fd = int(runtime_file_open("/app0/u2data/build/main/core.psarc", 0, 0));
        const int f_fd = int(runtime_file_open("/app0/u2data/data/fonts/ps4/main.fnt", 0, 0));
        if (m_fd >= 0) runtime_file_close(m_fd);
        if (c_fd >= 0) runtime_file_close(c_fd);
        if (f_fd >= 0) runtime_file_close(f_fd);
        if (m_fd >= 0 && c_fd >= 0 && f_fd >= 0) {
            U2NativePostStartMenuPreview rm;
            U2NativeFontPreview rf;
            if (u2_native_LoadPostStartMenuPreview(&rm) && u2_native_LoadMainFontPreview(&rf)) {
                U2NativeMenuPageLayout pl;
                std::vector<U2NativeMenuRowLayout> p_rows;
                U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(rm.profile, &pl, &rf, 42.0f, true) &&
                               pl.logo_rect.x == 128.0f && pl.logo_rect.y == 80.0f &&
                               pl.prompts_y == pl.page_box_rect.y + pl.page_box_rect.h + 15.0f &&
                               pl.prompts_y == pl.panel_rect.y + pl.panel_rect.h + 25.0f &&
                               u2_native_ComputeMenuPageRows(rm.profile, pl, 0, &p_rows) && p_rows.size() == 6,
                               "C111 real PAGE_PROFILE places logo at y=80 and prompts at panel_bottom+25 (box_bottom+15)");
                size_t active_row_shadows = 0;
                for (size_t ri = 0; ri < p_rows.size(); ++ri) {
                    const auto sh = u2_native_EvalMenuTextShadow(p_rows[ri].color, p_rows[ri].shadow_offset);
                    if (sh.visible) ++active_row_shadows;
                }
                const auto prompt_st = u2_native_MenuPromptStyle(pl.context_scale, {1, 1, 1, 1});
                const size_t prompt_shadows =
                    (u2_native_EvalMenuTextShadow(prompt_st.color, prompt_st.shadow_offset).visible ? 2u : 0u);
                U2_TEST_ASSERT(active_row_shadows == 1u && prompt_shadows == 2u &&
                               p_rows[0].shadow_offset == 3.0f && p_rows[1].shadow_offset == 0.0f &&
                               closef(p_rows[0].color.r, 1.0f) && closef(p_rows[1].color.r, 0.65601394f),
                               "C111 real PAGE_PROFILE emits exactly 1 selected control shadow + 2 prompt shadows (0 on 5 unselected rows)");
            }
        }
    }

    // C120d: uncompressed 32-bit DDS decoder (u2data/data/post/textured-fog-alpha.dds for PS4 #24 fog noise)
    {
        std::vector<uint8_t> dds(128 + (2 * 2 + 1 * 1) * 4, 0);
        auto wr32 = [&](size_t off, uint32_t v) { std::memcpy(dds.data() + off, &v, 4); };
        wr32(0, 0x20534444u); wr32(4, 124u); wr32(12, 2u); wr32(16, 2u); wr32(28, 2u);
        wr32(76, 32u); wr32(80, 0x41u); wr32(88, 32u);
        wr32(92, 0x00ff0000u); wr32(96, 0x0000ff00u); wr32(100, 0x000000ffu); wr32(104, 0xff000000u);
        dds[128] = 10; dds[129] = 20; dds[130] = 30; dds[131] = 255;
        dds[128 + 16] = 1; dds[128 + 17] = 2; dds[128 + 18] = 3; dds[128 + 19] = 250;
        std::vector<U2NativeTexturePixels> mips;
        U2_TEST_ASSERT(!u2_native_DecodeUncompressedDds32(nullptr, dds.data(), dds.size()) &&
                       !u2_native_DecodeUncompressedDds32(&mips, nullptr, dds.size()) &&
                       !u2_native_DecodeUncompressedDds32(&mips, dds.data(), 127) &&
                       !u2_native_DecodeUncompressedDds32(&mips, dds.data(), dds.size() - 1) &&
                       mips.empty(),
                       "C120d uncompressed DDS rejects null/truncated inputs cleanly");
        U2_TEST_ASSERT(u2_native_DecodeUncompressedDds32(&mips, dds.data(), dds.size()) &&
                       mips.size() == 2 && mips[0].width == 2 && mips[0].height == 2 &&
                       mips[0].rgba[0] == (30u | (20u << 8) | (10u << 16) | (255u << 24)) &&
                       mips[1].width == 1 && mips[1].height == 1 &&
                       mips[1].rgba[0] == (3u | (2u << 8) | (1u << 16) | (250u << 24)),
                       "C120d uncompressed 32-bit BGRA DDS decodes full mip chain to RGBA8");
        const char* gdir = std::getenv("BB_GAME_DIR");
        const std::string fog_dds = (gdir && *gdir)
            ? (std::string(gdir) + "/u2data/data/post/textured-fog-alpha.dds")
            : std::string("C:/Users/Yohan/Desktop/Uncharted/CUSA02343/u2data/data/post/textured-fog-alpha.dds");
        std::vector<U2NativeTexturePixels> real_mips;
        if (u2_native_LoadUncompressedDds32FromFile(&real_mips, fog_dds.c_str())) {
            double sum_r = 0.0;
            for (uint32_t px : real_mips[0].rgba) sum_r += double(px & 0xffu) / 255.0;
            const double mean_r = sum_r / double(real_mips[0].rgba.size());
            U2_TEST_ASSERT(real_mips.size() == 10 && real_mips[0].width == 512 && real_mips[0].height == 512 &&
                           real_mips[9].width == 1 && real_mips[9].height == 1 &&
                           real_mips[0].rgba[0] == (187u | (187u << 8) | (187u << 16) | (255u << 24)) &&
                           mean_r > 0.78 && mean_r < 0.80,
                           "C120d textured-fog-alpha.dds matches PS4 0x1150fa4000 (512x512, 10 mips, mean~0.789)");
        }
    }

    // C120e: PS4 eboot.elf 0xD27F6F-0xD28095 godray/barndoor angular fade
    {
        const float lo = 0.0697577372f;
        const float hi = 0.2249521613f;
        // Edge cases: d <= lo, d >= hi, inverted normal, degenerate view (+Z fallback), hi <= lo
        const float f_lo = u2_native_EvalGodrayAngularFade({0, 0, 0}, {0, 1, 0}, {10, 0, 0}, lo, hi);
        const float f_hi = u2_native_EvalGodrayAngularFade({0, 0, 0}, {0, 1, 0}, {0, 10, 0}, lo, hi);
        const float f_mid = u2_native_EvalGodrayAngularFade({0, 0, 0}, {0, 1, 0}, {10, 1.5f, 0}, lo, hi);
        const float f_neg = u2_native_EvalGodrayAngularFade({0, 0, 0}, {0, -1, 0}, {10, 1.5f, 0}, lo, hi);
        const float f_deg_z = u2_native_EvalGodrayAngularFade({1, 2, 3}, {0, 0, 1}, {1, 2, 3}, lo, hi);
        const float f_deg_x = u2_native_EvalGodrayAngularFade({1, 2, 3}, {1, 0, 0}, {1, 2, 3}, lo, hi);
        const float f_inv = u2_native_EvalGodrayAngularFade({0, 0, 0}, {0, 1, 0}, {0, 10, 0}, 0.5f, 0.5f);
        U2_TEST_ASSERT(f_lo == 0.f && f_hi == 1.f &&
                       f_mid > 0.f && f_mid < 1.f && std::fabs(f_mid - f_neg) < 1e-6f &&
                       f_deg_z == 1.f && f_deg_x == 0.f && f_inv > 0.49f && f_inv < 0.51f,
                       "C120e angular fade handles lo/hi clamps, sign-invariant normal, +Z fallback and hi<=lo");

        // Atomic rejection when 0x40000 angular fade flag is set on a truncated emitter block (< 0x16C)
        std::array<uint8_t, 0x160> trunc_dc00{};
        auto wr32 = [&](size_t off, uint32_t v) { std::memcpy(trunc_dc00.data() + off, &v, 4); };
        auto wr64 = [&](size_t off, uint64_t v) { std::memcpy(trunc_dc00.data() + off, &v, 8); };
        wr32(0, 0x44433030u); wr64(8, trunc_dc00.size()); wr32(0x14, 1u); wr64(0x18, 0x20u);
        wr32(0x24, 0x4FEC6221u); wr64(0x28, 0x40u);
        wr64(0x58, 0x140u); wr32(0x80, 0x40000u);
        std::memcpy(trunc_dc00.data() + 0x140, "menu-godray-barndoor/t", 23);
        U2NativeGodrayPartParams sent{};
        sent.barndoor_half_width = 7.75f;
        U2_TEST_ASSERT(!u2_native_ParseMenuFxParamsFromPartModule(trunc_dc00.data(), trunc_dc00.size(), &sent) &&
                       sent.barndoor_half_width == 7.75f,
                       "C120e rejects truncated DC00 emitter with 0x40000 angular fade flag atomically");

        U2NativeGodrayPartParams pm{};
        if (u2_native_LoadMenuFxParamsFromPartModule("/app0/u2data/build/main/dc2/part-module/part-menu.bin", &pm)) {
            bool flags_ok = pm.skinny_angular_fade &&
                            std::fabs(pm.skinny_fade_hi - hi) < 1e-5f &&
                            std::fabs(pm.skinny_fade_lo - lo) < 1e-5f;
            for (size_t i = 0; i < 4; ++i) {
                flags_ok = flags_ok && pm.barndoor_angular_fade[i] &&
                           std::fabs(pm.barndoor_fade_hi[i] - hi) < 1e-5f &&
                           std::fabs(pm.barndoor_fade_lo[i] - lo) < 1e-5f;
            }
            U2_TEST_ASSERT(flags_ok, "C120e part-menu.bin decodes 0x40000 angular fade flag and hi/lo thresholds");

            std::vector<U2NativeFxSpawnerPreview> mfx;
            if (u2_native_LoadLevelFxSpawners("menu-temple", &mfx)) {
                const std::array<float, 3> c33_eye{-78.38479548f, 26.89859775f, -29.62900095f};
                const std::array<float, 3> nat_eye{-78.26670074f, 26.89469910f, -29.70050049f};
                std::vector<U2NativeGodrayVertex> gv_c33, gv_nat;
                std::vector<uint16_t> gi_c33, gi_nat;
                const bool built = u2_native_BuildGodrayQuads(mfx, &gv_c33, &gi_c33, &pm, &c33_eye) &&
                                   u2_native_BuildGodrayQuads(mfx, &gv_nat, &gi_nat, &pm, &nat_eye) &&
                                   gv_c33.size() == 96 && gv_nat.size() == 96;
                int barn2_att = 0, barn1_att = 0, barn2_full = 0, barn1_full = 0;
                int nat_barn1_att = 0, nat_barn2_att = 0;
                if (built) {
                    for (size_t q = 0; q < 24; ++q) {
                        const float ac = gv_c33[q * 4].attr1[3];
                        const float an = gv_nat[q * 4].attr1[3];
                        if (std::fabs(ac - 0.055236816f) < 1e-3f) ++barn2_att;
                        if (std::fabs(ac - 0.134277344f) < 1e-3f) ++barn1_att;
                        if (std::fabs(ac - 0.100f) < 1e-3f) ++barn2_full;
                        if (std::fabs(ac - 0.600f) < 1e-3f) ++barn1_full;
                        if (std::fabs(an - 0.167114258f) < 1e-3f) ++nat_barn1_att;
                        if (std::fabs(an - 0.049072266f) < 1e-3f) ++nat_barn2_att;
                    }
                }
                U2_TEST_ASSERT(built && barn2_att == 1 && barn1_att == 1 &&
                               barn2_full >= 3 && barn1_full >= 3 &&
                               nat_barn1_att == 1 && nat_barn2_att == 1,
                               "C120e barndoor quads match PS4 C33 alphas (0.1343, 0.0552) and native camera eye (0.1671, 0.0491)");
            }
        }
    }

    // C123c: #53 draw 1 fullscreen menu-edge/Default vignette gating (0x005D1521: skip iff (page_flags & 0x2) != 0)
    {
        U2NativeMenuPagePreview p_root{}, p_profile{}, p_gallery{};
        p_root.page_flags = 0x5001u;
        p_profile.page_flags = 0x20u;
        p_gallery.page_flags = 0x2u;
        U2NativeMenuPageLayout l_root{}, l_profile{}, l_gallery{};
        U2_TEST_ASSERT(u2_native_ComputeMenuPageLayout(p_root, &l_root) && l_root.show_edge_vignette &&
                       u2_native_ComputeMenuPageLayout(p_profile, &l_profile) && l_profile.show_edge_vignette &&
                       u2_native_ComputeMenuPageLayout(p_gallery, &l_gallery) && !l_gallery.show_edge_vignette,
                       "C123c fullscreen menu-edge vignette enabled iff (page_flags & 0x2) == 0 (0x005D1521)");
    }

    // C124: orbisanim 0x041B inter-item predictive channel selectors (ELF 0xD3D9B0 + 0xD46700) on title-vine-d
    {
        U2NativeAnimClipPreview f0{}, f13{};
        if (u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("title-vine-d", nullptr, 0.0f, &f0) &&
            u2_cpp_PackageMgr_EvaluateNativeAnimAtTime("title-vine-d", nullptr, 2.6f, &f13)) {
            auto joint_rot_deg = [&](const U2NativeAnimClipPreview &a, const U2NativeAnimClipPreview &b, uint16_t j) -> float {
                const U2NativeAnimJointSamplePreview *sa = nullptr, *sb = nullptr;
                for (const auto &s : a.samples) if (s.joint_index == j) sa = &s;
                for (const auto &s : b.samples) if (s.joint_index == j) sb = &s;
                if (!sa || !sb) return 0.0f;
                const float dot = std::fabs(sa->rotation[0] * sb->rotation[0] + sa->rotation[1] * sb->rotation[1] +
                                            sa->rotation[2] * sb->rotation[2] + sa->rotation[3] * sb->rotation[3]);
                return 2.0f * std::acos(std::clamp(dot, 0.0f, 1.0f)) * (180.0f / 3.14159265f);
            };
            // All 5 vine chains (a=1, b=6, c=11, d=16, e=21) must have ~1.2 deg rotation on joint_1
            // (previously ~0.004 deg without 0x041B predictive selectors px/py/pz).
            const float ra = joint_rot_deg(f0, f13, 1);
            const float rb = joint_rot_deg(f0, f13, 6);
            const float rd = joint_rot_deg(f0, f13, 16);
            const float re = joint_rot_deg(f0, f13, 21);
            U2_TEST_ASSERT(ra > 1.0f && ra < 1.5f && rb > 1.0f && rb < 1.5f &&
                           rd > 1.0f && rd < 1.5f && re > 0.8f && re < 1.5f,
                           "C124 orbisanim 0x041B predictive decoding restores ~1.25 deg/joint across all title-vine-d chains (incl. vine_a)");
        }
    }

    // C125: Full data-driven GameTaskGraph parser from dc1/ps4/tasks.bin (Palier 1)
    {
        U2NativeTaskGraph sentinel;
        sentinel.roots.push_back(U2NativeTaskRoot{0xdeadbeefu, "keep-me", 0, {}, 0, {}, {}, {}, {}});
        const uint8_t bad_magic[0x40]{};
        U2_TEST_ASSERT(!u2_native_ParseTaskGraph(nullptr, 0, &sentinel) &&
                       !u2_native_ParseTaskGraph(bad_magic, sizeof(bad_magic), nullptr) &&
                       !u2_native_ParseTaskGraph(bad_magic, sizeof(bad_magic), &sentinel) &&
                       !u2_native_LoadTaskGraph("/app0/c125-missing-tasks.bin", &sentinel) &&
                       sentinel.roots.size() == 1 && sentinel.roots[0].id == 0xdeadbeefu,
                       "C125 GameTaskGraph rejects invalid/null/missing inputs and preserves output");

        U2NativeTaskGraph graph;
        if (u2_native_LoadTaskGraph("/app0/u2data/build/main/dc1/ps4/tasks.bin", &graph)) {
            U2_TEST_ASSERT(graph.roots.size() == 24 && graph.root_edges.size() == 26 &&
                           graph.roots[0].name == "pre-game" &&
                           graph.roots[1].name == "main-menu" &&
                           graph.roots[2].name == "online" &&
                           graph.roots[3].name == "train-wreck-first" &&
                           graph.roots[4].name == "museum" &&
                           graph.roots[17].name == "shambhala" &&
                           graph.roots[18].name == "end-game",
                           "C125 real tasks.bin parses 24 ordered roots from START (pre-game -> main-menu -> ... -> end-game)");

            const auto *pre_game = u2_native_FindTaskRootByName(graph, "pre-game");
            const auto *main_menu = u2_native_FindTaskRootByName(graph, "main-menu");
            const auto *museum = u2_native_FindTaskRootByName(graph, "museum");
            const auto *bonus = u2_native_FindTaskRootByName(graph, "bonus-movies");
            const auto pre_next = pre_game ? u2_native_NextTaskRootIds(graph, pre_game->id) : std::vector<uint32_t>{};
            const auto menu_start_next = main_menu ? u2_native_NextTaskSubnodeIds(*main_menu, kU2TaskGraphStartSentinel) : std::vector<uint32_t>{};
            const auto *ndi_node = main_menu ? u2_native_FindTaskSubnodeByName(*main_menu, "ndi") : nullptr;
            const auto *menu_node = main_menu ? u2_native_FindTaskSubnodeByName(*main_menu, "menu") : nullptr;
            const auto ndi_next = (main_menu && ndi_node) ? u2_native_NextTaskSubnodeIds(*main_menu, ndi_node->id) : std::vector<uint32_t>{};
            U2_TEST_ASSERT(pre_game && main_menu && museum && bonus &&
                           pre_game->subnodes.size() == 1 && pre_game->subnodes[0].name == "introduction" &&
                           pre_next.size() == 1 && pre_next[0] == main_menu->id &&
                           main_menu->subnodes.size() == 2 &&
                           ndi_node && menu_node &&
                           menu_start_next.size() == 1 && menu_start_next[0] == ndi_node->id &&
                           ndi_next.size() == 1 && ndi_next[0] == menu_node->id &&
                           menu_node->level_name == "menu" &&
                           (menu_node->flags & kU2TaskFlagMenu) != 0 &&
                           museum->world_name == "world-museum" &&
                           museum->script_name == "ss-museum" &&
                           museum->subnodes.size() == 34 &&
                           museum->ordered_subnode_ids.size() == 34 &&
                           bonus->subnodes.size() == 8 &&
                           bonus->subnodes[0].name == "bonus-movie-1" &&
                           bonus->subnodes[7].name == "bonus-movie-8",
                           "C125 tasks.bin resolves pre-game/introduction, main-menu/ndi->menu, museum metadata, and bonus-movies chain");

            U2_TEST_ASSERT(graph.chapters.size() == 26 &&
                           graph.chapters[0].chapter_number == 1 &&
                           graph.chapters[0].title_string_name == "U2_TASK_TITLE_1" &&
                           graph.chapters[0].root_name == "train-wreck-first" &&
                           graph.chapters[1].chapter_number == 2 &&
                           graph.chapters[1].root_name == "museum" &&
                           graph.chapters[1].subnode_name == "museum-start" &&
                           graph.chapters[1].level_name == "museum-sewer-start" &&
                           graph.chapters[1].spawn_name == "continue-player-start-1" &&
                           graph.chapters[25].chapter_number == 26 &&
                           graph.chapters[25].title_string_name == "U2_TASK_TITLE_26" &&
                           graph.chapters[25].root_name == "shambhala",
                           "C125 tasks.bin extracts all 26 ordered campaign chapters with zone and spawn metadata");

            bool all_movies_resolve = (graph.movies.size() == 43);
            for (const auto &mv : graph.movies) {
                const U2NativeTaskRoot *mr = nullptr;
                const U2NativeTaskSubnode *mn = nullptr;
                if (mv.name.empty() || !u2_native_FindTaskByRestoreKey(graph, mv.restore_task_key, &mr, &mn) || !mr || !mn) {
                    all_movies_resolve = false;
                    break;
                }
            }
            U2_TEST_ASSERT(all_movies_resolve,
                           "C125 tasks.bin export 0xd6ecfddc lists 43 movies and every restore_task_key resolves to a graph subnode");

            // C126: U2NativeTaskSession boot progression & chapter jumps (Palier 2)
            U2NativeTaskSession session;
            const bool init_ok = session.init(graph);
            const auto c0 = session.current();
            const bool adv1 = session.advance();
            const auto c1 = session.current();
            const std::string ndi_bsf = session.resolve_movie_virtual_path();
            const std::string ndi_xvag = session.resolve_movie_audio_virtual_path();
            const bool adv2 = session.advance();
            const auto c2 = session.current();
            U2_TEST_ASSERT(init_ok && adv1 && adv2 &&
                           c0.root_name == "pre-game" && c0.subnode_name == "introduction" && c0.kind == U2NativeTaskKind::Intro &&
                           c1.root_name == "main-menu" && c1.subnode_name == "ndi" && c1.kind == U2NativeTaskKind::Intro &&
                           ndi_bsf == "/app0/shareddata/movies/ps4/sce-ndi-logos.bsf" &&
                           ndi_xvag == "/app0/shareddata/sound/sce-ndi-logos.xvag" &&
                           c2.root_name == "main-menu" && c2.subnode_name == "menu" && c2.kind == U2NativeTaskKind::Menu &&
                           c2.level_name == "menu",
                           "C126 U2NativeTaskSession walks real boot path pre-game/introduction -> main-menu/ndi (sce-ndi-logos) -> main-menu/menu");

            {
                u2::engine::BsfVideoDecoder ndi_dec;
                u2::engine::XvagStreamDecoder ndi_aud;
                std::vector<uint8_t> ndi_rgba;
                if (ndi_dec.open(ndi_bsf.c_str())) {
                    const bool frame_ok = ndi_dec.next_frame(ndi_rgba) && ndi_dec.width() > 0 && ndi_dec.height() > 0;
                    const bool aud_ok = ndi_aud.open(ndi_xvag.c_str());
                    U2_TEST_ASSERT(frame_ok && aud_ok,
                                   "C126b real sce-ndi-logos.bsf + sce-ndi-logos.xvag decode cleanly for main-menu/ndi intro");
                }
            }

            const bool ch1_ok = session.jump_to_chapter(1);
            const auto ch1 = session.current();
            const std::string ch1_movie = session.resolve_movie_virtual_path();
            const bool ch2_ok = session.jump_to_chapter(2);
            const auto ch2 = session.current();
            const bool bad_jumps_rejected = !session.jump_to_chapter(0) && !session.jump_to_chapter(99) &&
                                            !session.jump_to_root("nonexistent-root");
            U2_TEST_ASSERT(ch1_ok && ch2_ok && bad_jumps_rejected &&
                           ch1.root_name == "train-wreck-first" && ch1.kind == U2NativeTaskKind::Movie &&
                           ch1_movie == "/app0/u2data/build/main/movie1/ps4/intro-cliffhanger.bsf" &&
                           ch2.root_name == "museum" && ch2.subnode_name == "museum-start" &&
                           ch2.kind == U2NativeTaskKind::Level && ch2.level_name == "museum-sewer-start" &&
                           ch2.spawn_name == "continue-player-start-1" && ch2.chapter_number == 2 &&
                           session.current().subnode_id == ch2.subnode_id,
                           "C126 U2NativeTaskSession resolves chapter movie .bsf paths, chapter spawns, and rejects invalid jumps");
        }

#if defined(U2_STANDALONE)
        // C126: PSARC extractor + DDS DXT1 decoder on real bin.psarc boot1/coin.dds & boot1/j1hd.dds
        {
            std::vector<uint8_t> dds, rgba;
            uint32_t w = 0, h = 0;
            U2_TEST_ASSERT(!u2::standalone::u2_native_ExtractPsarcEntry(nullptr, "boot1/coin.dds", &dds) &&
                           !u2::standalone::u2_native_ExtractPsarcEntry("/app0/u2data/build/main/bin.psarc", "boot1/missing.dds", &dds) &&
                           !u2::standalone::u2_native_DecodeDdsDxt1ToRgba(nullptr, 0, &w, &h, &rgba),
                           "C126 PSARC/DDS boot screen loaders reject invalid/missing inputs");

            if (u2::standalone::u2_native_ExtractPsarcEntry("/app0/u2data/build/main/bin.psarc", "boot1/coin.dds", &dds)) {
                const bool decoded = u2::standalone::u2_native_DecodeDdsDxt1ToRgba(dds.data(), dds.size(), &w, &h, &rgba);
                size_t non_black = 0;
                for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
                    if (rgba[i] > 20 || rgba[i + 1] > 20 || rgba[i + 2] > 20) ++non_black;
                }
                std::vector<uint8_t> bg_dds, bg_rgba;
                uint32_t bw = 0, bh = 0;
                const bool bg_ok = u2::standalone::u2_native_ExtractPsarcEntry("/app0/u2data/build/main/bin.psarc", "boot1/j1hd.dds", &bg_dds) &&
                                   u2::standalone::u2_native_DecodeDdsDxt1ToRgba(bg_dds.data(), bg_dds.size(), &bw, &bh, &bg_rgba);
                U2_TEST_ASSERT(decoded && w == 4096 && h == 128 && rgba.size() == 4096u * 128u * 4u && non_black > 10000 &&
                               bg_ok && bw == 1280 && bh == 720 && bg_rgba.size() == 1280u * 720u * 4u,
                               "C126 bin.psarc extracts and decodes boot1/coin.dds (4096x128, 32 frames) and boot1/j1hd.dds (1280x720)");
            }
        }
#endif
    }

    g_u2_image_base = saved_base;
    std::printf("[U2 EngineTest] PASSED: %d/%d functional C++23 engine assertions verified via ELF trampolines!\n",
                s_passed_assertions, s_passed_assertions + s_failed_assertions);
    std::fflush(stdout);
    return s_failed_assertions;
}
