#include <windows.h>
#include <string>
#include <unordered_map>
#include "mewjector.h"

static MewjectorAPI mj;

#define MOD_NAME "Terminatrix"

typedef void* (__fastcall* ApplyStatus_t)(
    void* name,
    void* target,
    int stacks,
    void* data,
    void* source,
    void* dmg,
    bool p7,
    bool p8
);

typedef void* (__fastcall* AddStatusInternal_t)(
    void* src,
    void* tgt,
    void* statusName,
    int* pStacks,
    void* data,
    void* dmg,
    bool p7
);

typedef void (__fastcall* StringDtor_t)(void* strObj);
typedef int (__fastcall* StatusNameToId_t)(void* name);
typedef int (__fastcall* GetStatusFlags_t)(void* name);
typedef bool (__fastcall* HasStatus_t)(void* name);
typedef unsigned char (__fastcall* StatusNameToMeta_t)(void* name);
typedef int (__fastcall* StatusFunc2_t)(void* name);
typedef uint64_t (__fastcall* StatusFunc6_t)(void* name);
typedef uint64_t (__fastcall* StatusFunc7_t)(void* name);
typedef uint64_t (__fastcall* StatusFunc8_t)(void* name);
typedef uint64_t (__fastcall* StatusFunc9_t)(void* name);

static ApplyStatus_t Original_ApplyStatus = nullptr;
static AddStatusInternal_t fnAddStatus = nullptr;
static StringDtor_t fnStringDtor = nullptr;

static StatusNameToId_t Original_StatusNameToId = nullptr;
static GetStatusFlags_t Original_GetStatusFlags = nullptr;
static HasStatus_t Original_HasStatus = nullptr;
static StatusNameToMeta_t Original_StatusNameToMeta = nullptr;
static StatusFunc2_t Original_StatusFunc2 = nullptr;
static StatusFunc6_t Original_StatusFunc6 = nullptr;
static StatusFunc7_t Original_StatusFunc7 = nullptr;
static StatusFunc8_t Original_StatusFunc8 = nullptr;
static StatusFunc9_t Original_StatusFunc9 = nullptr;

struct CXState {
    bool isCharged = false;
    int hits = 0;
    bool isBroken = false;
};

static std::unordered_map<void*, CXState> g_cxStates;

struct GameStr {
    char buf[16] = {0};
    size_t size = 0;
    size_t cap = 15;
    GameStr(const char* s) {
        size = strlen(s);
        if (size <= 15) {
            memcpy(buf, s, size + 1);
            cap = 15;
        }
    }
};

static const char* GetStr(void* strObj) {
    if (!strObj) return "";
    size_t cap = *(size_t*)((uintptr_t)strObj + 0x18);
    if (cap > 15) {
        char* p = *(char**)strObj;
        return p ? p : "";
    }
    return (const char*)strObj;
}

static bool IsTXStatus(void* strObj) {
    const char* s = GetStr(strObj);
    return (s[0] == 'T' && s[1] == 'X' && s[2] == '_');
}

int __fastcall Detour_StatusNameToId(void* name) {
    if (IsTXStatus(name)) {
        const char* s = GetStr(name);
        int customId = 2000;
        if (strcmp(s, "TX_CannonDurability") == 0) {
            customId = 2001;
        } else if (strcmp(s, "TX_CannonBroken") == 0) {
            customId = 2002;
        } else if (strcmp(s, "TX_PlasmaCharged") == 0) {
            customId = 2003;
        } else {
            int h = 0;
            for (int i = 3; s[i]; ++i) {
                h = (h * 31) + (unsigned char)s[i];
            }
            customId = 2100 + (h & 0x7fff);
        }
        if (fnStringDtor) fnStringDtor(name);
        return customId;
    }
    return Original_StatusNameToId(name);
}

int __fastcall Detour_GetStatusFlags(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_GetStatusFlags(name);
}

bool __fastcall Detour_HasStatus(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return true;
    }
    return Original_HasStatus(name);
}

unsigned char __fastcall Detour_StatusNameToMeta(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_StatusNameToMeta(name);
}

int __fastcall Detour_StatusFunc2(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_StatusFunc2(name);
}

uint64_t __fastcall Detour_StatusFunc6(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_StatusFunc6(name);
}

uint64_t __fastcall Detour_StatusFunc7(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_StatusFunc7(name);
}

uint64_t __fastcall Detour_StatusFunc8(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_StatusFunc8(name);
}

uint64_t __fastcall Detour_StatusFunc9(void* name) {
    if (IsTXStatus(name)) {
        if (fnStringDtor) fnStringDtor(name);
        return 0;
    }
    return Original_StatusFunc9(name);
}

void* __fastcall Detour_ApplyStatus(
    void* name,
    void* target,
    int stacks,
    void* data,
    void* source,
    void* dmg,
    bool p7,
    bool p8
) {
    if (name) {
        const char* sName = GetStr(name);
        const char* sData = GetStr(data);
        if (strcmp(sName, "TX_PlasmaCharged") == 0) {
            if (target) {
                auto& state = g_cxStates[target];
                if (state.isBroken) {
                    return nullptr;
                }
                state.isCharged = true;
            }
            if (fnAddStatus) {
                int s = stacks;
                return fnAddStatus(source ? source : target, target, name, &s, data, dmg, p7);
            }
        } else if (strcmp(sName, "RemoveStatus") == 0) {
            if (strcmp(sData, "TX_PlasmaCharged") == 0) {
                if (target) {
                    g_cxStates[target].isCharged = false;
                }
            }
        } else if (strcmp(sName, "RemoveStatusStacks") == 0) {
            if (strcmp(sData, "TX_CannonDurability") == 0) {
                if (target) {
                    auto& state = g_cxStates[target];
                    if (state.isCharged && !state.isBroken) {
                        state.hits++;
                        if (state.hits >= 10) {
                            state.isBroken = true;
                            state.isCharged = false;
                            GameStr sShow("ShowText");
                            GameStr sText("TX_CAN_BROKEN");
                            Original_ApplyStatus(&sShow, target, 0, &sText, target, nullptr, false, false);
                            GameStr sShake("DoScreenShake");
                            Original_ApplyStatus(&sShake, target, 1, nullptr, target, nullptr, false, false);
                            GameStr sPart("ParticleBurst");
                            GameStr sGibs("Gibs_default");
                            Original_ApplyStatus(&sPart, target, 0, &sGibs, target, nullptr, false, false);
                            GameStr sRem("RemoveStatus");
                            GameStr sPls("TX_PlasmaCharged");
                            Original_ApplyStatus(&sRem, target, 0, &sPls, target, nullptr, false, false);
                            GameStr sBrk("TX_CannonBroken");
                            Original_ApplyStatus(&sBrk, target, 1, nullptr, target, nullptr, false, false);
                        }
                    }
                }
                return nullptr;
            }
        } else if (sName[0] == 'T' && sName[1] == 'X' && sName[2] == '_') {
            if (fnAddStatus) {
                int s = stacks;
                return fnAddStatus(source ? source : target, target, name, &s, data, dmg, p7);
            }
        }
    }
    return Original_ApplyStatus(name, target, stacks, data, source, dmg, p7, p8);
}

extern "C" __declspec(dllexport) void MewtatorPlugin() {
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        if (!MJ_Require(MOD_NAME) || !MJ_Resolve(&mj)) {
            return TRUE;
        }

        uintptr_t gameBase = (uintptr_t)mj.GetGameBase();
        fnAddStatus = (AddStatusInternal_t)(gameBase + 0x810BA0);
        fnStringDtor = (StringDtor_t)(gameBase + 0x52780);

        void* tramp = nullptr;
        if (mj.InstallHook(0x483120, 15, (void*)Detour_ApplyStatus, &tramp, 10, MOD_NAME)) {
            Original_ApplyStatus = (ApplyStatus_t)tramp;
        }
        if (mj.InstallHook(0x4929c0, 15, (void*)Detour_StatusNameToId, &tramp, 10, MOD_NAME)) {
            Original_StatusNameToId = (StatusNameToId_t)tramp;
        }
        if (mj.InstallHook(0x493190, 15, (void*)Detour_GetStatusFlags, &tramp, 10, MOD_NAME)) {
            Original_GetStatusFlags = (GetStatusFlags_t)tramp;
        }
        if (mj.InstallHook(0x492e80, 14, (void*)Detour_HasStatus, &tramp, 10, MOD_NAME)) {
            Original_HasStatus = (HasStatus_t)tramp;
        }
        if (mj.InstallHook(0x5028f0, 17, (void*)Detour_StatusNameToMeta, &tramp, 10, MOD_NAME)) {
            Original_StatusNameToMeta = (StatusNameToMeta_t)tramp;
        }
        if (mj.InstallHook(0x492c20, 15, (void*)Detour_StatusFunc2, &tramp, 10, MOD_NAME)) {
            Original_StatusFunc2 = (StatusFunc2_t)tramp;
        }
        if (mj.InstallHook(0x493690, 15, (void*)Detour_StatusFunc6, &tramp, 10, MOD_NAME)) {
            Original_StatusFunc6 = (StatusFunc6_t)tramp;
        }
        if (mj.InstallHook(0x493910, 15, (void*)Detour_StatusFunc7, &tramp, 10, MOD_NAME)) {
            Original_StatusFunc7 = (StatusFunc7_t)tramp;
        }
        if (mj.InstallHook(0x493b80, 15, (void*)Detour_StatusFunc8, &tramp, 10, MOD_NAME)) {
            Original_StatusFunc8 = (StatusFunc8_t)tramp;
        }
        if (mj.InstallHook(0x493e00, 15, (void*)Detour_StatusFunc9, &tramp, 10, MOD_NAME)) {
            Original_StatusFunc9 = (StatusFunc9_t)tramp;
        }
    }
    return TRUE;
}
