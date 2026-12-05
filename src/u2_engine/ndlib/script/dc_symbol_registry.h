#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Enregistre un détour natif C/C++ (guest_offset -> host_fn) dans l'annuaire
// autonome de la VM dc en l'associant à son sym_hash.
void u2_native_RegisterDcDetour(uintptr_t guest_offset, uintptr_t host_fn);

// Résout un sym_hash DC00 vers le pointeur de fonction hôte C/C++ enregistré
// (retourne 0 si absent).
uintptr_t u2_native_LookupDcSymbol(uint32_t sym_hash);

// Retourne le nombre de symboles DC00 résolubles dans l'annuaire autonome.
size_t u2_native_GetDcSymbolCount(void);

// Enregistre un pointeur ScriptCode DC00 (sym_hash -> const U2ScriptCode *)
// pour les appels inter-scripts CALL_DEFUN (0x1B) en standalone.
void u2_native_RegisterDcScriptCode(uint32_t sym_hash, uintptr_t code_ptr);

// Résout un sym_hash vers un ScriptCode DC00 enregistré (0 si absent).
uintptr_t u2_native_LookupDcScriptCode(uint32_t sym_hash);

#ifdef __cplusplus
}
#endif
