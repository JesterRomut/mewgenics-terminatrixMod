#include <windows.h>
#include <string>
#include <unordered_map>
#include <cstdio>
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

typedef void (__fastcall* StringDtor_t)(void* strObj);

static ApplyStatus_t Original_ApplyStatus = nullptr;
static StringDtor_t fnStringDtor = nullptr;

struct CXBossState {
    bool isCharged = false;
    int hits = 0;
    bool isBroken = false;
};

static std::unordered_map<void*, CXBossState> g_cxBosses;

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

        if (strcmp(sName, "TX_CannonDurability") == 0) {
            if (target && stacks >= 10) {
                g_cxBosses[target] = CXBossState();
            }
        }

        if (strcmp(sName, "TX_PlasmaCharged") == 0) {
            if (target) {
                auto& state = g_cxBosses[target];
                if (state.isBroken) {
                    if (fnStringDtor) fnStringDtor(name);
                    return nullptr;
                }
                state.isCharged = true;
                GameStr sShow("ShowText");
                GameStr sText("TX_CHARGED");
                Original_ApplyStatus(&sShow, target, 0, &sText, target, nullptr, false, false);
            }
        }

        if (strcmp(sName, "RemoveStatusStacks") == 0) {
            const char* sData = GetStr(data);
            if (strcmp(sData, "TX_CannonDurability") == 0) {
                if (target) {
                    auto& state = g_cxBosses[target];
                    if (!state.isCharged || state.isBroken) {
                        if (fnStringDtor) fnStringDtor(name);
                        return nullptr;
                    }
                    state.hits++;
                    if (state.hits < 10) {
                        char hitKey[32];
                        snprintf(hitKey, sizeof(hitKey), "TX_HIT_%d", 10 - state.hits);
                        GameStr sShow("ShowText");
                        GameStr sKey(hitKey);
                        Original_ApplyStatus(&sShow, target, 0, &sKey, target, nullptr, false, false);
                    } else {
                        state.isBroken = true;
                        state.isCharged = false;

                        GameStr sRem("RemoveStatus");
                        GameStr sPls("TX_PlasmaCharged");
                        Original_ApplyStatus(&sRem, target, 0, &sPls, target, nullptr, false, false);

                        GameStr sDeb("TX_CannonBroken");
                        Original_ApplyStatus(&sDeb, target, 1, nullptr, target, nullptr, false, false);

                        GameStr sShow("ShowText");
                        GameStr sBrk("TX_CAN_BROKEN");
                        Original_ApplyStatus(&sShow, target, 0, &sBrk, target, nullptr, false, false);

                        GameStr sShake("DoScreenShake");
                        Original_ApplyStatus(&sShake, target, 1, nullptr, target, nullptr, false, false);

                        GameStr sPart("ParticleBurst");
                        GameStr sGibs("Gibs_terminatorskin");
                        Original_ApplyStatus(&sPart, target, 0, &sGibs, target, nullptr, false, false);
                    }
                }
            } else if (strcmp(sData, "TX_PlasmaCharged") == 0) {
                if (target) {
                    auto& state = g_cxBosses[target];
                    state.isCharged = false;
                }
            }
        }

        if (strcmp(sName, "RemoveStatus") == 0) {
            const char* sData = GetStr(data);
            if (strcmp(sData, "TX_PlasmaCharged") == 0) {
                if (target) {
                    auto& state = g_cxBosses[target];
                    state.isCharged = false;
                }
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
        fnStringDtor = (StringDtor_t)(gameBase + 0x52780);

        void* tramp = nullptr;
        if (mj.InstallHook(0x483120, 15, (void*)Detour_ApplyStatus, &tramp, 10, MOD_NAME)) {
            Original_ApplyStatus = (ApplyStatus_t)tramp;
        }
    }
    return TRUE;
}
