#pragma once
// Small shim: keeps main.cpp unchanged, uses And64InlineHook instead of Dobby.
extern "C" void A64HookFunction(void* symbol, void* replace, void** result);
static inline int DobbyHook(void* addr, void* replace, void** origin) {
    A64HookFunction(addr, replace, origin);
    return (origin && *origin) ? 0 : -1;
}
