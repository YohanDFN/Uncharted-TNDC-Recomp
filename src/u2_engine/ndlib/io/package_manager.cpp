// Uncharted 2: Among Thieves — Native package request registry
// Host-only PAK request registry. This is not a reimplementation of
// 0x0056C0E0: that historical attribution conflated LevelMgr and PackageMgr.
// The original Level loading path requests packages through 0x00B6CD10.

#include "u2_engine.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <new>
#include <algorithm>
#include <filesystem>
#include <map>
#include "game/loading/level_resources.h"
#include "game/camera/camera_position.h"

namespace {

constexpr size_t kMaxNativePackageRequests = 64;

struct NativePackageRequest {
    std::string name;
    std::string guest_path;
    uint32_t string_id{0};
    U2NativePackageState state{U2NativePackageState::Missing};
    uint64_t file_size{0};
    bool header_inspected{false};
    uint32_t page_count{0};
    uint32_t page_table_offset{0};
    bool first_page_verified{false};
    uint32_t first_page_offset{0};
    std::vector<uint8_t> first_page;
    uint32_t local_fixups{0};
    uint32_t pending_fixups{0};
    std::vector<uint8_t> second_page;
    std::vector<std::vector<uint8_t>> extra_pages;
    bool pointers_relocated{false};
    std::vector<std::string> resource_types;
    std::vector<std::string> login_types;
    std::vector<uint8_t> login_states;
    U2NativeLevelInfo level_info;
    U2NativeLevelOffset level_offset;
    U2NativeLightTable light_table;
    U2NativeEffectTable effect_table;
    U2NativeHavokBackgroundCollision havok_bg{};
    bool cameras_decoded{false};
    std::vector<U2NativeCameraDefinition> cameras;
    bool geometry_preview_decoded{false};
    std::vector<U2NativeMeshPreview> geometry_preview;
    bool foreground_section_decoded{false};
    U2NativeForegroundSectionPreview foreground_section{};
    bool joint_hierarchy_decoded{false};
    U2NativeJointHierarchyPreview joint_hierarchy{};
    std::vector<U2NativeAnimClipPreview> anim_clips;
    std::vector<std::pair<uint32_t, uint32_t>> anim_clip_locs;
    bool texture_table_loaded{false};
    bool material_images_bound{false};
    uint64_t vram_file_offset{0},vram_bytes{0};
    std::vector<U2NativeTexturePreview> texture_images;
    U2NativePackageInfo view{};
};

std::array<NativePackageRequest, kMaxNativePackageRequests> s_requests;
size_t s_request_count = 0;
std::mutex s_request_mutex;

uint32_t string_id(const char *text) {
    uint32_t hash = 0x811C9DC5u;
    if (!text) return hash;
    for (const auto *p = reinterpret_cast<const unsigned char *>(text); *p; ++p) {
        hash = (hash ^ *p) * 0x01000193u;
    }
    return hash;
}

NativePackageRequest *find_request(uint32_t id) {
    for (size_t i = 0; i < s_request_count; ++i) {
        if (s_requests[i].string_id == id) return &s_requests[i];
    }
    return nullptr;
}

void refresh_view(NativePackageRequest &request) {
    request.view = {
        request.name.c_str(),
        request.guest_path.c_str(),
        request.string_id,
        request.state,
        request.file_size,
        request.header_inspected,
        request.page_count,
        request.page_table_offset,
        request.first_page_verified,
        request.first_page_offset,
        static_cast<uint32_t>(request.first_page.size()),
        request.local_fixups,
        request.pending_fixups,
        static_cast<uint32_t>(request.second_page.size()),
        request.pointers_relocated,
        static_cast<uint32_t>(request.resource_types.size()),
        static_cast<uint32_t>(request.login_types.size()),
        request.level_info.loaded,
        request.level_info.value,
        request.cameras_decoded,
        static_cast<uint32_t>(request.cameras.size()),
        request.level_offset.decoded,
        request.texture_table_loaded,
        static_cast<uint32_t>(request.texture_images.size()),
        static_cast<uint32_t>(std::count_if(request.texture_images.begin(),request.texture_images.end(),
            [](const auto &image) { return !image.pixels.rgba.empty(); })),
        request.vram_file_offset,request.vram_bytes,
    };
}

uint32_t read_le32(const uint8_t *p) {
    return uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
           (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
}

bool read_login_types_multi(const uint8_t *header, size_t header_size,
                            const std::vector<const uint8_t *> &pages,
                            const std::vector<size_t> &sizes,
                            std::vector<std::string> *types) {
    if (!header || header_size < 16 || pages.size() < 2 || pages.size() != sizes.size() || !types) return false;
    const uint32_t root_page = read_le32(header + 8), root = read_le32(header + 12);
    if (root_page >= pages.size() || root > 0x7FFFFFFFu || root > sizes[root_page] ||
        0x28 > sizes[root_page] - root) return false;
    const auto *data = pages[root_page] + root;
    const uint32_t count = read_le32(data + 0x20);
    if (count > 0x7FFFFFFFu || count > (sizes[root_page] - root - 0x28) / 8) return false;
    try {
        std::vector<std::string> result;
        for (size_t i = 0; i < count; ++i) {
            const auto *entry = data + 0x28 + i * 8;
            const uint32_t index = read_le32(entry), offset = read_le32(entry + 4);
            if (index >= pages.size() || offset > 0x7FFFFFFFu || offset > sizes[index] ||
                32 > sizes[index] - offset) return false;
            uint64_t type_offset = 0;
            for (unsigned b = 0; b < 8; ++b) type_offset |= uint64_t{pages[index][offset + 8 + b]} << (b * 8);
            if (type_offset >= sizes[index]) return false;
            const auto *start = pages[index] + type_offset;
            const auto *end = static_cast<const uint8_t *>(std::memchr(start, 0, sizes[index] - type_offset));
            if (!end) return false;
            result.emplace_back(reinterpret_cast<const char *>(start), end - start);
        }
        *types = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool relocate_pages_multi(const uint8_t *header, size_t header_size,
                          const std::vector<uint8_t *> &pages,
                          const std::vector<size_t> &sizes,
                          uint32_t *local_out, uint32_t *pending_out, bool *relocated) {
    if (!header || header_size < 0x20 || pages.size() < 2 || pages.size() != sizes.size() ||
        !local_out || !pending_out || !relocated || *relocated) return false;
    if (read_le32(header + 0x18) != 8) return false;
    const uint32_t table = read_le32(header + 0x1C);
    if (table > 0x7FFFFFFFu || table > header_size || 96 > header_size - table) return false;
    struct Write { uint32_t destination; uint32_t slot; uint64_t value; };
    try {
        std::vector<Write> writes;
        uint64_t local_count = 0, pending_count = 0;
        for (size_t group = 0; group < 8; ++group) {
            const auto *desc = header + table + group * 12;
            const uint32_t count = read_le32(desc + 8);
            if (count > 0x7FFFFFFFu) return false;
            if (!count) continue;
            if (read_le32(desc) != 0) return false;
            const uint32_t offset = read_le32(desc + 4);
            if (offset > 0x7FFFFFFFu || offset > header_size || count > (header_size - offset) / 8) return false;
            for (size_t i = 0; i < count; ++i) {
                const auto *record = header + offset + i * 8;
                const uint32_t indices = read_le32(record);
                const uint32_t destination = indices & 0x7FFF;
                const uint32_t source = indices >> 16;
                if ((indices & 0x8000) || source >= pages.size() || destination >= pages.size()) return false;
                const uint32_t slot = read_le32(record + 4);
                if (slot > 0x7FFFFFFFu || slot % 8 || slot > sizes[destination] ||
                    8 > sizes[destination] - slot) return false;
                uint64_t target = 0;
                for (unsigned b = 0; b < 8; ++b) target |= uint64_t{pages[destination][slot + b]} << (b * 8);
                const uint64_t base = reinterpret_cast<uintptr_t>(pages[source]);
                if (target >= sizes[source] || target > UINT64_MAX - base) return false;
                writes.push_back({destination, slot, base + target});
                if (destination == 0) ++local_count; else ++pending_count;
            }
        }
        std::sort(writes.begin(), writes.end(), [](const Write &a, const Write &b) {
            return a.destination < b.destination || (a.destination == b.destination && a.slot < b.slot);
        });
        for (size_t i = 1; i < writes.size(); ++i) {
            if (writes[i].destination == writes[i - 1].destination && writes[i].slot == writes[i - 1].slot) return false;
        }
        if (local_count > UINT32_MAX || pending_count > UINT32_MAX) return false;
        for (const auto &write : writes) {
            std::memcpy(pages[write.destination] + write.slot, &write.value, sizeof(write.value));
        }
        *local_out = static_cast<uint32_t>(local_count);
        *pending_out = static_cast<uint32_t>(pending_count);
        *relocated = true;
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool resolve_package_file(NativePackageRequest &request) {
    request.guest_path = "/app0/u2data/build/main/pak22/ps4/" + request.name + ".pak";
    int fd = runtime_file_open(request.guest_path.c_str(), 0, 0);
    if (fd < 0 && request.name.size() >= 7 &&
        request.name.compare(request.name.size() - 7, 7, "-ingame") == 0) {
        request.guest_path = "/app0/u2data/build/main/pak22/ps4/" + request.name + "10.pak";
        fd = runtime_file_open(request.guest_path.c_str(), 0, 0);
    }
    if (fd < 0) {
        request.guest_path = "/app0/u2data/build/main/actor27/ps4/" + request.name + ".pak";
        fd = runtime_file_open(request.guest_path.c_str(), 0, 0);
    }
    if (fd < 0) return false;

    const int64_t size = runtime_file_lseek(fd, 0, 2);
    std::array<uint8_t, 0x18> prefix{};
    const int64_t bytes = runtime_file_pread(fd, prefix.data(), prefix.size(), 0);
    bool inspected = size >= 0 && bytes == static_cast<int64_t>(prefix.size()) &&
        u2_cpp_PackageMgr_InspectHeader(prefix.data(), prefix.size(),
            static_cast<uint64_t>(size), &request.page_count, &request.page_table_offset);
    // Read every table entry without following its embedded values. Bound the
    // work by the file extent, avoiding allocations based on untrusted counts.
    std::array<uint8_t, 12> entry{};
    std::array<uint8_t, 12> first_entry{};
    for (uint32_t i = 0; inspected && i < request.page_count; ++i) {
        const uint64_t offset = request.page_table_offset + uint64_t{i} * entry.size();
        inspected = runtime_file_pread(fd, entry.data(), entry.size(), offset) ==
                    static_cast<int64_t>(entry.size());
        if (i == 0 && inspected) first_entry = entry;
    }
    // Incremental payload: kind-0 pages across multi-page packages (excluding menu.pak UI bank).
    // Host-owned page storage stays fixed once pointers have been relocated;
    // no executable memory is allocated.
    if (inspected && request.page_count >= 2 && request.page_count <= 64 && request.name != "menu") {
        const uint32_t offset = read_le32(first_entry.data());
        const uint32_t page_size = read_le32(first_entry.data() + 4);
        constexpr uint32_t kInspectionBudget = 4 * 1024 * 1024;
        if ((read_le32(first_entry.data() + 8) & 0xFFu) == 0 && page_size >= 16 &&
            page_size <= kInspectionBudget && offset <= kInspectionBudget &&
            offset <= static_cast<uint64_t>(size) &&
            page_size <= static_cast<uint64_t>(size) - offset) {
            try {
                std::vector<uint8_t> page(page_size);
                if (runtime_file_pread(fd, page.data(), page.size(), offset) == page_size &&
                    u2_cpp_PackageMgr_CheckPage(first_entry.data(), first_entry.size(),
                        static_cast<uint64_t>(size), page.data(), page.size())) {
                    request.first_page = std::move(page);
                    request.first_page_offset = offset;
                    request.first_page_verified = true;
                    std::vector<uint8_t> header(offset);
                    if (runtime_file_pread(fd, header.data(), header.size(), 0) == offset) {
                        bool all_pages_ok = true;
                        request.extra_pages.clear();
                        if (request.page_count > 2) request.extra_pages.resize(request.page_count - 2);
                        for (uint32_t p = 1; p < request.page_count; ++p) {
                            std::array<uint8_t, 12> pentry{};
                            if (runtime_file_pread(fd, pentry.data(), pentry.size(),
                                    uint64_t{request.page_table_offset} + uint64_t{p} * 12) != 12) {
                                all_pages_ok = false; break;
                            }
                            const uint32_t poff = read_le32(pentry.data());
                            const uint32_t psize = read_le32(pentry.data() + 4);
                            if (psize < 16 || psize > kInspectionBudget ||
                                poff > static_cast<uint64_t>(size) ||
                                psize > static_cast<uint64_t>(size) - poff) {
                                all_pages_ok = false; break;
                            }
                            auto &dst_vec = (p == 1) ? request.second_page : request.extra_pages[p - 2];
                            dst_vec.resize(psize);
                            if (runtime_file_pread(fd, dst_vec.data(), psize, poff) != psize ||
                                !u2_cpp_PackageMgr_CheckPage(pentry.data(), pentry.size(),
                                    static_cast<uint64_t>(size), dst_vec.data(), psize)) {
                                all_pages_ok = false; break;
                            }
                        }
                        if (all_pages_ok) {
                            std::vector<uint8_t *> mut_pages;
                            std::vector<const uint8_t *> pages;
                            std::vector<size_t> sizes;
                            mut_pages.reserve(request.page_count);
                            pages.reserve(request.page_count);
                            sizes.reserve(request.page_count);
                            mut_pages.push_back(request.first_page.data());
                            pages.push_back(request.first_page.data());
                            sizes.push_back(request.first_page.size());
                            mut_pages.push_back(request.second_page.data());
                            pages.push_back(request.second_page.data());
                            sizes.push_back(request.second_page.size());
                            for (auto &ep : request.extra_pages) {
                                mut_pages.push_back(ep.data());
                                pages.push_back(ep.data());
                                sizes.push_back(ep.size());
                            }
                            if (u2_cpp_PackageMgr_ReadResourceTypes(request.first_page.data(),
                                    request.first_page.size(), &request.resource_types) &&
                                read_login_types_multi(header.data(), header.size(), pages, sizes, &request.login_types) &&
                                relocate_pages_multi(header.data(), header.size(), mut_pages, sizes,
                                    &request.local_fixups, &request.pending_fixups, &request.pointers_relocated)) {
                                std::printf("[U2 Native PackageMgr] fixups audited local=%u pending=%u (relocated across %u pages)\n",
                                            request.local_fixups, request.pending_fixups, request.page_count);
                                std::printf("[U2 Native PackageMgr] page1 verified bytes=%zu; relocated=%u\n",
                                            request.second_page.size(), request.local_fixups + request.pending_fixups);
                                std::printf("[U2 Native PackageMgr] resource catalog entries=%zu (login pending)\n",
                                            request.resource_types.size());
                                request.login_states.assign(request.login_types.size(), 0);
                                for (size_t i = 0; i < request.login_types.size(); ++i)
                                    std::printf("[U2 Native PackageMgr] login[%zu]=%s (pending)\n", i, request.login_types[i].c_str());
                                const uint32_t root_index = read_le32(header.data() + 8);
                                const auto *root = pages[root_index] + read_le32(header.data() + 12);
                                    if (!request.login_types.empty() && request.login_types[0] == "LEVEL_INFO_1") {
                                        const uint32_t page_index = read_le32(root + 0x28);
                                        const uint32_t metadata = read_le32(root + 0x2C);
                                        if (u2_native_LoginLevelInfo(&request.level_info, pages[page_index], sizes[page_index], metadata)) {
                                            request.login_states[0] = 1;
                                            std::printf("[U2 Native Level] LEVEL_INFO_1 loaded value=0x%08X; remaining login=%zu\n",
                                                        request.level_info.value, request.login_types.size() - 1);
                                        }
                                    }
                                    // Decode & register catalog resources into login_states.
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_types[i] != "LEVEL_OFFSET_1") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        if (u2_native_ReadLevelOffset(&request.level_offset, pages[page_index], sizes[page_index], metadata)) {
                                            request.login_states[i] = 1;
                                            std::printf("[U2 Native Level] LEVEL_OFFSET_1 decoded translation=(%.9f, %.9f, %.9f) (logged in)\n",
                                                request.level_offset.translation[0], request.level_offset.translation[1], request.level_offset.translation[2]);
                                        }
                                    }
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_types[i] != "EFFECT_TABLE") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        const bool decoded = u2_native_ReadEffectTable(&request.effect_table,
                                            pages[page_index], sizes[page_index], metadata);
                                        if (decoded) request.login_states[i] = 1;
                                        std::printf("[U2 Native Effect] EFFECT_TABLE decoded=%u fx=%zu techniques=%zu entries=%zu\n",
                                            unsigned(decoded), request.effect_table.fx_names.size(),
                                            request.effect_table.technique_names.size(), request.effect_table.entries.size());
                                        for (const auto &name : request.effect_table.fx_names)
                                            std::printf("[U2 Native Effect] fx=%s\n", name.c_str());
                                    }
                                    for (size_t i=0;i<request.login_types.size();++i) {
                                        if(request.login_types[i]!="LIGHT_TABLE_1") continue;
                                        const uint32_t page_index=read_le32(root+0x28+i*8);
                                        const uint32_t metadata=read_le32(root+0x2C+i*8);
                                        const bool decoded=u2_native_ReadLightTable(&request.light_table,
                                            pages[page_index],sizes[page_index],metadata);
                                        if (decoded) request.login_states[i] = 1;
                                        std::printf("[U2 Native Light] LIGHT_TABLE_1 decoded=%u probes=%zu dynamic=%u",
                                            unsigned(decoded),request.light_table.probes.size(),request.light_table.dynamic_light_count);
                                        const auto &light=request.light_table;
                                        if(light.has_sun_direction)
                                            std::printf(" sun_dir=(%g,%g,%g)",light.sun_direction[0],light.sun_direction[1],light.sun_direction[2]);
                                        if(light.has_sun_params)
                                            std::printf(" sun_params=(%g,%g,%g,%g,%g,%g)",light.sun_params[0],light.sun_params[1],
                                                light.sun_params[2],light.sun_params[3],light.sun_params[4],light.sun_params[5]);
                                        std::printf("\n");
                                    }
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_types[i] != "COLLISION_DATA_HAVOK_BG") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        const bool decoded = page_index < pages.size() &&
                                            u2_native_ReadHavokBackgroundCollision(&request.havok_bg,
                                                pages[page_index], sizes[page_index], metadata);
                                        if (decoded) request.login_states[i] = 1;
                                        const auto &bg = request.havok_bg;
                                        std::printf("[U2 Native Collision] COLLISION_DATA_HAVOK_BG decoded=%u version=%u instances=%u shapes=%u static_compound_flags=%u mode_flag=%u flag_34=%u metadata_bytes=%zu package=%s\n",
                                            unsigned(decoded), bg.version, bg.instance_count, bg.shape_count,
                                            bg.static_compound_flags, unsigned(bg.mode_flag), unsigned(bg.flag_34),
                                            bg.metadata_bytes.size(), request.name.c_str());
                                        for (size_t j = 0; j < bg.instances.size(); ++j)
                                            std::printf("[U2 Native Collision] instance[%zu] count_20=%u records=%zu\n",
                                                j, bg.instances[j].count_20, bg.instances[j].records.size());
                                    }
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_types[i] != "CAMERA_TABLE_1") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        request.cameras_decoded = u2_native_ReadCameraDefinitions(&request.cameras,
                                            pages[page_index], sizes[page_index], metadata);
                                        if (request.cameras_decoded) request.login_states[i] = 1;
                                        std::printf("[U2 Native Camera] CAMERA_TABLE_1 decoded=%u definitions=%zu (logged in)\n",
                                                    request.cameras_decoded, request.cameras.size());
                                        for (auto &camera : request.cameras) {
                                            camera.position_translated = u2_native_TranslateCameraPosition(camera,
                                                request.level_offset, &camera.translated_position);
                                            if (camera.is_start) {
                                                std::printf("[U2 Native Camera] start='%s' position=(%.6f, %.6f, %.6f)\n",
                                                    camera.name.c_str(), camera.position[0], camera.position[1], camera.position[2]);
                                                std::printf("[U2 Native Camera] stored orientation A=(%.6f, %.6f, %.6f) B=(%.6f, %.6f, %.6f) external-transform=%u\n",
                                                    camera.orientation_axis_a[0], camera.orientation_axis_a[1], camera.orientation_axis_a[2],
                                                    camera.orientation_axis_b[0], camera.orientation_axis_b[1], camera.orientation_axis_b[2],
                                                    camera.uses_external_transform);
                                                if (camera.orientation_calculated)
                                                    std::printf("[U2 Native Camera] quaternion xyzw=(%.9f, %.9f, %.9f, %.9f)\n",
                                                        camera.orientation_xyzw[0], camera.orientation_xyzw[1],
                                                        camera.orientation_xyzw[2], camera.orientation_xyzw[3]);
                                                if (camera.position_translated)
                                                    std::printf("[U2 Native Camera] translated position=(%.9f, %.9f, %.9f)\n",
                                                        camera.translated_position[0], camera.translated_position[1], camera.translated_position[2]);
                                            }
                                        }
                                    }
                                    for (size_t i=0;i<request.login_types.size();++i) {
                                        if (request.login_types[i]!="GEOMETRY_1") continue;
                                        const uint32_t page_index=read_le32(root+0x28+i*8);
                                        const uint32_t metadata=read_le32(root+0x2C+i*8);
                                        request.geometry_preview_decoded=page_index < pages.size() && u2_native_ReadGeometryPreviewMulti(
                                            &request.geometry_preview,pages.data(),sizes.data(),pages.size(),page_index,metadata);
                                        if (request.geometry_preview_decoded) request.login_states[i] = 1;
                                        size_t vertices=0,triangles=0,normals=0,texcoords=0,materials=0,texture_refs=0;
                                        for (const auto &mesh : request.geometry_preview) {
                                            vertices+=mesh.positions.size();triangles+=mesh.triangles.size();normals+=mesh.normals.size();
                                            texcoords+=mesh.texcoords.size();
                                            materials+=mesh.material_index>=0;
                                            texture_refs+=mesh.material_textures.size();
                                        }
                                        std::printf("[U2 Native Geometry] decoded=%u meshes=%zu positions=%zu triangles=%zu normals=%zu uv=%zu materials=%zu texture-refs=%zu (logged in)\n",
                                            request.geometry_preview_decoded,request.geometry_preview.size(),vertices,triangles,normals,texcoords,materials,texture_refs);
                                    }
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_types[i] != "FOREGROUND_SECTION_2") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        request.foreground_section_decoded = page_index < pages.size() &&
                                            u2_native_ReadForegroundSectionPreviewMulti(
                                                &request.foreground_section, pages.data(), sizes.data(), pages.size(),
                                                page_index, metadata);
                                        if (request.foreground_section_decoded) request.login_states[i] = 1;
                                        std::printf("[U2 Native Skeleton] FOREGROUND_SECTION_2 decoded=%u proto=%s joints=%zu hash=0x%llX\n",
                                            unsigned(request.foreground_section_decoded),
                                            request.foreground_section.prototype_name.c_str(),
                                            request.foreground_section.joint_hashes.size(),
                                            static_cast<unsigned long long>(request.foreground_section.section_hash));
                                        break;
                                    }
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_types[i] != "JOINT_HIERARCHY") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        request.joint_hierarchy_decoded = page_index < pages.size() &&
                                            u2_native_ReadJointHierarchyPreviewMulti(
                                                &request.joint_hierarchy, pages.data(), sizes.data(), pages.size(),
                                                page_index, metadata);
                                        if (request.joint_hierarchy_decoded) request.login_states[i] = 1;
                                        std::printf("[U2 Native Skeleton] JOINT_HIERARCHY decoded=%u hash=0x%08X joints=%zu animated=%u\n",
                                            unsigned(request.joint_hierarchy_decoded),
                                            request.joint_hierarchy.hierarchy_hash,
                                            request.joint_hierarchy.joints.size(),
                                            unsigned(request.joint_hierarchy.num_animated_joints));
                                        break;
                                    }
                                    for (size_t i = 0; i < request.login_types.size() && request.anim_clips.size() < 64; ++i) {
                                        if (request.login_types[i] != "ANIM") continue;
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        U2NativeAnimClipPreview clip;
                                        if (page_index < pages.size() &&
                                            u2_native_ReadAnimPreviewMulti(&clip, pages.data(), sizes.data(),
                                                                           pages.size(), page_index, metadata)) {
                                            request.login_states[i] = 1;
                                            request.anim_clips.push_back(std::move(clip));
                                            request.anim_clip_locs.emplace_back(page_index, metadata);
                                        }
                                    }
                                    if (!request.anim_clips.empty()) {
                                        std::printf("[U2 Native Anim] decoded=%zu first='%s' hash=0x%08X frames=%u\n",
                                            request.anim_clips.size(),
                                            request.anim_clips[0].name.c_str(),
                                            request.anim_clips[0].hierarchy_hash,
                                            unsigned(request.anim_clips[0].frame_count));
                                    }
                                    for(size_t i=0;i<request.login_types.size();++i) {
                                        if(request.login_types[i]!="TEXTURE_TABLE") continue;
                                        uint64_t vram_offset=0,vram_bytes=0;
                                        if(u2_cpp_PackageMgr_InspectVramExtent(header.data(),header.size(),uint64_t(size),&vram_offset,&vram_bytes)) {
                                            std::vector<uint8_t> vram(static_cast<size_t>(vram_bytes));
                                            const uint32_t page_index=read_le32(root+0x28+i*8),metadata=read_le32(root+0x2C+i*8);
                                            if(runtime_file_pread(fd,vram.data(),vram.size(),int64_t(vram_offset))==int64_t(vram.size()) &&
                                               u2_native_ReadTextureTablePreview(&request.texture_images,pages[page_index],sizes[page_index],metadata,
                                                                                 vram.data(),vram.size())) {
                                                request.texture_table_loaded=true;
                                                request.login_states[i] = 1;
                                                request.vram_file_offset=vram_offset;request.vram_bytes=vram_bytes;
                                            }
                                        }
                                        const size_t decoded=std::count_if(request.texture_images.begin(),request.texture_images.end(),
                                            [](const auto &image) { return !image.pixels.rgba.empty(); });
                                        std::printf("[U2 Native Textures] loaded=%u images=%zu decoded-bc1=%zu compressed-only=%zu vram-offset=0x%llX bytes=%llu (logged in)\n",
                                            request.texture_table_loaded,request.texture_images.size(),decoded,request.texture_images.size()-decoded,
                                            static_cast<unsigned long long>(request.vram_file_offset),static_cast<unsigned long long>(request.vram_bytes));
                                    }
                                    if(request.geometry_preview_decoded && request.texture_table_loaded) {
                                        request.material_images_bound=u2_native_BindGeometryTexturePreviews(&request.geometry_preview,request.texture_images);
                                        size_t bound=0,decoded=0;
                                        for(const auto &mesh:request.geometry_preview) for(const auto &ref:mesh.material_textures) {
                                            if(ref.image_index<0 || size_t(ref.image_index)>=request.texture_images.size()) continue;
                                            ++bound;decoded+=!request.texture_images[size_t(ref.image_index)].pixels.rgba.empty();
                                        }
                                        std::printf("[U2 Native Material Images] linked=%u references=%zu decoded=%zu (logged in)\n",
                                            request.material_images_bound,bound,decoded);
                                    }
                                    for (size_t i = 0; i < request.login_types.size(); ++i) {
                                        if (request.login_states[i]) continue;
                                        const std::string &lt = request.login_types[i];
                                        if (lt != "SOUND_BANK_TABLE" && lt != "LEVEL_PATS_1" &&
                                            lt != "DEBUG_INFO_1" && lt != "PACKAGE_ITEM_LOOKUP" &&
                                            lt != "ARTGROUP_DATA") {
                                            continue;
                                        }
                                        const uint32_t page_index = read_le32(root + 0x28 + i * 8);
                                        const uint32_t metadata = read_le32(root + 0x2C + i * 8);
                                        std::string item_name;
                                        if (page_index < pages.size() &&
                                            u2_native_VerifyCatalogMetadataItem(lt.c_str(), pages[page_index], sizes[page_index], metadata, &item_name)) {
                                            request.login_states[i] = 1;
                                            std::printf("[U2 Native PackageMgr] catalog-login type=%s name='%s' (logged in)\n",
                                                lt.c_str(), item_name.c_str());
                                        }
                                    }
                                    size_t logged_count = 0;
                                    for (uint8_t st : request.login_states) if (st) ++logged_count;
                                    std::printf("[U2 Native PackageMgr] '%s' login status: %zu/%zu catalog entries active\n",
                                                request.name.c_str(), logged_count, request.login_types.size());
                                } else {
                                    request.second_page.clear();
                                    request.extra_pages.clear();
                                    request.resource_types.clear();
                                    request.login_types.clear();
                                    std::fprintf(stderr, "[U2 Native PackageMgr] page/relocation rejected\n");
                                }
                            }
                        }
                    }
                } catch (const std::bad_alloc &) {
                std::fprintf(stderr, "[U2 Native PackageMgr] page inspection allocation failed\n");
            }
        }
        std::printf("[U2 Native PackageMgr] '%s' page0=%s offset=0x%X bytes=%zu\n",
                    request.name.c_str(), request.first_page_verified ? "verified" : "rejected",
                    offset, request.first_page.size());
    }
    runtime_file_close(fd);
    if (size < 0) return false;

    request.file_size = static_cast<uint64_t>(size);
    request.state = U2NativePackageState::Resolved;
    request.header_inspected = inspected;
    std::printf("[U2 Native PackageMgr] '%s' header=%s pages=%u table=0x%X\n",
                request.name.c_str(), inspected ? "inspected" : "rejected",
                request.page_count, request.page_table_offset);
    return true;
}

} // namespace

// Observed uncompressed two-page package: VRAM follows the last CPU page.
// The declared header+20 extent must terminate exactly at EOF; no fixed offset.
extern "C" bool u2_cpp_PackageMgr_InspectVramExtent(const uint8_t *header,size_t header_size,uint64_t file_size,
                                                   uint64_t *offset,uint64_t *bytes) {
    if(!header || !offset || !bytes || header_size<0x24) return false;
    const uint32_t page_count=read_le32(header+0x10);
    if(page_count<1 || page_count>64) return false;
    const uint32_t table=read_le32(header+0x14),length=read_le32(header+0x20);
    if(table>header_size || size_t(page_count)*12>header_size-table || length>16*1024*1024) return false;
    uint64_t end=header_size;
    for(uint32_t i=0;i<page_count;++i) {
        const auto *entry=header+table+size_t(i)*12;
        const uint64_t begin=read_le32(entry),size=read_le32(entry+4);
        if((read_le32(entry+8)&0xFFu)!=0 || size<16 || begin<end || begin>file_size || size>file_size-begin) return false;
        end=begin+size;
    }
    if(end>file_size || length!=file_size-end) return false;
    *offset=end;*bytes=length;return true;
}


namespace {
struct TitlePackagePages {
    std::vector<uint8_t> header;
    std::array<std::vector<uint8_t>,2> pages;
    std::vector<std::string> types;
    std::vector<uint8_t> vram;
    struct Resource { uint32_t page,metadata; };
    std::vector<Resource> resources;
};

bool read_uncompressed_two_page_package(const char *path, TitlePackagePages &out, bool textures) {
    out={};
    const int fd=runtime_file_open(path,0,0);
    if(fd<0) return false;
    struct Close { int fd;~Close() { runtime_file_close(fd); } } close{fd};
    const int64_t file_size=runtime_file_lseek(fd,0,2);
    std::array<uint8_t,44> prefix{};
    uint32_t count=0,table=0;
    if(file_size<0 || runtime_file_pread(fd,prefix.data(),prefix.size(),0)!=int64_t(prefix.size()) ||
       !u2_cpp_PackageMgr_InspectHeader(prefix.data(),prefix.size(),uint64_t(file_size),&count,&table) || count!=2) return false;
    std::array<uint8_t,24> entries{};
    if(runtime_file_pread(fd,entries.data(),entries.size(),table)!=int64_t(entries.size())) return false;
    const uint32_t header_size=read_le32(entries.data());
    if(header_size<uint64_t(table)+entries.size() || header_size>4*1024*1024) return false;
    out.header.resize(header_size);
    if(runtime_file_pread(fd,out.header.data(),header_size,0)!=header_size) return false;
    uint64_t end=header_size;
    for(size_t i=0;i<2;++i) {
        const auto *e=entries.data()+i*12;
        const uint32_t begin=read_le32(e),bytes=read_le32(e+4);
        // Directly readable CPU pages have their own extent at +0x0C equal to the page-table size.
        if(begin<end || bytes<16 || bytes>4*1024*1024 ||
           begin>uint64_t(file_size) || bytes>uint64_t(file_size)-begin) return false;
        out.pages[i].resize(bytes);
        if(runtime_file_pread(fd,out.pages[i].data(),bytes,begin)!=bytes ||
           read_le32(out.pages[i].data()+12)!=bytes) return false;
        end=uint64_t(begin)+bytes;
    }
    if(!u2_cpp_PackageMgr_ReadLoginTypes(out.header.data(),out.header.size(),
        out.pages[0].data(),out.pages[0].size(),out.pages[1].data(),out.pages[1].size(),&out.types)) return false;
    const auto *root=out.pages[read_le32(prefix.data()+8)].data()+read_le32(prefix.data()+12);
    for(size_t i=0;i<out.types.size();++i)
        out.resources.push_back({read_le32(root+40+i*8),read_le32(root+44+i*8)});
    if(textures) {
        const uint64_t bytes=uint64_t(file_size)-end;
        if(!bytes || bytes>16*1024*1024 || read_le32(prefix.data()+32)!=bytes) return false;
        out.vram.resize(size_t(bytes));
        if(runtime_file_pread(fd,out.vram.data(),bytes,int64_t(end))!=int64_t(bytes)) return false;
    }
    return true;
}
}

bool load_level_actors_preview_impl(const char *package_name, const std::vector<std::string> *allowed_assets,
                                    U2NativeTitleActorsPreview *out) {
    if(!package_name || !*package_name || !out) return false;
    *out={};
    try {
        const std::string scene_path=std::string("/app0/u2data/build/main/pak22/ps4/")+package_name+"-ingame10.pak";
        TitlePackagePages scene;
        if(!read_uncompressed_two_page_package(scene_path.c_str(),scene,false)) return false;
        std::vector<U2NativeActorPlacementPreview> actors;
        bool placements=false;
        U2NativeLevelOffset level{};
        for(size_t i=0;i<scene.types.size();++i) {
            const auto &r=scene.resources[i];const auto &page=scene.pages[r.page];
            if(scene.types[i]=="SPAWNER_GROUP") {
                if(placements || !u2_native_ReadSimpleActorPlacements(&actors,page.data(),page.size(),r.metadata)) return false;
                placements=true;
            }
            if(scene.types[i]=="LEVEL_OFFSET_1") {
                if(!u2_native_ReadLevelOffset(&level,page.data(),page.size(),r.metadata)) return false;
            }
        }
        if(!placements) return false;
        if(actors.empty()) {
            std::printf("[U2 Native Actors] package=%s placements=0 (no SimpleActor records)\n",package_name);
            return true;
        }
        std::vector<std::string> unique_assets;
        for(const auto &actor:actors) {
            if(allowed_assets && std::find(allowed_assets->begin(),allowed_assets->end(),actor.asset)==allowed_assets->end())
                continue;
            if(std::find(unique_assets.begin(),unique_assets.end(),actor.asset)==unique_assets.end())
                unique_assets.push_back(actor.asset);
        }
        U2NativeTitleActorsPreview result;
        size_t skipped_assets=0, skinned_instances=0;
        std::vector<std::string> level_anim_packages;
        bool has_any_spawn_anim=false;
        for(const auto &actor:actors) {
            if(allowed_assets && std::find(allowed_assets->begin(),allowed_assets->end(),actor.asset)==allowed_assets->end())
                continue;
            if(!actor.spawn_anim_clip.empty()) { has_any_spawn_anim=true; break; }
        }
        if(has_any_spawn_anim) {
            U2NativePakManifest manifest;
            if(u2_native_LoadPakManifest(&manifest)) {
                for(const auto &lvl:manifest.levels) {
                    if(lvl.level_name!=package_name) continue;
                    for(const auto &a:lvl.actors) {
                        if(a.rfind("anim-",0)==0 && u2_cpp_PackageMgr_RequestPackage(nullptr,a.c_str()))
                            level_anim_packages.push_back(a);
                    }
                    break;
                }
            }
        }
        for(const std::string &asset:unique_assets) {
            TitlePackagePages model;
            const std::string path=std::string("/app0/u2data/build/main/actor27/ps4/")+asset+".pak";
            if(!read_uncompressed_two_page_package(path.c_str(),model,true)) { ++skipped_assets;continue; }
            bool relocated=false;
            if(!u2_cpp_PackageMgr_RelocatePages(model.header.data(),model.header.size(),
                model.pages[0].data(),model.pages[0].size(),model.pages[1].data(),model.pages[1].size(),&relocated)) {
                ++skipped_assets;continue;
            }
            std::vector<U2NativeMeshPreview> meshes;
            std::vector<U2NativeTexturePreview> images;
            U2NativeJointHierarchyPreview jh{};
            U2NativeAnimClipPreview embedded_clip{};
            bool geometry=false,textures=false,has_jh=false,has_embedded_clip=false;
            const uint8_t *m_ptrs[2]={model.pages[0].data(),model.pages[1].data()};
            const size_t m_sizes[2]={model.pages[0].size(),model.pages[1].size()};
            for(size_t i=0;i<model.types.size();++i) {
                const auto &r=model.resources[i];const auto &page=model.pages[r.page];
                if(model.types[i]=="GEOMETRY_1") {
                    if(geometry || !u2_native_ReadGeometryPreview(&meshes,page.data(),page.size(),r.metadata)) { geometry=false;break; }
                    geometry=true;
                }
                if(model.types[i]=="TEXTURE_TABLE") {
                    if(textures || !u2_native_ReadTextureTablePreview(&images,page.data(),page.size(),r.metadata,
                        model.vram.data(),model.vram.size())) { textures=false;break; }
                    textures=true;
                }
                if(model.types[i]=="JOINT_HIERARCHY" && !has_jh) {
                    has_jh=u2_native_ReadJointHierarchyPreviewMulti(&jh,m_ptrs,m_sizes,2,r.page,r.metadata);
                }
                if(model.types[i]=="ANIM" && !has_embedded_clip) {
                    has_embedded_clip=u2_native_ReadAnimPreviewMulti(&embedded_clip,m_ptrs,m_sizes,2,r.page,r.metadata);
                }
            }
            if(!geometry || !textures || !u2_native_BindGeometryTexturePreviews(&meshes,images)) { ++skipped_assets;continue; }
            std::vector<std::array<float,16>> embedded_skin_mats;
            bool embedded_anim_registered=false;
            if(has_jh && has_embedded_clip && embedded_clip.hierarchy_hash==jh.hierarchy_hash) {
                std::vector<std::array<float,16>> pose_world;
                if(u2_native_EvaluateAnimPoseWorld(jh,embedded_clip,&pose_world)) {
                    u2_native_ComputeSkinMatrices(jh,pose_world,&embedded_skin_mats);
                }
                if(!embedded_skin_mats.empty() && embedded_clip.frame_count>1) {
                    embedded_anim_registered=u2_cpp_PackageMgr_RequestPackage(nullptr,asset.c_str());
                }
            }
            bool all_have_color=true;
            for(auto &mesh:meshes) {
                bool color=false;
                for(auto &ref:mesh.material_textures) {
                    if(ref.image_index<0 || size_t(ref.image_index)>=images.size()) { all_have_color=false;break; }
                    if(ref.parameter_name=="g_tColorMap") color=!images[size_t(ref.image_index)].pixels.rgba.empty();
                    ref.image_index+=int32_t(result.textures.size());
                }
                if(!color) { all_have_color=false;break; }
            }
            if(!all_have_color) { ++skipped_assets;continue; }
            for(auto actor:actors) {
                if(actor.asset!=asset) continue;
                for(size_t c=0;c<3;++c) actor.position[c]+=level.translation[c];
                auto instance=meshes;
                const std::vector<std::array<float,16>> *active_skin=nullptr;
                std::vector<std::array<float,16>> spawn_skin_mats;
                std::string rig_anim_pkg;
                std::string rig_anim_clip;
                uint32_t rig_frame_count=0;
                if(has_jh && !actor.spawn_anim_clip.empty() && !level_anim_packages.empty()) {
                    U2NativeAnimClipPreview clip;
                    bool got_clip=false;
                    for(const auto &ap:level_anim_packages) {
                        if(u2_cpp_PackageMgr_GetNativeAnimPreview(ap.c_str(),actor.spawn_anim_clip.c_str(),&clip)) {
                            got_clip=true; rig_anim_pkg=ap; rig_anim_clip=actor.spawn_anim_clip; rig_frame_count=clip.frame_count; break;
                        }
                    }
                    std::vector<std::array<float,16>> pose_world;
                    if(got_clip &&
                       u2_native_EvaluateAnimPoseWorld(jh,clip,&pose_world) &&
                       u2_native_ComputeSkinMatrices(jh,pose_world,&spawn_skin_mats)) {
                        active_skin=&spawn_skin_mats;
                    }
                } else if(!embedded_skin_mats.empty()) {
                    active_skin=&embedded_skin_mats;
                    if(embedded_anim_registered) {
                        rig_anim_pkg=asset;
                        rig_anim_clip.clear();
                        rig_frame_count=embedded_clip.frame_count;
                    }
                }
                std::vector<bool> mesh_skinned(instance.size(),false);
                if(active_skin) {
                    bool any_skinned=false;
                    for(size_t mi=0;mi<instance.size();++mi) {
                        auto &mesh=instance[mi];
                        std::vector<std::array<float,3>> posed;
                        std::vector<std::array<float,4>> posed_n;
                        if(u2_native_SkinMeshLBS(mesh,*active_skin,&posed,mesh.normals.empty() ? nullptr : &posed_n)) {
                            mesh.positions=std::move(posed);
                            if(!posed_n.empty()) mesh.normals=std::move(posed_n);
                            mesh_skinned[mi]=true;
                            any_skinned=true;
                        }
                    }
                    if(any_skinned) ++skinned_instances;
                }
                if(!u2_native_PlaceActorGeometry(&instance,actor)) return false;
                result.placements.push_back(actor);
                for(size_t mi=0;mi<instance.size();++mi) {
                    const size_t out_idx=result.meshes.size();
                    if(mesh_skinned[mi] && rig_frame_count>1 && !rig_anim_pkg.empty()) {
                        U2NativeAnimatedActorRig rig{};
                        rig.mesh_index=out_idx;
                        rig.anim_package=rig_anim_pkg;
                        rig.anim_clip=rig_anim_clip;
                        rig.hierarchy=jh;
                        rig.placement=actor;
                        rig.bind_mesh=meshes[mi];
                        rig.bind_mesh.baked_radiosity.clear();
                        rig.bind_mesh.vertex_colors.clear();
                        rig.bind_mesh.material_textures.clear();
                        result.animated_rigs.push_back(std::move(rig));
                    }
                    result.meshes.push_back(std::move(instance[mi]));
                }
            }
            for(auto &image:images) result.textures.push_back(std::move(image));
        }
        std::printf("[U2 Native Actors] package=%s placements=%zu meshes=%zu textures=%zu skipped_assets=%zu skinned=%zu\n",
            package_name,result.placements.size(),result.meshes.size(),result.textures.size(),skipped_assets,skinned_instances);
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_LoadLevelActorsPreview(const char *package_name, U2NativeTitleActorsPreview *out) {
    return load_level_actors_preview_impl(package_name,nullptr,out);
}

bool u2_native_LoadLevelStartCharacters(const char *package_name, U2NativeTitleActorsPreview *out) {
    if(!package_name || !*package_name || !out) return false;
    *out={};
    try {
        const std::string scene_path=std::string("/app0/u2data/build/main/pak22/ps4/")+package_name+"-ingame10.pak";
        TitlePackagePages scene;
        if(!read_uncompressed_two_page_package(scene_path.c_str(),scene,false)) return false;
        U2NativeLevelOffset level{};
        const uint8_t *spawner_page=nullptr;
        size_t spawner_size=0;
        uint32_t spawner_meta=0;
        for(size_t i=0;i<scene.types.size();++i) {
            const auto &r=scene.resources[i];const auto &page=scene.pages[r.page];
            if(scene.types[i]=="SPAWNER_GROUP") {
                spawner_page=page.data();spawner_size=page.size();spawner_meta=r.metadata;
            } else if(scene.types[i]=="LEVEL_OFFSET_1") {
                if(!u2_native_ReadLevelOffset(&level,page.data(),page.size(),r.metadata)) return false;
            }
        }
        if(!spawner_page || spawner_meta>spawner_size || spawner_size-spawner_meta<0x48) return false;
        const auto u32=[&](size_t at) { uint32_t n=0;for(unsigned b=0;b<4;++b)n|=uint32_t(spawner_page[at+b])<<(8*b);return n; };
        const auto u64=[&](size_t at) { uint64_t n=0;for(unsigned b=0;b<8;++b)n|=uint64_t(spawner_page[at+b])<<(8*b);return n; };
        const auto range=[&](uint64_t at,size_t bytes) { return at<=spawner_size && bytes<=spawner_size-at; };
        const uint64_t type=u64(spawner_meta+8);
        constexpr char expected[]="SPAWNER_GROUP";
        if(!range(type,sizeof(expected)) || std::memcmp(spawner_page+type,expected,sizeof(expected))) return false;
        const uint32_t count=u32(spawner_meta+0x30);
        const uint64_t table=u64(spawner_meta+0x28);
        if(count>spawner_size/8 || !range(table,size_t(count)*8) || table%8) return false;

        std::vector<U2NativeActorPlacementPreview> targets;
        bool has_player=false, has_flynn=false;
        for(size_t i=0;i<count;++i) {
            const uint64_t at=u64(size_t(table)+i*8);
            if(!range(at,0x70)) return false;
            const uint64_t name_off=u64(size_t(at)+0x20);
            if(!range(name_off,1)) continue;
            const auto *end=static_cast<const uint8_t *>(std::memchr(spawner_page+name_off,0,spawner_size-name_off));
            if(!end) continue;
            const std::string_view sp_name(reinterpret_cast<const char *>(spawner_page+name_off),end-(spawner_page+name_off));
            const bool is_start_suffix=sp_name.size()>=8 && sp_name.ends_with("-start-1");
            if(!is_start_suffix) continue;
            const char *asset=nullptr;
            if(!has_player && sp_name.starts_with("continue-player-")) { asset="costume-hero-heist"; has_player=true; }
            else if(!has_flynn && sp_name.starts_with("continue-flynn-")) { asset="costume-hero-flynn-heist"; has_flynn=true; }
            if(!asset) continue;
            U2NativeActorPlacementPreview actor;
            actor.name=std::string(sp_name);
            actor.asset=asset;
            double norm=0;
            for(size_t c=0;c<3;++c) {
                actor.position[c]=std::bit_cast<float>(u32(size_t(at)+c*4))+level.translation[c];
                if(!std::isfinite(actor.position[c])) return false;
            }
            for(size_t c=0;c<4;++c) {
                actor.orientation[c]=std::bit_cast<float>(u32(size_t(at)+0x10+c*4));
                norm+=double(actor.orientation[c])*actor.orientation[c];
            }
            if(!std::isfinite(norm) || std::abs(norm-1)>0.00001) return false;
            targets.push_back(std::move(actor));
        }

        std::vector<std::array<float,16>> proto_skin_mats;
        if(u2_cpp_PackageMgr_RequestPackage(nullptr,"proto")) {
            U2NativeJointHierarchyPreview jh;
            U2NativeAnimClipPreview clip;
            std::vector<std::array<float,16>> pose_world;
            if(u2_cpp_PackageMgr_GetNativeJointHierarchyPreview("proto",&jh) &&
               (u2_cpp_PackageMgr_GetNativeAnimPreview("proto","idle",&clip) ||
                u2_cpp_PackageMgr_GetFirstNativeAnimPreview("proto",&clip)) &&
               u2_native_EvaluateAnimPoseWorld(jh,clip,&pose_world) &&
               u2_native_ComputeSkinMatrices(jh,pose_world,&proto_skin_mats)) {
                for(size_t j=201;j<proto_skin_mats.size();++j) {
                    proto_skin_mats[j]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
                }
                while(proto_skin_mats.size()<jh.joints.size()) {
                    proto_skin_mats.push_back({1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1});
                }
            }
        }

        U2NativeTitleActorsPreview result;
        size_t skinned_meshes=0;
        for(const auto &actor : targets) {
            if(!u2_cpp_PackageMgr_RequestPackage(nullptr,actor.asset.c_str())) continue;
            std::vector<U2NativeMeshPreview> char_meshes;
            if(!u2_cpp_PackageMgr_GetNativeGeometryPreview(actor.asset.c_str(),&char_meshes) || char_meshes.empty()) continue;
            for(size_t mi=0;mi<char_meshes.size();++mi) {
                auto &mesh=char_meshes[mi];
                if(!proto_skin_mats.empty()) {
                    std::vector<std::array<float,3>> posed;
                    std::vector<std::array<float,4>> posed_n;
                    if(u2_native_SkinMeshLBS(mesh,proto_skin_mats,&posed,mesh.normals.empty() ? nullptr : &posed_n)) {
                        mesh.positions=std::move(posed);
                        if(!posed_n.empty()) mesh.normals=std::move(posed_n);
                        ++skinned_meshes;
                    }
                }
                for(size_t ri=0;ri<mesh.material_textures.size();++ri) {
                    U2NativeTexturePreview tex;
                    if(u2_cpp_PackageMgr_GetNativeMaterialTexturePreview(actor.asset.c_str(),mi,ri,&tex)) {
                        mesh.material_textures[ri].image_index=int32_t(result.textures.size());
                        result.textures.push_back(std::move(tex));
                    } else {
                        mesh.material_textures[ri].image_index=-1;
                    }
                }
            }
            if(!u2_native_PlaceActorGeometry(&char_meshes,actor)) continue;
            result.placements.push_back(actor);
            for(auto &m : char_meshes) result.meshes.push_back(std::move(m));
        }
        *out=std::move(result);
        std::printf("[U2 Native Characters] package=%s spawned=%zu meshes=%zu skinned=%zu textures=%zu\n",
            package_name,out->placements.size(),out->meshes.size(),skinned_meshes,out->textures.size());
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_LoadTitleActorsPreview(U2NativeTitleActorsPreview *out) {
    const std::vector<std::string> title_assets{"temple-cloth-banner-single","title-vine-d"};
    return load_level_actors_preview_impl("menu-temple",&title_assets,out) && !out->placements.empty();
}

std::string u2_native_ResolveManifestPackageName(const std::string &manifest_name) {
    if (manifest_name.size() >= 7 &&
        manifest_name.compare(manifest_name.size() - 7, 7, "-ingame") == 0) {
        return manifest_name + "10";
    }
    return manifest_name;
}

bool u2_native_ReadPakManifest(const char *data, size_t size, U2NativePakManifest *out) {
    if (!data || !size || !out) return false;
    try {
        U2NativePakManifest parsed;
        U2NativePakManifestLevel current;
        bool has_current = false;
        auto flush_level = [&]() {
            if (has_current && !current.level_name.empty()) {
                parsed.levels.push_back(std::move(current));
            }
            current = {};
            has_current = false;
        };
        auto dedup = [](std::vector<std::string> &vec) {
            std::sort(vec.begin(), vec.end());
            vec.erase(std::unique(vec.begin(), vec.end()), vec.end());
        };
        size_t pos = 0;
        while (pos < size) {
            size_t end = pos;
            while (end < size && data[end] != '\n' && data[end] != '\r') ++end;
            std::string_view line(data + pos, end - pos);
            while (end < size && (data[end] == '\n' || data[end] == '\r')) ++end;
            pos = end;

            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
            while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
            if (line.empty() || line.front() == '#') continue;

            const size_t sp = line.find_first_of(" \t");
            if (sp == std::string_view::npos) continue;
            const std::string_view key = line.substr(0, sp);
            std::string_view val = line.substr(sp + 1);
            while (!val.empty() && (val.front() == ' ' || val.front() == '\t')) val.remove_prefix(1);
            if (val.empty()) continue;

            if (key == "level-name") {
                flush_level();
                current.level_name.assign(val);
                has_current = true;
            } else if (!has_current) {
                continue;
            } else if (key == "level-id") {
                current.level_id.assign(val);
            } else if (key == "package") {
                std::string pkg = u2_native_ResolveManifestPackageName(std::string(val));
                parsed.unique_packages.push_back(pkg);
                current.packages.push_back(std::move(pkg));
            } else if (key == "cache") {
                current.caches.emplace_back(val);
            } else if (key == "actor") {
                std::string act(val);
                parsed.unique_actors.push_back(act);
                current.actors.push_back(std::move(act));
            } else if (key == "package-ts") {
                std::string ts(val);
                parsed.unique_package_ts.push_back(ts);
                current.package_ts.push_back(std::move(ts));
            } else if (key == "sound-bank") {
                std::string sb(val);
                parsed.unique_sound_banks.push_back(sb);
                current.sound_banks.push_back(std::move(sb));
            }
        }
        flush_level();
        if (parsed.levels.empty()) return false;
        dedup(parsed.unique_packages);
        dedup(parsed.unique_actors);
        dedup(parsed.unique_package_ts);
        dedup(parsed.unique_sound_banks);
        *out = std::move(parsed);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_native_LoadPakManifest(U2NativePakManifest *out, const char *virtual_path) {
    if (!out || !virtual_path || !*virtual_path) return false;
    const int fd = runtime_file_open(virtual_path, 0, 0);
    if (fd < 0) return false;
    const int64_t fsize = runtime_file_lseek(fd, 0, 2);
    if (fsize <= 0 || fsize > 16 * 1024 * 1024) {
        runtime_file_close(fd);
        return false;
    }
    try {
        std::vector<char> buf(static_cast<size_t>(fsize));
        const int64_t got = runtime_file_pread(fd, buf.data(), buf.size(), 0);
        runtime_file_close(fd);
        if (got != fsize) return false;
        return u2_native_ReadPakManifest(buf.data(), buf.size(), out);
    } catch (const std::bad_alloc &) {
        runtime_file_close(fd);
        return false;
    }
}

bool u2_native_InspectPakStateless(const char *guest_path, U2NativePakSummary *out) {
    if (!guest_path || !*guest_path || !out) return false;
    const int fd = runtime_file_open(guest_path, 0, 0);
    if (fd < 0) return false;
    const int64_t file_size = runtime_file_lseek(fd, 0, 2);
    if (file_size < 0x18) {
        runtime_file_close(fd);
        return false;
    }
    std::array<uint8_t, 0x18> prefix{};
    uint32_t page_count = 0, page_table_offset = 0;
    if (runtime_file_pread(fd, prefix.data(), prefix.size(), 0) != static_cast<int64_t>(prefix.size()) ||
        !u2_cpp_PackageMgr_InspectHeader(prefix.data(), prefix.size(), uint64_t(file_size),
                                         &page_count, &page_table_offset) ||
        page_count == 0 || page_count > 64) {
        runtime_file_close(fd);
        return false;
    }
    try {
        std::vector<std::array<uint8_t, 12>> entries(page_count);
        for (uint32_t i = 0; i < page_count; ++i) {
            if (runtime_file_pread(fd, entries[i].data(), 12,
                                   uint64_t(page_table_offset) + uint64_t(i) * 12) != 12) {
                runtime_file_close(fd);
                return false;
            }
        }
        const uint32_t first_off = read_le32(entries[0].data());
        constexpr uint32_t kBudget = 4 * 1024 * 1024;
        if (first_off < 0x18 || first_off > kBudget || first_off > uint64_t(file_size)) {
            runtime_file_close(fd);
            return false;
        }
        std::vector<uint8_t> header(first_off);
        if (runtime_file_pread(fd, header.data(), header.size(), 0) != int64_t(header.size())) {
            runtime_file_close(fd);
            return false;
        }
        std::vector<std::vector<uint8_t>> page_storage(page_count);
        uint64_t max_end = 0;
        for (uint32_t i = 0; i < page_count; ++i) {
            const uint32_t poff = read_le32(entries[i].data());
            const uint32_t psize = read_le32(entries[i].data() + 4);
            const uint32_t pflags = read_le32(entries[i].data() + 8);
            if ((pflags & 0xFFu) != 0 || psize < 16 || psize > kBudget ||
                poff > uint64_t(file_size) || psize > uint64_t(file_size) - poff) {
                runtime_file_close(fd);
                return false;
            }
            page_storage[i].resize(psize);
            if (runtime_file_pread(fd, page_storage[i].data(), psize, poff) != int64_t(psize) ||
                !u2_cpp_PackageMgr_CheckPage(entries[i].data(), 12, uint64_t(file_size),
                                             page_storage[i].data(), psize)) {
                runtime_file_close(fd);
                return false;
            }
            max_end = std::max(max_end, uint64_t(poff) + uint64_t(psize));
        }
        runtime_file_close(fd);

        std::vector<uint8_t *> mut_pages(page_count);
        std::vector<const uint8_t *> pages(page_count);
        std::vector<size_t> sizes(page_count);
        for (uint32_t i = 0; i < page_count; ++i) {
            mut_pages[i] = page_storage[i].data();
            pages[i] = page_storage[i].data();
            sizes[i] = page_storage[i].size();
        }
        U2NativePakSummary summary;
        summary.page_count = page_count;
        summary.vram_bytes = uint64_t(file_size) - max_end;
        if (!u2_cpp_PackageMgr_ReadResourceTypes(pages[0], sizes[0], &summary.resource_types)) {
            return false;
        }
        uint32_t local_fx = 0, pending_fx = 0;
        bool reloc_ok = false;
        if (page_count >= 2) {
            if (!read_login_types_multi(header.data(), header.size(), pages, sizes, &summary.login_types) ||
                !relocate_pages_multi(header.data(), header.size(), mut_pages, sizes,
                                      &local_fx, &pending_fx, &reloc_ok)) {
                return false;
            }
            const uint32_t root_index = read_le32(header.data() + 8);
            const uint32_t root_off = read_le32(header.data() + 12);
            if (root_index < pages.size() && root_off + 0x28 <= sizes[root_index]) {
                const uint8_t *root = pages[root_index] + root_off;
                for (size_t i = 0; i < summary.login_types.size(); ++i) {
                    if (summary.login_types[i] != "TEXTURE_TABLE") continue;
                    const uint32_t p_idx = read_le32(root + 0x28 + i * 8);
                    const uint32_t meta = read_le32(root + 0x2C + i * 8);
                    if (p_idx >= pages.size() || meta + 0x40 > sizes[p_idx]) continue;
                    const uint8_t *tp = pages[p_idx];
                    const size_t tsz = sizes[p_idx];
                    auto u32_at = [&](size_t at) {
                        return uint32_t(tp[at]) | (uint32_t(tp[at + 1]) << 8) |
                               (uint32_t(tp[at + 2]) << 16) | (uint32_t(tp[at + 3]) << 24);
                    };
                    auto u64_at = [&](size_t at) {
                        return uint64_t(u32_at(at)) | (uint64_t(u32_at(at + 4)) << 32);
                    };
                    auto ptr_off = [&](uint64_t addr, size_t need, size_t &off_out) {
                        const auto base = reinterpret_cast<uintptr_t>(tp);
                        if (addr < base || addr - base > tsz || need > tsz - (addr - base)) return false;
                        off_out = size_t(addr - base);
                        return true;
                    };
                    const uint32_t tcount = u32_at(meta + 0x20);
                    size_t names_off = 0, descs_off = 0;
                    if (tcount && tcount <= 4096 &&
                        ptr_off(u64_at(meta + 0x30), size_t(tcount) * 8, names_off) &&
                        ptr_off(u64_at(meta + 0x38), size_t(tcount) * 8, descs_off)) {
                        for (uint32_t ti = 0; ti < tcount; ++ti) {
                            size_t d_off = 0;
                            if (!ptr_off(u64_at(descs_off + ti * 8), 64, d_off)) continue;
                            const uint8_t *d = tp + d_off;
                            auto du32 = [&](size_t at) {
                                return uint32_t(d[at]) | (uint32_t(d[at + 1]) << 8) |
                                       (uint32_t(d[at + 2]) << 16) | (uint32_t(d[at + 3]) << 24);
                            };
                            auto du64 = [&](size_t at) {
                                return uint64_t(du32(at)) | (uint64_t(du32(at + 4)) << 32);
                            };
                            U2NativePakTextureDescSummary td;
                            td.stored_bytes = du32(0x10);
                            td.layers = du32(0x18);
                            td.format = du32(0x1C);
                            td.flags = du32(0x20);
                            td.mip_count = du32(0x24);
                            td.width = du32(0x28);
                            td.height = du32(0x2C);
                            td.layout_tag = du32(0x34);
                            size_t r_off = 0, c_off = 0;
                            if (ptr_off(u64_at(names_off + ti * 8), 1, r_off)) {
                                const auto *end = static_cast<const uint8_t *>(std::memchr(tp + r_off, 0, tsz - r_off));
                                if (end) td.resource_name.assign(reinterpret_cast<const char *>(tp + r_off), size_t(end - (tp + r_off)));
                            }
                            if (ptr_off(du64(0x38), 1, c_off)) {
                                const auto *end = static_cast<const uint8_t *>(std::memchr(tp + c_off, 0, tsz - c_off));
                                if (end) td.cooked_name.assign(reinterpret_cast<const char *>(tp + c_off), size_t(end - (tp + c_off)));
                            }
                            summary.texture_descs.push_back(std::move(td));
                        }
                    }
                }
            }
        }
        *out = std::move(summary);
        return true;
    } catch (const std::bad_alloc &) {
        runtime_file_close(fd);
        return false;
    }
}

bool u2_native_RunGlobalPakTextureAudit(const char *host_u2data_main_dir) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir) return false;
    U2NativePakManifest manifest;
    const bool have_manifest = u2_native_LoadPakManifest(&manifest);
    size_t manifest_pkgs_ok = 0, manifest_actors_ok = 0;
    if (have_manifest) {
        for (const auto &p : manifest.unique_packages) {
            const std::string vp = "/app0/u2data/build/main/pak22/ps4/" + p + ".pak";
            const int fd = runtime_file_open(vp.c_str(), 0, 0);
            if (fd >= 0) { runtime_file_close(fd); ++manifest_pkgs_ok; }
        }
        for (const auto &a : manifest.unique_actors) {
            const std::string vp = "/app0/u2data/build/main/actor27/ps4/" + a + ".pak";
            const int fd = runtime_file_open(vp.c_str(), 0, 0);
            if (fd >= 0) { runtime_file_close(fd); ++manifest_actors_ok; }
        }
        std::printf("[Audit] Manifest: levels=%zu unique_packages=%zu (on_disk=%zu) unique_actors=%zu (on_disk=%zu)\n",
                    manifest.levels.size(), manifest.unique_packages.size(), manifest_pkgs_ok,
                    manifest.unique_actors.size(), manifest_actors_ok);
    }

    size_t total_paks = 0, loaded_paks = 0, failed_paks = 0, total_textures = 0;
    std::map<std::tuple<uint32_t, uint32_t, uint32_t, uint32_t>, size_t> fmt_counts;
    std::map<std::string, size_t> login_counts;
    std::vector<std::string> disk_pak22, disk_actor27;
    size_t ex_layers2 = 0, ex_tag3 = 0;
    for (const char *sub : {"pak22/ps4", "actor27/ps4"}) {
        const std::filesystem::path dir = std::filesystem::path(host_u2data_main_dir) / sub;
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) continue;
        for (const auto &ent : std::filesystem::directory_iterator(dir, ec)) {
            if (ent.path().extension() != ".pak") continue;
            const std::string stem = ent.path().stem().string();
            if (std::strcmp(sub, "pak22/ps4") == 0) disk_pak22.push_back(stem);
            else disk_actor27.push_back(stem);
            ++total_paks;
            const std::string guest = std::string("/app0/u2data/build/main/") + sub + "/" +
                                      ent.path().filename().string();
            U2NativePakSummary sum;
            if (!u2_native_InspectPakStateless(guest.c_str(), &sum)) {
                ++failed_paks;
                continue;
            }
            ++loaded_paks;
            for (const auto &lt : sum.login_types) ++login_counts[lt];
            for (const auto &td : sum.texture_descs) {
                ++total_textures;
                ++fmt_counts[{td.format, td.flags, td.layout_tag, td.layers}];
                if (td.layers == 2 && ex_layers2 < 10) {
                    ++ex_layers2;
                    std::printf("[Audit] EX layers=2 pak=%s name='%s' %ux%u mips=%u bytes=%u fmt=%u flags=0x%08X\n",
                                ent.path().stem().string().c_str(), td.resource_name.c_str(),
                                td.width, td.height, td.mip_count, td.stored_bytes, td.format, td.flags);
                }
                if (td.layout_tag == 3 && ex_tag3 < 10) {
                    ++ex_tag3;
                    std::printf("[Audit] EX tag=3 pak=%s name='%s' %ux%u mips=%u bytes=%u fmt=%u flags=0x%08X\n",
                                ent.path().stem().string().c_str(), td.resource_name.c_str(),
                                td.width, td.height, td.mip_count, td.stored_bytes, td.format, td.flags);
                }
            }
        }
    }
    if (have_manifest) {
        auto report_diff = [](const char *label, const std::vector<std::string> &a, std::vector<std::string> b) {
            std::vector<std::string> sa = a;
            std::sort(sa.begin(), sa.end());
            std::sort(b.begin(), b.end());
            size_t only_a = 0, only_b = 0;
            std::string sample_a, sample_b;
            for (const auto &x : sa) {
                if (!std::binary_search(b.begin(), b.end(), x)) {
                    if (only_a < 8) { if (!sample_a.empty()) sample_a += ", "; sample_a += x; }
                    ++only_a;
                }
            }
            for (const auto &y : b) {
                if (!std::binary_search(sa.begin(), sa.end(), y)) {
                    if (only_b < 8) { if (!sample_b.empty()) sample_b += ", "; sample_b += y; }
                    ++only_b;
                }
            }
            std::printf("[Audit] %s diff: manifest_only=%zu (%s) disk_only=%zu (%s)\n",
                        label, only_a, sample_a.c_str(), only_b, sample_b.c_str());
        };
        report_diff("pak22/ps4", manifest.unique_packages, disk_pak22);
        report_diff("actor27/ps4", manifest.unique_actors, disk_actor27);
    }
    std::printf("[Audit] PAKs stateless: total=%zu loaded=%zu failed=%zu total_textures=%zu\n",
                total_paks, loaded_paks, failed_paks, total_textures);
    for (const auto &[k, cnt] : fmt_counts) {
        std::printf("[Audit] TEX format=%u flags=0x%08X layout_tag=%u layers=%u count=%zu\n",
                    std::get<0>(k), std::get<1>(k), std::get<2>(k), std::get<3>(k), cnt);
    }
    return failed_paks == 0 && loaded_paks > 0;
}

bool u2_native_LoadLevelFxSpawners(const char *package_name, std::vector<U2NativeFxSpawnerPreview> *out) {
    if(!package_name || !*package_name || !out) return false;
    out->clear();
    try {
        const std::string scene_path=std::string("/app0/u2data/build/main/pak22/ps4/")+package_name+"-ingame10.pak";
        TitlePackagePages scene;
        if(!read_uncompressed_two_page_package(scene_path.c_str(),scene,false)) return false;
        U2NativeLevelOffset level{};
        const uint8_t *spawner_page=nullptr;
        size_t spawner_size=0;
        uint32_t spawner_meta=0;
        for(size_t i=0;i<scene.types.size();++i) {
            const auto &r=scene.resources[i];const auto &page=scene.pages[r.page];
            if(scene.types[i]=="SPAWNER_GROUP") {
                spawner_page=page.data();spawner_size=page.size();spawner_meta=r.metadata;
            } else if(scene.types[i]=="LEVEL_OFFSET_1") {
                if(!u2_native_ReadLevelOffset(&level,page.data(),page.size(),r.metadata)) return false;
            }
        }
        if(!spawner_page || spawner_meta>spawner_size || spawner_size-spawner_meta<0x48) return false;
        const auto u16=[&](size_t at) { return uint16_t(spawner_page[at])|(uint16_t(spawner_page[at+1])<<8); };
        const auto u32=[&](size_t at) { uint32_t n=0;for(unsigned b=0;b<4;++b)n|=uint32_t(spawner_page[at+b])<<(8*b);return n; };
        const auto u64=[&](size_t at) { uint64_t n=0;for(unsigned b=0;b<8;++b)n|=uint64_t(spawner_page[at+b])<<(8*b);return n; };
        const auto f32=[&](size_t at) { return std::bit_cast<float>(u32(at)); };
        const auto range=[&](uint64_t at,size_t bytes) { return at<=spawner_size && bytes<=spawner_size-at; };
        const auto text=[&](uint64_t at,std::string &s) {
            if(!range(at,1)) return false;
            const auto *end=static_cast<const uint8_t *>(std::memchr(spawner_page+at,0,spawner_size-at));
            if(!end) return false;
            s.assign(reinterpret_cast<const char *>(spawner_page+at),end-(spawner_page+at));
            return true;
        };
        const uint64_t type=u64(spawner_meta+8);
        constexpr char expected[]="SPAWNER_GROUP";
        if(!range(type,sizeof(expected)) || std::memcmp(spawner_page+type,expected,sizeof(expected))) return false;
        const uint32_t count=u32(spawner_meta+0x30);
        const uint64_t table=u64(spawner_meta+0x28);
        if(count>spawner_size/8 || !range(table,size_t(count)*8)) return false;
        std::vector<U2NativeFxSpawnerPreview> result;
        for(size_t i=0;i<count;++i) {
            const uint64_t at=u64(size_t(table)+i*8);
            if(!range(at,0x70)) return false;
            if(u32(size_t(at)+0x40)!=0xA51C3C09u) continue;
            U2NativeFxSpawnerPreview sp;
            if(!text(u64(size_t(at)+0x20),sp.name)) return false;
            for(size_t c=0;c<3;++c) {
                sp.position[c]=f32(size_t(at)+c*4)+level.translation[c];
                if(!std::isfinite(sp.position[c])) return false;
            }
            for(size_t c=0;c<4;++c) {
                sp.orientation[c]=f32(size_t(at)+0x10+c*4);
                if(!std::isfinite(sp.orientation[c])) return false;
            }
            const uint64_t sub=u64(size_t(at)+0x68);
            if(sub!=0 && range(sub,12)) {
                const uint64_t arr=u64(size_t(sub));
                const uint32_t pcnt=u32(size_t(sub)+8);
                if(pcnt<=64 && range(arr,size_t(pcnt)*16)) {
                    for(uint32_t k=0;k<pcnt;++k) {
                        const uint32_t h=u32(size_t(arr)+k*16);
                        const uint64_t p=u64(size_t(arr)+k*16+8);
                        if(!range(p,16)) continue;
                        const uint16_t kind=u16(size_t(p)),sz=u16(size_t(p)+2);
                        const uint64_t vp=u64(size_t(p)+8);
                        if(!range(vp,sz)) continue;
                        if(h==0xE57536B9u && kind==5 && sz>=8) {
                            text(u64(size_t(vp)),sp.fx_name);
                        } else if(h==0xE13ADC9Fu && kind==4 && sz>=4) {
                            const float v=f32(size_t(vp));
                            if(std::isfinite(v)) sp.alpha=v;
                        } else if(h==0x603F8BB3u && kind==4 && sz>=4) {
                            const float v=f32(size_t(vp));
                            if(std::isfinite(v)) sp.scale=v;
                        } else if(h==0x71E73C6Cu && kind==8 && sz>=12) {
                            std::array<float,3> col{};
                            bool ok=true;
                            for(size_t c=0;c<3;++c) { col[c]=f32(size_t(vp)+c*4); ok &= std::isfinite(col[c]); }
                            if(ok) sp.color=col;
                        }
                    }
                }
            }
            result.push_back(std::move(sp));
        }
        *out=std::move(result);
        std::printf("[U2 Native FX] package=%s spawners=%zu\n",package_name,out->size());
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_LoadLevelSpawnerCamera(const char *package_name, U2NativeSpawnerCameraPreview *out) {
    if(!package_name || !*package_name || !out) return false;
    try {
        const std::string scene_path=std::string("/app0/u2data/build/main/pak22/ps4/")+package_name+"-ingame10.pak";
        TitlePackagePages scene;
        if(!read_uncompressed_two_page_package(scene_path.c_str(),scene,false)) return false;
        U2NativeLevelOffset level{};
        const uint8_t *spawner_page=nullptr;
        size_t spawner_size=0;
        uint32_t spawner_meta=0;
        for(size_t i=0;i<scene.types.size();++i) {
            const auto &r=scene.resources[i];const auto &page=scene.pages[r.page];
            if(scene.types[i]=="SPAWNER_GROUP") {
                spawner_page=page.data();spawner_size=page.size();spawner_meta=r.metadata;
            } else if(scene.types[i]=="LEVEL_OFFSET_1") {
                if(!u2_native_ReadLevelOffset(&level,page.data(),page.size(),r.metadata)) return false;
            }
        }
        if(!spawner_page || spawner_meta>spawner_size || spawner_size-spawner_meta<0x48) return false;
        const auto u16=[&](size_t at) { return uint16_t(spawner_page[at])|(uint16_t(spawner_page[at+1])<<8); };
        const auto u32=[&](size_t at) { uint32_t n=0;for(unsigned b=0;b<4;++b)n|=uint32_t(spawner_page[at+b])<<(8*b);return n; };
        const auto u64=[&](size_t at) { uint64_t n=0;for(unsigned b=0;b<8;++b)n|=uint64_t(spawner_page[at+b])<<(8*b);return n; };
        const auto f32=[&](size_t at) { return std::bit_cast<float>(u32(at)); };
        const auto range=[&](uint64_t at,size_t bytes) { return at<=spawner_size && bytes<=spawner_size-at; };
        const auto text=[&](uint64_t at,std::string &s) {
            if(!range(at,1)) return false;
            const auto *end=static_cast<const uint8_t *>(std::memchr(spawner_page+at,0,spawner_size-at));
            if(!end) return false;
            s.assign(reinterpret_cast<const char *>(spawner_page+at),end-(spawner_page+at));
            return true;
        };
        const uint64_t type=u64(spawner_meta+8);
        constexpr char expected[]="SPAWNER_GROUP";
        if(!range(type,sizeof(expected)) || std::memcmp(spawner_page+type,expected,sizeof(expected))) return false;
        const uint32_t count=u32(spawner_meta+0x30);
        const uint64_t table=u64(spawner_meta+0x28);
        if(count>spawner_size/8 || !range(table,size_t(count)*8)) return false;
        for(size_t i=0;i<count;++i) {
            const uint64_t at=u64(size_t(table)+i*8);
            if(!range(at,0x70)) return false;
            if(u32(size_t(at)+0x40)!=0x738BF818u) continue;
            U2NativeSpawnerCameraPreview cam;
            if(!text(u64(size_t(at)+0x20),cam.name)) return false;
            for(size_t c=0;c<3;++c) {
                cam.position[c]=f32(size_t(at)+c*4)+level.translation[c];
                if(!std::isfinite(cam.position[c])) return false;
            }
            float qlen2=0.0f;
            for(size_t c=0;c<4;++c) {
                cam.orientation_xyzw[c]=f32(size_t(at)+0x10+c*4);
                if(!std::isfinite(cam.orientation_xyzw[c])) return false;
                qlen2+=cam.orientation_xyzw[c]*cam.orientation_xyzw[c];
            }
            if(!(qlen2>1e-8f) || !std::isfinite(qlen2)) return false;
            const float inv_qlen=1.0f/std::sqrt(qlen2);
            for(size_t c=0;c<4;++c) cam.orientation_xyzw[c]*=inv_qlen;
            const uint64_t sub=u64(size_t(at)+0x68);
            if(sub!=0 && range(sub,12)) {
                const uint64_t arr=u64(size_t(sub));
                const uint32_t pcnt=u32(size_t(sub)+8);
                if(pcnt<=64 && range(arr,size_t(pcnt)*16)) {
                    for(uint32_t k=0;k<pcnt;++k) {
                        const uint32_t h=u32(size_t(arr)+k*16);
                        const uint64_t p=u64(size_t(arr)+k*16+8);
                        if(!range(p,16)) continue;
                        const uint16_t kind=u16(size_t(p)),sz=u16(size_t(p)+2);
                        const uint64_t vp=u64(size_t(p)+8);
                        if(!range(vp,sz)) continue;
                        if(h==0x6FBD6D25u && kind==4 && sz>=4) {
                            const float v=f32(size_t(vp));
                            if(std::isfinite(v) && v>1.0f && v<179.0f) {
                                cam.fov_deg=v;
                                cam.has_fov=true;
                            }
                        }
                    }
                }
            }
            *out=std::move(cam);
            std::printf("[U2 Native Camera] spawner=%s package=%s pos=(%.4f, %.4f, %.4f) fov=%.2f\n",
                out->name.c_str(),package_name,out->position[0],out->position[1],out->position[2],
                out->has_fov ? out->fov_deg : 0.0f);
            return true;
        }
        return false;
    } catch(const std::bad_alloc &) { return false; }
}

static bool load_two_page_pak_texture_pair(const char *pak_path,
                                           const char *const cooked[2],
                                           const uint32_t expected_fmt[2],
                                           const uint32_t expected_w[2],
                                           const uint32_t expected_h[2],
                                           U2NativeTexturePixels *out,
                                           int chapter_index=-1) {
    if(!pak_path || !*pak_path || !out || chapter_index>=32 || chapter_index < -1) return false;
    const int fd=runtime_file_open(pak_path,0,0);
    if(fd<0) return false;
    struct Close { int fd;~Close() { runtime_file_close(fd); } } close{fd};
    try {
        const int64_t file_size=runtime_file_lseek(fd,0,2);
        std::array<uint8_t,0x2C> prefix{};
        uint32_t count=0,table=0;
        if(file_size<0 || runtime_file_pread(fd,prefix.data(),prefix.size(),0)!=int64_t(prefix.size()) ||
           !u2_cpp_PackageMgr_InspectHeader(prefix.data(),prefix.size(),uint64_t(file_size),&count,&table) || count!=2) return false;
        std::array<uint8_t,24> entries{};
        if(runtime_file_pread(fd,entries.data(),entries.size(),table)!=int64_t(entries.size())) return false;
        const uint32_t header_bytes=read_le32(entries.data());
        if(header_bytes< uint64_t(table)+entries.size() || header_bytes>4*1024*1024) return false;
        std::vector<uint8_t> header(header_bytes);
        if(runtime_file_pread(fd,header.data(),header.size(),0)!=int64_t(header.size())) return false;
        // The menu/hud VRAM banks exceed the resident-loader's 16 MiB budget.
        // Validate their extent without allocating it; read just the two planes.
        uint64_t vram_start=header_bytes;
        for(size_t i=0;i<2;++i) {
            const auto *e=entries.data()+i*12;
            const uint64_t begin=read_le32(e),bytes=read_le32(e+4);
            if(read_le32(e+8)!=0 || begin<vram_start || begin>uint64_t(file_size) || bytes>uint64_t(file_size)-begin) return false;
            vram_start=begin+bytes;
        }
        const uint64_t vram_bytes=uint64_t(file_size)-vram_start;
        if(read_le32(header.data()+0x20)!=vram_bytes) return false;
        std::array<std::vector<uint8_t>,2> pages;
        for(size_t i=0;i<2;++i) {
            const auto *e=entries.data()+i*12;
            const uint32_t bytes=read_le32(e+4);
            if(bytes<16 || bytes>4*1024*1024) return false;
            pages[i].resize(bytes);
            if(runtime_file_pread(fd,pages[i].data(),bytes,read_le32(e))!=int64_t(bytes) ||
               !u2_cpp_PackageMgr_CheckPage(e,12,uint64_t(file_size),pages[i].data(),bytes)) return false;
        }
        std::vector<std::string> types;bool relocated=false;
        if(!u2_cpp_PackageMgr_ReadLoginTypes(header.data(),header.size(),pages[0].data(),pages[0].size(),pages[1].data(),pages[1].size(),&types) ||
           !u2_cpp_PackageMgr_RelocatePages(header.data(),header.size(),pages[0].data(),pages[0].size(),pages[1].data(),pages[1].size(),&relocated)) return false;
        const uint32_t root_page=read_le32(header.data()+8),root_offset=read_le32(header.data()+12);
        if(root_page>=pages.size() || root_offset>pages[root_page].size() ||
           0x28+types.size()*8>pages[root_page].size()-root_offset) return false;
        const auto *root=pages[root_page].data()+root_offset;
        std::array<std::vector<uint8_t>,2> blocks;
        std::array<uint32_t,2> widths{expected_w[0],expected_w[1]},heights{expected_h[0],expected_h[1]};
        for(size_t login=0;login<types.size();++login) {
            if(types[login]!="TEXTURE_TABLE") continue;
            const uint32_t pi=read_le32(root+0x28+login*8),md=read_le32(root+0x2C+login*8);
            if(pi>=pages.size()) return false;
            const auto &page=pages[pi];const size_t size=page.size();
            const auto range=[&](uint64_t address,size_t bytes,size_t &offset) {
                const auto base=reinterpret_cast<uintptr_t>(page.data());
                if(address<base || address-base>size || bytes>size-(address-base)) return false;
                offset=size_t(address-base);return true;
            };
            if(md>size || size-md<0x40) return false;
            const auto *m=page.data()+md;
            const auto u64=[](const uint8_t *p) { uint64_t n=0;for(unsigned i=0;i<8;++i)n|=uint64_t(p[i])<<(8*i);return n; };
            const uint32_t textures=read_le32(m+0x20);
            size_t keys=0,descriptors=0;
            if(textures>4096 || !range(u64(m+0x28),size_t(textures)*4,keys) || !range(u64(m+0x38),size_t(textures)*8,descriptors)) return false;
            for(size_t i=0;i<textures;++i) {
                size_t at=0,name=0;
                if(!range(u64(page.data()+descriptors+i*8),64,at)) return false;
                const auto *d=page.data()+at;
                if(!range(u64(d+0x38),1,name) || !std::memchr(page.data()+name,0,size-name)) return false;
                for(size_t slot=0;slot<2;++slot) {
                    if(std::strcmp(reinterpret_cast<const char*>(page.data()+name),cooked[slot])) continue;
                    if(!blocks[slot].empty()) return false;
                    const uint64_t offset=u64(d+8);const uint32_t bytes=read_le32(d+0x10);
                    const uint32_t w=read_le32(d+0x28),h=read_le32(d+0x2C);
                    if(chapter_index>=0) {
                        if(slot!=0 || w!=2048 || h!=8192 || read_le32(d+0x14)!=read_le32(page.data()+keys+i*4) ||
                           read_le32(d+0x18)!=1 || read_le32(d+0x1C)!=71 || read_le32(d+0x20)!=0x01000000 ||
                           read_le32(d+0x24)!=14 || read_le32(d+0x34)!=3 || bytes!=0xAAB800 ||
                           offset>vram_bytes || bytes>vram_bytes-offset) return false;
                        blocks[0].resize(1024*512/2);
                        // Thin microtiles are 8x8 BC1 blocks (32x32 texels).
                        // The complete atlas is bottom-up: logical row r -> 15-r.
                        const size_t column=unsigned(chapter_index)/16,row=15-unsigned(chapter_index)%16;
                        for(size_t tile_y=0;tile_y<16;++tile_y) {
                            const uint64_t source=vram_start+offset+(row*16+tile_y)*32768+column*16384;
                            if(runtime_file_pread(fd,blocks[0].data()+tile_y*16384,16384,int64_t(source))!=16384) return false;
                        }
                        continue;
                    }
                    if(read_le32(d+0x14)!=read_le32(page.data()+keys+i*4) || read_le32(d+0x18)!=1 ||
                       read_le32(d+0x1C)!=expected_fmt[slot] || read_le32(d+0x20)!=0x01000000 ||
                       w<2 || h<2 || w>4096 || h>4096 || bytes==0 || bytes>4*1024*1024 ||
                       read_le32(d+0x34)!=3 || offset>vram_bytes || bytes>vram_bytes-offset) return false;
                    if(widths[slot]==0 && heights[slot]==0) { widths[slot]=w;heights[slot]=h; }
                    else if(w!=widths[slot] || h!=heights[slot]) return false;
                    blocks[slot].resize(bytes);
                    if(runtime_file_pread(fd,blocks[slot].data(),bytes,int64_t(vram_start+offset))!=int64_t(bytes)) return false;
                }
            }
        }
        if(chapter_index>=0) return !blocks[0].empty() &&
            u2_native_DecodeMenuChapterCell(out,blocks[0].data(),blocks[0].size());
        if(blocks[0].empty() || blocks[1].empty() || widths[0]==0 || heights[0]==0 || widths[1]==0 || heights[1]==0) return false;
        return u2_native_BuildColorAlphaPreview(out,blocks[0].data(),blocks[0].size(),widths[0],heights[0],
                                                expected_fmt[1],blocks[1].data(),blocks[1].size(),widths[1],heights[1]);
    } catch(const std::bad_alloc &) { return false; }
}

static bool load_menu_pak_texture_pair(const char *const cooked[2], uint32_t expected_w, uint32_t expected_h,
                                       U2NativeTexturePixels *out, int chapter_index=-1) {
    const uint32_t fmts[2]={71u,80u};
    const uint32_t ws[2]={expected_w,expected_w};
    const uint32_t hs[2]={expected_h,expected_h};
    return load_two_page_pak_texture_pair("/app0/u2data/build/main/pak22/ps4/menu.pak",cooked,fmts,ws,hs,out,chapter_index);
}

extern "C" bool u2_cpp_PackageMgr_LoadNativeTitleLogoPreview(U2NativeTexturePixels *out) {
    static const char *const cooked[]={
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/logo2.tga/3DA08A9F6983BA12.ndb",
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/logo2-alpha.tga/4C70F66839038231.ndb"};
    return load_menu_pak_texture_pair(cooked,2048,512,out);
}

extern "C" bool u2_cpp_PackageMgr_LoadNativeMenuEdgePreview(U2NativeTexturePixels *out) {
    static const char *const cooked[]={
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/edge-shadow.tga/128BB450FF1FC61D.ndb",
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/edge-shadow-alpha.tga/BCB9E15BA819491A.ndb"};
    return load_menu_pak_texture_pair(cooked,0,0,out);
}

extern "C" bool u2_cpp_PackageMgr_LoadNativeHudPaperGrimePreview(U2NativeTexturePixels *out) {
    static const char *const cooked[]={
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/hud/white-color.tga/CB776F0040259656.ndb",
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/hud/details/paper-grime.tga/71EFEB2592CA7E9D.ndb"};
    static constexpr uint32_t fmts[2]={71u,80u};
    static constexpr uint32_t ws[2]={2u,512u};
    static constexpr uint32_t hs[2]={2u,512u};
    return load_two_page_pak_texture_pair("/app0/u2data/build/main/pak22/ps4/hud.pak",cooked,fmts,ws,hs,out);
}

extern "C" bool u2_cpp_PackageMgr_LoadNativeHudPaintStripThinPreview(U2NativeTexturePixels *out) {
    static const char *const cooked[]={
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/hud/details/paint-strip-thin.tga/B717F35770429F23.ndb",
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/hud/details/paint-strip-thin.tga/232645102E2E3AF6.ndb"};
    static constexpr uint32_t fmts[2]={71u,71u};
    static constexpr uint32_t ws[2]={2048u,2048u};
    static constexpr uint32_t hs[2]={32u,32u};
    return load_two_page_pak_texture_pair("/app0/u2data/build/main/pak22/ps4/hud.pak",cooked,fmts,ws,hs,out);
}

extern "C" bool u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview(const char *dictionary,const char *name,
                                                                    U2NativeTexturePreview *out) {
    if(!dictionary || !*dictionary || !name || !*name || !out) return false;
    size_t length=0;
    for(const char *c=dictionary;*c;++c) {
        if(++length>96 || !((*c>='a' && *c<='z') || (*c>='A' && *c<='Z') ||
             (*c>='0' && *c<='9') || *c=='-' || *c=='_')) return false;
    }
    try {
        const std::string path="/app0/u2data/build/main/texturedict1/ps4/"+std::string(dictionary)+".pak";
        const int fd=runtime_file_open(path.c_str(),0,0);
        if(fd<0) return false;
        struct Close { int fd;~Close() { runtime_file_close(fd); } } close{fd};
        const int64_t file_size=runtime_file_lseek(fd,0,2);
        std::array<uint8_t,0x2C> header{};
        if(file_size<int64_t(header.size()) || runtime_file_pread(fd,header.data(),header.size(),0)!=int64_t(header.size())) return false;
        uint32_t count=0,table=0;
        if(!u2_cpp_PackageMgr_InspectHeader(header.data(),header.size(),uint64_t(file_size),&count,&table) || count!=1 ||
           read_le32(header.data()+8)!=0) return false;
        std::array<uint8_t,12> entry{};
        if(runtime_file_pread(fd,entry.data(),entry.size(),table)!=int64_t(entry.size())) return false;
        const uint64_t begin=read_le32(entry.data()),bytes=read_le32(entry.data()+4);
        if(read_le32(entry.data()+8)!=0 || begin<uint64_t(table)+entry.size() || !bytes || bytes>4*1024*1024 ||
           begin>uint64_t(file_size) || bytes>uint64_t(file_size)-begin) return false;
        const uint64_t vram_start=begin+bytes,vram_bytes=uint64_t(file_size)-vram_start;
        if(read_le32(header.data()+0x20)!=vram_bytes) return false;
        std::vector<uint8_t> page(static_cast<size_t>(bytes));
        if(runtime_file_pread(fd,page.data(),page.size(),int64_t(begin))!=int64_t(page.size()) ||
           !u2_cpp_PackageMgr_CheckPage(entry.data(),entry.size(),uint64_t(file_size),page.data(),page.size())) return false;
        U2NativeDictionaryTextureDescriptor descriptor;
        if(!u2_native_FindDictionaryTextureDescriptor(&descriptor,page.data(),page.size(),read_le32(header.data()+12),name,vram_bytes)) return false;
        auto &image=descriptor.image;
        image.resident_blocks.resize(descriptor.stored_bytes);
        if(runtime_file_pread(fd,image.resident_blocks.data(),image.resident_blocks.size(),int64_t(vram_start+image.vram_offset))!=int64_t(image.resident_blocks.size())) return false;
        const bool ok=u2_native_DecodeTextureMipChain(&image.mipmaps,image.format,image.width,image.height,
            image.mip_count,image.resident_blocks.data(),image.resident_blocks.size());
        if(!ok) return false;
        image.pixels=image.mipmaps.front();
        *out=std::move(image);return true;
    } catch(const std::bad_alloc &) { return false; }
}

extern "C" bool u2_cpp_PackageMgr_GetNativeTexturePreview(const char *package,size_t index,U2NativeTexturePreview *out) {
    if(!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request=find_request(string_id(package));
    if(!request || !request->texture_table_loaded || index>=request->texture_images.size()) return false;
    try { auto snapshot=request->texture_images[index];*out=std::move(snapshot);return true; }
    catch(const std::bad_alloc &) { return false; }
}

extern "C" bool u2_cpp_PackageMgr_GetNativeMaterialTexturePreview(const char *package,size_t mesh,size_t reference,
                                                                  U2NativeTexturePreview *out) {
    if(!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request=find_request(string_id(package));
    if(!request || !request->material_images_bound || mesh>=request->geometry_preview.size()) return false;
    const auto &refs=request->geometry_preview[mesh].material_textures;
    if(reference>=refs.size() || refs[reference].image_index<0 || size_t(refs[reference].image_index)>=request->texture_images.size()) return false;
    const auto &image=request->texture_images[size_t(refs[reference].image_index)];
    if(!u2_native_TextureImageMatchesReference(refs[reference],image)) return false;
    try { auto snapshot=image;*out=std::move(snapshot);return true; }
    catch(const std::bad_alloc &) { return false; }
}

// DoLogin 0xB6B9F2..0xB6BA49: root page/offset at PakHdr+8/+12,
// count at root+0x20 and signed (page, metadata offset) pairs at root+0x28.
// Input is raw pages, before metadata name/type normalization.
extern "C" bool u2_cpp_PackageMgr_ReadLoginTypes(const uint8_t *header, size_t header_size,
                                                const uint8_t *page0, size_t size0,
                                                const uint8_t *page1, size_t size1,
                                                std::vector<std::string> *types) {
    if (!header || header_size < 16 || !page0 || !page1 || !types) return false;
    const uint8_t *pages[] = {page0, page1};
    const size_t sizes[] = {size0, size1};
    const uint32_t root_page = read_le32(header + 8), root = read_le32(header + 12);
    if (root_page > 1 || root > 0x7FFFFFFFu || root > sizes[root_page] ||
        0x28 > sizes[root_page] - root) return false;
    const auto *data = pages[root_page] + root;
    const uint32_t count = read_le32(data + 0x20);
    if (count > 0x7FFFFFFFu || count > (sizes[root_page] - root - 0x28) / 8) return false;
    try {
        std::vector<std::string> result;
        for (size_t i = 0; i < count; ++i) {
            const auto *entry = data + 0x28 + i * 8;
            const uint32_t index = read_le32(entry), offset = read_le32(entry + 4);
            if (index > 1 || offset > 0x7FFFFFFFu || offset > sizes[index] ||
                32 > sizes[index] - offset) return false;
            uint64_t type_offset = 0;
            for (unsigned b = 0; b < 8; ++b) type_offset |= uint64_t{pages[index][offset + 8 + b]} << (b * 8);
            if (type_offset >= sizes[index]) return false;
            const auto *start = pages[index] + type_offset;
            const auto *end = static_cast<const uint8_t *>(std::memchr(start, 0, sizes[index] - type_offset));
            if (!end) return false;
            result.emplace_back(reinterpret_cast<const char *>(start), end - start);
        }
        *types = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

extern "C" const char *u2_cpp_PackageMgr_GetLoginType(const char *package, size_t index) {
    if (!package || !*package) return nullptr;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    return request && index < request->login_types.size() ? request->login_types[index].c_str() : nullptr;
}

extern "C" bool u2_cpp_PackageMgr_GetNativeGeometryPreview(const char *package, std::vector<U2NativeMeshPreview> *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request=find_request(string_id(package));
    if (!request || !request->geometry_preview_decoded) return false;
    try {
        auto copy=request->geometry_preview;
        *out=std::move(copy);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

extern "C" bool u2_cpp_PackageMgr_GetNativeForegroundSectionPreview(const char *package, U2NativeForegroundSectionPreview *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || !request->foreground_section_decoded) return false;
    try {
        auto copy = request->foreground_section;
        *out = std::move(copy);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

extern "C" bool u2_cpp_PackageMgr_GetNativeJointHierarchyPreview(const char *package, U2NativeJointHierarchyPreview *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || !request->joint_hierarchy_decoded) return false;
    try {
        auto copy = request->joint_hierarchy;
        *out = std::move(copy);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

extern "C" bool u2_cpp_PackageMgr_GetNativeAnimPreview(const char *package, const char *anim_name, U2NativeAnimClipPreview *out) {
    if (!package || !*package || !anim_name || !*anim_name || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request) return false;
    for (const auto &clip : request->anim_clips) {
        if (clip.name == anim_name) {
            try {
                auto copy = clip;
                *out = std::move(copy);
                return true;
            } catch (const std::bad_alloc &) { return false; }
        }
    }
    return false;
}

extern "C" bool u2_cpp_PackageMgr_GetFirstNativeAnimPreview(const char *package, U2NativeAnimClipPreview *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || request->anim_clips.empty()) return false;
    try {
        auto copy = request->anim_clips[0];
        *out = std::move(copy);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

extern "C" bool u2_cpp_PackageMgr_EvaluateNativeAnimAtTime(const char *package, const char *anim_name,
                                                           float time_sec, U2NativeAnimClipPreview *out) {
    if (!package || !*package || !out || !std::isfinite(time_sec)) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || request->anim_clips.empty() ||
        request->anim_clips.size() != request->anim_clip_locs.size())
        return false;
    size_t idx = request->anim_clips.size();
    if (!anim_name || !*anim_name) {
        idx = 0;
    } else {
        for (size_t i = 0; i < request->anim_clips.size(); ++i) {
            if (request->anim_clips[i].name == anim_name) { idx = i; break; }
        }
    }
    if (idx >= request->anim_clips.size()) return false;
    const auto &base_clip = request->anim_clips[idx];
    const auto [page_index, metadata] = request->anim_clip_locs[idx];
    std::vector<const uint8_t *> pages;
    std::vector<size_t> sizes;
    if (!request->first_page.empty()) {
        pages.push_back(request->first_page.data());
        sizes.push_back(request->first_page.size());
    }
    if (!request->second_page.empty()) {
        pages.push_back(request->second_page.data());
        sizes.push_back(request->second_page.size());
    }
    for (const auto &ep : request->extra_pages) {
        pages.push_back(ep.data());
        sizes.push_back(ep.size());
    }
    if (page_index >= pages.size() || base_clip.frame_count == 0 || base_clip.fps <= 0.0f) return false;
    double frame_d = std::fmod(double(time_sec) * double(base_clip.fps), double(base_clip.frame_count));
    if (frame_d < 0.0) frame_d += double(base_clip.frame_count);
    const uint32_t frame_idx = uint32_t(frame_d) % base_clip.frame_count;
    const float frac = float(frame_d - std::floor(frame_d));
    return u2_native_ReadAnimFrameMulti(out, pages.data(), sizes.data(), pages.size(),
                                        page_index, metadata, frame_idx, frac);
}

extern "C" bool u2_cpp_PackageMgr_GetNativeLevelOffset(const char *package, U2NativeLevelOffset *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || !request->level_offset.decoded) return false;
    *out = request->level_offset;
    return true;
}

extern "C" bool u2_cpp_PackageMgr_GetLightTable(const char *package, U2NativeLightTable *out) {
    if(!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request=find_request(string_id(package));
    if(!request || !request->light_table.decoded) return false;
    try {
        auto result=request->light_table;
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

extern "C" const U2NativeEffectTable *u2_cpp_PackageMgr_GetEffectTable(const char *package_name) {
    if (!package_name || !*package_name) return nullptr;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package_name));
    return request && request->effect_table.decoded ? &request->effect_table : nullptr;
}

extern "C" bool u2_cpp_PackageMgr_GetNativeCamera(const char *package, size_t index,
                                                 U2NativeCameraDefinition *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || !request->cameras_decoded || index >= request->cameras.size()) return false;
    try {
        auto camera = request->cameras[index];
        *out = std::move(camera);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

// LoadingPages 0xB69FB0..0xB6A026: uint16 count at +0x12,
// 16-byte descriptors at +0x14, metadata offset at descriptor+8.
// Metadata's first two uint64 values are page-relative name/type strings.
// Parse before the original's separate metadata-pointer normalization stage.
extern "C" bool u2_cpp_PackageMgr_ReadResourceTypes(const uint8_t *page, size_t size,
                                                   std::vector<std::string> *types) {
    if (!page || !types || size < 0x14) return false;
    const uint32_t count = uint32_t{page[0x12]} | (uint32_t{page[0x13]} << 8);
    if (count > (size - 0x14) / 16) return false;
    try {
        std::vector<std::string> result;
        for (size_t i = 0; i < count; ++i) {
            const uint32_t metadata = read_le32(page + 0x14 + i * 16 + 8);
            if (metadata > 0x7FFFFFFFu || metadata > size || 32 > size - metadata) return false;
            std::string type;
            for (size_t field = 0; field < 2; ++field) {
                uint64_t offset = 0;
                for (unsigned b = 0; b < 8; ++b) offset |= uint64_t{page[metadata + field * 8 + b]} << (b * 8);
                if (offset >= size) return false;
                const auto *end = static_cast<const uint8_t *>(std::memchr(page + offset, 0, size - offset));
                if (!end) return false;
                if (field == 1) type.assign(reinterpret_cast<const char *>(page + offset), end - (page + offset));
            }
            result.push_back(std::move(type));
        }
        *types = std::move(result);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

extern "C" size_t u2_cpp_PackageMgr_CountResourceType(const char *package, const char *type) {
    if (!package || !*package || !type) return 0;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request) return 0;
    return static_cast<size_t>(std::count(request->resource_types.begin(), request->resource_types.end(), type));
}

extern "C" bool u2_cpp_PackageMgr_RelocatePages(const uint8_t *header, size_t header_size,
                                               uint8_t *page0, size_t size0, uint8_t *page1, size_t size1,
                                               bool *relocated) {
    if (!relocated || *relocated || !page0 || !page1) return false;
    uint32_t local = 0, pending = 0;
    if (!u2_cpp_PackageMgr_AuditFixups(header, header_size, page0, size0, &local, &pending)) return false;
    // Prepare every write first. No mutation is allowed until the entire plan
    // is valid. Vectors owning page0/page1 must not resize after this call.
    struct Write { uint32_t destination; uint32_t slot; uint64_t value; };
    try {
        std::vector<Write> writes;
        const uint32_t table = read_le32(header + 0x1C);
        uint8_t *pages[] = {page0, page1};
        const size_t sizes[] = {size0, size1};
        for (size_t group = 0; group < 8; ++group) {
            const auto *desc = header + table + group * 12;
            const uint32_t offset = read_le32(desc + 4), count = read_le32(desc + 8);
            for (size_t i = 0; i < count; ++i) {
                const auto *record = header + offset + i * 8;
                const uint32_t destination = read_le32(record) & 0x7FFF;
                const uint32_t slot = read_le32(record + 4);
                if (slot > 0x7FFFFFFFu || slot % 8 || slot > sizes[destination] ||
                    8 > sizes[destination] - slot) return false;
                uint64_t target = 0;
                for (unsigned b = 0; b < 8; ++b) target |= uint64_t{pages[destination][slot + b]} << (b * 8);
                const uint64_t base = reinterpret_cast<uintptr_t>(page0);
                if (target >= size0 || target > UINT64_MAX - base) return false;
                writes.push_back({destination, slot, base + target});
            }
        }
        std::sort(writes.begin(), writes.end(), [](const Write &a, const Write &b) {
            return a.destination < b.destination || (a.destination == b.destination && a.slot < b.slot);
        });
        for (size_t i = 1; i < writes.size(); ++i) {
            if (writes[i].destination == writes[i-1].destination && writes[i].slot == writes[i-1].slot) return false;
        }
        for (const auto &write : writes) {
            std::memcpy(pages[write.destination] + write.slot, &write.value, sizeof(write.value));
        }
        *relocated = true;
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

// Read-only preflight of the eight groups consumed by FixUpPakPointers
// (0xB6E800). Only destination/base page 0 is available in this milestone.
extern "C" bool u2_cpp_PackageMgr_AuditFixups(const uint8_t *header, size_t header_size,
                                             const uint8_t *page, size_t page_size,
                                             uint32_t *local, uint32_t *pending) {
    if (!local || !pending) return false;
    *local = *pending = 0;
    if (!header || header_size < 0x20 || !page || read_le32(header + 0x18) != 8) return false;
    const uint32_t table = read_le32(header + 0x1C);
    if (table > 0x7FFFFFFFu || table > header_size || 96 > header_size - table) return false;
    uint64_t local_count = 0, pending_count = 0;
    for (size_t group = 0; group < 8; ++group) {
        const auto *desc = header + table + group * 12;
        const uint32_t count = read_le32(desc + 8);
        if (count > 0x7FFFFFFFu) return false;
        if (!count) continue;
        // Nonzero source-page groups need additional loaded pages.
        if (read_le32(desc) != 0) return false;
        const uint32_t offset = read_le32(desc + 4);
        if (offset > 0x7FFFFFFFu || offset > header_size || count > (header_size - offset) / 8) return false;
        for (size_t i = 0; i < count; ++i) {
            const auto *record = header + offset + i * 8;
            const uint32_t indices = read_le32(record);
            const uint32_t destination = indices & 0x7FFF;
            if ((indices & 0x8000) || (indices >> 16) != 0 || destination > 1) return false;
            if (destination == 1) { ++pending_count; continue; }
            const uint32_t slot = read_le32(record + 4);
            if (slot > 0x7FFFFFFFu || slot % 8 || slot > page_size || 8 > page_size - slot) return false;
            uint64_t target = 0;
            for (unsigned byte = 0; byte < 8; ++byte) target |= uint64_t{page[slot + byte]} << (byte * 8);
            if (target >= page_size) return false;
            ++local_count;
        }
    }
    if (local_count > UINT32_MAX || pending_count > UINT32_MAX) return false;
    *local = static_cast<uint32_t>(local_count);
    *pending = static_cast<uint32_t>(pending_count);
    return true;
}

extern "C" bool u2_cpp_PackageMgr_CheckPage(const uint8_t *entry, size_t entry_size,
                                            uint64_t file_size, const uint8_t *page, size_t page_size) {
    if (!entry || entry_size < 12 || !page || page_size < 16) return false;
    const uint32_t offset = read_le32(entry);
    const uint32_t size = read_le32(entry + 4);
    return (read_le32(entry + 8) & 0xFFu) == 0 && offset <= file_size &&
           size <= file_size - offset && page_size == size &&
           read_le32(page + 0x0C) == size;
}

// Proven by 0x00B6DE33..0x00B6DE7C: count at +0x10, signed
// table offset at +0x14, and a 12-byte entry stride. Other fields are unknown.
extern "C" bool u2_cpp_PackageMgr_InspectHeader(const uint8_t *prefix, size_t prefix_size,
                                               uint64_t file_size, uint32_t *page_count,
                                               uint32_t *page_table_offset) {
    if (!page_count || !page_table_offset) return false;
    *page_count = 0;
    *page_table_offset = 0;
    if (!prefix || prefix_size < 0x18 || file_size < prefix_size) return false;
    auto read_le32 = [](const uint8_t *p) {
        return uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
               (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
    };
    const uint32_t count = read_le32(prefix + 0x10);
    const uint32_t offset = read_le32(prefix + 0x14);
    if (offset > 0x7FFFFFFFu || offset < 0x18 || offset > file_size ||
        uint64_t{count} > (file_size - offset) / 12) return false;
    *page_count = count;
    *page_table_offset = offset;
    return true;
}

extern "C" bool ABI u2_cpp_PackageMgr_RequestPackage(void *mgr, const char *name) {
    (void)mgr;
    if (!name || !*name) return false;

    std::lock_guard lock(s_request_mutex);
    const uint32_t id = string_id(name);
    if (auto *existing = find_request(id)) {
        return existing->state != U2NativePackageState::Missing;
    }
    if (s_request_count >= s_requests.size()) {
        std::fprintf(stderr, "[U2 Native PackageMgr] request registry full (%zu entries)\n", s_requests.size());
        return false;
    }

    auto &request = s_requests[s_request_count++];
    request.name = name;
    request.string_id = id;
    const bool resolved = resolve_package_file(request);
    refresh_view(request);

    std::printf("[U2 Native PackageMgr] '%s' id=0x%08X state=%s path='%s' size=%llu\n",
                request.name.c_str(), request.string_id,
                resolved ? "resolved" : "missing", request.guest_path.c_str(),
                static_cast<unsigned long long>(request.file_size));
    std::fflush(stdout);
    return resolved;
}

extern "C" const U2NativePackageInfo *u2_cpp_PackageMgr_FindNativeRequest(const char *name) {
    if (!name || !*name) return nullptr;
    std::lock_guard lock(s_request_mutex);
    auto *request = find_request(string_id(name));
    return request ? &request->view : nullptr;
}

extern "C" bool u2_cpp_PackageMgr_GetLoginStatus(const char *package_name, U2NativePackageLoginStatus *out) {
    if (!package_name || !*package_name || !out) return false;
    *out = U2NativePackageLoginStatus{};
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package_name));
    if (!request) return false;
    out->package_name = request->name;
    out->total_entries = static_cast<uint32_t>(request->login_types.size());
    out->entries.reserve(request->login_types.size());
    uint32_t logged = 0;
    for (size_t i = 0; i < request->login_types.size(); ++i) {
        U2NativeLoginResourceEntry ent;
        ent.type_name = request->login_types[i];
        ent.logged_in = (i < request->login_states.size() && request->login_states[i] != 0);
        if (ent.logged_in) ++logged;
        if (ent.type_name == "GEOMETRY_1") ent.resource_count = static_cast<uint32_t>(request->geometry_preview.size());
        else if (ent.type_name == "TEXTURE_TABLE") ent.resource_count = static_cast<uint32_t>(request->texture_images.size());
        else if (ent.type_name == "CAMERA_TABLE_1") ent.resource_count = static_cast<uint32_t>(request->cameras.size());
        else if (ent.type_name == "LIGHT_TABLE_1") ent.resource_count = static_cast<uint32_t>(request->light_table.probes.size());
        else if (ent.type_name == "ANIM") ent.resource_count = static_cast<uint32_t>(request->anim_clips.size());
        else if (ent.logged_in) ent.resource_count = 1;
        out->entries.push_back(std::move(ent));
    }
    out->logged_entries = logged;
    return true;
}

extern "C" bool u2_cpp_PackageMgr_GetHavokBackgroundCollision(const char *package,
                                                            U2NativeHavokBackgroundCollision *out) {
    if (!package || !*package || !out) return false;
    std::lock_guard lock(s_request_mutex);
    const auto *request = find_request(string_id(package));
    if (!request || !request->havok_bg.decoded) return false;
    *out = request->havok_bg;
    return true;
}

extern "C" size_t u2_cpp_PackageMgr_GetNativeRequestCount(void) {
    std::lock_guard lock(s_request_mutex);
    return s_request_count;
}

extern "C" void u2_cpp_PackageMgr_ResetNativeRequestsForTests(void) {
    std::lock_guard lock(s_request_mutex);
    for (auto &request : s_requests) request = {};
    s_request_count = 0;
}

extern "C" bool u2_cpp_PackageMgr_LoadNativeMenuShotFramePreview(U2NativeTexturePixels *out) {
    static const char *const cooked[]={
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/shot-frame.tga/D888E21A379FA913.ndb",
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/shot-frame-alpha.tga/7D1C7C25EC6DDD28.ndb"};
    U2NativeTexturePixels image;
    if(!out || !load_menu_pak_texture_pair(cooked,1024,512,&image)) return false;
    u2_native_FlipTexturePreviewRows(image);*out=std::move(image);return true;
}
extern "C" bool u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview(uint32_t index,U2NativeTexturePixels *out) {
    static const char *const cooked[]={
        "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/menu/shot-chapters.tga/862C5C52AB84CBDC.ndb", ""};
    return index<32 && load_menu_pak_texture_pair(cooked,2048,8192,out,int(index));
}
