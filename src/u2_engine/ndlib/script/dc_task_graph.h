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

enum class U2NativeTaskKind {
    Intro,
    Menu,
    Movie,
    Level,
    Other,
};

struct U2NativeTaskCursor {
    uint32_t root_id{0};
    uint32_t subnode_id{0};
    U2NativeTaskKind kind{U2NativeTaskKind::Other};
    std::string root_name;
    std::string subnode_name;
    std::string world_name;
    std::string script_name;
    std::string level_name;
    std::string spawn_name;
    std::string movie_bsf_name;
    uint32_t restore_task_key{0};
    uint32_t chapter_number{0};
};

// Stateful progression controller driven purely by U2NativeTaskGraph (tasks.bin).
class U2NativeTaskSession {
public:
    bool init(U2NativeTaskGraph graph);
    bool is_ready() const noexcept { return m_ready; }
    bool is_finished() const noexcept { return m_finished; }
    const U2NativeTaskGraph &graph() const noexcept { return m_graph; }
    const U2NativeTaskCursor &current() const noexcept { return m_cursor; }

    // Advance to the next subnode (crossing into the next root when reaching END sentinel).
    bool advance();

    bool jump_to_root(std::string_view root_name);
    bool jump_to_task(std::string_view root_name, std::string_view subnode_name);
    bool jump_to_chapter(uint32_t chapter_number);
    bool jump_to_restore_key(uint32_t restore_task_key);

    // Virtual path to the .bsf movie when current() has an associated video (e.g. Movie or main-menu/ndi).
    std::string resolve_movie_virtual_path() const;
    // Virtual path to the .xvag audio when current() has an explicit intro audio track (e.g. main-menu/ndi).
    std::string resolve_movie_audio_virtual_path() const;

private:
    bool set_cursor(const U2NativeTaskRoot &root, const U2NativeTaskSubnode &node);
    bool enter_root(uint32_t root_id);

    U2NativeTaskGraph m_graph;
    U2NativeTaskCursor m_cursor;
    bool m_ready{false};
    bool m_finished{false};
};
