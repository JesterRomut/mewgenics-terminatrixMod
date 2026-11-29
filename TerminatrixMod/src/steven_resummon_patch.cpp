#include "steven_resummon_patch.h"
#include <windows.h>
#include <cstdint>
#include <cstring>

#ifndef TX_STEVEN_REPLACE_C1000
#define TX_STEVEN_REPLACE_C1000 0
#endif

/*
 * Steven's house boss resummon menu, Mewgenics v1.1.21239, RVA 0x283530:
 * builds 9 hardcoded stack std::strings of boss ids (guillotina_1..3, pyrophina,
 * zaratana, pyrophina_vs_zaratana, terminator_1..3) plus a parallel array of
 * POPUP_TRY_RESUMMON_* csv keys. The click handler at RVA 0x283DD0 captures the
 * id string of the pressed slot and queues the rematch via RVA 0x1C65A0, which
 * looks the id up in the data/house_boss_info.gon registry, so everything past
 * the menu itself is data-driven; only this 9-entry list is hardcoded.
 * The patch repoints the terminator_2 (C-1000) entry to terminatrix in place:
 * the two rip loads of the id construction at RVA 0x283741 are redirected to a
 * "terminatrix" buffer, the SSO size imm 0xC becomes 0xB, and the csv key at
 * RVA 0xF03958 becomes POPUP_TRY_RESUMMON_TX (the trailing 2 at 0xF0396C).
 * The buffer is VirtualAlloc'd within rip-relative reach (2GB) of the patch site:
 * the mod DLL itself loads ~500GB away from the exe on some machines, so a
 * static buffer in the DLL is not addressable by a disp32.
 * The full 0x40-byte construction block and the popup string are verified
 * first; any mismatch (wrong game version) skips the patch silently.
 */
static const uint8_t TX_T2_ENTRY_ORIG[0x40] = {
    0x0f,0x57,0xc0,0x0f,0x11,0x85,0xb0,0x01,0x00,0x00,0x48,0xc7,0x85,0xc0,0x01,0x00,
    0x00,0x0c,0x00,0x00,0x00,0x48,0xc7,0x85,0xc8,0x01,0x00,0x00,0x0f,0x00,0x00,0x00,
    0xf2,0x0f,0x10,0x05,0x1f,0x5c,0xc6,0x00,0xf2,0x0f,0x11,0x85,0xb0,0x01,0x00,0x00,
    0x8b,0x05,0x19,0x5c,0xc6,0x00,0x89,0x85,0xb8,0x01,0x00,0x00,0x44,0x88,0xbd,0xbc,
};
static const char TX_POPUP_ORIG[] = "POPUP_TRY_RESUMMON_T2";
static const char TX_ID[] = "terminatrix";

static bool WriteBytes(void* addr, const void* data, size_t len) {
    DWORD old;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(addr, data, len);
    VirtualProtect(addr, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return true;
}

static void* AllocRipReachable(uintptr_t site) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    for (uintptr_t step = 0x1000000; step < 0x70000000; step += 0x1000000) {
        for (int above = 0; above < 2; above++) {
            uintptr_t want = above ? site + step : site - step;
            void* p = VirtualAlloc((void*)want, si.dwAllocationGranularity, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (p) return p;
        }
    }
    return nullptr;
}

bool InitStevenResummonPatch(uintptr_t gameBase, MewjectorAPI* mj) {
    if (!gameBase || !mj || !mj->Log) return false;

    if (!TX_STEVEN_REPLACE_C1000) {
        mj->Log("Terminatrix", "steven resummon: C-1000 replacement disabled (independent slot pending)");
        return false;
    }

    uint8_t* entry = (uint8_t*)(gameBase + 0x283741);
    if (memcmp(entry, TX_T2_ENTRY_ORIG, sizeof(TX_T2_ENTRY_ORIG)) != 0) {
        mj->Log("Terminatrix", "steven resummon skipped: exe signature mismatch");
        return false;
    }
    char* popup = (char*)(gameBase + 0xF03958);
    if (memcmp(popup, TX_POPUP_ORIG, sizeof(TX_POPUP_ORIG)) != 0) {
        mj->Log("Terminatrix", "steven resummon skipped: popup key mismatch");
        return false;
    }

    char* idBuf = (char*)AllocRipReachable(gameBase + 0x283769);
    if (!idBuf) {
        mj->Log("Terminatrix", "steven resummon skipped: no rip-reachable memory");
        return false;
    }
    memcpy(idBuf, TX_ID, 12);

    uintptr_t idVA = (uintptr_t)idBuf;
    int64_t dispLo = (int64_t)idVA - (int64_t)(gameBase + 0x283769);
    int64_t dispHi = (int64_t)(idVA + 8) - (int64_t)(gameBase + 0x283777);
    if (dispLo < INT32_MIN || dispLo > INT32_MAX || dispHi < INT32_MIN || dispHi > INT32_MAX) {
        mj->Log("Terminatrix", "steven resummon skipped: id buffer out of rip range");
        return false;
    }
    int32_t dispLo32 = (int32_t)dispLo;
    int32_t dispHi32 = (int32_t)dispHi;

    static const uint8_t sizeImm[4] = {0x0b, 0x00, 0x00, 0x00};
    static const char popupX[1] = {'X'};
    bool ok = WriteBytes(entry + 0x11, sizeImm, 4)
        && WriteBytes(entry + 0x24, &dispLo32, 4)
        && WriteBytes(entry + 0x32, &dispHi32, 4)
        && WriteBytes(popup + 0x14, popupX, 1);

    mj->Log("Terminatrix", ok ? "steven resummon: C-1000 slot now resummons C-X (id buffer %p, %+lld / %+lld from site)"
                              : "steven resummon: write failed",
            idBuf, (long long)dispLo, (long long)dispHi);
    return ok;
}
