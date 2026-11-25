#include <windows.h>
#include <cstdint>
#include "mewjector.h"
#include "mcpf_transform_patch.h"
#include "turnkind_probe.h"

#define MOD_NAME "Terminatrix"

static MewjectorAPI mj;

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

        InitMCPFTransformPatch(gameBase, &mj);
        InitTurnKindProbe(gameBase, &mj, hModule);
    }
    return TRUE;
}
