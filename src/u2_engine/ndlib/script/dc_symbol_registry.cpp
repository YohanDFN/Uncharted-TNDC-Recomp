#include "dc_symbol_registry.h"

#include "../../../../tools/u2_map/u2_guest_hooks.h"

#include <mutex>
#include <unordered_map>
#include <vector>

namespace {

struct DcRegistryState {
    std::mutex mu;
    bool offset_map_built{false};
    std::unordered_map<uint64_t, std::vector<uint32_t>> offset_to_hashes;
    std::unordered_map<uint32_t, uintptr_t> hash_to_host;
    std::unordered_map<uint32_t, uintptr_t> hash_to_script;
};

DcRegistryState &registry() {
    static DcRegistryState s;
    return s;
}

void ensure_offset_map_locked(DcRegistryState &st) {
    if (st.offset_map_built) return;
    st.offset_map_built = true;
    constexpr size_t count = sizeof(u2_native_functions) / sizeof(u2_native_functions[0]);
    st.offset_to_hashes.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const auto &info = u2_native_functions[i];
        if (info.sym_hash != 0 && info.guest_offset != 0) {
            st.offset_to_hashes[info.guest_offset].push_back(info.sym_hash);
        }
    }
}

} // namespace

extern "C" void u2_native_RegisterDcDetour(uintptr_t guest_offset, uintptr_t host_fn) {
    if (!guest_offset || !host_fn) return;
    auto &st = registry();
    std::lock_guard<std::mutex> lock(st.mu);
    ensure_offset_map_locked(st);
    const auto it = st.offset_to_hashes.find(uint64_t(guest_offset));
    if (it == st.offset_to_hashes.end()) return;
    for (uint32_t h : it->second) {
        st.hash_to_host[h] = host_fn;
    }
}

extern "C" uintptr_t u2_native_LookupDcSymbol(uint32_t sym_hash) {
    if (!sym_hash) return 0;
    auto &st = registry();
    std::lock_guard<std::mutex> lock(st.mu);
    const auto it = st.hash_to_host.find(sym_hash);
    return (it != st.hash_to_host.end()) ? it->second : 0;
}

extern "C" size_t u2_native_GetDcSymbolCount(void) {
    auto &st = registry();
    std::lock_guard<std::mutex> lock(st.mu);
    return st.hash_to_host.size();
}

extern "C" void u2_native_RegisterDcScriptCode(uint32_t sym_hash, uintptr_t code_ptr) {
    if (!sym_hash || !code_ptr) return;
    auto &st = registry();
    std::lock_guard<std::mutex> lock(st.mu);
    st.hash_to_script[sym_hash] = code_ptr;
}

extern "C" uintptr_t u2_native_LookupDcScriptCode(uint32_t sym_hash) {
    if (!sym_hash) return 0;
    auto &st = registry();
    std::lock_guard<std::mutex> lock(st.mu);
    const auto it = st.hash_to_script.find(sym_hash);
    return (it != st.hash_to_script.end()) ? it->second : 0;
}
