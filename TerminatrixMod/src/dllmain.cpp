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

void __fastcall TX_Cannon_OnDamage(void* self, void* damage_ctx, char flag) {
    (void)flag;
    if (!self || !damage_ctx) return;

    /* damage_ctx + 0x90 is incoming damage (int32_t), verified from Brace slot 63 at RVA 0xa0c00 in Mewgenics v1.1.21239. */
    int32_t damage = *(int32_t*)((char*)damage_ctx + 0x90);
    if (damage <= 0) return;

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
                g_csf.RegisterBehavior("TX_Cannon_OnDamage", 63, CSF_CHAIN_REPLACE, (void*)TX_Cannon_OnDamage);
            }
            g_csf.RegisterExtension("TX_PlasmaCharged", 63, (void*)TX_Cannon_OnDamage);
        }
    }
    return TRUE;
}
