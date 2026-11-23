#include <windows.h>
#include <string>
#include <cstdio>
#include "mewjector.h"
#include "csf_core_api.h"

#define MOD_NAME "Terminatrix"

static MewjectorAPI mj;
static CSFCoreAPI g_csf;

typedef void (__fastcall* StrCtor_t)(void* strBuf, const char* s);
typedef void (__fastcall* StrDtor_t)(void* strBuf);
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

static StrCtor_t fnStrCtor = nullptr;
static StrDtor_t fnStrDtor = nullptr;
static ApplyStatus_t fnApplyStatus = nullptr;

static void ApplyStatusHelper(const char* statusName, void* target, int stacks, const char* dataStr = nullptr) {
    if (!fnStrCtor || !fnApplyStatus) return;

    char nameBuf[32];
    fnStrCtor(nameBuf, statusName);

    char dataBuf[32];
    void* pData = nullptr;
    if (dataStr) {
        fnStrCtor(dataBuf, dataStr);
        pData = dataBuf;
    }

    fnApplyStatus(nameBuf, target, stacks, pData, target, nullptr, false, false);

    if (dataStr && fnStrDtor) {
        fnStrDtor(dataBuf);
    }
}

void __fastcall TX_Cannon_OnDamage(void* self, void* event_data) {
    if (!self || !event_data) return;

    int32_t* pStacks = (int32_t*)((char*)self + 0x5C);
    if (*pStacks <= 0) return;

    void* bearer = *(void**)((char*)self + 0x38);
    if (!bearer) return;

    *pStacks -= 1;
    int remaining = *pStacks;

    if (remaining > 0) {
        char key[32];
        snprintf(key, sizeof(key), "TX_HIT_%d", remaining);
        ApplyStatusHelper("ShowText", bearer, 0, key);
    } else {
        if (g_csf.RequestRemoval) {
            g_csf.RequestRemoval(self);
        }
        ApplyStatusHelper("RemoveStatus", bearer, 0, "TX_PlasmaCharged");
        ApplyStatusHelper("TX_CannonBroken", bearer, 1, nullptr);
        ApplyStatusHelper("ShowText", bearer, 0, "TX_CAN_BROKEN");
        ApplyStatusHelper("DoScreenShake", bearer, 1, nullptr);
        ApplyStatusHelper("ParticleBurst", bearer, 0, "Gibs_terminatorskin");
    }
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
        if (!gameBase) gameBase = (uintptr_t)GetModuleHandleA(NULL);

        fnStrCtor = (StrCtor_t)(gameBase + 0x52af0);
        fnStrDtor = (StrDtor_t)(gameBase + 0x52780);
        fnApplyStatus = (ApplyStatus_t)(gameBase + 0x483120);

        if (CSFCore_Resolve(&g_csf)) {
            if (g_csf.RegisterBehavior) {
                g_csf.RegisterBehavior("TX_Cannon_OnDamage", 67, CSF_CHAIN_REPLACE, (void*)TX_Cannon_OnDamage);
            }
            g_csf.RegisterExtension("TX_CannonDurability", 67, (void*)TX_Cannon_OnDamage);
        }
    }
    return TRUE;
}
