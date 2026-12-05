#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

struct U2NativeDcScriptEntry {
    uint32_t symbol_id{0};
    uint64_t bytecode_offset{0};
    uint64_t constants_offset{0};
    size_t bytecode_size{0};
    size_t constants_size{0};
};

struct U2NativeDcScriptCode {
    const uint8_t *bytecode{nullptr};
    const uint64_t *constants{nullptr};
};

struct U2NativeDcScriptPack {
    std::vector<uint8_t> data;
    std::vector<U2NativeDcScriptEntry> entries;
    std::vector<U2NativeDcScriptCode> codes;
};

// Charge un fichier DC00 (.bin) contenant une table de scripts compilés
// (ex: script-funcs.bin, script-user-funcs.bin, anim-defuns.bin).
bool u2_native_LoadDcScriptPack(const char *virtual_path, U2NativeDcScriptPack *out);

// Parse un buffer DC00 en mémoire contenant une table de scripts compilés.
bool u2_native_ParseDcScriptPack(const uint8_t *bytes, size_t size, U2NativeDcScriptPack *out);

// Enregistre les entrées ScriptCode d'un pack dans l'annuaire autonome pour
// permettre CALL_DEFUN (0x1B) inter-scripts (le pack doit rester vivant).
size_t u2_native_RegisterDcScriptPack(U2NativeDcScriptPack *pack);

// Charge et enregistre les packs DC00 standard (script-funcs.bin,
// script-user-funcs.bin, anim-defuns.bin) et retourne le nombre d'entrées.
size_t u2_native_LoadDefaultDcScriptPacks(std::vector<U2NativeDcScriptPack> *out_packs);

enum class U2NativeDcRunStatus { Rejected, Suspended, Completed, Aborted };

using U2NativeDcCallback = int64_t (__attribute__((sysv_abi)) *)(int32_t, uint64_t *, uint32_t *);
struct U2NativeDcBinding {
    uint32_t symbol_id;
    U2NativeDcCallback callback;
};

// Owns the suspended frames, pack snapshot and explicit host bindings.
// Use from one thread. Destruction discards any suspended frames.
class U2NativeDcExecution {
public:
    U2NativeDcExecution();
    ~U2NativeDcExecution();
    U2NativeDcExecution(const U2NativeDcExecution &) = delete;
    U2NativeDcExecution &operator=(const U2NativeDcExecution &) = delete;

private:
    struct State;
    std::unique_ptr<State> state_;
    friend U2NativeDcRunStatus u2_native_RunDcScript(U2NativeDcExecution &, const U2NativeDcScriptPack &,
        uint32_t, std::span<const uint64_t>, std::span<const U2NativeDcBinding>, uint64_t &, std::optional<int32_t>);
    friend U2NativeDcRunStatus u2_native_ResumeDcScript(U2NativeDcExecution &, uint64_t &, std::optional<int32_t>);
    friend U2NativeDcRunStatus u2_native_RunDcStateWaitReplay(U2NativeDcExecution &, const char *,
        uint32_t, uint32_t, uint64_t &, int32_t);
};

// Runs the supported standalone opcodes. Defuns are resolved within the pack.
// The built-in DC wait requires relative game time in 300 Hz ticks, in the
// same clock domain on each call. The caller supplies a tick on each poll.
U2NativeDcRunStatus u2_native_RunDcScript(U2NativeDcExecution &execution, const U2NativeDcScriptPack &pack,
    uint32_t symbol_id, std::span<const uint64_t> args, std::span<const U2NativeDcBinding> bindings,
    uint64_t &result, std::optional<int32_t> game_tick = std::nullopt);
U2NativeDcRunStatus u2_native_ResumeDcScript(U2NativeDcExecution &execution, uint64_t &result,
    std::optional<int32_t> game_tick = std::nullopt);

// Replay the captured five-instruction wait at the first action of a
// StateScript record. The caller chooses the root and record by their IDs.
U2NativeDcRunStatus u2_native_RunDcStateWaitReplay(U2NativeDcExecution &execution, const char *path,
    uint32_t root_id, uint32_t record_id, uint64_t &result, int32_t game_tick);

struct U2NativeDcTaskPrerequisite {
    uint32_t subnode_id{0};
    uint32_t state{0};
};

struct U2NativeDcTaskSubnode {
    uint32_t root_id{0};
    uint32_t subnode_id{0};
    uint32_t zone_id{0};
    uint32_t initial_state{0};
    std::vector<U2NativeDcTaskPrerequisite> prerequisites;
};

// C68/C71/C72 layout, through export 0x6e51b48f (with 0xA5E5F0 inter-root traversal).
// Copies values; retains no file pointers. Failure preserves the output.
bool u2_native_ParseDcTaskSubnode(const uint8_t *bytes, size_t size, uint32_t root_id,
    uint32_t subnode_id, U2NativeDcTaskSubnode *out);
bool u2_native_LoadDcTaskSubnode(const char *path, uint32_t root_id,
    uint32_t subnode_id, U2NativeDcTaskSubnode *out);

struct U2NativeDcMuseumInitialGate {
    uint32_t root_id{0};
    uint32_t initial_state_id{0};
    uint32_t required_zone_id{0};
    uint32_t required_player_id{0};
    uint32_t required_flynn_id{0};
    uint32_t next_state_id{0};
};

// Scene-owned C67/C71/C72/C73 semantic replay.
struct U2NativeDcMuseumTaskScene {
    std::optional<U2NativeDcTaskSubnode> task;
    std::optional<U2NativeDcMuseumInitialGate> initial_gate;
    uint32_t progression_state{0};
    std::vector<U2NativeDcTaskPrerequisite> prerequisite_states;
    std::vector<uint32_t> spawned_zones;
    std::vector<uint32_t> spawned_objects;
    uint32_t state_id{0x3ed2be7a};
    U2NativeDcExecution waiting_main;
};
bool u2_native_ParseDcMuseumInitialGate(const uint8_t *bytes, size_t size,
    U2NativeDcMuseumInitialGate *out);
bool u2_native_LoadDcMuseumInitialGate(const char *museum_path,
    U2NativeDcMuseumInitialGate *out);
bool u2_native_InitDcMuseumTaskScene(U2NativeDcMuseumTaskScene &scene, const char *tasks_path);
bool u2_native_InitDcMuseumTaskSceneFromStart(U2NativeDcMuseumTaskScene &scene,
    const char *tasks_path, const char *museum_path);
U2NativeDcRunStatus u2_native_StepDcMuseumInitialGate(U2NativeDcMuseumTaskScene &scene,
    uint64_t &result);
// nullopt means missing task, unsupported ID/state, or missing prerequisite state.
std::optional<uint32_t> u2_native_EvaluateDcMuseumTaskPredicate(
    const U2NativeDcMuseumTaskScene &scene, uint32_t predicate_id);
U2NativeDcRunStatus u2_native_RunDcMuseumTaskTrigger(U2NativeDcMuseumTaskScene &scene,
    const char *museum_path, uint32_t predicate_id, uint64_t &result, int32_t game_tick);

// Recherche une entrée ScriptCode par son symbol_id.
const U2NativeDcScriptEntry *u2_native_FindDcScript(const U2NativeDcScriptPack &pack, uint32_t symbol_id);

// Exécute un script DC00 autonome via detour_EvalEx (sans code invité PS4).
bool u2_native_EvalDcScript(const U2NativeDcScriptPack &pack,
                            uint32_t symbol_id,
                            int32_t argc,
                            const uint64_t *args,
                            int64_t *out_result);
