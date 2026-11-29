#include <windows.h>
#include <cstdint>
#include <cstring>
#include <intrin.h>
#include "mewjector.h"
#include "csf_core_api.h"
#include "mcpf_transform_patch.h"
// #include "steven_resummon_patch.h"
// #include "steven_tenth_slot.h"

#define MOD_NAME "Terminatrix"

#if defined(_MSC_VER)
#define TX_RETURN_ADDRESS() _ReturnAddress()
#else
#define TX_RETURN_ADDRESS() __builtin_return_address(0)
#endif

static MewjectorAPI mj;
static CSFCoreAPI g_csf;
static uintptr_t g_gameBase = 0;

typedef void(__fastcall *StrCtor_t)(void *strBuf, const char *s);
typedef void(__fastcall *TriggerAbilityFromPassive_t)(void *passive, void *strBufAbilityName, bool arg3, bool immediate);
typedef bool(__fastcall *Equipment_IsQuestItem_t)(const void *item);

static StrCtor_t fnStrCtor = nullptr;
static TriggerAbilityFromPassive_t fnTriggerAbilityFromPassive = nullptr;
static Equipment_IsQuestItem_t fnEquipment_IsQuestItem_Trampoline = nullptr;

static const char *ReadMsvcStdString(const void *pStr)
{
    if (!pStr)
        return nullptr;
    size_t len = *(const size_t *)((const char *)pStr + 0x10);
    size_t cap = *(const size_t *)((const char *)pStr + 0x18);
    if (len == 0 || len > cap)
        return nullptr;
    return (cap >= 16) ? *(const char *const *)pStr : (const char *)pStr;
}

static bool __fastcall Hook_Equipment_IsQuestItem(const void *item)
{
    /* Only bypass the pre-embark unequipped quest item check (RVA 0x34dcd0 -> call at 0x34dd36, retaddr 0x34dd3b). */
    if (item && g_gameBase && (uintptr_t)TX_RETURN_ADDRESS() == (g_gameBase + 0x34dd3b))
    {
        const char *id = ReadMsvcStdString((const char *)item + 8);
        if (id && (strcmp(id, "C800Collar") == 0 || strcmp(id, "CXCollar") == 0))
        {
            return false;
        }
    }
    return fnEquipment_IsQuestItem_Trampoline ? fnEquipment_IsQuestItem_Trampoline(item) : false;
}

void __fastcall TX_Cannon_OnDamage(void *self, void *report)
{
    if (!self || !report)
        return;

    /* report + 0x14 is health damage taken (int32_t), report + 0x18 is shield damage taken (int32_t), verified from StatusOnTakeHealthOrShieldDamage slot 67 at RVA 0x78760 in Mewgenics v1.1.21239. */
    int32_t hpDmg = *(int32_t *)((char *)report + 0x14);
    int32_t shieldDmg = *(int32_t *)((char *)report + 0x18);
    if (hpDmg <= 1 && shieldDmg <= 1)
        return;

    int32_t *pStacks = (int32_t *)((char *)self + CSF_INSTANCE_COUNTER);
    if (*pStacks <= 0)
        return;

    if (mj.Log)
    {
        mj.Log(MOD_NAME, "meltdown cb: stacks %d hp %d sh %d", *pStacks, hpDmg, shieldDmg);
    }

    *pStacks -= 1;
    if (*pStacks <= 0)
    {
        *pStacks = 0;
        /* The character's UseAbilityWhenOutOfStatus passive fires TX_CannonMeltdown on removal. */
        if (g_csf.RequestRemoval)
        {
            g_csf.RequestRemoval(self);
        }
    }
}

extern "C" __declspec(dllexport) void MewtatorPlugin()
{
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);
        if (!MJ_Require(MOD_NAME) || !MJ_Resolve(&mj))
        {
            return TRUE;
        }

        uintptr_t gameBase = (uintptr_t)mj.GetGameBase();
        if (!gameBase)
            gameBase = (uintptr_t)GetModuleHandleA(NULL);
        g_gameBase = gameBase;

        /*
         * Equipment::IsQuestItem in Mewgenics v1.1.21239.
         * RVA 0x2ddfe0, prologue: 40 53 48 83 ec 40 48 8b d1 48 8b 0d e0 99 0e 01 (16 bytes).
         */
        uint8_t *pIsQuestItem = (uint8_t *)(gameBase + 0x2ddfe0);
        if (*(uint32_t *)pIsQuestItem == 0x83485340)
        {
            mj.InstallHook(0x2ddfe0, 0x10, (void *)Hook_Equipment_IsQuestItem, (void **)&fnEquipment_IsQuestItem_Trampoline, 20, MOD_NAME);
        }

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
        // InitStevenResummonPatch(gameBase, &mj);
        // InitStevenTenthSlot(gameBase, &mj);

        if (CSFCore_Resolve(&g_csf))
        {
            if (g_csf.RegisterBehavior)
            {
                g_csf.RegisterBehavior("TX_Cannon_OnDamage", 67, CSF_CHAIN_REPLACE, (void *)TX_Cannon_OnDamage);
            }
            g_csf.RegisterExtension("TX_PlasmaCharged", 67, (void *)TX_Cannon_OnDamage);
        }
    }
    return TRUE;
}
