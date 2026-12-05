#include "dc_script_loader.h"
#include "dc_symbol_registry.h"

#include "../../../runtime.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>

struct U2ScriptCodeC {
    const uint8_t *bytecode;
    const uint64_t *constants;
};

extern "C" int64_t __attribute__((sysv_abi)) detour_EvalEx(const U2ScriptCodeC *code, int32_t argc, const uint64_t *args);

namespace {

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

constexpr uint32_t kDcWaitSymbol = 0x568EAB14u;
constexpr float kSecondsPerScriptTick = std::bit_cast<float>(0x3b5a740eu);

float script_seconds(int32_t game_tick) {
    return static_cast<float>(game_tick) * kSecondsPerScriptTick;
}

float wait_deadline(int32_t game_tick, float seconds) {
    // The ELF rounds the multiply and the add separately.
#pragma clang fp contract(off)
    return script_seconds(game_tick) + seconds;
}

} // namespace

bool u2_native_ParseDcScriptPack(const uint8_t *bytes, size_t size, U2NativeDcScriptPack *out) {
    if (!bytes || size < 0x28 || !out) return false;
    // DC00 magic ("00CD" in little-endian u32 = 0x44433030)
    if (read_u32(bytes) != 0x44433030u) return false;

    const uint64_t fixup_offset = read_u64(bytes + 0x08);
    const uint64_t table_offset = read_u64(bytes + 0x10);
    if (table_offset < 0x20 || table_offset > size - 8 || fixup_offset > size) return false;

    const uint32_t count = read_u32(bytes + table_offset + 4);
    const uint64_t entries_start = table_offset + 8;
    if (count == 0 || count > (size - entries_start) / 16) return false;

    U2NativeDcScriptPack result;
    result.data.assign(bytes, bytes + size);
    result.entries.reserve(count);

    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t pair_off = entries_start + uint64_t(i) * 16;
        const uint32_t sym_id = read_u32(bytes + pair_off);
        const uint64_t code_off = read_u64(bytes + pair_off + 8);
        if (code_off < 0x20 || code_off > size - 16) return false;

        const uint64_t bc_off = read_u64(bytes + code_off);
        const uint64_t const_off = read_u64(bytes + code_off + 8);
        if (bc_off < 0x20 || bc_off > size - 4) return false;
        if (const_off != 0 && (const_off < 0x20 || const_off > size - 8)) return false;

        result.entries.push_back({sym_id, bc_off, const_off});
    }

    *out = std::move(result);
    return true;
}

namespace {

std::vector<uint8_t> read_dc_file(const char *virtual_path) {
    if (!virtual_path || !*virtual_path) return {};
    const int fd = runtime_file_open(virtual_path, 0, 0);
    if (fd < 0) return {};
    struct Close {
        int fd;
        ~Close() { runtime_file_close(fd); }
    } closer{fd};

    const int64_t file_size = runtime_file_lseek(fd, 0, 2);
    if (file_size < 0x28 || file_size > 16 * 1024 * 1024) return {};
    std::vector<uint8_t> buf(static_cast<size_t>(file_size));
    if (runtime_file_pread(fd, buf.data(), size_t(file_size), 0) != file_size) return {};
    return buf;
}

struct DcStateActionLocation {
    uint64_t fixups{0};
    uint64_t bc{0};
    uint64_t pool{0};
};

std::optional<DcStateActionLocation> find_state_action_code(
    std::span<const uint8_t> bytes, uint32_t root_id, uint32_t record_id,
    size_t op_count, uint64_t pool_min_size) {
    if (bytes.size() < 0x28 || read_u32(bytes.data()) != 0x44433030u) return {};
    const uint64_t fixups = read_u64(bytes.data() + 8);
    if (fixups < 0x28 || fixups > bytes.size() - 4) return {};
    const size_t mask_size = read_u32(bytes.data() + fixups);
    if (mask_size > bytes.size() - fixups - 4) return {};

    const auto fits = [fixups](uint64_t offset, uint64_t length) {
        return offset >= 0x10 && offset <= fixups && length <= fixups - offset;
    };
    const auto link = [&](uint64_t slot, uint64_t target_size, uint64_t alignment = 8) -> uint64_t {
        if (slot % 8 || !fits(slot, 8) || slot / 64 >= mask_size) return 0;
        if ((bytes[fixups + 4 + slot / 64] & (1u << ((slot / 8) % 8))) == 0) return 0;
        const uint64_t target = read_u64(bytes.data() + slot);
        return target % alignment == 0 && fits(target, target_size) ? target : 0;
    };
    const auto find_pair = [&](uint64_t start, uint32_t count, uint32_t id) -> uint64_t {
        if (!fits(start, uint64_t(count) * 16)) return 0;
        for (uint32_t i = 0; i < count; ++i) {
            const uint64_t pair = start + uint64_t(i) * 16;
            if (read_u32(bytes.data() + pair) == id) return pair;
        }
        return 0;
    };

    const uint64_t table = link(0x10, 8);
    if (!table || read_u32(bytes.data() + table) != 1) return {};
    const uint64_t pair = find_pair(table + 8, read_u32(bytes.data() + table + 4), root_id);
    const uint64_t root = pair ? link(pair + 8, 0x40) : 0;
    if (!root || read_u32(bytes.data() + root + 0x3c) != 0x45c51f9f) return {}; // state-script
    const uint32_t record_count = read_u32(bytes.data() + root + 0x28);
    const uint64_t records = link(root + 0x30, uint64_t(record_count) * 16);
    const uint64_t record = records ? find_pair(records, record_count, record_id) : 0;
    if (!record || read_u32(bytes.data() + record + 4) == 0) return {};
    const uint64_t first = link(record + 8, 0x18);
    const uint64_t entry = first ? link(first + 0x10, 0x18) : 0;
    if (!entry || read_u32(bytes.data() + entry) != 1 ||
        read_u32(bytes.data() + entry + 0x14) != 0x3b5fa3e9) return {}; // ss-track-group
    const uint64_t actions = link(entry + 8, 0x18);
    if (!actions || read_u32(bytes.data() + actions) != 0x87f13bc2 || // main
        read_u32(bytes.data() + actions + 0x14) != 0x1ed2e0a2) return {}; // array
    const uint32_t action_count = read_u32(bytes.data() + actions + 4);
    const uint64_t first_action = action_count ? link(actions + 8, uint64_t(action_count) * 16) : 0;
    const uint64_t code = first_action ? link(first_action + 8, 16) : 0;
    if (!code) return {};

    const uint64_t bc = link(code, op_count * 4, 4);
    const uint64_t pool = link(code + 8, pool_min_size);
    if (!bc || !pool || bc + op_count * 4 > pool) return {};
    return DcStateActionLocation{fixups, bc, pool};
}

std::optional<U2NativeDcScriptEntry> find_state_wait(std::span<const uint8_t> bytes,
                                                     uint32_t root_id, uint32_t record_id) {
    constexpr std::array<uint8_t, 5> opcodes{0x15, 0x40, 0x16, 0x1c, 0x00};
    const auto loc = find_state_action_code(bytes, root_id, record_id, opcodes.size(), 16);
    if (!loc || read_u32(bytes.data() + loc->pool) != kDcWaitSymbol) return {};
    for (size_t i = 0; i < opcodes.size(); ++i) {
        if (bytes[loc->bc + 4 * i] != opcodes[i]) return {};
    }
    return U2NativeDcScriptEntry{0, loc->bc, loc->pool, opcodes.size() * 4, 16};
}

} // namespace

bool u2_native_LoadDcScriptPack(const char *virtual_path, U2NativeDcScriptPack *out) {
    if (!out) return false;
    const auto buf = read_dc_file(virtual_path);
    return u2_native_ParseDcScriptPack(buf.data(), buf.size(), out);
}

bool u2_native_ParseDcTaskSubnode(const uint8_t *bytes, size_t size, uint32_t root_id,
    uint32_t subnode_id, U2NativeDcTaskSubnode *out) {
    if (!out || !bytes || size < 0x28 || size > 16 * 1024 * 1024 ||
        read_u32(bytes) != 0x44433030u) return false;
    const uint64_t fixups = read_u64(bytes + 8);
    if (fixups < 0x28 || fixups % 8 || fixups > size - 4) return false;
    const uint32_t mask_size = read_u32(bytes + fixups);
    if (mask_size > size - fixups - 4) return false;
    const auto fits = [fixups](uint64_t offset, uint64_t length) {
        return offset >= 0x20 && offset <= fixups && length <= fixups - offset;
    };
    const auto link = [&](uint64_t slot, uint64_t length, uint64_t alignment = 8) -> uint64_t {
        if (slot < 0x10 || slot % 8 || slot > fixups - 8 || slot / 64 >= mask_size ||
            !(bytes[fixups + 4 + slot / 64] & (1u << ((slot / 8) % 8)))) return 0;
        const uint64_t target = read_u64(bytes + slot);
        return target % alignment == 0 && fits(target, length) ? target : 0;
    };
    const auto pair = [&](uint64_t start, uint32_t count, uint32_t id) -> uint64_t {
        if (start % 8 || !count || !fits(start, uint64_t(count) * 16)) return 0;
        for (uint32_t i = 0; i < count; ++i) {
            const uint64_t at = start + uint64_t(i) * 16;
            // Match the ordered lookup in the C68 diagnostic reader. The
            // serialized span can contain later words equal to this ID.
            if (read_u32(bytes + at) == id) return at;
        }
        return 0;
    };
    const uint64_t exports = link(0x10, 8);
    if (!exports || read_u32(bytes + exports) != 1) return false;
    const uint64_t exported = pair(exports + 8, read_u32(bytes + exports + 4), 0x6e51b48f);
    const uint64_t map = exported ? link(exported + 8, 16) : 0;
    if (!map) return false;
    const uint32_t root_count = read_u32(bytes + map);
    const uint64_t roots = link(map + 8, uint64_t(root_count) * 16);
    const uint64_t root_pair = roots ? pair(roots, root_count, root_id) : 0;
    const uint64_t root = root_pair ? link(root_pair + 8, 0x40) : 0;
    if (!root || read_u32(bytes + root + 8) != root_id) return false;
    const uint64_t children_map = link(root + 0x30, 16);
    if (!children_map) return false;
    const uint32_t child_count = read_u32(bytes + children_map);
    const uint64_t children = link(children_map + 8, uint64_t(child_count) * 16);
    const uint64_t child_pair = children ? pair(children, child_count, subnode_id) : 0;
    const uint64_t node = child_pair ? link(child_pair + 8, 0x40) : 0;
    if (!node || read_u32(bytes + node + 8) != subnode_id) return false;
    const uint64_t state = link(node + 0x38, 4, 4);
    if (!state) return false;

    std::vector<U2NativeDcTaskPrerequisite> prerequisites;
    const auto add_prereq_subnode = [&](uint64_t sub_children, uint32_t sub_count, uint32_t target_id) -> bool {
        const uint64_t prereq_pair = sub_children ? pair(sub_children, sub_count, target_id) : 0;
        if (!prereq_pair) return true; // Matches 0xA5D7FA / 0xA5E7E0: missing ID is skipped.
        const uint64_t prereq_node = link(prereq_pair + 8, 0x40);
        if (!prereq_node || read_u32(bytes + prereq_node + 8) != target_id) return false;
        const uint64_t prereq_state = link(prereq_node + 0x38, 4, 4);
        if (!prereq_state) return false;
        prerequisites.push_back({target_id, read_u32(bytes + prereq_state)});
        return true;
    };
    std::vector<uint32_t> visited_roots;
    const auto collect_inter_root_prereqs = [&](auto &self, uint64_t cur_root, uint32_t cur_root_id) -> bool {
        if (!fits(cur_root, 0x48)) return false;
        const uint64_t parent_graph = link(cur_root + 0x40, 16);
        if (!parent_graph) return false;
        const uint64_t g_roots_map = link(parent_graph, 16);
        const uint64_t g_edges_map = link(parent_graph + 8, 16);
        if (!g_roots_map || !g_edges_map) return false;
        const uint32_t g_root_count = read_u32(bytes + g_roots_map);
        const uint64_t g_roots = g_root_count ? link(g_roots_map + 8, uint64_t(g_root_count) * 16) : 0;
        if (g_root_count && !g_roots) return false;
        const uint32_t g_edge_count = read_u32(bytes + g_edges_map);
        if (!g_edge_count) return true;
        const uint64_t g_edges = link(g_edges_map + 8, uint64_t(g_edge_count) * 8, 4);
        if (!g_edges) return false;
        if (std::find(visited_roots.begin(), visited_roots.end(), cur_root_id) != visited_roots.end()) return true;
        visited_roots.push_back(cur_root_id);
        for (uint32_t gi = 0; gi < g_edge_count; ++gi) {
            const uint64_t ge = g_edges + uint64_t(gi) * 8;
            if (read_u32(bytes + ge + 4) != cur_root_id) continue;
            const uint32_t src_root_id = read_u32(bytes + ge);
            const uint64_t src_root_pair = g_roots ? pair(g_roots, g_root_count, src_root_id) : 0;
            if (!src_root_pair) continue;
            const uint64_t src_root = link(src_root_pair + 8, 0x40);
            if (!src_root || read_u32(bytes + src_root + 8) != src_root_id) return false;
            const uint64_t src_edge_table = link(src_root + 0x38, 16);
            if (!src_edge_table) return false;
            const uint32_t src_edge_count = read_u32(bytes + src_edge_table);
            if (!src_edge_count) continue;
            const uint64_t src_edges = link(src_edge_table + 8, uint64_t(src_edge_count) * 8, 4);
            if (!src_edges) return false;
            const uint64_t src_children_map = link(src_root + 0x30, 16);
            if (!src_children_map) return false;
            const uint32_t src_child_count = read_u32(bytes + src_children_map);
            const uint64_t src_children = src_child_count ? link(src_children_map + 8, uint64_t(src_child_count) * 16) : 0;
            if (src_child_count && !src_children) return false;
            for (uint32_t se = 0; se < src_edge_count; ++se) {
                const uint64_t edge_at = src_edges + uint64_t(se) * 8;
                if (read_u32(bytes + edge_at + 4) != 0xb02f292du) continue;
                const uint32_t e_src = read_u32(bytes + edge_at);
                if (e_src == 0x9cab8bc3u || e_src == 0xb02f292du) {
                    if (!self(self, src_root, src_root_id)) return false;
                } else {
                    if (!add_prereq_subnode(src_children, src_child_count, e_src)) return false;
                }
            }
        }
        return true;
    };

    const uint64_t edge_slot = root + 0x38;
    const bool has_edge_reloc = edge_slot < fixups && (edge_slot / 64) < mask_size &&
        (bytes[fixups + 4 + edge_slot / 64] & (1u << ((edge_slot / 8) % 8)));
    if (has_edge_reloc || read_u64(bytes + edge_slot) != 0) {
        const uint64_t edge_table = link(edge_slot, 16);
        if (!edge_table) return false;
        const uint32_t edge_count = read_u32(bytes + edge_table);
        if (edge_count > 0) {
            const uint64_t edges = link(edge_table + 8, uint64_t(edge_count) * 8, 4);
            if (!edges) return false;
            for (uint32_t i = 0; i < edge_count; ++i) {
                const uint64_t edge = edges + uint64_t(i) * 8;
                const uint32_t src_id = read_u32(bytes + edge);
                const uint32_t dst_id = read_u32(bytes + edge + 4);
                if (dst_id != subnode_id) continue;
                if (src_id == 0x9cab8bc3u || src_id == 0xb02f292du) {
                    if (!collect_inter_root_prereqs(collect_inter_root_prereqs, root, root_id)) return false;
                    continue;
                }
                if (!add_prereq_subnode(children, child_count, src_id)) return false;
            }
        }
    }

    *out = {root_id, subnode_id, read_u32(bytes + node + 0x28), read_u32(bytes + state),
        std::move(prerequisites)};
    return true;
}

bool u2_native_LoadDcTaskSubnode(const char *path, uint32_t root_id,
    uint32_t subnode_id, U2NativeDcTaskSubnode *out) {
    if (!out) return false;
    const auto bytes = read_dc_file(path);
    return u2_native_ParseDcTaskSubnode(bytes.data(), bytes.size(), root_id, subnode_id, out);
}

bool u2_native_ParseDcMuseumInitialGate(const uint8_t *bytes, size_t size,
    U2NativeDcMuseumInitialGate *out) {
    if (!out || !bytes || size > 16 * 1024 * 1024) return false;
    constexpr uint32_t root_id = 0xc3430824, initial_state_id = 0x167d4e25;
    constexpr std::array<uint8_t, 20> opcodes{
        0x15, 0x42, 0x16, 0x1c, 0x2f,
        0x15, 0x42, 0x16, 0x1c, 0x2f,
        0x15, 0x42, 0x16, 0x1c, 0x2f,
        0x15, 0x42, 0x16, 0x1c, 0x00,
    };
    const auto loc = find_state_action_code(
        std::span<const uint8_t>(bytes, size), root_id, initial_state_id, opcodes.size(), 0x38);
    if (!loc) return false;
    for (size_t i = 0; i < opcodes.size(); ++i) {
        if (bytes[loc->bc + 4 * i] != opcodes[i]) return false;
    }
    if (read_u32(bytes + loc->pool) != 0x4553458fu ||        // levels-fully-spawned?
        read_u32(bytes + loc->pool + 0x10) != 0xa93d2926u || // object-spawned?
        read_u32(bytes + loc->pool + 0x28) != 0xc2c05f3au)   // go
        return false;
    *out = {
        root_id,
        initial_state_id,
        read_u32(bytes + loc->pool + 0x08),
        read_u32(bytes + loc->pool + 0x18),
        read_u32(bytes + loc->pool + 0x20),
        read_u32(bytes + loc->pool + 0x30),
    };
    return true;
}

bool u2_native_LoadDcMuseumInitialGate(const char *museum_path,
    U2NativeDcMuseumInitialGate *out) {
    if (!out) return false;
    const auto bytes = read_dc_file(museum_path);
    return u2_native_ParseDcMuseumInitialGate(bytes.data(), bytes.size(), out);
}

bool u2_native_InitDcMuseumTaskScene(U2NativeDcMuseumTaskScene &scene, const char *tasks_path) {
    if (scene.task || scene.state_id != 0x3ed2be7a) return false;
    U2NativeDcTaskSubnode task;
    if (!u2_native_LoadDcTaskSubnode(tasks_path, 0x6577a65a, 0xba5c7494, &task) ||
        task.zone_id != 0x9eb59025 || task.initial_state != 0) return false;
    scene.prerequisite_states = task.prerequisites;
    scene.task = std::move(task);
    scene.progression_state = scene.task->initial_state;
    return true;
}

bool u2_native_InitDcMuseumTaskSceneFromStart(U2NativeDcMuseumTaskScene &scene,
    const char *tasks_path, const char *museum_path) {
    if (scene.task || scene.initial_gate) return false;
    U2NativeDcMuseumInitialGate gate;
    if (!u2_native_LoadDcMuseumInitialGate(museum_path, &gate)) return false;
    U2NativeDcTaskSubnode task;
    if (!u2_native_LoadDcTaskSubnode(tasks_path, 0x6577a65a, 0xba5c7494, &task) ||
        task.zone_id != gate.required_zone_id || task.initial_state != 0) return false;
    scene.prerequisite_states = task.prerequisites;
    scene.task = std::move(task);
    scene.initial_gate = gate;
    scene.progression_state = scene.task->initial_state;
    scene.spawned_zones.clear();
    scene.spawned_objects.clear();
    scene.state_id = gate.initial_state_id;
    return true;
}

U2NativeDcRunStatus u2_native_StepDcMuseumInitialGate(U2NativeDcMuseumTaskScene &scene,
    uint64_t &result) {
    using Status = U2NativeDcRunStatus;
    result = 0;
    if (!scene.task || !scene.initial_gate ||
        scene.state_id != scene.initial_gate->initial_state_id) return Status::Rejected;
    const auto has = [](const std::vector<uint32_t> &vec, uint32_t id) {
        return std::find(vec.begin(), vec.end(), id) != vec.end();
    };
    if (!has(scene.spawned_zones, scene.initial_gate->required_zone_id) ||
        !has(scene.spawned_objects, scene.initial_gate->required_player_id) ||
        !has(scene.spawned_objects, scene.initial_gate->required_flynn_id)) {
        return Status::Completed;
    }
    scene.state_id = scene.initial_gate->next_state_id;
    result = 1;
    return Status::Completed;
}

std::optional<uint32_t> u2_native_EvaluateDcMuseumTaskPredicate(
    const U2NativeDcMuseumTaskScene &scene, uint32_t predicate_id) {
    if (!scene.task || scene.task->root_id != 0x6577a65a ||
        scene.task->subnode_id != 0xba5c7494 || scene.task->zone_id != 0x9eb59025 ||
        scene.task->initial_state != 0 || scene.progression_state > 3) return {};
    const auto is_active = [&]() -> std::optional<bool> {
        // 0xA5D6E0 (task-subnode-active?): 3 -> inactive, 2 -> active, 0/1 -> all prereqs == 3.
        if (scene.progression_state == 3) return false;
        if (scene.progression_state == 2) return true;
        for (const auto &req : scene.task->prerequisites) {
            const auto it = std::find_if(scene.prerequisite_states.begin(), scene.prerequisite_states.end(),
                [&](const U2NativeDcTaskPrerequisite &p) { return p.subnode_id == req.subnode_id; });
            if (it == scene.prerequisite_states.end() || it->state > 3) return {};
            if (it->state != 3) return false;
        }
        return true;
    };
    switch (predicate_id) {
    case 0x4d2bf414: {
        // Inactive and not done (C67 0x32058 -> waiting).
        const auto active = is_active();
        if (!active) return {};
        return (!*active && scene.progression_state != 3) ? 1u : 0u;
    }
    case 0x13e68c9f: {
        // task-subnode-active? (0xA5D6E0, C67 0x32078 -> waiting).
        const auto active = is_active();
        if (!active) return {};
        return *active ? 1u : 0u;
    }
    case 0xf1360136:
        // task-defines.bin export ebee8318 reads *(node+0x38) == 3.
        return scene.progression_state == 3 ? 1u : 0u;
    default:
        return {};
    }
}

U2NativeDcRunStatus u2_native_RunDcMuseumTaskTrigger(U2NativeDcMuseumTaskScene &scene,
    const char *museum_path, uint32_t predicate_id, uint64_t &result, int32_t game_tick) {
    using Status = U2NativeDcRunStatus;
    result = 0;
    if (scene.state_id != 0x3ed2be7a) return Status::Rejected;
    const auto predicate = u2_native_EvaluateDcMuseumTaskPredicate(scene, predicate_id);
    if (!predicate) return Status::Rejected;
    if (!*predicate) return Status::Completed; // C67 conditional skips DcGo.
    if (predicate_id == 0xf1360136) {
        // Destination in the constants of C67 descriptor 0x32098.
        scene.state_id = 0xb4e4034e;
        result = 1; // DcGo's observed VM return, not completion of done/main.
        return Status::Completed;
    }
    const Status status = u2_native_RunDcStateWaitReplay(scene.waiting_main, museum_path,
        0xc3430824, 0xb2bef232, result, game_tick);
    if (status == Status::Suspended || status == Status::Completed) scene.state_id = 0xb2bef232;
    return status;
}

const U2NativeDcScriptEntry *u2_native_FindDcScript(const U2NativeDcScriptPack &pack, uint32_t symbol_id) {
    for (const auto &e : pack.entries) {
        if (e.symbol_id == symbol_id) return &e;
    }
    return nullptr;
}

size_t u2_native_RegisterDcScriptPack(U2NativeDcScriptPack *pack) {
    if (!pack || pack->entries.empty() || pack->data.empty()) return 0;
    pack->codes.clear();
    pack->codes.reserve(pack->entries.size());
    size_t registered = 0;
    for (const auto &e : pack->entries) {
        if (e.bytecode_offset + 4 > pack->data.size()) continue;
        if (e.constants_offset != 0 && e.constants_offset + 8 > pack->data.size()) continue;
        const U2NativeDcScriptCode code{
            pack->data.data() + e.bytecode_offset,
            e.constants_offset ? reinterpret_cast<const uint64_t *>(pack->data.data() + e.constants_offset) : nullptr};
        pack->codes.push_back(code);
        u2_native_RegisterDcScriptCode(e.symbol_id, reinterpret_cast<uintptr_t>(&pack->codes.back()));
        ++registered;
    }
    return registered;
}

size_t u2_native_LoadDefaultDcScriptPacks(std::vector<U2NativeDcScriptPack> *out_packs) {
    if (!out_packs) return 0;
    static const char *const kDefaultPacks[3] = {
        "/app0/u2data/build/main/dc1/ps4/script-funcs.bin",
        "/app0/u2data/build/main/dc1/ps4/script-user-funcs.bin",
        "/app0/u2data/build/main/dc1/ps4/anim-defuns.bin",
    };
    out_packs->clear();
    out_packs->reserve(3);
    size_t total = 0;
    for (const char *path : kDefaultPacks) {
        U2NativeDcScriptPack pack;
        if (u2_native_LoadDcScriptPack(path, &pack)) {
            out_packs->push_back(std::move(pack));
            total += u2_native_RegisterDcScriptPack(&out_packs->back());
        }
    }
    return total;
}

struct U2NativeDcExecution::State {
    static constexpr size_t kArgBase = 24;
    static constexpr size_t kMaxArgs = 16;
    struct Register {
        uint64_t value = 0;
        bool symbol = false;
    };
    struct Frame {
        const U2NativeDcScriptEntry *entry;
        size_t pc;
        size_t end;
        uint8_t return_register;
        std::array<Register, 64> regs;
    };

    U2NativeDcScriptPack pack;
    std::optional<U2NativeDcScriptEntry> state_action;
    std::vector<U2NativeDcBinding> bindings;
    std::array<Frame, 64> frames{};
    size_t depth = 0;
    bool running = false;
    std::optional<float> wake_deadline;

    size_t region_end(size_t start) const {
        size_t end = pack.data.size();
        const uint64_t fixups = read_u64(pack.data.data() + 8);
        if (fixups > start && fixups < end) end = size_t(fixups);
        for (const auto &entry : pack.entries) {
            if (entry.bytecode_offset > start && entry.bytecode_offset < end)
                end = size_t(entry.bytecode_offset);
            if (entry.constants_offset > start && entry.constants_offset < end)
                end = size_t(entry.constants_offset);
        }
        return end;
    }

    bool push(const U2NativeDcScriptEntry *entry, std::span<const Register> args, uint8_t dst) {
        if (!entry || depth == frames.size() || entry->bytecode_offset % 4 != 0)
            return false;
        const size_t start = size_t(entry->bytecode_offset);
        Frame &frame = frames[depth++];
        const size_t end = entry->bytecode_size ? start + entry->bytecode_size : region_end(start);
        frame = {entry, start, end, dst, {}};
        std::ranges::copy(args, frame.regs.begin() + kArgBase);
        return true;
    }

    U2NativeDcRunStatus step(uint64_t &result, std::optional<int32_t> game_tick) {
        using Status = U2NativeDcRunStatus;
        for (size_t budget = 65536; budget != 0; --budget) {
            Frame &frame = frames[depth - 1];
            if (frame.pc > frame.end || frame.end - frame.pc < 4) return Status::Aborted;
            const uint8_t *ins = pack.data.data() + frame.pc;
            frame.pc += 4;
            const uint8_t op = ins[0], dst = ins[1], src = ins[2], aux = ins[3];
            auto &regs = frame.regs;
            if (dst >= regs.size()) return Status::Aborted;
            switch (op) {
            case 0x00: { // RET
                if (src >= regs.size()) return Status::Aborted;
                const Register value = regs[src];
                if (--depth == 0) {
                    if (value.symbol) return Status::Aborted;
                    result = value.value;
                    return Status::Completed;
                }
                frames[depth - 1].regs[frame.return_register] = value;
                break;
            }
            case 0x0C: // LOAD_IMM16
                regs[dst] = {uint64_t(aux) * 256 + src};
                break;
            case 0x15: // LOAD_SYM
            case 0x40: { // LOAD_F32
                const size_t start = size_t(frame.entry->constants_offset);
                if (start == 0 || start % 8 != 0) return Status::Aborted;
                const size_t size = frame.entry->constants_size ? frame.entry->constants_size :
                    region_end(start) - start;
                const size_t offset = size_t(src) * 8;
                if (offset > size || size - offset < 8) return Status::Aborted;
                const uint32_t bits = read_u32(pack.data.data() + start + offset);
                if (op == 0x15) {
                    regs[dst] = {bits, true};
                } else {
                    if (regs[dst].symbol) return Status::Aborted;
                    regs[dst].value = (regs[dst].value & 0xffffffff00000000ull) | bits;
                }
                break;
            }
            case 0x16: // MOV
                if (src >= regs.size()) return Status::Aborted;
                regs[dst] = regs[src];
                break;
            case 0x1B: // CALL_DEFUN
            case 0x1C: { // CALL_NATIVE
                if (src >= regs.size() || aux > kMaxArgs || !regs[src].symbol)
                    return Status::Aborted;
                const auto id = uint32_t(regs[src].value);
                const auto args = std::span(regs).subspan(kArgBase, aux);
                if (op == 0x1B) {
                    if (!push(u2_native_FindDcScript(pack, id), args, dst)) return Status::Aborted;
                    break;
                }
                const auto binding = std::ranges::find(bindings, id, &U2NativeDcBinding::symbol_id);
                if (binding == bindings.end() && id == kDcWaitSymbol) {
                    if (!game_tick || args.size() != 1 || args[0].symbol) return Status::Aborted;
                    const float seconds = std::bit_cast<float>(static_cast<uint32_t>(args[0].value));
                    if (!std::isfinite(seconds) || seconds <= 0) return Status::Aborted;
                    wake_deadline = wait_deadline(*game_tick, seconds);
                    regs[dst] = {1};
                    return Status::Suspended;
                }
                if (binding == bindings.end() || !binding->callback) return Status::Aborted;
                std::array<uint64_t, kMaxArgs> argv{};
                for (size_t i = 0; i < args.size(); ++i) {
                    if (args[i].symbol) return Status::Aborted;
                    argv[i] = args[i].value;
                }
                uint32_t status = 0;
                regs[dst] = {uint64_t(binding->callback(aux, argv.data(), &status))};
                if (status == 2) return Status::Suspended;
                if (status != 0) return Status::Aborted;
                break;
            }
            case 0x3B: // ADD_IMM
                if (src >= regs.size() || regs[src].symbol) return Status::Aborted;
                regs[dst] = {regs[src].value + aux};
                break;
            default:
                return Status::Aborted;
            }
        }
        return Status::Aborted;
    }
};

U2NativeDcExecution::U2NativeDcExecution() = default;
U2NativeDcExecution::~U2NativeDcExecution() = default;

U2NativeDcRunStatus u2_native_RunDcScript(U2NativeDcExecution &execution, const U2NativeDcScriptPack &pack,
    uint32_t symbol_id, std::span<const uint64_t> args, std::span<const U2NativeDcBinding> bindings,
    uint64_t &result, std::optional<int32_t> game_tick) {
    using Status = U2NativeDcRunStatus;
    using State = U2NativeDcExecution::State;
    result = 0;
    if (execution.state_ || args.size() > State::kMaxArgs) return Status::Rejected;
    auto state = std::make_unique<State>();
    if (!u2_native_ParseDcScriptPack(pack.data.data(), pack.data.size(), &state->pack))
        return Status::Rejected;
    state->bindings.assign(bindings.begin(), bindings.end());
    std::array<State::Register, State::kMaxArgs> registers{};
    for (size_t i = 0; i < args.size(); ++i) registers[i] = {args[i]};
    if (!state->push(u2_native_FindDcScript(state->pack, symbol_id),
                     std::span(registers).first(args.size()), 0))
        return Status::Rejected;
    execution.state_ = std::move(state);
    return u2_native_ResumeDcScript(execution, result, game_tick);
}

U2NativeDcRunStatus u2_native_ResumeDcScript(U2NativeDcExecution &execution, uint64_t &result,
    std::optional<int32_t> game_tick) {
    using Status = U2NativeDcRunStatus;
    result = 0;
    if (!execution.state_ || execution.state_->running) return Status::Rejected;
    if (execution.state_->wake_deadline) {
        if (!game_tick) return Status::Rejected;
        if (script_seconds(*game_tick) < *execution.state_->wake_deadline) return Status::Suspended;
        execution.state_->wake_deadline.reset();
    }
    execution.state_->running = true;
    const Status status = execution.state_->step(result, game_tick);
    if (status == Status::Suspended) execution.state_->running = false;
    else execution.state_.reset();
    return status;
}

U2NativeDcRunStatus u2_native_RunDcStateWaitReplay(U2NativeDcExecution &execution, const char *path,
    uint32_t root_id, uint32_t record_id, uint64_t &result, int32_t game_tick) {
    using Status = U2NativeDcRunStatus;
    result = 0;
    if (execution.state_) return Status::Rejected;
    auto state = std::make_unique<U2NativeDcExecution::State>();
    state->pack.data = read_dc_file(path);
    state->state_action = find_state_wait(state->pack.data, root_id, record_id);
    if (!state->state_action || !state->push(&*state->state_action, {}, 0)) return Status::Rejected;
    execution.state_ = std::move(state);
    return u2_native_ResumeDcScript(execution, result, game_tick);
}

bool u2_native_EvalDcScript(const U2NativeDcScriptPack &pack,
                            uint32_t symbol_id,
                            int32_t argc,
                            const uint64_t *args,
                            int64_t *out_result) {
    if (!out_result) return false;
    const auto *entry = u2_native_FindDcScript(pack, symbol_id);
    if (!entry || entry->bytecode_offset + 4 > pack.data.size()) return false;
    if (entry->constants_offset != 0 && entry->constants_offset + 8 > pack.data.size()) return false;

    const U2ScriptCodeC code{
        pack.data.data() + entry->bytecode_offset,
        entry->constants_offset ? reinterpret_cast<const uint64_t *>(pack.data.data() + entry->constants_offset) : nullptr};
    *out_result = detour_EvalEx(&code, argc, args);
    return true;
}
