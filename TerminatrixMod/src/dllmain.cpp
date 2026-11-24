#include <windows.h>
#include <cstdint>
#include "mewjector.h"
#include "csf_core_api.h"
#include "mcpf_transform_patch.h"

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
typedef void* (__fastcall* FindAbility_t)(void* character, void* strBuf, bool include_unusable);
typedef void* (__fastcall* TriggerAbility_t)(void* character, void* ability, void* eventContext);

static StrCtor_t fnStrCtor = nullptr;
static StrDtor_t fnStrDtor = nullptr;
static ApplyStatus_t fnApplyStatus = nullptr;
static FindAbility_t fnFindAbility = nullptr;
static TriggerAbility_t fnTriggerAbility = nullptr;

static void ApplyStatus(const char* statusName, void* target, int stacks) {
    if (!fnStrCtor || !fnApplyStatus) return;

    char nameBuf[32];
    fnStrCtor(nameBuf, statusName);

    fnApplyStatus(nameBuf, target, stacks, nullptr, target, nullptr, false, false);

    if (fnStrDtor) {
        fnStrDtor(nameBuf);
    }
}

static void TriggerAbility(void* character, const char* abilityName, void* eventContext) {
    if (!fnStrCtor || !fnFindAbility || !fnTriggerAbility || !character || !abilityName) return;

    char nameBuf[32];
    fnStrCtor(nameBuf, abilityName);

    void* ability = fnFindAbility(character, nameBuf, true);

    if (fnStrDtor) {
        fnStrDtor(nameBuf);
    }

    if (ability) {
        fnTriggerAbility(character, ability, eventContext);
    }
}

void __fastcall TX_Cannon_OnDamage(void* self, void* event_data) {
    if (!self || !event_data) return;

    int32_t* pStacks = (int32_t*)((char*)self + 0x5C);
    if (*pStacks <= 0) return;

    *pStacks -= 1;
    if (*pStacks <= 0) {
        *pStacks = 0;
        void* bearer = CSF_BEARER(self);
        if (g_csf.RequestRemoval) {
            g_csf.RequestRemoval(self);
        }
        if (bearer) {
            TriggerAbility(bearer, "TX_CannonMeltdown", event_data);
        }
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

        /*
         * std::string constructor in Mewgenics v1.1.21239.
         * RVA 0x52af0.
         */
        fnStrCtor = (StrCtor_t)(gameBase + 0x52af0);
        /*
         * std::string destructor in Mewgenics v1.1.21239.
         * RVA 0x52780.
         */
        fnStrDtor = (StrDtor_t)(gameBase + 0x52780);
        /*
         * StatusManager::ApplyStatus in Mewgenics v1.1.21239.
         * RVA 0x483120.
         */
        fnApplyStatus = (ApplyStatus_t)(gameBase + 0x483120);
        /*
         * glaiel::Character::FindAbility in Mewgenics v1.1.21239.
         * RVA 0x118df0.
         */
        fnFindAbility = (FindAbility_t)(gameBase + 0x118df0);
        /*
         * QueueTriggerAbility in Mewgenics v1.1.21239.
         * RVA 0x677700.
         */
        fnTriggerAbility = (TriggerAbility_t)(gameBase + 0x677700);

        InitMCPFTransformPatch(gameBase, &mj);

        if (CSFCore_Resolve(&g_csf)) {
            if (g_csf.RegisterBehavior) {
                g_csf.RegisterBehavior("TX_Cannon_OnDamage", 67, CSF_CHAIN_REPLACE, (void*)TX_Cannon_OnDamage);
            }
            g_csf.RegisterExtension("TX_PlasmaCharged", 67, (void*)TX_Cannon_OnDamage);
        }
    }
    return TRUE;
}
