#include "turnkind_probe.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>

namespace {

FILE* g_log = nullptr;
int g_seq = 0;

typedef void (__fastcall* BrainBeginTurn_t)(void* brain, int kind);
BrainBeginTurn_t g_trampoline = nullptr;

void LogLine(const char* fmt, ...) {
    if (!g_log) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

/*
 * Brain::BeginTurn in Mewgenics v1.1.b21239, RVA 0x137D50.
 * Prologue: 4C 8B DC (mov r11, rsp), 49 89 5B 08 (mov [r11+8], rbx), 57 (push rdi),
 * 48 81 EC B0 00 00 00 (sub rsp, 0xb0) = 15 stolen bytes; next instruction is 0x33 (xor eax, eax).
 * rcx = brain, edx = turn kind (0 main, 1 stacked, 2 dispersed, 3 round start, 4 round end).
 */
void __fastcall Hook_BrainBeginTurn(void* brain, int kind) {
    void* character = brain ? *(void**)((uint8_t*)brain + 0x38) : nullptr;
    LogLine("%04d kind=%d brain=%p character=%p", ++g_seq, kind, brain, character);
    if (g_trampoline) {
        g_trampoline(brain, kind);
    }
}

}  // namespace

bool InitTurnKindProbe(uintptr_t gameBase, MewjectorAPI* mj, HMODULE self) {
    if (!gameBase || !mj || !mj->InstallHook) return false;

    char path[MAX_PATH];
    DWORD len = GetModuleFileNameA(self, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;
    char* slash = path + len;
    while (slash > path && *slash != '\\') --slash;
    if (*slash != '\\') return false;
    slash[1] = 0;
    if (strcat_s(path, MAX_PATH, "turnkind.log") != 0) return false;
    g_log = fopen(path, "w");

    uint8_t* prologue = (uint8_t*)(gameBase + 0x137D50);
    if (prologue[0] != 0x4C || prologue[1] != 0x8B || prologue[2] != 0xDC) return false;
    if (prologue[3] != 0x49 || prologue[4] != 0x89 || prologue[5] != 0x5B || prologue[6] != 0x08) return false;
    if (prologue[15] != 0x33) return false;

    mj->InstallHook(0x137D50, 0xF, (void*)Hook_BrainBeginTurn, (void**)&g_trampoline, 50, "Terminatrix");
    return g_trampoline != nullptr;
}
