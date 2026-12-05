#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

inline constexpr uint32_t kU2TaskGraphExportId      = 0x6e51b48fu;
inline constexpr uint32_t kU2TaskMoviesExportId     = 0xd6ecfddcu;
inline constexpr uint32_t kU2TaskGraphStartSentinel = 0x9cab8bc3u;
inline constexpr uint32_t kU2TaskGraphEndSentinel   = 0xb02f292du;
inline constexpr uint32_t kU2TaskFlagChapterStart   = 0x00000040u;
inline constexpr uint32_t kU2TaskFlagMenu           = 0x00000800u;

struct U2NativeTaskEdge {
    uint32_t src_id{0};
    uint32_t dst_id{0};
};

struct U2NativeTaskSubnode {
    uint32_t id{0};
    std::string name;
    uint32_t title_string_id{0};
    std::string title_string_name;
    uint32_t level_id{0};
    std::string level_name;
    uint32_t restore_task_key{0};
    uint32_t initial_state{0};
    uint32_t flags{0};
    uint32_t spawn_id{0};
    std::string spawn_name;
    bool has_timing_params{false};
    bool has_aux_params{false};

    bool is_chapter_start() const noexcept {
        return (flags & kU2TaskFlagChapterStart) != 0;
    }
};

struct U2NativeTaskRoot {
    uint32_t id{0};
    std::string name;
    uint32_t world_id{0};
    std::string world_name;
    uint32_t script_id{0};
    std::string script_name;
    std::vector<U2NativeTaskSubnode> subnodes;
    std::vector<U2NativeTaskEdge> edges;
    std::vector<uint32_t> ordered_subnode_ids;
};

struct U2NativeTaskMovieEntry {
    std::string name;
    uint32_t restore_task_key{0};
};

struct U2NativeTaskChapterRef {
    uint32_t chapter_number{0};
    uint32_t root_id{0};
    uint32_t subnode_id{0};
    std::string root_name;
    std::string subnode_name;
    std::string title_string_name;
    uint32_t title_string_id{0};
    std::string level_name;
    std::string spawn_name;
    uint32_t restore_task_key{0};
};

struct U2NativeTaskGraph {
    std::vector<U2NativeTaskRoot> roots;
    std::vector<U2NativeTaskEdge> root_edges;
    std::vector<U2NativeTaskMovieEntry> movies;
    std::vector<U2NativeTaskChapterRef> chapters;
};

// Parse a DC00 tasks.bin buffer (export 0x6e51b48f + optional movie table 0xd6ecfddc).
// Copies all strings/values; retains no pointers to the input buffer.
// On failure, *out is left untouched.
bool u2_native_ParseTaskGraph(const uint8_t *bytes, size_t size, U2NativeTaskGraph *out);

// Load and parse a DC00 tasks.bin file from virtual path (e.g. "/app0/u2data/build/main/dc1/ps4/tasks.bin").
bool u2_native_LoadTaskGraph(const char *tasks_virtual_path, U2NativeTaskGraph *out);

const U2NativeTaskRoot *u2_native_FindTaskRootById(const U2NativeTaskGraph &graph, uint32_t root_id);
const U2NativeTaskRoot *u2_native_FindTaskRootByName(const U2NativeTaskGraph &graph, std::string_view name);
const U2NativeTaskSubnode *u2_native_FindTaskSubnodeById(const U2NativeTaskRoot &root, uint32_t subnode_id);
const U2NativeTaskSubnode *u2_native_FindTaskSubnodeByName(const U2NativeTaskRoot &root, std::string_view name);

bool u2_native_FindTaskByRestoreKey(const U2NativeTaskGraph &graph,
                                    uint32_t restore_key,
                                    const U2NativeTaskRoot **out_root,
                                    const U2NativeTaskSubnode **out_subnode);

std::vector<uint32_t> u2_native_NextTaskRootIds(const U2NativeTaskGraph &graph, uint32_t root_id);
std::vector<uint32_t> u2_native_NextTaskSubnodeIds(const U2NativeTaskRoot &root, uint32_t subnode_id);
std::vector<uint32_t> u2_native_PrevTaskSubnodeIds(const U2NativeTaskRoot &root, uint32_t subnode_id);
