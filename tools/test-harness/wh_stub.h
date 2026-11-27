#pragma once
// Minimal stand-ins for the Windhawk API, so the mod can be compiled and run
// in a normal test executable.
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

std::map<std::wstring, std::wstring>& StubSettings();
std::map<std::wstring, std::wstring>& StubStorage();

inline void Wh_Log_(PCWSTR fmt, ...) {
    va_list a;
    va_start(a, fmt);
    fwprintf(stdout, L"  [mod] ");
    vfwprintf(stdout, fmt, a);
    va_end(a);
    fwprintf(stdout, L"\n");
    fflush(stdout);
}
#define Wh_Log(fmt, ...) Wh_Log_(fmt, ##__VA_ARGS__)

inline PCWSTR Wh_GetStringSetting(PCWSTR name, ...) {
    auto& m = StubSettings();
    auto it = m.find(name);
    return _wcsdup(it != m.end() ? it->second.c_str() : L"");
}
inline void Wh_FreeStringSetting(PCWSTR s) { free((void*)s); }
inline int Wh_GetIntSetting(PCWSTR name, ...) {
    auto& m = StubSettings();
    auto it = m.find(name);
    return it != m.end() ? _wtoi(it->second.c_str()) : 0;
}

inline BOOL Wh_SetStringValue(PCWSTR name, PCWSTR value) {
    StubStorage()[name] = value;
    return TRUE;
}
inline size_t Wh_GetStringValue(PCWSTR name, PWSTR buf, size_t size) {
    auto& m = StubStorage();
    auto it = m.find(name);
    std::wstring v = it != m.end() ? it->second : L"";
    if (size) {
        wcsncpy(buf, v.c_str(), size - 1);
        buf[size - 1] = 0;
    }
    return v.size();
}
inline BOOL Wh_DeleteValue(PCWSTR name) {
    StubStorage().erase(name);
    return TRUE;
}

// Hooks for the test process.
//
// ntdll system call stubs are small, position independent and the same in
// every Windows 10/11 build:
//   mov r10, rcx / mov eax, N / test [7FFE0308h], 1 / jne / syscall / ret /
//   int 2Eh / ret
// Their trampoline is a copy of the stub; the stub is overwritten with
// "mov rax, hook / jmp rax".
//
// Other functions are hooked in the import tables (normal and delay-load) of
// all loaded modules. That only catches calls through imports that are
// already resolved, so the harness uses the shell once before hooking.
struct StubPatch {
    BYTE* address;
    size_t size;
    BYTE saved[24];
};
inline std::vector<StubPatch>& StubPatches() {
    static std::vector<StubPatch> v;
    return v;
}
inline void StubWrite(void* address, const void* data, size_t size) {
    StubPatch p{(BYTE*)address, size, {}};
    memcpy(p.saved, address, size);
    DWORD old;
    VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &old);
    memcpy(address, data, size);
    VirtualProtect(address, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), address, size);
    StubPatches().push_back(p);
}
inline int StubPatchImports(void* target, void* hook) {
    HMODULE modules[1024];
    DWORD needed = 0;
    K32EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &needed);
    int count = 0;
    for (DWORD m = 0; m < needed / sizeof(HMODULE); m++) {
        BYTE* base = (BYTE*)modules[m];
        auto* dos = (IMAGE_DOS_HEADER*)base;
        auto* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
        auto patchThunks = [&](DWORD iatRva) {
            for (auto* t = (IMAGE_THUNK_DATA*)(base + iatRva); t->u1.Function; t++) {
                if ((void*)t->u1.Function == target) {
                    StubWrite(&t->u1.Function, &hook, sizeof(hook));
                    count++;
                }
            }
        };
        auto& imp = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (imp.VirtualAddress) {
            for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + imp.VirtualAddress);
                 d->Name; d++) {
                patchThunks(d->FirstThunk);
            }
        }
        auto& delay = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
        if (delay.VirtualAddress) {
            for (auto* d = (IMAGE_DELAYLOAD_DESCRIPTOR*)(base + delay.VirtualAddress);
                 d->DllNameRVA; d++) {
                patchThunks(d->ImportAddressTableRVA);
            }
        }
    }
    return count;
}
inline BOOL Wh_SetFunctionHook(void* target, void* hook, void** original) {
    BYTE* t = (BYTE*)target;
    if (t[0] == 0x4C && t[1] == 0x8B && t[2] == 0xD1 && t[3] == 0xB8) {
        BYTE* tramp = (BYTE*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE,
                                          PAGE_EXECUTE_READWRITE);
        memcpy(tramp, t, 24);
        *original = tramp;
        BYTE patch[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
        memcpy(patch + 2, &hook, 8);
        StubWrite(t, patch, sizeof(patch));
        return TRUE;
    }
    *original = target;
    int n = StubPatchImports(target, hook);
    fwprintf(stdout, L"  [stub] import hook: %d entries\n", n);
    return TRUE;
}
inline void StubRemoveHooks() {
    auto& v = StubPatches();
    for (auto it = v.rbegin(); it != v.rend(); ++it) {
        DWORD old;
        VirtualProtect(it->address, it->size, PAGE_EXECUTE_READWRITE, &old);
        memcpy(it->address, it->saved, it->size);
        VirtualProtect(it->address, it->size, old, &old);
    }
    v.clear();
}
