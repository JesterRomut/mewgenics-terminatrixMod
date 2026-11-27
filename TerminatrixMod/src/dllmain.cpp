#include <windows.h>
#include <cstdint>
#include "mewjector.h"
#include "csf_core_api.h"
#include "mcpf_transform_patch.h"
#include "turnkind_probe.h"

#define MOD_NAME "Terminatrix"

static MewjectorAPI mj;
static CSFCoreAPI g_csf;

typedef void (__fastcall* StrCtor_t)(void* strBuf, const char* s);
typedef void (__fastcall* TriggerAbilityFromPassive_t)(void* passive, void* strBufAbilityName, bool arg3, bool immediate);

static StrCtor_t fnStrCtor = nullptr;
static TriggerAbilityFromPassive_t fnTriggerAbilityFromPassive = nullptr;

void __fastcall TX_Cannon_OnDamage(void* self, void* report) {
    if (!self || !report) return;

    /* report + 0x14 is health damage taken (int32_t), report + 0x18 is shield damage taken (int32_t), verified from StatusOnTakeHealthOrShieldDamage slot 67 at RVA 0x78760 in Mewgenics v1.1.21239. */
    int32_t hpDmg = *(int32_t*)((char*)report + 0x14);
    int32_t shieldDmg = *(int32_t*)((char*)report + 0x18);
    if (hpDmg <= 0 && shieldDmg <= 0) return;

    int32_t* pStacks = (int32_t*)((char*)self + CSF_INSTANCE_COUNTER);
    if (*pStacks <= 0) return;

    *pStacks -= 1;
    if (*pStacks <= 0) {
        *pStacks = 0;
        if (fnStrCtor && fnTriggerAbilityFromPassive) {
            *(uint8_t*)((char*)self + 0x77) = 0;
            *(uint8_t*)((char*)self + 0x78) = 0;
            char nameBuf[32];
            fnStrCtor(nameBuf, "TX_CannonMeltdown");
            fnTriggerAbilityFromPassive(self, nameBuf, false, false);
        }
        if (g_csf.RequestRemoval) {
            g_csf.RequestRemoval(self);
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
         * Passive::TriggerAbility in Mewgenics v1.1.21239.
         * RVA 0x76ab80.
         * Resolves ability by name on bearer character, builds ability action and enqueues into event queue.
         * Callee destructs std::string passed in rdx.
         */
        fnTriggerAbilityFromPassive = (TriggerAbilityFromPassive_t)(gameBase + 0x76ab80);

        InitMCPFTransformPatch(gameBase, &mj);
        InitTurnKindProbe(gameBase, &mj, hModule);

        if (CSFCore_Resolve(&g_csf)) {
            if (g_csf.RegisterBehavior) {
                g_csf.RegisterBehavior("TX_Cannon_OnDamage", 67, CSF_CHAIN_REPLACE, (void*)TX_Cannon_OnDamage);
            }
            g_csf.RegisterExtension("TX_PlasmaCharged", 67, (void*)TX_Cannon_OnDamage);
        }
    }
    return TRUE;
}
