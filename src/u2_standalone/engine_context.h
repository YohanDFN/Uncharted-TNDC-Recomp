// Uncharted 2: Among Thieves — Standalone Native C++ Engine Context
// Replaces PS4 ELF guest code execution with 100% native C++23 host execution.
// ADR-006: Dual-Executable Architecture.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstddef>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>
#include <iostream>
#include <fstream>
#include <windows.h>
#include <SDL3/SDL.h>
#include "../src/runtime.h"
#include "../src/u2_engine/u2_engine.h"
#include "../src/u2_engine/job_system.h"
#include "png_loader.h"
#include "boot_screen.h"
#include "temple_preview.h"
#include "title_preview.h"
#include "vulkan_sdl_presenter.h"
#include "ndlib/script/dc_script_loader.h"
#include "ndlib/script/dc_symbol_registry.h"
#include "ndlib/script/dc_task_graph.h"
#include "ndlib/video/bsf_decoder.h"
#include "ndlib/audio/xvag_stream.h"

namespace u2::standalone {

inline void native_log(const std::string &msg) {
    std::printf("%s", msg.c_str());
    std::fflush(stdout);
    FILE *log_f = std::fopen("user/native_run.log", "a");
    if (log_f) {
        std::fputs(msg.c_str(), log_f);
        std::fflush(log_f);
        std::fclose(log_f);
    }
}

constexpr size_t kEngineDataBufferSize = 24 * 1024 * 1024; // 24 MiB data & rodata buffer

class EngineContext {
public:
    EngineContext() = default;
    ~EngineContext() {
        shutdown();
    }

    bool initialize(const std::string &game_dir, const std::string &elf_override_path = "", bool headless = false, int display_index = -1, const u2::engine::JobSystemConfig &job_cfg = {}) {
        native_log("============================================================\n");
        native_log("[U2 Native] Uncharted 2: Among Thieves — Native C++23 Recomp\n");
        native_log("[U2 Native] Starting Standalone Engine (Zero PS4 Code Execution)\n");
        native_log("============================================================\n");

        // 0. Configure game filesystem mounts (/app0 -> game_dir)
        if (!game_dir.empty()) {
            runtime_file_configure(game_dir.c_str(), "user");
        }

        // 1. Allocate non-executable guest data buffer (PAGE_READWRITE only)
        if (!allocate_memory_buffer()) {
            native_log("[U2 Native] FATAL: Failed to allocate 24 MiB non-executable data buffer.\n");
            return false;
        }

        // 2. Load .rodata & static tables from ELF into memory
        std::string elf_path = elf_override_path;
        if (elf_path.empty()) {
            elf_path = "out/big2/eboot.elf";
            std::ifstream test_f(elf_path, std::ios::binary);
            if (!test_f.is_open() && !game_dir.empty()) {
                elf_path = game_dir + "/big2-ps4_Shipping.elf";
            }
        }
        load_elf_data(elf_path);

        // 2b. Install native detours into the data buffer for trampoline calling
        runtime_u2_install_detours(m_data_buffer, kEngineDataBufferSize);

        // 3. Initialize Memory Subsystem (C++23 AllocStack depth 46)
        m_alloc_stack = u2_cpp_AllocateAllocStack();
        if (!m_alloc_stack) {
            native_log("[U2 Native] FATAL: Failed to initialize AllocStack.\n");
            return false;
        }
        native_log("[U2 Native] Memory Subsystem initialized (AllocStack depth 46, thread-local active)\n");

        // 3b. Initialize Configurable JobSystem (PS4 6+2 baseline by default, scalable on PC)
        u2::engine::JobSystemConfig resolved_job_req = job_cfg;
        resolved_job_req.enable_alloc_stack = true;
        if (m_job_system.init(resolved_job_req)) {
            const auto &jc = m_job_system.resolved_config();
            native_log(std::string("[U2 Native JobSystem] profile=") + u2::engine::u2_native_CpuProfileName(jc.profile) +
                       " workers=" + std::to_string(jc.general_workers) +
                       " (hw=" + std::to_string(jc.hardware_threads) +
                       ") io_workers=" + std::to_string(jc.io_workers) +
                       " max_workers=" + std::to_string(jc.max_workers) + "\n");
        }

        // 4. Initialize Platform Window & Vulkan/Direct3D Renderer
        initialize_graphics(1920, 1080, "Uncharted 2: Among Thieves (Native C++ Recomp)", headless, display_index);

        // 4b. App::Init alignment: AudioFile singleton + async SaveWorker + SDL3 Audio stream
        u2_cpp_AudioFile_Initialize(u2::engine::elf_ptr<void>(0x01111FD0));
        m_job_system.submit(u2::engine::JobLane::IoStreaming, u2::engine::JobPriority::Normal, "saveworker-init",
            [this]() {
                U2NativeSavedataStatus st{};
                const bool ok = u2_native_DetectSavedataStatus(&st);
                m_job_system.enqueue_main_thread([ok, st]() {
                    if (ok) {
                        native_log("[U2 Native SaveWorker] ready profile=" + std::to_string(int(st.has_profile)) +
                                   " campaign=" + std::to_string(int(st.has_campaign_save)) + "\n");
                    }
                });
            });
        if (!headless && m_window) {
            const char *mute_env = std::getenv("BB_NATIVE_MUTE");
            m_audio_disabled = (mute_env && std::strcmp(mute_env, "1") == 0);
        } else {
            m_audio_disabled = true;
        }

        // 5. Load and Display Splash Screen (sce_sys/pic1.png)
        std::string splash_path;
        if (!game_dir.empty()) {
            splash_path = game_dir + "/sce_sys/pic1.png";
        }
        if (splash_path.empty() || !std::ifstream(splash_path, std::ios::binary).is_open()) {
            splash_path = "sce_sys/pic1.png";
        }
        load_splash_screen(splash_path);

        // 6. Initialize and Step Boot State Machine (UCCApp State 1 -> State 7 Menu)
        native_log("[U2 Native] Initializing Boot State Machine & Subsystems...\n");
        *reinterpret_cast<int32_t *>(m_ucc_app_state) = 1;
        while (*reinterpret_cast<int32_t *>(m_ucc_app_state) < 7) {
            int32_t old_state = *reinterpret_cast<int32_t *>(m_ucc_app_state);
            u2_cpp_UCCApp_StateMachineUpdate(m_ucc_app_state, 0.016f);
            int32_t new_state = *reinterpret_cast<int32_t *>(m_ucc_app_state);
            native_log("[U2 Native] Boot State Transition: State " + std::to_string(old_state)
                       + " -> State " + std::to_string(new_state) + "\n");
        }
        // Step State 7 once to configure Main Menu camera & environment
        u2_cpp_UCCApp_StateMachineUpdate(m_ucc_app_state, 0.016f);
        const size_t dc_scripts = u2_native_LoadDefaultDcScriptPacks(&m_dc_script_packs);
        native_log("[U2 Native Script] Loaded " + std::to_string(m_dc_script_packs.size())
                   + " DC00 packs (" + std::to_string(dc_scripts) + " ScriptCode entries, "
                   + std::to_string(u2_native_GetDcSymbolCount()) + " native C symbols)\n");

        // 7. Load data-driven GameTaskGraph (tasks.bin) and walk boot sequence to main-menu
        {
            U2NativeTaskGraph task_graph;
            if (u2_native_LoadTaskGraph("/app0/u2data/build/main/dc1/ps4/tasks.bin", &task_graph) &&
                m_task_session.init(std::move(task_graph))) {
                std::string boot_trace = m_task_session.current().root_name + "/" + m_task_session.current().subnode_name;
                for (int hops = 0; hops < 8 && m_task_session.current().kind == U2NativeTaskKind::Intro; ++hops) {
                    if (!m_task_session.advance()) break;
                    boot_trace += " -> " + m_task_session.current().root_name + "/" + m_task_session.current().subnode_name;
                }
                native_log("[U2 Native TaskGraph] loaded " + std::to_string(m_task_session.graph().roots.size())
                           + " roots, " + std::to_string(m_task_session.graph().chapters.size())
                           + " chapters, " + std::to_string(m_task_session.graph().movies.size())
                           + " movies; boot: " + boot_trace + "\n");
            }
            if (m_renderer && m_loading_screen.load(m_renderer)) {
                native_log("[U2 Native Boot] Loaded bin.psarc boot1/coin.dds ("
                           + std::to_string(m_loading_screen.frame_count()) + " frames)\n");
            }
        }

        native_log("[U2 Native] Boot sequence complete! Reached State 7 (MAIN MENU ACTIVE).\n");

        m_initialized = true;
        return true;
    }

    void run_loop(int timeout_seconds = 0) {
        const char *level_env = std::getenv("BB_NATIVE_LEVEL");
        const char *capture_env = std::getenv("BB_NATIVE_CAPTURE");
        const char *capture_page_env = std::getenv("BB_NATIVE_CAPTURE_PAGE");
        const char *skip_intro_env = std::getenv("BB_NATIVE_SKIP_INTRO");
        const bool automated_run = (timeout_seconds > 0) ||
            (capture_env && *capture_env) ||
            (capture_page_env && *capture_page_env) ||
            (level_env && *level_env) ||
            (skip_intro_env && std::strcmp(skip_intro_env, "1") == 0);
        const char *scene_pkg = (level_env && *level_env) ? level_env : "menu-temple";
        std::string active_level = scene_pkg;
        m_active_level_name = active_level;
        const bool is_menu_temple = std::strcmp(scene_pkg, "menu-temple") == 0;
        const bool async_boot_menu = (!automated_run && is_menu_temple && m_window && m_renderer);
        if (async_boot_menu) {
            SDL_SetRenderLogicalPresentation(m_renderer, 1920, 1080, SDL_LOGICAL_PRESENTATION_LETTERBOX);
            m_async_level_loading = true;
            m_async_target_level = scene_pkg;
            native_log("[U2 Native Boot] Async loading menu-temple behind intro/loading screen...\n");
            m_job_system.submit(u2::engine::JobLane::IoStreaming, u2::engine::JobPriority::High, "async-boot-menu",
                [this]() {
                    auto prep = std::make_shared<TemplePreview::PreparedLevel>();
                    const bool ok = TemplePreview::prepare_level("menu-temple", prep.get());
                    m_job_system.enqueue_main_thread([this, prep, ok]() {
                        if (ok) {
                            m_pending_boot_menu = prep;
                        } else {
                            m_async_level_loading = false;
                            m_async_target_level.clear();
                            native_log("[U2 Native Boot] Async menu-temple load failed.\n");
                        }
                    });
                });
            // Play real SCE + Naughty Dog intro video from main-menu/ndi while menu-temple loads in background.
            if (m_task_session.is_ready()) {
                U2NativeTaskSession intro_probe = m_task_session;
                if (intro_probe.jump_to_task("main-menu", "ndi")) {
                    const std::string intro_bsf = intro_probe.resolve_movie_virtual_path();
                    const std::string intro_xvag = intro_probe.resolve_movie_audio_virtual_path();
                    if (!intro_bsf.empty()) {
                        start_movie(intro_bsf, intro_xvag.empty() ? nullptr : intro_xvag.c_str());
                    }
                }
            }
        } else if (m_temple_preview.load(m_renderer, scene_pkg)) {
            native_log(std::string("[U2 Native] Previewing real ") + scene_pkg + " opaque surfaces with depth from the start camera.\n");
            if (m_renderer) SDL_SetRenderLogicalPresentation(m_renderer,1920,1080,SDL_LOGICAL_PRESENTATION_LETTERBOX);
            if (!is_menu_temple) {
                m_title_visible = false;
            } else {
                if(!m_title_preview.load(m_renderer)) native_log("[U2 Native Title] original logo unavailable; keeping geometry preview.\n");
            }
            const char *capture_page=std::getenv("BB_NATIVE_CAPTURE_PAGE");
            if(capture_page && m_title_preview.ready()) {
                const std::string_view preset(capture_page);
                if(preset=="PROFILE") {
                    m_title_preview.press_select();
                    const auto *page=m_title_preview.current_page();
                    native_log(std::string("[native-title] capture preset page=")+(page ? page->name : "none")+"\n");
                } else if(preset=="OPTIONS" || preset=="CONTROLS") {
                    m_title_preview.press_select();
                    m_title_preview.state_machine().transition_to_page(0xB793B4B2u,false);
                    if(preset=="CONTROLS") m_title_preview.state_machine().transition_to_page(0x5C717AADu,false);
                    m_title_preview.state_machine().snap_animations();
                    m_title_preview.move_cursor(1);m_title_preview.move_cursor(-1);
                    const auto *page=m_title_preview.current_page();
                    native_log(std::string("[native-title] capture preset page=")+(page ? page->name : "none")+"\n");
                } else if(preset=="PLAY") {
                    m_title_preview.press_select();
                    const auto res = m_title_preview.press_select();
                    if(!res.target_level.empty() && m_temple_preview.load(m_renderer, res.target_level.c_str())) {
                        active_level = res.target_level;
                        m_active_level_name = active_level;
                        m_title_visible = false;
                        m_capture_attempted = false;
                        start_music_for_level(active_level);
                        native_log("[native-title] level-transition -> package=" + res.target_level + " status=loaded\n");
                    } else {
                        native_log("[native-title] level-transition -> package=" + res.target_level + " status=failed\n");
                    }
                } else if(preset=="ROOT" || preset=="PAGE_ROOT_MAIN") m_title_preview.reset_to_root();
            }
        } else {
            native_log("[U2 Native] Temple position preview unavailable; see resource diagnostics.\n");
        }
        if (!m_window || !m_renderer) {
            native_log("[U2 Native] Headless loop running...\n");
            if (timeout_seconds > 0) {
                SDL_Delay(timeout_seconds * 1000);
            }
            return;
        }

        native_log(m_temple_preview.ready()
            ? "[U2 Native] Native loop active: temple geometry preview.\n"
            : "[U2 Native] Native loop active: prototype menu.\n");
        m_run_start_ticks = SDL_GetTicks();
        const uint64_t start_ticks = m_run_start_ticks;
        uint64_t prev_ticks = start_ticks;
        int last_remaining = -1;
        bool running = true;
        std::unique_ptr<U2NativeDcMuseumTaskScene> museum_scene;
        bool museum_wait_active = false;
        uint64_t replay_elapsed_ms = 0;
        const char *dc_replay_env = std::getenv("BB_NATIVE_DC_REPLAY");
        const bool museum_wait_requested = dc_replay_env && std::string_view(dc_replay_env) == "museum-wait";
        auto init_museum_scene_if_needed = [&]() {
            museum_scene.reset();
            museum_wait_active = false;
            replay_elapsed_ms = 0;
            if (!m_temple_preview.ready() || active_level != "museum-courtyard-1") {
                if (museum_wait_requested && active_level == "menu-temple") {
                    native_log("[U2 Native DC Replay] museum-wait waiting for museum-courtyard-1 level load\n");
                }
                return;
            }
            auto scene = std::make_unique<U2NativeDcMuseumTaskScene>();
            if (!u2_native_InitDcMuseumTaskSceneFromStart(*scene,
                    "/app0/u2data/build/main/dc1/ps4/tasks.bin",
                    "/app0/u2data/build/main/dc1/ps4/ss-museum.bin")) {
                native_log("[U2 Native DC Museum] failed to initialize tasks.bin/ss-museum.bin scene\n");
                return;
            }
            scene->spawned_zones.push_back(0x9eb59025); // museum-courtyard-1 .pak loaded in viewer
            if (m_temple_preview.spawned_player()) scene->spawned_objects.push_back(0xcde4b742);
            if (m_temple_preview.spawned_flynn()) scene->spawned_objects.push_back(0xc85d3d2f);
            uint64_t gate_res = 0;
            u2_native_StepDcMuseumInitialGate(*scene, gate_res);
            native_log("[U2 Native DC Museum] initialized state=0x" +
                       ([&]() {
                           char buf[16]{};
                           std::snprintf(buf, sizeof(buf), "%x", scene->state_id);
                           return std::string(buf);
                       })() +
                       " zone=0x9eb59025 player=" + std::to_string(m_temple_preview.spawned_player() ? 1 : 0) +
                       " flynn=" + std::to_string(m_temple_preview.spawned_flynn() ? 1 : 0) +
                       " prereqs=" + std::to_string(scene->prerequisite_states.size()) + "\n");
            if (museum_wait_requested) {
                if (scene->state_id == 0x3ed2be7a &&
                    u2_native_RunDcMuseumTaskTrigger(*scene,
                        "/app0/u2data/build/main/dc1/ps4/ss-museum.bin", 0x4d2bf414, gate_res, 0) ==
                        U2NativeDcRunStatus::Suspended) {
                    museum_wait_active = true;
                    native_log("[U2 Native DC Replay] museum 0x167d4e25 -> 0x3ed2be7a -> waiting/main suspended at tick=0\n");
                } else {
                    native_log("[U2 Native DC Replay] museum full-chain trigger did not suspend\n");
                }
            }
            museum_scene = std::move(scene);
        };
        auto request_level_async = [&](const std::string &target_pkg, bool show_title_after) {
            if (target_pkg.empty()) return;
            if (m_async_level_loading) {
                native_log("[native-title] async-level-load busy (pending=" + m_async_target_level + ")\n");
                return;
            }
            m_async_level_loading = true;
            m_async_target_level = target_pkg;
            native_log("[native-title] level-transition -> package=" + target_pkg + " status=loading (async-io)\n");
            m_job_system.submit(u2::engine::JobLane::IoStreaming, u2::engine::JobPriority::High, "async-level-load",
                [this, target_pkg, show_title_after, &active_level, &running, &init_museum_scene_if_needed]() {
                    auto prep = std::make_shared<TemplePreview::PreparedLevel>();
                    const bool ok = TemplePreview::prepare_level(target_pkg.c_str(), prep.get());
                    m_job_system.enqueue_main_thread([this, target_pkg, show_title_after, prep, ok,
                                                      &active_level, &running, &init_museum_scene_if_needed]() {
                        m_async_level_loading = false;
                        m_async_target_level.clear();
                        if (!running) return;
                        if (ok && m_temple_preview.commit_prepared_level(m_renderer, std::move(*prep))) {
                            active_level = target_pkg;
                            m_active_level_name = active_level;
                            if (show_title_after && (m_title_preview.ready() || m_title_preview.load(m_renderer))) {
                                m_title_preview.reset_to_root();
                                m_title_visible = true;
                            } else {
                                m_title_visible = show_title_after;
                            }
                            m_capture_attempted = false;
                            init_museum_scene_if_needed();
                            start_music_for_level(active_level);
                            if (active_level != "menu-temple") m_temple_preview.set_free_camera(true);
                            native_log("[native-title] level-transition -> package=" + target_pkg + " status=loaded (async-io)\n");
                        } else {
                            native_log("[native-title] level-transition -> package=" + target_pkg + " status=failed (async-io)\n");
                        }
                    });
                });
        };
        init_museum_scene_if_needed();
        if (!m_video_playing && !m_async_level_loading) {
            start_music_for_level(active_level);
        }
        if (const char *movie_env = std::getenv("BB_NATIVE_MOVIE")) {
            if (*movie_env) start_movie(movie_env);
        }
        SDL_Event ev;

        auto sync_menu_host_mode = [&]() {
            const int32_t desired_mode = m_async_level_loading ? 3
                : (m_title_visible ? (m_title_preview.is_pause_menu() ? 2 : 1) : 0);
            if (u2_cpp_MenuHost_GetMode(nullptr) != desired_mode) {
                u2_cpp_MenuHost_SetMode(nullptr, desired_mode, 0);
            }
        };

        while (running) {
            sync_menu_host_mode();
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_EVENT_QUIT ||
                    (ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                     ev.window.windowID == SDL_GetWindowID(m_window))) {
                    running = false;
                    break;
                }
                if (m_temple_preview.ready()) {
                    if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && ev.key.key == SDLK_M) {
                        toggle_audio_mute();
                        continue;
                    }
                    if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && ev.key.key == SDLK_F4) {
                        if (m_video_playing) stop_movie();
                        else start_movie("intro-cliffhanger.bsf");
                        continue;
                    }
                    if (m_video_playing) {
                        if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat &&
                            (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_SPACE || ev.key.key == SDLK_RETURN)) {
                            stop_movie();
                        }
                        continue;
                    }
                    if(ev.type==SDL_EVENT_KEY_DOWN && ev.key.key==SDLK_F1 && !ev.key.repeat && m_title_preview.ready()) {
                        m_title_visible=!m_title_visible;
                        native_log(std::string("[native-title] visibility=")+(m_title_visible ? "visible\n" : "hidden\n"));
                        continue;
                    }
                    if(ev.type==SDL_EVENT_KEY_DOWN && !ev.key.repeat && active_level!="menu-temple" &&
                       (ev.key.key==SDLK_F3 || (!m_title_visible && ev.key.key==SDLK_BACKSPACE))) {
                        request_level_async("menu-temple", true);
                        continue;
                    }
                    if(ev.type==SDL_EVENT_GAMEPAD_ADDED) {
                        open_gamepad(ev.gdevice.which);
                        continue;
                    } else if(ev.type==SDL_EVENT_GAMEPAD_REMOVED) {
                        close_gamepad(ev.gdevice.which);
                        continue;
                    }
                    if(m_title_visible && m_title_preview.ready()) {
                        auto handle_menu_transition=[&](const char *action, const U2NativeMenuTransitionResult &res) {
                            const auto *page=m_title_preview.current_page();
                            std::string line=std::string("[native-title] ")+action+" -> page="+(page ? page->name : "none")+
                                " depth="+std::to_string(m_title_preview.stack_depth());
                            if(!res.status_note.empty()) line+=" note=\""+res.status_note+"\"";
                            native_log(line+"\n");
                            if(res.action == U2NativeMenuActionKind::PauseRestartCheckpoint) {
                                m_title_visible = false;
                                request_level_async(active_level, false);
                            } else if(res.action == U2NativeMenuActionKind::PauseQuitToMenu) {
                                request_level_async("menu-temple", true);
                            } else if(!res.target_level.empty()) {
                                request_level_async(res.target_level, false);
                            }
                        };
                        if(ev.type==SDL_EVENT_KEY_DOWN) {
                            const auto key=ev.key.key;
                            if(key==SDLK_UP || key==SDLK_W || key==SDLK_DOWN || key==SDLK_S) {
                                if(m_title_preview.move_cursor(key==SDLK_UP || key==SDLK_W ? -1 : 1))
                                    native_log("[native-title] cursor="+std::to_string(m_title_preview.current_cursor())+"\n");
                            } else if(key==SDLK_LEFT || key==SDLK_A || key==SDLK_RIGHT || key==SDLK_D) {
                                if(m_title_preview.adjust_control(key==SDLK_LEFT || key==SDLK_A ? -1 : 1))
                                    native_log("[native-title] adjust cursor="+std::to_string(m_title_preview.current_cursor())+"\n");
                            } else if(!ev.key.repeat && (key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_SPACE)) {
                                handle_menu_transition("select", m_title_preview.press_select());
                            } else if(!ev.key.repeat && (key==SDLK_BACKSPACE || (key==SDLK_ESCAPE && m_title_preview.stack_depth()>1))) {
                                handle_menu_transition("back", m_title_preview.press_back());
                            } else if(!ev.key.repeat && key==SDLK_ESCAPE && m_title_preview.is_pause_menu()) {
                                m_title_visible=false;
                                native_log("[native-title] visibility=hidden (resume from pause)\n");
                            } else if(key==SDLK_ESCAPE) running=false;
                        } else if(ev.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                            const auto btn=ev.gbutton.button;
                            if(btn==SDL_GAMEPAD_BUTTON_DPAD_UP || btn==SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
                                if(m_title_preview.move_cursor(btn==SDL_GAMEPAD_BUTTON_DPAD_UP ? -1 : 1))
                                    native_log("[native-title] gamepad cursor="+std::to_string(m_title_preview.current_cursor())+"\n");
                            } else if(btn==SDL_GAMEPAD_BUTTON_DPAD_LEFT || btn==SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
                                if(m_title_preview.adjust_control(btn==SDL_GAMEPAD_BUTTON_DPAD_LEFT ? -1 : 1))
                                    native_log("[native-title] gamepad adjust cursor="+std::to_string(m_title_preview.current_cursor())+"\n");
                            } else if(btn==SDL_GAMEPAD_BUTTON_SOUTH) {
                                handle_menu_transition("gamepad-select", m_title_preview.press_select());
                            } else if(btn==SDL_GAMEPAD_BUTTON_EAST && m_title_preview.stack_depth()>1) {
                                handle_menu_transition("gamepad-back", m_title_preview.press_back());
                            } else if(btn==SDL_GAMEPAD_BUTTON_START && m_title_preview.is_pause_menu()) {
                                m_title_visible=false;
                                native_log("[native-title] visibility=hidden (gamepad resume from pause)\n");
                            }
                        } else if(ev.type==SDL_EVENT_GAMEPAD_AXIS_MOTION) {
                            constexpr Sint16 kStickDeadzone = 16000;
                            auto quantize=[&](Sint16 v) -> int {
                                return v > kStickDeadzone ? 1 : (v < -kStickDeadzone ? -1 : 0);
                            };
                            if(ev.gaxis.axis==SDL_GAMEPAD_AXIS_LEFTY) {
                                const int dir=quantize(ev.gaxis.value);
                                if(dir!=m_stick_y) {
                                    m_stick_y=dir;
                                    if(dir!=0 && m_title_preview.move_cursor(dir))
                                        native_log("[native-title] stick cursor="+std::to_string(m_title_preview.current_cursor())+"\n");
                                }
                            } else if(ev.gaxis.axis==SDL_GAMEPAD_AXIS_LEFTX) {
                                const int dir=quantize(ev.gaxis.value);
                                if(dir!=m_stick_x) {
                                    m_stick_x=dir;
                                    if(dir!=0 && m_title_preview.adjust_control(dir))
                                        native_log("[native-title] stick adjust cursor="+std::to_string(m_title_preview.current_cursor())+"\n");
                                }
                            }
                        } else if(ev.type==SDL_EVENT_MOUSE_MOTION ||
                                  (ev.type==SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button==SDL_BUTTON_LEFT)) {
                            // SDL converts window pixels through high-DPI, letterbox, viewport and scale.
                            // CurrentRenderOutputSize uses that same logical presentation (1920x1080).
                            SDL_Event converted=ev;
                            int rw=0,rh=0;
                            if(SDL_ConvertEventToRenderCoordinates(m_renderer,&converted) &&
                               SDL_GetCurrentRenderOutputSize(m_renderer,&rw,&rh)) {
                                if(ev.type==SDL_EVENT_MOUSE_MOTION)
                                    m_title_preview.hover_at(converted.motion.x,converted.motion.y,rw,rh);
                                else {
                                    const auto click_res=m_title_preview.click_at(converted.button.x,converted.button.y,rw,rh);
                                    if(click_res.handled) handle_menu_transition("click", click_res);
                                }
                            }
                        }
                        continue;
                    }
                    if ((ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && ev.key.key == SDLK_ESCAPE) ||
                        (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && ev.gbutton.button == SDL_GAMEPAD_BUTTON_START)) {
                        if (active_level != "menu-temple" && m_title_preview.ready()) {
                            m_title_preview.enter_pause_menu();
                            m_title_visible = true;
                            native_log("[native-title] visibility=visible (pause menu)\n");
                        } else if (active_level != "menu-temple") {
                            request_level_async("menu-temple", true);
                        } else if (m_title_preview.ready()) {
                            m_title_preview.reset_to_root();
                            m_title_visible = true;
                            native_log("[native-title] visibility=visible (menu pause)\n");
                        } else {
                            running = false;
                        }
                        continue;
                    }
                    if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && ev.gbutton.button == SDL_GAMEPAD_BUTTON_NORTH) {
                        m_temple_preview.toggle_free_camera();
                        m_capture_attempted = false;
                        continue;
                    }
                    if(ev.type==SDL_EVENT_KEY_DOWN && ev.key.key==SDLK_F2 && !ev.key.repeat) {
                        m_temple_preview.toggle_free_camera();m_capture_attempted=false;
                    }
                    if(ev.type==SDL_EVENT_KEY_DOWN && ev.key.key==SDLK_SPACE && !ev.key.repeat) {
                        m_temple_preview.toggle_mode();m_capture_attempted=false;
                    }
                    if(ev.type==SDL_EVENT_MOUSE_MOTION && m_temple_preview.free_camera() &&
                       (ev.motion.state & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK))) {
                        m_temple_preview.rotate_free_camera(ev.motion.xrel,ev.motion.yrel);
                    }
                    continue;
                }
                if (ev.type == SDL_EVENT_KEY_DOWN) {
                    if (ev.key.key == SDLK_ESCAPE) {
                        running = false;
                    } else if (ev.key.key == SDLK_UP) {
                        if (!m_menu_items.empty()) {
                            m_menu_selected_item = (m_menu_selected_item - 1 + static_cast<int>(m_menu_items.size())) % static_cast<int>(m_menu_items.size());
                            native_log("[U2 Native] Menu Naviguer HAUT -> Selection: " + m_menu_items[m_menu_selected_item].title + "\n");
                        }
                    } else if (ev.key.key == SDLK_DOWN) {
                        if (!m_menu_items.empty()) {
                            m_menu_selected_item = (m_menu_selected_item + 1) % static_cast<int>(m_menu_items.size());
                            native_log("[U2 Native] Menu Naviguer BAS -> Selection: " + m_menu_items[m_menu_selected_item].title + "\n");
                        }
                    } else if (ev.key.key == SDLK_RETURN || ev.key.key == SDLK_KP_ENTER) {
                        if (!m_menu_items.empty()) {
                            native_log("[U2 Native] Menu Action -> Valide: " + m_menu_items[m_menu_selected_item].title + "\n");
                            u2_cpp_MenuHost_TriggerControlClicked(nullptr, m_menu_selected_item);
                            m_last_action_msg = "Action: " + m_menu_items[m_menu_selected_item].title;
                            m_last_action_time = SDL_GetTicks();
                            if (m_menu_selected_item == 5) { // QUITTER
                                native_log("[U2 Native] Option Quitter selectionnee. Arret du moteur.\n");
                                running = false;
                            }
                        }
                    }
                } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    if (ev.button.button == SDL_BUTTON_LEFT) {
                        float mx = ev.button.x;
                        float my = ev.button.y;
                        for (int i = 0; i < static_cast<int>(m_menu_items.size()); ++i) {
                            float item_y = 360.0f + i * 78.0f;
                            if (mx >= 120.0f && mx <= 620.0f && my >= item_y && my <= item_y + 58.0f) {
                                m_menu_selected_item = i;
                                native_log("[U2 Native] Clic Souris -> Selection: " + m_menu_items[i].title + "\n");
                                u2_cpp_MenuHost_TriggerControlClicked(nullptr, i);
                                m_last_action_msg = "Action: " + m_menu_items[i].title;
                                m_last_action_time = SDL_GetTicks();
                                if (i == 5) { // QUITTER
                                    running = false;
                                }
                                break;
                            }
                        }
                    }
                } else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                    float mx = ev.motion.x;
                    float my = ev.motion.y;
                    for (int i = 0; i < static_cast<int>(m_menu_items.size()); ++i) {
                        float item_y = 360.0f + i * 78.0f;
                        if (mx >= 120.0f && mx <= 620.0f && my >= item_y && my <= item_y + 58.0f) {
                            m_menu_selected_item = i;
                            break;
                        }
                    }
                }
            }

            m_job_system.pump_main_thread();

            const uint64_t now_ticks = SDL_GetTicks();
            const float frame_dt = std::clamp(float(now_ticks - prev_ticks) / 1000.0f, 0.001f, 0.1f);
            (void)u2_cpp_ProcessMgr_StepScriptUpdates(nullptr, frame_dt);
            if (museum_scene && museum_wait_active && running) {
                replay_elapsed_ms += std::clamp<uint64_t>(now_ticks - prev_ticks, 1, 100);
                const auto tick = static_cast<int32_t>(replay_elapsed_ms * 3 / 10);
                uint64_t result = 0;
                const auto status = u2_native_ResumeDcScript(museum_scene->waiting_main, result, tick);
                if (status != U2NativeDcRunStatus::Suspended) {
                    if (status == U2NativeDcRunStatus::Completed) {
                        native_log("[U2 Native DC Replay] resumed at tick=" + std::to_string(tick) +
                                   " result=" + std::to_string(result) + "\n");
                    } else {
                        native_log("[U2 Native DC Replay] wait failed during scene update\n");
                    }
                    museum_wait_active = false;
                }
            }
            const float dt = std::clamp(static_cast<float>(now_ticks - prev_ticks) / 1000.0f, 0.001f, 0.1f);
            prev_ticks = now_ticks;
            update_audio();
            if (m_video_playing) {
                update_movie(dt);
            } else if (m_pending_boot_menu) {
                if (m_boot_loading_shown_ticks == 0) {
                    m_boot_loading_shown_ticks = now_ticks;
                }
                // Let the real loading screen (boot1/j1hd.dds + spinning boot1/coin.dds)
                // animate visibly before blocking briefly for the GPU/menu commit.
                if (now_ticks - m_boot_loading_shown_ticks >= 900) {
                    auto prep = std::move(m_pending_boot_menu);
                    m_async_level_loading = false;
                    m_async_target_level.clear();
                    if (m_temple_preview.commit_prepared_level(m_renderer, std::move(*prep))) {
                        if (!m_title_preview.load(m_renderer)) {
                            native_log("[U2 Native Title] original logo unavailable; keeping geometry preview.\n");
                        }
                        start_music_for_level("menu-temple");
                        native_log("[U2 Native Boot] menu-temple ready (main-menu/menu active)\n");
                    } else {
                        native_log("[U2 Native Boot] Async menu-temple commit failed.\n");
                    }
                }
            } else if (m_temple_preview.ready() && !m_title_visible) {
                const bool *keys = SDL_GetKeyboardState(nullptr);
                float fwd = (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP] ? 1.0f : 0.0f) -
                            (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN] ? 1.0f : 0.0f);
                float right = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT] ? 1.0f : 0.0f) -
                              (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT] ? 1.0f : 0.0f);
                float up = (keys[SDL_SCANCODE_E] ? 1.0f : 0.0f) -
                           (keys[SDL_SCANCODE_C] || keys[SDL_SCANCODE_LCTRL] ? 1.0f : 0.0f);
                bool fast = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
                float look_x = 0.0f, look_y = 0.0f;

                if (!m_gamepads.empty() && m_gamepads[0]) {
                    SDL_Gamepad *gp = m_gamepads[0];
                    auto read_axis = [&](SDL_GamepadAxis ax) -> float {
                        const float v = float(SDL_GetGamepadAxis(gp, ax)) / 32767.0f;
                        return (std::fabs(v) > 0.18f) ? v : 0.0f;
                    };
                    const float lx = read_axis(SDL_GAMEPAD_AXIS_LEFTX);
                    const float ly = read_axis(SDL_GAMEPAD_AXIS_LEFTY);
                    const float rx = read_axis(SDL_GAMEPAD_AXIS_RIGHTX);
                    const float ry = read_axis(SDL_GAMEPAD_AXIS_RIGHTY);
                    fwd = std::clamp(fwd - ly, -1.0f, 1.0f);
                    right = std::clamp(right + lx, -1.0f, 1.0f);
                    up = std::clamp(up + (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) ? 1.0f : 0.0f) -
                                        (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) ? 1.0f : 0.0f),
                                    -1.0f, 1.0f);
                    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_STICK) ||
                        SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_SOUTH)) {
                        fast = true;
                    }
                    look_x = rx * 900.0f * dt;
                    look_y = ry * 650.0f * dt;
                }

                if (m_temple_preview.free_camera()) {
                    if (look_x != 0.0f || look_y != 0.0f) m_temple_preview.rotate_free_camera(look_x, look_y);
                    m_temple_preview.update_free_camera(dt, fwd, right, up, fast);
                }
            }

            const Uint64 frame_start_ns = SDL_GetTicksNS();
            render_frame();

            if (timeout_seconds > 0) {
                uint64_t elapsed_ms = SDL_GetTicks() - start_ticks;
                int elapsed_sec = static_cast<int>(elapsed_ms / 1000);
                int remaining = timeout_seconds - elapsed_sec;
                if (remaining < 0) remaining = 0;

                if (remaining != last_remaining) {
                    last_remaining = remaining;
                    std::string title = "Uncharted 2: Among Thieves (Pure C++23 Standalone) - "
                                        + std::string(m_temple_preview.ready() ? "Temple : apercu natif" : "Menu prototype")
                                        + " [Fermeture auto dans "
                                        + std::to_string(remaining) + "s - ECHAP pour quitter]";
                    SDL_SetWindowTitle(m_window, title.c_str());
                    native_log("[U2 Native] Temps restant avant fermeture: " + std::to_string(remaining) + "s\n");
                }

                if (elapsed_sec >= timeout_seconds) {
                    native_log("[U2 Native] Delai de " + std::to_string(timeout_seconds) + "s atteint. Fermeture propre du moteur.\n");
                    break;
                }
            }

            if (!m_vsync_active) {
                constexpr Uint64 kTargetFrameNs = 16'666'667ull; // 60 Hz fallback when VSync unavailable
                const Uint64 elapsed_ns = SDL_GetTicksNS() - frame_start_ns;
                if (elapsed_ns < kTargetFrameNs) {
                    SDL_DelayNS(kTargetFrameNs - elapsed_ns);
                }
            }
        }
        if (museum_wait_active) {
            museum_scene.reset();
            native_log("[U2 Native DC Replay] cancelled on scene exit\n");
        }
    }

    void shutdown() {
        for (SDL_Gamepad *gp : m_gamepads) {
            if (gp) SDL_CloseGamepad(gp);
        }
        m_gamepads.clear();
        m_stick_x = 0;
        m_stick_y = 0;
        m_job_system.shutdown();
        stop_audio();
        stop_movie(false);
        m_temple_preview.release_texture();
        m_title_preview.release_texture();
        if (m_splash_texture) {
            SDL_DestroyTexture(m_splash_texture);
            m_splash_texture = nullptr;
        }
        if (m_renderer) {
            SDL_DestroyRenderer(m_renderer);
            m_renderer = nullptr;
        }
        m_vulkan_presenter.reset();
        if (m_window) {
            SDL_DestroyWindow(m_window);
            m_window = nullptr;
        }
        SDL_Quit();

        if (m_data_buffer) {
            VirtualFree(m_data_buffer, 0, MEM_RELEASE);
            m_data_buffer = nullptr;
            g_u2_image_base = nullptr;
        }
        m_initialized = false;
    }

    uint8_t *data_buffer() const noexcept {
        return m_data_buffer;
    }

private:
    bool allocate_memory_buffer() {
        // Strict Security Constraint: PAGE_READWRITE only, NEVER PAGE_EXECUTE_*
        m_data_buffer = static_cast<uint8_t *>(VirtualAlloc(
            nullptr, kEngineDataBufferSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE
        ));
        if (!m_data_buffer) return false;

        std::memset(m_data_buffer, 0, kEngineDataBufferSize);
        g_u2_image_base = m_data_buffer;
        native_log("[U2 Native] Engine Context initialized (24 MiB non-executable data buffer, 0 guest code pages)\n");
        return true;
    }

    struct Elf64Phdr {
        uint32_t p_type;
        uint32_t p_flags;
        uint64_t p_offset;
        uint64_t p_vaddr;
        uint64_t p_paddr;
        uint64_t p_filesz;
        uint64_t p_memsz;
        uint64_t p_align;
    };
    static_assert(sizeof(Elf64Phdr) == 56, "Elf64Phdr size must be 56 bytes");

    void load_elf_data(const std::string &path) {
        native_log("[U2 Native] Loading ELF data from: " + path + "\n");
        FILE *f = std::fopen(path.c_str(), "rb");
        if (!f) {
            native_log("[U2 Native] Note: ELF file not found at '" + path + "'. Initialized clean empty data space.\n");
            return;
        }

        // Parse ELF64 header
        uint8_t hdr[64] = {};
        if (std::fread(hdr, 1, 64, f) != 64 || hdr[0] != 0x7F || hdr[1] != 'E' || hdr[2] != 'L' || hdr[3] != 'F') {
            native_log("[U2 Native] Note: File is not a valid ELF binary.\n");
            std::fclose(f);
            return;
        }

        uint64_t phoff = *reinterpret_cast<const uint64_t *>(hdr + 0x20);
        uint16_t phentsize = *reinterpret_cast<const uint16_t *>(hdr + 0x36);
        uint16_t phnum = *reinterpret_cast<const uint16_t *>(hdr + 0x38);

        size_t loaded_segments = 0;
        size_t loaded_bytes = 0;

        for (uint16_t i = 0; i < phnum; ++i) {
            std::fseek(f, static_cast<long>(phoff + i * phentsize), SEEK_SET);
            Elf64Phdr phdr = {};
            if (std::fread(&phdr, sizeof(phdr), 1, f) != 1) break;

            // PT_LOAD = 1
            if (phdr.p_type == 1 && phdr.p_vaddr < kEngineDataBufferSize) {
                size_t copy_sz = static_cast<size_t>(phdr.p_filesz);
                if (phdr.p_vaddr + copy_sz > kEngineDataBufferSize) {
                    copy_sz = kEngineDataBufferSize - phdr.p_vaddr;
                }
                std::fseek(f, static_cast<long>(phdr.p_offset), SEEK_SET);
                size_t nread = std::fread(m_data_buffer + phdr.p_vaddr, 1, copy_sz, f);
                loaded_bytes += nread;
                ++loaded_segments;
            }
        }
        std::fclose(f);

        native_log("[U2 Native] Loaded " + std::to_string(loaded_segments) + " data/rodata segments ("
                   + std::to_string(loaded_bytes / 1024) + " KiB) from '" + path + "'\n");
    }

    bool initialize_graphics(int width, int height, const char *title, bool headless = false, int display_index = -1) {
        if (headless) {
            native_log("[U2 Native] Headless mode active: window and surface creation skipped.\n");
            return true;
        }

        const char *env_headless = std::getenv("BB_HEADLESS");
        if (env_headless && *env_headless && *env_headless != '0') {
            native_log("[U2 Native] BB_HEADLESS active: window and surface creation skipped.\n");
            return true;
        }

        native_log("[U2 Native] Initializing SDL video subsystem...\n");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
            native_log("[U2 Native] WARNING: SDL_InitSubSystem failed (" + std::string(SDL_GetError())
                       + "). Falling back to headless mode.\n");
            return true;
        }
        if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            int count = 0;
            if (SDL_JoystickID *ids = SDL_GetGamepads(&count)) {
                for (int i = 0; i < count; ++i) open_gamepad(ids[i]);
                SDL_free(ids);
            }
        } else {
            native_log("[U2 Native] Note: SDL_INIT_GAMEPAD unavailable (" + std::string(SDL_GetError()) + ").\n");
        }

        // Enumerate displays
        int num_displays = 0;
        SDL_DisplayID *displays = SDL_GetDisplays(&num_displays);
        native_log("[U2 Native] Enumerated " + std::to_string(num_displays) + " connected display(s):\n");
        if (displays) {
            for (int i = 0; i < num_displays; ++i) {
                SDL_Rect b = {};
                SDL_GetDisplayBounds(displays[i], &b);
                const char *dname = SDL_GetDisplayName(displays[i]);
                native_log("  Display [" + std::to_string(i) + "] ID=" + std::to_string(displays[i])
                           + " '" + (dname ? dname : "Unknown") + "' Bounds=("
                           + std::to_string(b.x) + "," + std::to_string(b.y) + " "
                           + std::to_string(b.w) + "x" + std::to_string(b.h) + ")\n");
            }
        }

        native_log("[U2 Native] Creating SDL window (" + std::to_string(width) + "x" + std::to_string(height) + ")...\n");
        const char* cpu_preview = std::getenv("BB_NATIVE_CPU_PREVIEW");
        const bool prefer_vulkan = !(cpu_preview && std::strcmp(cpu_preview, "1") == 0);
        const char* presenter_probe = std::getenv("BB_NATIVE_VULKAN_SDL_DEVICE_PROBE");
        const char* adr7_tonemap = std::getenv("BB_ADR007_TONEMAP");
        bool use_presenter_probe = prefer_vulkan &&
            ((presenter_probe && std::strcmp(presenter_probe, "1") == 0) ||
             (adr7_tonemap && std::strcmp(adr7_tonemap, "1") == 0));
        const SDL_WindowFlags flags = use_presenter_probe ? SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN
                                                         : SDL_WINDOW_RESIZABLE;
        m_window = SDL_CreateWindow(title, width, height, flags);
        if (!m_window && use_presenter_probe) {
            native_log("[U2 Native Vulkan] Vulkan window unavailable for presenter probe: " +
                       std::string(SDL_GetError()) + "\n");
            use_presenter_probe = false;
            m_window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
        }
        if (!m_window) {
            native_log("[U2 Native] WARNING: SDL_CreateWindow failed (" + std::string(SDL_GetError())
                       + "). Falling back to headless mode.\n");
            if (displays) SDL_free(displays);
            return true;
        }

        // Position window on requested display if specified
        if (displays && num_displays > 0 && display_index >= 0) {
            int target_idx = display_index;
            if (target_idx >= num_displays) {
                native_log("[U2 Native] Requested display index " + std::to_string(display_index)
                           + " exceeds available displays (" + std::to_string(num_displays)
                           + "). Defaulting to display 0.\n");
                target_idx = 0;
            }
            SDL_Rect b = {};
            if (SDL_GetDisplayBounds(displays[target_idx], &b)) {
                int win_x = b.x + (b.w > width ? (b.w - width) / 2 : 0);
                int win_y = b.y + (b.h > height ? (b.h - height) / 2 : 0);
                SDL_SetWindowPosition(m_window, win_x, win_y);
                const char *dname = SDL_GetDisplayName(displays[target_idx]);
                native_log("[U2 Native] Positioned window on Display " + std::to_string(target_idx)
                           + " ('" + (dname ? dname : "Unknown") + "') at coordinates ("
                           + std::to_string(win_x) + ", " + std::to_string(win_y) + ")\n");
            }
        }
        if (displays) {
            SDL_free(displays);
            displays = nullptr;
        }

        native_log("[U2 Native] Creating accelerated renderer...\n");
        if (use_presenter_probe) {
            m_renderer = m_vulkan_presenter.create_renderer(m_window);
            if (!m_renderer) {
                native_log("[U2 Native Vulkan] application presenter device unavailable: " +
                           std::string(SDL_GetError()) + "\n");
            }
        }
        if (!m_renderer && prefer_vulkan)
            m_renderer=SDL_CreateRenderer(m_window,"vulkan");
        if(!m_renderer) m_renderer=SDL_CreateRenderer(m_window,nullptr);
        if (!m_renderer) {
            native_log("[U2 Native] WARNING: SDL_CreateRenderer failed (" + std::string(SDL_GetError())
                       + "). Falling back to headless mode.\n");
            return true;
        }

        int vsync_mode = 0;
        if (SDL_SetRenderVSync(m_renderer, 1) && SDL_GetRenderVSync(m_renderer, &vsync_mode)) {
            m_vsync_active = (vsync_mode == 1);
        } else {
            m_vsync_active = false;
        }
        native_log("[U2 Native] Graphics & Window initialized (" + std::to_string(width) + "x"
                   + std::to_string(height) + ", Presenter: " + std::string(SDL_GetRendererName(m_renderer))
                   + ", VSync: " + std::to_string(vsync_mode) + ")\n");
        return true;
    }

    void load_splash_screen(const std::string &path) {
        if (!m_renderer) return;

        DecodedImage img;
        if (load_png(path, img)) {
            m_splash_texture = SDL_CreateTexture(
                m_renderer,
                SDL_PIXELFORMAT_RGBA32,
                SDL_TEXTUREACCESS_STATIC,
                img.width,
                img.height
            );
            if (m_splash_texture) {
                SDL_UpdateTexture(m_splash_texture, nullptr, img.pixels.data(), img.width * 4);
                native_log("[U2 Native] Loaded Splash Screen '" + path + "' ("
                           + std::to_string(img.width) + "x" + std::to_string(img.height) + ")\n");
                return;
            }
        }

        native_log("[U2 Native] Note: Splash screen '" + path + "' not found. Using procedural fallback splash.\n");
        create_procedural_splash(1920, 1080);
    }

    void create_procedural_splash(int width, int height) {
        m_splash_texture = SDL_CreateTexture(
            m_renderer,
            SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STATIC,
            width,
            height
        );
        if (!m_splash_texture) return;

        std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4, 0);
        for (int y = 0; y < height; ++y) {
            uint8_t gradient = static_cast<uint8_t>(20 + (y * 40 / height));
            for (int x = 0; x < width; ++x) {
                size_t idx = (static_cast<size_t>(y) * width + x) * 4;
                pixels[idx + 0] = 12;            // R
                pixels[idx + 1] = gradient;      // G
                pixels[idx + 2] = gradient + 20; // B
                pixels[idx + 3] = 255;           // A
            }
        }
        SDL_UpdateTexture(m_splash_texture, nullptr, pixels.data(), width * 4);
    }

    void draw_debug_text(float x, float y, const char *str, float scale = 1.0f) {
        if (!m_renderer || !str) return;
        if (scale != 1.0f) {
            SDL_SetRenderScale(m_renderer, scale, scale);
            SDL_RenderDebugText(m_renderer, x / scale, y / scale, str);
            SDL_SetRenderScale(m_renderer, 1.0f, 1.0f);
        } else {
            SDL_RenderDebugText(m_renderer, x, y, str);
        }
    }

    void render_phurba_dagger_3d(float center_x, float center_y, float scale, float time_sec) {
        float angle_y = time_sec * 0.9f;
        float cos_y = std::cos(angle_y);
        float sin_y = std::sin(angle_y);
        float tilt_x = 0.28f; // Legere inclinaison perspective
        float cos_x = std::cos(tilt_x);
        float sin_x = std::sin(tilt_x);

        struct Point3D { float x, y, z; };
        struct Edge { int i0, i1; };

        const std::vector<Point3D> vertices = {
            // 0: Pointe inferieure aceree
            {0.0f, -170.0f, 0.0f},
            // 1, 2, 3: Lame triangulaire inferieure (section 1)
            {24.0f * std::cos(0.0f), -80.0f, 24.0f * std::sin(0.0f)},
            {24.0f * std::cos(2.0944f), -80.0f, 24.0f * std::sin(2.0944f)},
            {24.0f * std::cos(4.1888f), -80.0f, 24.0f * std::sin(4.1888f)},
            // 4, 5, 6: Base large de la triple lame (section 2)
            {38.0f * std::cos(0.0f), 0.0f, 38.0f * std::sin(0.0f)},
            {38.0f * std::cos(2.0944f), 0.0f, 38.0f * std::sin(2.0944f)},
            {38.0f * std::cos(4.1888f), 0.0f, 38.0f * std::sin(4.1888f)},
            // 7, 8, 9, 10: Tetes Makara / Garde
            {26.0f, 22.0f, 0.0f}, {-26.0f, 22.0f, 0.0f}, {0.0f, 22.0f, 26.0f}, {0.0f, 22.0f, -26.0f},
            // 11, 12, 13, 14: Manche / Noeud vajra central
            {15.0f, 65.0f, 0.0f}, {-15.0f, 65.0f, 0.0f}, {0.0f, 65.0f, 15.0f}, {0.0f, 65.0f, -15.0f},
            // 15, 16, 17, 18: Tetes des trois divinites couronnees
            {30.0f, 105.0f, 0.0f}, {-30.0f, 105.0f, 0.0f}, {0.0f, 105.0f, 30.0f}, {0.0f, 105.0f, -30.0f},
            // 19: Couronne / Flamme superieure
            {0.0f, 140.0f, 0.0f}
        };

        const std::vector<Edge> edges = {
            // Aretes de la lame vers la pointe
            {0, 1}, {0, 2}, {0, 3},
            {1, 2}, {2, 3}, {3, 1},
            {1, 4}, {2, 5}, {3, 6},
            {4, 5}, {5, 6}, {6, 4},
            // Jonction garde
            {4, 7}, {5, 8}, {6, 9}, {4, 10},
            {7, 9}, {9, 8}, {8, 10}, {10, 7},
            // Poignee vajra
            {7, 11}, {8, 12}, {9, 13}, {10, 14},
            {11, 13}, {13, 12}, {12, 14}, {14, 11},
            // Pommeau aux visages
            {11, 15}, {12, 16}, {13, 17}, {14, 18},
            {15, 17}, {17, 16}, {16, 18}, {18, 15},
            // Couronne superieure
            {15, 19}, {16, 19}, {17, 19}, {18, 19}
        };

        std::vector<SDL_FPoint> proj(vertices.size());
        std::vector<float> depths(vertices.size());
        const float dist = 420.0f;

        for (size_t i = 0; i < vertices.size(); ++i) {
            const auto &v = vertices[i];
            float rx = v.x * cos_y - v.z * sin_y;
            float rz = v.x * sin_y + v.z * cos_y;
            float ry = v.y;

            float fy = ry * cos_x - rz * sin_x;
            float fz = ry * sin_x + rz * cos_x;
            float fx = rx;

            depths[i] = fz;
            float pscale = dist / (dist + fz);
            proj[i].x = center_x + fx * pscale * scale;
            proj[i].y = center_y - fy * pscale * scale;
        }

        for (const auto &e : edges) {
            float avg_z = (depths[e.i0] + depths[e.i1]) * 0.5f;
            int intensity = static_cast<int>(180 + (avg_z / 40.0f) * 75.0f);
            if (intensity < 90) intensity = 90;
            if (intensity > 255) intensity = 255;

            SDL_SetRenderDrawColor(
                m_renderer,
                static_cast<Uint8>(intensity),
                static_cast<Uint8>(intensity * 0.82f),
                static_cast<Uint8>(intensity * 0.25f),
                230
            );
            SDL_RenderLine(m_renderer, proj[e.i0].x, proj[e.i0].y, proj[e.i1].x, proj[e.i1].y);
        }
    }

    struct SnowFlake {
        float x{0.0f};
        float y{0.0f};
        float vx{1.0f};
        float vy{2.0f};
        float size{2.0f};
        float alpha{180.0f};
    };

    std::vector<SnowFlake> m_snowflakes;

    void init_snowflakes() {
        if (!m_snowflakes.empty()) return;
        m_snowflakes.resize(340);
        for (auto &f : m_snowflakes) {
            f.x = static_cast<float>(std::rand() % 1920);
            f.y = static_cast<float>(std::rand() % 1080);
            float depth = static_cast<float>(std::rand() % 100) / 100.0f; // 0.0 (fond) a 1.0 (premier plan)
            f.size = 1.0f + depth * 3.2f;
            f.vy = 1.4f + depth * 3.6f;
            f.vx = 0.8f + depth * 2.5f;
            f.alpha = 80.0f + depth * 160.0f;
        }
    }

    void render_snowflakes(float time_sec) {
        init_snowflakes();
        for (auto &f : m_snowflakes) {
            f.x += f.vx + std::sin(time_sec * 2.2f + f.y * 0.007f) * 0.8f;
            f.y += f.vy;
            if (f.y > 1080.0f) {
                f.y = -6.0f;
                f.x = static_cast<float>(std::rand() % 1920);
            }
            if (f.x > 1920.0f) {
                f.x = 0.0f;
            }

            Uint8 a = static_cast<Uint8>(f.alpha);
            SDL_SetRenderDrawColor(m_renderer, 240, 245, 255, a);
            SDL_FRect r = {f.x, f.y, f.size, f.size};
            SDL_RenderFillRect(m_renderer, &r);
        }
    }

    void render_uncharted_logo(float x, float y) {
        // Ombre portee profonde 3D noire
        SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 235);
        draw_debug_text(x + 4.0f, y + 4.0f, "UNCHARTED", 3.2f);
        draw_debug_text(x + 284.0f, y - 4.0f, "2", 4.2f);

        // Titre "UNCHARTED" en pierre ivoire alpine avec biseau
        SDL_SetRenderDrawColor(m_renderer, 245, 242, 235, 255);
        draw_debug_text(x, y, "UNCHARTED", 3.2f);

        // Chiffre "2" officiel Naughty Dog sculpte en rouge rubis / ambre
        SDL_SetRenderDrawColor(m_renderer, 235, 75, 45, 255);
        draw_debug_text(x + 280.0f, y - 8.0f, "2", 4.2f);

        // Filet decoratif dore superieur
        SDL_SetRenderDrawColor(m_renderer, 215, 175, 65, 230);
        SDL_RenderLine(m_renderer, x, y + 54.0f, x + 340.0f, y + 54.0f);

        // Sous-titre "A M O N G   T H I E V E S"
        SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 200);
        draw_debug_text(x + 13.0f, y + 62.0f, "A M O N G   T H I E V E S", 1.35f);
        SDL_SetRenderDrawColor(m_renderer, 255, 225, 130, 255);
        draw_debug_text(x + 12.0f, y + 61.0f, "A M O N G   T H I E V E S", 1.35f);

        // Filet decoratif dore inferieur
        SDL_SetRenderDrawColor(m_renderer, 215, 175, 65, 230);
        SDL_RenderLine(m_renderer, x, y + 84.0f, x + 340.0f, y + 84.0f);
    }

    void render_main_menu() {
        if (!m_renderer) return;

        float time_sec = static_cast<float>(SDL_GetTicks()) / 1000.0f;
        SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

        // 1. Degrade cinematographique atmospherique sur la gauche (pour contraster le texte avec le paysage)
        for (int col = 0; col < 850; col += 30) {
            float progress = static_cast<float>(col) / 850.0f;
            float alpha = 210.0f * (1.0f - progress * progress);
            if (alpha < 0.0f) alpha = 0.0f;
            SDL_FRect strip = {static_cast<float>(col), 0.0f, 30.0f, 1080.0f};
            SDL_SetRenderDrawColor(m_renderer, 4, 7, 12, static_cast<Uint8>(alpha));
            SDL_RenderFillRect(m_renderer, &strip);
        }

        // 2. Particules de blizzard et flocons de neige himalayens en temps reel
        render_snowflakes(time_sec);

        // 3. Logo officiel sculpte d'Uncharted 2: Among Thieves
        render_uncharted_logo(140.0f, 170.0f);

        // 4. Liste des options authentiques de menu Naughty Dog
        for (int i = 0; i < static_cast<int>(m_menu_items.size()); ++i) {
            float item_y = 360.0f + i * 78.0f;

            if (i == m_menu_selected_item) {
                // Pulsation lumineuse doree
                float pulse = 0.85f + 0.15f * std::sin(time_sec * 5.0f);
                Uint8 gold_r = 255;
                Uint8 gold_g = static_cast<Uint8>(215 * pulse);
                Uint8 gold_b = static_cast<Uint8>(55 * pulse);

                // Filet vertical dore discret a gauche de la selection
                SDL_FRect bar = {118.0f, item_y + 4.0f, 5.0f, 44.0f};
                SDL_SetRenderDrawColor(m_renderer, gold_r, gold_g, gold_b, 240);
                SDL_RenderFillRect(m_renderer, &bar);

                // Ombre portee douce
                SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 230);
                std::string label = "> " + m_menu_items[i].title;
                draw_debug_text(138.0f, item_y + 8.0f, label.c_str(), 2.15f);

                // Titre dore illuminé
                SDL_SetRenderDrawColor(m_renderer, gold_r, gold_g, gold_b, 255);
                draw_debug_text(136.0f, item_y + 6.0f, label.c_str(), 2.15f);

                // Description sous l'option sélectionnée
                SDL_SetRenderDrawColor(m_renderer, 220, 215, 180, 220);
                draw_debug_text(160.0f, item_y + 36.0f, m_menu_items[i].description.c_str(), 1.05f);
            } else {
                // Ombre portee
                SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 190);
                std::string label = "  " + m_menu_items[i].title;
                draw_debug_text(138.0f, item_y + 8.0f, label.c_str(), 1.95f);

                // Titre en pierre ivoire douce Naughty Dog
                SDL_SetRenderDrawColor(m_renderer, 205, 215, 225, 220);
                draw_debug_text(136.0f, item_y + 6.0f, label.c_str(), 1.95f);
            }
        }

        // 5. Notification d'action si récente (< 2.0 secondes)
        if (!m_last_action_msg.empty()) {
            uint64_t diff = SDL_GetTicks() - m_last_action_time;
            if (diff < 2000) {
                SDL_FRect notif_bar = {120.0f, 850.0f, 480.0f, 40.0f};
                SDL_SetRenderDrawColor(m_renderer, 15, 30, 20, 200);
                SDL_RenderFillRect(m_renderer, &notif_bar);
                SDL_SetRenderDrawColor(m_renderer, 80, 200, 120, 220);
                SDL_RenderRect(m_renderer, &notif_bar);
                SDL_SetRenderDrawColor(m_renderer, 220, 255, 220, 255);
                draw_debug_text(140.0f, 862.0f, m_last_action_msg.c_str(), 1.15f);
            }
        }

        // 6. Dague rituelle Phurba 3D integree dans le décor enneigé (côté droit)
        render_phurba_dagger_3d(1480.0f, 540.0f, 1.8f, time_sec);

        // 7. Pied de page cinématique sobre
        SDL_FRect footer = {0.0f, 1030.0f, 1920.0f, 50.0f};
        SDL_SetRenderDrawColor(m_renderer, 5, 8, 14, 235);
        SDL_RenderFillRect(m_renderer, &footer);
        SDL_SetRenderDrawColor(m_renderer, 215, 175, 65, 140);
        SDL_RenderLine(m_renderer, 0.0f, 1030.0f, 1920.0f, 1030.0f);

        SDL_SetRenderDrawColor(m_renderer, 210, 220, 235, 230);
        draw_debug_text(60.0f, 1046.0f,
            "[FLECHES HAUT / BAS / SOURIS] Naviguer   [ENTREE / CLIC] Valider   [ECHAP] Quitter   -- Uncharted 2: Among Thieves",
            1.15f);
    }

    void render_frame() {
        const uint64_t now_ticks=SDL_GetTicks();
        const float dt_sec=m_last_frame_ticks ? std::clamp(float(now_ticks-m_last_frame_ticks)*0.001f,0.0f,0.05f) : 0.0f;
        m_last_frame_ticks=now_ticks;
        if (m_video_playing && m_video_texture) {
            SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 255);
            SDL_RenderClear(m_renderer);
            SDL_RenderTexture(m_renderer, m_video_texture, nullptr, nullptr);
            SDL_RenderPresent(m_renderer);
            return;
        }
        if (m_temple_preview.ready()) {
            const bool title=m_title_visible && m_title_preview.ready();
            m_temple_preview.draw(m_renderer,!title);
            if(title) {
                m_title_preview.update(dt_sec);
                m_title_preview.draw(m_renderer);
            }
            if (m_async_level_loading && m_loading_screen.ready()) {
                const float load_sec = float(now_ticks - m_run_start_ticks) * 0.001f;
                m_loading_screen.render(m_renderer, load_sec, false);
            }
            if (!m_capture_attempted && SDL_GetTicks() - m_run_start_ticks >= 1800) {
                m_capture_attempted=true;
                const char *path=std::getenv("BB_NATIVE_CAPTURE");
                if (path && *path) {
                    SDL_Surface *surface=SDL_RenderReadPixels(m_renderer,nullptr);
                    const bool saved=surface && SDL_SaveBMP(surface,path);
                    if (surface) SDL_DestroySurface(surface);
                    native_log(std::string("[U2 Native Preview] framebuffer capture ")+(saved ? "saved: " : "failed: ")+path+"\n");
                }
            }
            SDL_RenderPresent(m_renderer);
            return;
        }
        if (m_loading_screen.ready()) {
            const float load_sec = float(now_ticks - m_run_start_ticks) * 0.001f;
            m_loading_screen.render(m_renderer, load_sec, true);
            SDL_RenderPresent(m_renderer);
            return;
        }
        SDL_SetRenderDrawColor(m_renderer, 10, 10, 15, 255);
        SDL_RenderClear(m_renderer);

        if (m_splash_texture) {
            SDL_RenderTexture(m_renderer, m_splash_texture, nullptr, nullptr);
        }

        int32_t state = *reinterpret_cast<const int32_t *>(m_ucc_app_state);
        if (state >= 7) {
            render_main_menu();
        }

        SDL_RenderPresent(m_renderer);
    }

    struct MenuItem {
        std::string title;
        std::string description;
    };

    std::vector<MenuItem> m_menu_items = {
        {"CONTINUER", "Reprendre la derniere partie sauvegardee"},
        {"NOUVELLE PARTIE", "Commencer une nouvelle aventure au Tibet"},
        {"SELECTION DE CHAPITRE", "Rejouer un chapitre deverrouille"},
        {"OPTIONS & PARAMETRES", "Graphismes, audio, commandes et affichage"},
        {"BONUS & GALERIE", "Tresors collectes, modeles 3D et cinematiques"},
        {"QUITTER", "Quitter vers le bureau Windows"}
    };

    void open_gamepad(SDL_JoystickID instance_id) {
        if (instance_id == 0) return;
        for (SDL_Gamepad *existing : m_gamepads) {
            if (existing && SDL_GetGamepadID(existing) == instance_id) return;
        }
        if (SDL_Gamepad *gp = SDL_OpenGamepad(instance_id)) {
            m_gamepads.push_back(gp);
            const char *name = SDL_GetGamepadName(gp);
            native_log("[native-gamepad] connected: " + std::string(name ? name : "Unknown") + "\n");
        }
    }

    void close_gamepad(SDL_JoystickID instance_id) {
        for (auto it = m_gamepads.begin(); it != m_gamepads.end(); ++it) {
            if (*it && SDL_GetGamepadID(*it) == instance_id) {
                const char *name = SDL_GetGamepadName(*it);
                native_log("[native-gamepad] disconnected: " + std::string(name ? name : "Unknown") + "\n");
                SDL_CloseGamepad(*it);
                m_gamepads.erase(it);
                break;
            }
        }
        if (m_gamepads.empty()) {
            m_stick_x = 0;
            m_stick_y = 0;
        }
    }

    bool start_movie(const std::string &name, const char *audio_override = nullptr) {
        stop_movie(false);
        if (!m_renderer || name.empty()) return false;
        std::string path = name;
        if (path.find('/') == std::string::npos && path.find('\\') == std::string::npos) {
            path = "/app0/u2data/build/main/movie1/ps4/" + path;
        }
        if (path.size() < 4 || path.substr(path.size() - 4) != ".bsf") {
            path += ".bsf";
        }
        if (!m_video_decoder.open(path.c_str())) {
            native_log("[U2 Native Video] failed to open movie: " + path + "\n");
            return false;
        }
        m_video_texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                            m_video_decoder.width(), m_video_decoder.height());
        if (!m_video_texture || !m_video_decoder.next_frame(m_video_rgba)) {
            stop_movie(false);
            return false;
        }
        SDL_UpdateTexture(m_video_texture, nullptr, m_video_rgba.data(), m_video_decoder.width() * 4);
        m_video_accum_sec = 0.0;
        m_video_start_ticks = SDL_GetTicks();
        m_video_frames_shown = 1;
        m_video_playing = true;
        const char *movie_audio = (audio_override && audio_override[0])
            ? audio_override
            : u2::engine::u2_native_ResolveMovieAudioPath(path.c_str());
        if (movie_audio) {
            start_music(movie_audio, false);
            m_video_start_ticks = SDL_GetTicks();
        }
        native_log("[U2 Native Video] playing '" + path + "' (" + std::to_string(m_video_decoder.width()) + "x" +
                   std::to_string(m_video_decoder.height()) + " @ " + std::to_string(int(m_video_decoder.fps())) + " fps)\n");
        return true;
    }

    void update_movie(float /*dt_sec*/) {
        if (!m_video_playing || !m_video_texture) return;
        const double fps = std::max(1.0, m_video_decoder.fps());
        const double elapsed_sec = double(SDL_GetTicks() - m_video_start_ticks) * 0.001;
        const uint64_t target_frames = 1ull + uint64_t(std::max(0.0, elapsed_sec) * fps);
        bool updated = false;
        while (m_video_frames_shown < target_frames) {
            if (!m_video_decoder.next_frame(m_video_rgba)) {
                native_log("[U2 Native Video] playback finished\n");
                stop_movie(true);
                return;
            }
            ++m_video_frames_shown;
            updated = true;
        }
        if (updated) {
            SDL_UpdateTexture(m_video_texture, nullptr, m_video_rgba.data(), m_video_decoder.width() * 4);
        }
    }

    void stop_movie(bool restore_level_music = true) {
        const bool was_playing = m_video_playing;
        m_video_playing = false;
        m_video_accum_sec = 0.0;
        if (m_video_texture) {
            SDL_DestroyTexture(m_video_texture);
            m_video_texture = nullptr;
        }
        m_video_decoder.close();
        m_video_rgba.clear();
        if (was_playing && restore_level_music && !m_async_level_loading && !m_active_level_name.empty()) {
            start_music_for_level(m_active_level_name);
        } else if (was_playing && m_async_level_loading) {
            stop_audio();
        }
    }

    void start_music_for_level(const std::string &level_name) {
        const char *track = u2::engine::u2_native_ResolveLevelMusicPath(level_name.c_str());
        if (track && m_active_audio_track != track) {
            start_music(track, true);
        }
    }

    bool start_music(const std::string &guest_or_host_path, bool loop = true) {
        stop_audio();
        if (m_audio_disabled || guest_or_host_path.empty()) return false;
        if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            native_log("[U2 Native Audio] SDL_INIT_AUDIO unavailable: " + std::string(SDL_GetError()) + "\n");
            return false;
        }
        if (!m_audio_decoder.open(guest_or_host_path.c_str())) {
            native_log("[U2 Native Audio] failed to open XVAG: " + guest_or_host_path + "\n");
            return false;
        }
        SDL_AudioSpec spec{};
        spec.format = SDL_AUDIO_S16;
        spec.channels = int(m_audio_decoder.channels());
        spec.freq = int(m_audio_decoder.sample_rate());
        m_audio_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (!m_audio_stream) {
            native_log("[U2 Native Audio] SDL_OpenAudioDeviceStream failed: " + std::string(SDL_GetError()) + "\n");
            m_audio_decoder.close();
            return false;
        }
        m_audio_loop = loop;
        m_active_audio_track = guest_or_host_path;
        if (!m_audio_muted) SDL_ResumeAudioStreamDevice(m_audio_stream);
        update_audio();
        native_log("[U2 Native Audio] streaming '" + guest_or_host_path + "' (" +
                   std::to_string(spec.freq) + " Hz, " + std::to_string(spec.channels) + " ch)\n");
        return true;
    }

    void update_audio() {
        if (!m_audio_stream || !m_audio_decoder.is_open() || m_audio_muted) return;
        const int target_bytes = int(m_audio_decoder.sample_rate()) * int(m_audio_decoder.channels()) * 2 / 2;
        if (SDL_GetAudioStreamQueued(m_audio_stream) < target_bytes) {
            if (m_audio_decoder.read_pcm(m_audio_pcm_buf, 16, m_audio_loop)) {
                SDL_PutAudioStreamData(m_audio_stream, m_audio_pcm_buf.data(),
                                       int(m_audio_pcm_buf.size() * sizeof(int16_t)));
            }
        }
    }

    void toggle_audio_mute() {
        m_audio_muted = !m_audio_muted;
        if (m_audio_stream) {
            if (m_audio_muted) SDL_PauseAudioStreamDevice(m_audio_stream);
            else SDL_ResumeAudioStreamDevice(m_audio_stream);
        }
        native_log(std::string("[U2 Native Audio] ") + (m_audio_muted ? "muted\n" : "unmuted\n"));
    }

    void stop_audio() {
        if (m_audio_stream) {
            SDL_DestroyAudioStream(m_audio_stream);
            m_audio_stream = nullptr;
        }
        m_audio_decoder.close();
        m_audio_pcm_buf.clear();
        m_active_audio_track.clear();
    }

    u2::engine::JobSystem m_job_system;
    u2::engine::XvagStreamDecoder m_audio_decoder;
    SDL_AudioStream *m_audio_stream{nullptr};
    std::vector<int16_t> m_audio_pcm_buf;
    bool m_audio_muted{false};
    bool m_audio_disabled{false};
    bool m_audio_loop{true};
    std::string m_active_audio_track;
    std::string m_active_level_name;
    u2::engine::BsfVideoDecoder m_video_decoder;
    SDL_Texture *m_video_texture{nullptr};
    std::vector<uint8_t> m_video_rgba;
    bool m_video_playing{false};
    double m_video_accum_sec{0.0};
    uint64_t m_video_start_ticks{0};
    uint64_t m_video_frames_shown{0};
    bool m_async_level_loading{false};
    std::string m_async_target_level;
    std::shared_ptr<TemplePreview::PreparedLevel> m_pending_boot_menu;
    uint64_t m_boot_loading_shown_ticks{0};
    TemplePreview m_temple_preview;
    TitlePreview m_title_preview;
    U2NativeTaskSession m_task_session;
    U2NativeLoadingScreen m_loading_screen;
    std::vector<U2NativeDcScriptPack> m_dc_script_packs;
    std::vector<SDL_Gamepad *> m_gamepads;
    int m_stick_x{0};
    int m_stick_y{0};
    uint64_t m_last_frame_ticks{0};
    bool m_title_visible{true};
    bool m_capture_attempted{false};
    uint64_t m_run_start_ticks{0};
    int m_menu_selected_item{0};
    std::string m_last_action_msg{""};
    uint64_t m_last_action_time{0};
    uint8_t *m_data_buffer{nullptr};
    void *m_alloc_stack{nullptr};
    SDL_Window *m_window{nullptr};
    SDL_Renderer *m_renderer{nullptr};
    bool m_vsync_active{false};
    VulkanSdlPresenterDevice m_vulkan_presenter;
    SDL_Texture *m_splash_texture{nullptr};
    uint8_t m_ucc_app_state[0x100]{};
    bool m_initialized{false};
};

} // namespace u2::standalone
