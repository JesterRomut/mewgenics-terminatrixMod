#include "steven_tenth_slot.h"

#include <windows.h>
#include <cstdint>
#include <cstring>
#include <intrin.h>

#if defined(_MSC_VER)
#define TX_CALLER_ADDRESS() _ReturnAddress()
#else
#define TX_CALLER_ADDRESS() __builtin_return_address(0)
#endif

typedef void* (__fastcall* Alloc_t)(size_t);
typedef void (__fastcall* StrCtor_t)(void* strBuf, const char* s);
typedef void* (__fastcall* PopupCopy_t)(void* dest, void* src);
typedef void (__fastcall* AfterIdLoop_t)(void* a, int b, int c, void* d);
typedef void (__fastcall* MenuBuilder_t)(void* state, int mode);
typedef void (__fastcall* PanelShow_t)(void* panel, void* a, void* b, void* c);

static MewjectorAPI* g_tenthMj = nullptr;
static uintptr_t g_tenthBase = 0;
static Alloc_t fnAlloc = nullptr;
static StrCtor_t fnStrCtor = nullptr;
static PopupCopy_t fnPopupCopy = nullptr;
static AfterIdLoop_t fnAfterIdLoop = nullptr;
static MenuBuilder_t fnMenuBuilder = nullptr;
static PanelShow_t fnPanelShow = nullptr;

static const uint8_t SIG_MENU_BUILDER[15] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x48,0x89,0x7c,0x24,0x18};
static const uint8_t SIG_POPUP_COPY[15] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x4c,0x89,0x44,0x24,0x18};
static const uint8_t SIG_AFTER_ID_LOOP[15] = {0x48,0x8b,0xc4,0x4c,0x89,0x48,0x20,0x4c,0x89,0x40,0x18,0x48,0x89,0x50,0x10};
static const uint8_t SIG_PANEL_SHOW[15] = {0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x4c,0x89,0x50,0x10,0x48,0x89,0x48,0x08};

static const char* StringData(const void* p) {
    if (!p) return nullptr;
    const size_t len = *(const size_t*)((const char*)p + 0x10);
    const size_t cap = *(const size_t*)((const char*)p + 0x18);
    if (len == 0 || len > cap) return nullptr;
    return (cap >= 16) ? *(const char* const*)p : (const char*)p;
}

static void AppendToVector(void** vec, const char* value, const char* tag) {
    if (!vec || !value) return;
    const uintptr_t begin = (uintptr_t)vec[0];
    const uintptr_t end = (uintptr_t)vec[1];
    if (!begin || end < begin) return;
    const size_t count = (end - begin) / 0x20;
    if (count < 1 || count >= 12) return;

    const size_t newCount = count + 1;
    void* next = fnAlloc ? fnAlloc(newCount * 0x20) : nullptr;
    if (!next) return;

    for (size_t i = 0; i < count; ++i) {
        const char* s = StringData((const void*)(begin + i * 0x20));
        fnStrCtor((char*)next + i * 0x20, s ? s : "");
    }
    fnStrCtor((char*)next + count * 0x20, value);

    vec[0] = next;
    vec[1] = (char*)next + newCount * 0x20;
    vec[2] = vec[1];

    if (g_tenthMj && g_tenthMj->Log) {
        g_tenthMj->Log("Terminatrix", "steven10 %s: vector %p count %d -> %d, appended %s",
            tag, vec, (int)count, (int)newCount, value);
    }
}

static void* __fastcall Hook_PopupCopy(void* dest, void* src) {
    void* r = fnPopupCopy ? fnPopupCopy(dest, src) : dest;
    if ((uintptr_t)TX_CALLER_ADDRESS() == g_tenthBase + 0x283b95) {
        AppendToVector((void**)dest, "POPUP_TRY_RESUMMON_TX", "popup");
        AppendToVector((void**)dest, "", "popup");
        AppendToVector((void**)dest, "", "popup");
    }
    return r;
}

#if defined(_MSC_VER)
extern "C" void Hook_AfterIdLoop_C(void* a, int b, int c, void* d) {
    if (fnAfterIdLoop) fnAfterIdLoop(a, b, c, d);

    const uintptr_t retSlot = (uintptr_t)_AddressOfReturnAddress();
    const uintptr_t ret = *(const uintptr_t*)retSlot;
    if (ret == g_tenthBase + 0x283867) {
        void** vec = (void**)(retSlot + 8 + 0x20);
        AppendToVector(vec, "terminatrix", "id");
        AppendToVector(vec, "", "id");
        AppendToVector(vec, "", "id");
    }
}
#define HOOK_AFTERID Hook_AfterIdLoop_C
#else
extern "C" uintptr_t g_afterIdRsp = 0;

extern "C" __attribute__((naked)) void Hook_AfterIdLoop_Asm() {
    __asm__(
        "movq %rsp, g_afterIdRsp(%rip)\n\t"
        "jmp Hook_AfterIdLoop_C\n\t"
    );
}

extern "C" void Hook_AfterIdLoop_C(void* a, int b, int c, void* d) {
    if (fnAfterIdLoop) fnAfterIdLoop(a, b, c, d);

    const uintptr_t retSlot = g_afterIdRsp;
    const uintptr_t ret = *(const uintptr_t*)retSlot;
    if (ret == g_tenthBase + 0x283867) {
        void** vec = (void**)(retSlot + 8 + 0x20);
        AppendToVector(vec, "terminatrix", "id");
        AppendToVector(vec, "", "id");
        AppendToVector(vec, "", "id");
    }
}
#define HOOK_AFTERID Hook_AfterIdLoop_Asm
#endif

static void __fastcall Hook_MenuBuilder(void* state, int mode) {
    if (fnMenuBuilder) fnMenuBuilder(state, mode);
    if (!g_tenthMj || !g_tenthMj->Log || !state) return;
    const uintptr_t v0 = *(const uintptr_t*)state;
    const uintptr_t v8 = *(const uintptr_t*)((const char*)state + 8);
    const uintptr_t v18 = *(const uintptr_t*)((const char*)state + 0x18);
    g_tenthMj->Log("Terminatrix", "steven10 builder: state %p mode %d v0 %p v8 %p v18 %p",
        state, mode, (void*)v0, (void*)v8, (void*)v18);
}

static void __fastcall Hook_PanelShow(void* panel, void* a, void* b, void* c) {
    if (panel && *(uintptr_t*)panel == g_tenthBase + 0xf03c88 && g_tenthMj && g_tenthMj->Log) {
        int* pages = (int*)((char*)panel + 0x30);
        int* buttons = (int*)((char*)panel + 0x34);
        g_tenthMj->Log("Terminatrix", "steven10 panel: layout %d x %d, page %d",
            *pages, *buttons, (int)*(int*)((char*)panel + 0x40));
        if (*(int*)((char*)panel + 0x40) == 2 && *pages == 3) {
            *pages = 4;
            g_tenthMj->Log("Terminatrix", "steven10 panel: layout pages 3 -> 4");
        }
    }
    if (fnPanelShow) fnPanelShow(panel, a, b, c);
}

bool InitStevenTenthSlot(uintptr_t gameBase, MewjectorAPI* mj) {
#if !TX_STEVEN_TENTH_SLOT
    (void)gameBase;
    (void)mj;
    return false;
#else
    if (!gameBase || !mj || !mj->InstallHook || !mj->Log) return false;

    g_tenthBase = gameBase;
    g_tenthMj = mj;
    fnAlloc = (Alloc_t)(gameBase + 0x52a40);
    fnStrCtor = (StrCtor_t)(gameBase + 0x52af0);

    if (memcmp((const void*)(gameBase + 0x283530), SIG_MENU_BUILDER, sizeof(SIG_MENU_BUILDER)) != 0 ||
        memcmp((const void*)(gameBase + 0x726b0), SIG_POPUP_COPY, sizeof(SIG_POPUP_COPY)) != 0 ||
        memcmp((const void*)(gameBase + 0xd3e248), SIG_AFTER_ID_LOOP, sizeof(SIG_AFTER_ID_LOOP)) != 0 ||
        memcmp((const void*)(gameBase + 0x77dd30), SIG_PANEL_SHOW, sizeof(SIG_PANEL_SHOW)) != 0) {
        mj->Log("Terminatrix", "steven10 skipped: signature mismatch");
        return false;
    }

    mj->InstallHook(0x283530, 15, (void*)Hook_MenuBuilder, (void**)&fnMenuBuilder, 50, "Terminatrix");
    mj->InstallHook(0x726b0, 15, (void*)Hook_PopupCopy, (void**)&fnPopupCopy, 50, "Terminatrix");
    mj->InstallHook(0xd3e248, 15, (void*)HOOK_AFTERID, (void**)&fnAfterIdLoop, 50, "Terminatrix");
    mj->InstallHook(0x77dd30, 15, (void*)Hook_PanelShow, (void**)&fnPanelShow, 50, "Terminatrix");

    mj->Log("Terminatrix", "steven10: hooks installed (builder %p popup %p afterid %p panel %p)",
        (void*)fnMenuBuilder, (void*)fnPopupCopy, (void*)fnAfterIdLoop, (void*)fnPanelShow);
    return fnMenuBuilder && fnPopupCopy && fnAfterIdLoop && fnPanelShow;
#endif
}
