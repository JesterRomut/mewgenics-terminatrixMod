#include "steven_tenth_slot.h"

#include <windows.h>
#include <cstdint>
#include <cstring>

typedef void (__fastcall* Queue_t)(void* manager, void* idStr, int diff);
typedef void (__fastcall* StrCtor_t)(void* strBuf, const char* s);
typedef void (__fastcall* Prompt_t)(void* text, void* a, void* b, void* c);

static MewjectorAPI* g_mj = nullptr;
static uintptr_t g_base = 0;
static Queue_t fnQueue = nullptr;
static StrCtor_t fnStrCtor = nullptr;
static Prompt_t fnPrompt = nullptr;
static volatile bool g_f7Down = false;
static volatile bool g_swapArmed = false;

static const uint8_t SIG_QUEUE[15] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x54,0x24,0x10};
static const uint8_t SIG_PROMPT[15] = {0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x48,0x89,0x50,0x10,0x48,0x89,0x48,0x08};

static const char* StringData(const void* p) {
    if (!p) return nullptr;
    const size_t len = *(const size_t*)((const char*)p + 0x10);
    const size_t cap = *(const size_t*)((const char*)p + 0x18);
    if (len == 0 || len > cap) return nullptr;
    const char* s = cap >= 16 ? *(const char* const*)p : (const char*)p;
    return s ? s : nullptr;
}

static void __fastcall Hook_Queue(void* manager, void* idStr, int diff) {
    void* use = idStr;
    const char* id = StringData(idStr);
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx queue: id '%s' diff %d f7 %d armed %d", id ? id : "", diff, (int)g_f7Down, (int)g_swapArmed);
    if ((g_f7Down || g_swapArmed) && fnStrCtor && id && strcmp(id, "terminator_3") == 0) {
        static char idBuf[0x20];
        memset(idBuf, 0, sizeof(idBuf));
        fnStrCtor(idBuf, "terminatrix");
        use = idBuf;
        g_swapArmed = false;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: terminatrix summoned (difficulty %d)", diff);
    }
    if (fnQueue) fnQueue(manager, use, diff);
}

static void __fastcall Hook_Prompt(void* text, void* a, void* b, void* c) {
    if (g_mj && g_mj->Log) {
        const char* s = StringData(text);
        char hx[160];
        int k = 0;
        static const char* h = "0123456789abcdef";
        for (int i = 0; i < 48; ++i) {
            const unsigned char v = text ? ((const unsigned char*)text)[i] : 0;
            hx[k++] = h[v >> 4];
            hx[k++] = h[v & 15];
            hx[k++] = ' ';
        }
        hx[k] = 0;
        g_mj->Log("Terminatrix", "stevenx prompt: text %p '%s' raw[%s] a %p b %p c %p",
            text, s ? s : "", hx, a, b, c);
    }
    void* use = text;
    const char* key = StringData(text);
    if (g_f7Down && key && strcmp(key, "POPUP_TRY_RESUMMON_T3") == 0) {
        static char keyBuf[0x20];
        memset(keyBuf, 0, sizeof(keyBuf));
        if (fnStrCtor) fnStrCtor(keyBuf, "POPUP_TRY_RESUMMON_TX");
        use = keyBuf;
        g_swapArmed = true;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: prompt key swapped to POPUP_TRY_RESUMMON_TX");
    }
    if (fnPrompt) fnPrompt(use, a, b, c);
}

static DWORD WINAPI KeyThread(LPVOID) {
    for (;;) {
        Sleep(30);
        g_f7Down = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
    }
    return 0;
}

bool InitStevenTenthSlot(uintptr_t gameBase, MewjectorAPI* mj) {
#if !TX_STEVEN_TENTH_SLOT
    (void)gameBase;
    (void)mj;
    return false;
#else
    if (!gameBase || !mj || !mj->InstallHook || !mj->Log) return false;

    g_base = gameBase;
    g_mj = mj;
    fnStrCtor = (StrCtor_t)(gameBase + 0x52af0);

    if (memcmp((const void*)(gameBase + 0x1c65a0), SIG_QUEUE, sizeof(SIG_QUEUE)) != 0) {
        mj->Log("Terminatrix", "stevenx skipped: queue signature mismatch");
        return false;
    }
    const bool sigPrompt = memcmp((const void*)(gameBase + 0x77dd30), SIG_PROMPT, sizeof(SIG_PROMPT)) == 0;

    mj->InstallHook(0x1c65a0, 15, (void*)Hook_Queue, (void**)&fnQueue, 50, "Terminatrix");
    if (sigPrompt) mj->InstallHook(0x77dd30, 15, (void*)Hook_Prompt, (void**)&fnPrompt, 50, "Terminatrix");
    mj->Log("Terminatrix", "stevenx: prompt sig %d", (int)sigPrompt);
    CreateThread(nullptr, 0, KeyThread, nullptr, 0, nullptr);
    mj->Log("Terminatrix", "stevenx: ready (hold F7 while confirming act-3 third boss to summon C-X)");
    return fnQueue != nullptr;
#endif
}
