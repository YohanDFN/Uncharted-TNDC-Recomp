#include "dc_task_graph.h"

#include "../../../runtime.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

namespace {

constexpr uint32_t kDc00Magic = 0x44433030u;
constexpr size_t kMaxTaskFileBytes = 16u * 1024u * 1024u;
constexpr uint32_t kMaxRoots = 4096u;
constexpr uint32_t kMaxNodesPerRoot = 4096u;
constexpr uint32_t kMaxEdges = 16384u;
constexpr uint32_t kMaxMovies = 4096u;

uint32_t read_u32(const uint8_t *p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

uint64_t read_u64(const uint8_t *p) {
    uint64_t v = 0;
    std::memcpy(&v, p, 8);
    return v;
}

struct Dc00Reader {
    const uint8_t *data{nullptr};
    size_t size{0};
    uint64_t fixups{0};
    uint32_t mask_size{0};

    bool init(const uint8_t *bytes, size_t len) {
        if (!bytes || len < 0x28 || len > kMaxTaskFileBytes) return false;
        if (read_u32(bytes) != kDc00Magic || read_u32(bytes + 4) != 1u) return false;
        const uint64_t fx = read_u64(bytes + 8);
        if (fx < 0x28 || (fx % 8u) != 0 || fx > len - 4u) return false;
        const uint32_t msz = read_u32(bytes + fx);
        if (msz > len - fx - 4u) return false;
        data = bytes;
        size = len;
        fixups = fx;
        mask_size = msz;
        return true;
    }

    bool fits(uint64_t offset, uint64_t length) const {
        return offset >= 0x20u && offset <= fixups && length <= fixups - offset;
    }

    bool has_reloc(uint64_t slot) const {
        if (slot < 0x10u || (slot % 8u) != 0 || slot > fixups - 8u) return false;
        const uint64_t byte_idx = slot / 64u;
        if (byte_idx >= mask_size) return false;
        return (data[fixups + 4u + byte_idx] & (1u << ((slot / 8u) % 8u))) != 0;
    }

    uint64_t link(uint64_t slot, uint64_t target_length, uint64_t alignment = 8u) const {
        if (!has_reloc(slot)) return 0;
        const uint64_t target = read_u64(data + slot);
        if (alignment != 0 && (target % alignment) != 0) return 0;
        return fits(target, target_length) ? target : 0;
    }

    bool optional_cstr(uint64_t slot, std::string &out) const {
        out.clear();
        if (!has_reloc(slot)) {
            return read_u64(data + slot) == 0;
        }
        const uint64_t off = read_u64(data + slot);
        if (off < 0x20u || off >= fixups) return false;
        const size_t max_len = std::min<size_t>(size_t(fixups - off), 256u);
        const void *nul = std::memchr(data + off, 0, max_len);
        if (!nul) return false;
        const size_t len = size_t(static_cast<const uint8_t *>(nul) - (data + off));
        out.assign(reinterpret_cast<const char *>(data + off), len);
        return true;
    }

    bool read_edges(uint64_t slot, std::vector<U2NativeTaskEdge> &out) const {
        out.clear();
        if (!has_reloc(slot)) {
            return read_u64(data + slot) == 0;
        }
        const uint64_t edge_map = link(slot, 16u);
        if (!edge_map) return false;
        const uint32_t count = read_u32(data + edge_map);
        if (count > kMaxEdges) return false;
        if (count == 0) return true;
        const uint64_t table = link(edge_map + 8u, uint64_t(count) * 8u, 4u);
        if (!table) return false;
        out.reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            const uint64_t at = table + uint64_t(i) * 8u;
            out.push_back({read_u32(data + at), read_u32(data + at + 4u)});
        }
        return true;
    }
};

std::vector<uint32_t> order_from_start(const std::vector<uint32_t> &all_ids,
                                       const std::vector<U2NativeTaskEdge> &edges) {
    std::map<uint32_t, std::vector<uint32_t>> adj;
    for (const auto &e : edges) {
        adj[e.src_id].push_back(e.dst_id);
    }
    std::set<uint32_t> valid(all_ids.begin(), all_ids.end());
    std::set<uint32_t> visited;
    std::vector<uint32_t> ordered;
    ordered.reserve(all_ids.size());

    std::vector<uint32_t> stack;
    stack.push_back(kU2TaskGraphStartSentinel);
    while (!stack.empty()) {
        const uint32_t cur = stack.back();
        stack.pop_back();
        if (!visited.insert(cur).second) continue;
        if (valid.contains(cur)) {
            ordered.push_back(cur);
        }
        const auto it = adj.find(cur);
        if (it != adj.end()) {
            for (auto rit = it->second.rbegin(); rit != it->second.rend(); ++rit) {
                if (!visited.contains(*rit)) {
                    stack.push_back(*rit);
                }
            }
        }
    }
    return ordered;
}

std::vector<uint8_t> read_virtual_file(const char *path) {
    if (!path || !path[0]) return {};
    const int fd = int(runtime_file_open(path, 0, 0));
    if (fd < 0) return {};
    const int64_t len = runtime_file_lseek(fd, 0, 2);
    if (len <= 0 || uint64_t(len) > kMaxTaskFileBytes) {
        runtime_file_close(fd);
        return {};
    }
    std::vector<uint8_t> buf(static_cast<size_t>(len));
    const int64_t got = runtime_file_pread(fd, buf.data(), buf.size(), 0);
    runtime_file_close(fd);
    if (got != len) return {};
    return buf;
}

} // namespace

bool u2_native_ParseTaskGraph(const uint8_t *bytes, size_t size, U2NativeTaskGraph *out) {
    if (!out) return false;
    Dc00Reader r;
    if (!r.init(bytes, size)) return false;

    const uint64_t exports_tbl = r.link(0x10u, 8u);
    if (!exports_tbl || read_u32(bytes + exports_tbl) != 1u) return false;
    const uint32_t export_count = read_u32(bytes + exports_tbl + 4u);
    if (export_count == 0 || export_count > 4096u ||
        !r.fits(exports_tbl + 8u, uint64_t(export_count) * 16u)) {
        return false;
    }

    uint64_t graph_off = 0;
    uint64_t movies_off = 0;
    for (uint32_t i = 0; i < export_count; ++i) {
        const uint64_t entry = exports_tbl + 8u + uint64_t(i) * 16u;
        const uint32_t eid = read_u32(bytes + entry);
        if (eid == kU2TaskGraphExportId) {
            if (graph_off != 0) return false;
            graph_off = r.link(entry + 8u, 16u);
            if (!graph_off) return false;
        } else if (eid == kU2TaskMoviesExportId) {
            movies_off = r.link(entry + 8u, 16u);
        }
    }
    if (!graph_off) return false;

    const uint64_t roots_map = r.link(graph_off, 16u);
    if (!roots_map) return false;
    const uint32_t root_count = read_u32(bytes + roots_map);
    if (root_count == 0 || root_count > kMaxRoots) return false;
    const uint64_t root_pairs = r.link(roots_map + 8u, uint64_t(root_count) * 16u);
    if (!root_pairs) return false;

    U2NativeTaskGraph result;
    if (!r.read_edges(graph_off + 8u, result.root_edges)) return false;

    std::map<uint32_t, U2NativeTaskRoot> root_by_id;
    std::vector<uint32_t> raw_root_order;
    raw_root_order.reserve(root_count);

    for (uint32_t i = 0; i < root_count; ++i) {
        const uint64_t pair_at = root_pairs + uint64_t(i) * 16u;
        const uint32_t root_id = read_u32(bytes + pair_at);
        const uint64_t root_off = r.link(pair_at + 8u, 0x48u);
        if (!root_off || read_u32(bytes + root_off + 8u) != root_id) return false;
        if (root_by_id.contains(root_id)) return false;

        U2NativeTaskRoot root;
        root.id = root_id;
        if (!r.optional_cstr(root_off + 0x00u, root.name)) return false;
        if (!r.optional_cstr(root_off + 0x10u, root.world_name)) return false;
        root.world_id = read_u32(bytes + root_off + 0x18u);
        if (!r.optional_cstr(root_off + 0x20u, root.script_name)) return false;
        root.script_id = read_u32(bytes + root_off + 0x28u);

        if (!r.read_edges(root_off + 0x38u, root.edges)) return false;

        const uint64_t nodes_map = r.link(root_off + 0x30u, 16u);
        if (!nodes_map) return false;
        const uint32_t node_count = read_u32(bytes + nodes_map);
        if (node_count > kMaxNodesPerRoot) return false;

        std::map<uint32_t, U2NativeTaskSubnode> node_by_id;
        std::vector<uint32_t> raw_node_order;
        raw_node_order.reserve(node_count);

        if (node_count > 0) {
            const uint64_t node_pairs = r.link(nodes_map + 8u, uint64_t(node_count) * 16u);
            if (!node_pairs) return false;
            for (uint32_t j = 0; j < node_count; ++j) {
                const uint64_t np = node_pairs + uint64_t(j) * 16u;
                const uint32_t node_id = read_u32(bytes + np);
                const uint64_t node_off = r.link(np + 8u, 0x60u);
                if (!node_off || read_u32(bytes + node_off + 8u) != node_id) return false;
                if (node_by_id.contains(node_id)) return false;

                U2NativeTaskSubnode node;
                node.id = node_id;
                if (!r.optional_cstr(node_off + 0x00u, node.name)) return false;
                if (!r.optional_cstr(node_off + 0x10u, node.title_string_name)) return false;
                node.title_string_id = read_u32(bytes + node_off + 0x18u);
                if (!r.optional_cstr(node_off + 0x20u, node.level_name)) return false;
                node.level_id = read_u32(bytes + node_off + 0x28u);
                node.restore_task_key = read_u32(bytes + node_off + 0x30u);

                const uint64_t state_ptr = r.link(node_off + 0x38u, 4u, 4u);
                if (!state_ptr) return false;
                node.initial_state = read_u32(bytes + state_ptr);

                node.has_timing_params = r.has_reloc(node_off + 0x40u);
                node.flags = read_u32(bytes + node_off + 0x48u);

                if (r.has_reloc(node_off + 0x50u)) {
                    const uint64_t spawn_ptr = r.link(node_off + 0x50u, 0x10u);
                    if (!spawn_ptr) return false;
                    if (!r.optional_cstr(spawn_ptr + 0x00u, node.spawn_name)) return false;
                    node.spawn_id = read_u32(bytes + spawn_ptr + 0x08u);
                }
                node.has_aux_params = r.has_reloc(node_off + 0x58u);

                raw_node_order.push_back(node_id);
                node_by_id.emplace(node_id, std::move(node));
            }
        }

        root.ordered_subnode_ids = order_from_start(raw_node_order, root.edges);
        std::set<uint32_t> placed;
        root.subnodes.reserve(node_count);
        for (uint32_t nid : root.ordered_subnode_ids) {
            if (placed.insert(nid).second) {
                root.subnodes.push_back(std::move(node_by_id.at(nid)));
            }
        }
        for (uint32_t nid : raw_node_order) {
            if (placed.insert(nid).second) {
                root.subnodes.push_back(std::move(node_by_id.at(nid)));
            }
        }

        raw_root_order.push_back(root_id);
        root_by_id.emplace(root_id, std::move(root));
    }

    const auto ordered_root_ids = order_from_start(raw_root_order, result.root_edges);
    std::set<uint32_t> placed_roots;
    result.roots.reserve(root_count);
    for (uint32_t rid : ordered_root_ids) {
        if (placed_roots.insert(rid).second) {
            result.roots.push_back(std::move(root_by_id.at(rid)));
        }
    }
    for (uint32_t rid : raw_root_order) {
        if (placed_roots.insert(rid).second) {
            result.roots.push_back(std::move(root_by_id.at(rid)));
        }
    }

    // Collect chapters in graph progression order (flags & 0x40).
    uint32_t chapter_num = 0;
    for (const auto &root : result.roots) {
        for (const auto &node : root.subnodes) {
            if (node.is_chapter_start()) {
                ++chapter_num;
                result.chapters.push_back({
                    chapter_num,
                    root.id,
                    node.id,
                    root.name,
                    node.name,
                    node.title_string_name,
                    node.title_string_id,
                    node.level_name,
                    node.spawn_name,
                    node.restore_task_key,
                });
            }
        }
    }

    // Optional movie table (export 0xd6ecfddc).
    if (movies_off != 0) {
        const uint32_t movie_count = read_u32(bytes + movies_off);
        if (movie_count > kMaxMovies) return false;
        if (movie_count > 0) {
            const uint64_t movie_arr = r.link(movies_off + 8u, uint64_t(movie_count) * 16u);
            if (!movie_arr) return false;
            result.movies.reserve(movie_count);
            for (uint32_t i = 0; i < movie_count; ++i) {
                const uint64_t entry = movie_arr + uint64_t(i) * 16u;
                U2NativeTaskMovieEntry mv;
                if (!r.optional_cstr(entry + 0x00u, mv.name)) return false;
                mv.restore_task_key = read_u32(bytes + entry + 0x08u);
                result.movies.push_back(std::move(mv));
            }
        }
    }

    *out = std::move(result);
    return true;
}

bool u2_native_LoadTaskGraph(const char *tasks_virtual_path, U2NativeTaskGraph *out) {
    if (!out) return false;
    const auto buf = read_virtual_file(tasks_virtual_path);
    if (buf.empty()) return false;
    return u2_native_ParseTaskGraph(buf.data(), buf.size(), out);
}

const U2NativeTaskRoot *u2_native_FindTaskRootById(const U2NativeTaskGraph &graph, uint32_t root_id) {
    for (const auto &r : graph.roots) {
        if (r.id == root_id) return &r;
    }
    return nullptr;
}

const U2NativeTaskRoot *u2_native_FindTaskRootByName(const U2NativeTaskGraph &graph, std::string_view name) {
    for (const auto &r : graph.roots) {
        if (r.name == name) return &r;
    }
    return nullptr;
}

const U2NativeTaskSubnode *u2_native_FindTaskSubnodeById(const U2NativeTaskRoot &root, uint32_t subnode_id) {
    for (const auto &n : root.subnodes) {
        if (n.id == subnode_id) return &n;
    }
    return nullptr;
}

const U2NativeTaskSubnode *u2_native_FindTaskSubnodeByName(const U2NativeTaskRoot &root, std::string_view name) {
    for (const auto &n : root.subnodes) {
        if (n.name == name) return &n;
    }
    return nullptr;
}

bool u2_native_FindTaskByRestoreKey(const U2NativeTaskGraph &graph,
                                    uint32_t restore_key,
                                    const U2NativeTaskRoot **out_root,
                                    const U2NativeTaskSubnode **out_subnode) {
    if (restore_key == 0) return false;
    for (const auto &r : graph.roots) {
        for (const auto &n : r.subnodes) {
            if (n.restore_task_key == restore_key) {
                if (out_root) *out_root = &r;
                if (out_subnode) *out_subnode = &n;
                return true;
            }
        }
    }
    return false;
}

std::vector<uint32_t> u2_native_NextTaskRootIds(const U2NativeTaskGraph &graph, uint32_t root_id) {
    std::vector<uint32_t> next;
    for (const auto &e : graph.root_edges) {
        if (e.src_id == root_id) next.push_back(e.dst_id);
    }
    return next;
}

std::vector<uint32_t> u2_native_NextTaskSubnodeIds(const U2NativeTaskRoot &root, uint32_t subnode_id) {
    std::vector<uint32_t> next;
    for (const auto &e : root.edges) {
        if (e.src_id == subnode_id) next.push_back(e.dst_id);
    }
    return next;
}

std::vector<uint32_t> u2_native_PrevTaskSubnodeIds(const U2NativeTaskRoot &root, uint32_t subnode_id) {
    std::vector<uint32_t> prev;
    for (const auto &e : root.edges) {
        if (e.dst_id == subnode_id) prev.push_back(e.src_id);
    }
    return prev;
}

namespace {

bool is_movie_restore_key(const U2NativeTaskGraph &graph, uint32_t restore_key) {
    if (restore_key == 0) return false;
    for (const auto &mv : graph.movies) {
        if (mv.restore_task_key == restore_key) return true;
    }
    return false;
}

std::string derive_movie_bsf_name(const U2NativeTaskSubnode &node) {
    constexpr std::string_view kPrefix = "movie-";
    if (node.name.size() > kPrefix.size() &&
        std::string_view(node.name).substr(0, kPrefix.size()) == kPrefix) {
        return node.name.substr(kPrefix.size()) + ".bsf";
    }
    return {};
}

U2NativeTaskKind classify_task(const U2NativeTaskGraph &graph,
                               const U2NativeTaskRoot &root,
                               const U2NativeTaskSubnode &node) {
    if ((node.flags & kU2TaskFlagMenu) != 0 ||
        (root.name == "main-menu" && node.level_name == "menu")) {
        return U2NativeTaskKind::Menu;
    }
    if (is_movie_restore_key(graph, node.restore_task_key) ||
        node.name.rfind("movie-", 0) == 0 ||
        node.name.rfind("bonus-movie-", 0) == 0) {
        return U2NativeTaskKind::Movie;
    }
    if (root.name == "pre-game" || (root.name == "main-menu" && node.level_name.empty())) {
        return U2NativeTaskKind::Intro;
    }
    if (!node.level_name.empty()) {
        return U2NativeTaskKind::Level;
    }
    return U2NativeTaskKind::Other;
}

uint32_t resolve_chapter_number(const U2NativeTaskGraph &graph, uint32_t root_id, uint32_t subnode_id) {
    uint32_t current = 0;
    for (const auto &r : graph.roots) {
        for (const auto &n : r.subnodes) {
            if (n.is_chapter_start()) ++current;
            if (r.id == root_id && n.id == subnode_id) return current;
        }
    }
    return 0;
}

} // namespace

bool U2NativeTaskSession::set_cursor(const U2NativeTaskRoot &root, const U2NativeTaskSubnode &node) {
    U2NativeTaskCursor cur;
    cur.root_id = root.id;
    cur.subnode_id = node.id;
    cur.kind = classify_task(m_graph, root, node);
    cur.root_name = root.name;
    cur.subnode_name = node.name;
    cur.world_name = root.world_name;
    cur.script_name = root.script_name;
    cur.level_name = node.level_name;
    cur.spawn_name = node.spawn_name;
    if (cur.kind == U2NativeTaskKind::Movie) {
        cur.movie_bsf_name = derive_movie_bsf_name(node);
    }
    cur.restore_task_key = node.restore_task_key;
    cur.chapter_number = resolve_chapter_number(m_graph, root.id, node.id);
    m_cursor = std::move(cur);
    m_ready = true;
    m_finished = false;
    return true;
}

bool U2NativeTaskSession::enter_root(uint32_t root_id) {
    std::set<uint32_t> visited;
    uint32_t cur_root_id = root_id;
    while (cur_root_id != 0 && cur_root_id != kU2TaskGraphEndSentinel) {
        if (!visited.insert(cur_root_id).second) return false;
        const auto *root = u2_native_FindTaskRootById(m_graph, cur_root_id);
        if (root && !root->subnodes.empty()) {
            const auto first_ids = u2_native_NextTaskSubnodeIds(*root, kU2TaskGraphStartSentinel);
            for (uint32_t nid : first_ids) {
                if (const auto *node = u2_native_FindTaskSubnodeById(*root, nid)) {
                    return set_cursor(*root, *node);
                }
            }
            return set_cursor(*root, root->subnodes.front());
        }
        const auto next_roots = u2_native_NextTaskRootIds(m_graph, cur_root_id);
        cur_root_id = next_roots.empty() ? 0 : next_roots.front();
    }
    m_finished = true;
    return false;
}

bool U2NativeTaskSession::init(U2NativeTaskGraph graph) {
    if (graph.roots.empty()) return false;
    m_graph = std::move(graph);
    m_cursor = {};
    m_ready = false;
    m_finished = false;
    const auto start_roots = u2_native_NextTaskRootIds(m_graph, kU2TaskGraphStartSentinel);
    if (!start_roots.empty() && enter_root(start_roots.front())) {
        return true;
    }
    for (const auto &r : m_graph.roots) {
        if (!r.subnodes.empty()) {
            return set_cursor(r, r.subnodes.front());
        }
    }
    return false;
}

bool U2NativeTaskSession::advance() {
    if (!m_ready || m_finished) return false;
    const auto *root = u2_native_FindTaskRootById(m_graph, m_cursor.root_id);
    if (!root) return false;
    const auto next_nodes = u2_native_NextTaskSubnodeIds(*root, m_cursor.subnode_id);
    for (uint32_t nid : next_nodes) {
        if (nid == kU2TaskGraphEndSentinel) {
            const auto next_roots = u2_native_NextTaskRootIds(m_graph, root->id);
            if (next_roots.empty()) {
                m_finished = true;
                return false;
            }
            return enter_root(next_roots.front());
        }
        if (const auto *node = u2_native_FindTaskSubnodeById(*root, nid)) {
            return set_cursor(*root, *node);
        }
    }
    const auto next_roots = u2_native_NextTaskRootIds(m_graph, root->id);
    if (!next_roots.empty()) {
        return enter_root(next_roots.front());
    }
    m_finished = true;
    return false;
}

bool U2NativeTaskSession::jump_to_root(std::string_view root_name) {
    if (!m_ready) return false;
    const auto *root = u2_native_FindTaskRootByName(m_graph, root_name);
    if (!root) return false;
    return enter_root(root->id);
}

bool U2NativeTaskSession::jump_to_task(std::string_view root_name, std::string_view subnode_name) {
    if (!m_ready) return false;
    const auto *root = u2_native_FindTaskRootByName(m_graph, root_name);
    if (!root) return false;
    const auto *node = u2_native_FindTaskSubnodeByName(*root, subnode_name);
    if (!node) return false;
    return set_cursor(*root, *node);
}

bool U2NativeTaskSession::jump_to_chapter(uint32_t chapter_number) {
    if (!m_ready || chapter_number == 0 || chapter_number > m_graph.chapters.size()) return false;
    const auto &ch = m_graph.chapters[chapter_number - 1];
    const auto *root = u2_native_FindTaskRootById(m_graph, ch.root_id);
    if (!root) return false;
    const auto *node = u2_native_FindTaskSubnodeById(*root, ch.subnode_id);
    if (!node) return false;
    return set_cursor(*root, *node);
}

bool U2NativeTaskSession::jump_to_restore_key(uint32_t restore_task_key) {
    if (!m_ready || restore_task_key == 0) return false;
    const U2NativeTaskRoot *root = nullptr;
    const U2NativeTaskSubnode *node = nullptr;
    if (!u2_native_FindTaskByRestoreKey(m_graph, restore_task_key, &root, &node) || !root || !node) {
        return false;
    }
    return set_cursor(*root, *node);
}

std::string U2NativeTaskSession::resolve_movie_virtual_path() const {
    if (!m_ready) return {};
    if (m_cursor.kind == U2NativeTaskKind::Intro && m_cursor.subnode_name == "ndi") {
        return "/app0/shareddata/movies/ps4/sce-ndi-logos.bsf";
    }
    if (m_cursor.kind != U2NativeTaskKind::Movie || m_cursor.movie_bsf_name.empty()) {
        return {};
    }
    return std::string("/app0/u2data/build/main/movie1/ps4/") + m_cursor.movie_bsf_name;
}

std::string U2NativeTaskSession::resolve_movie_audio_virtual_path() const {
    if (!m_ready) return {};
    if (m_cursor.kind == U2NativeTaskKind::Intro && m_cursor.subnode_name == "ndi") {
        return "/app0/shareddata/sound/sce-ndi-logos.xvag";
    }
    return {};
}
