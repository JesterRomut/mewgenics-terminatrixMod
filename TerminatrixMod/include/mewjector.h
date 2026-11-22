#ifndef MEWJECTOR_H
#define MEWJECTOR_H
#include <windows.h>
#define MJ_API_VERSION 3
typedef int (__cdecl *MJ_fn_InstallHook)(
    UINT_PTR    rva,
    int         stolenBytes,
    void*       hookFn,
    void**      outTrampoline,
    int         priority,
    const char* owner
);
typedef int (__cdecl *MJ_fn_QueryHook)(
    UINT_PTR rva
);
typedef UINT_PTR (__cdecl *MJ_fn_AllocTypeIdPair)(
    const char* owner
);
typedef int (__cdecl *MJ_fn_RegisterName)(
    const char* category,
    const char* name,
    const char* owner
);
typedef const char* (__cdecl *MJ_fn_LookupName)(
    const char* category,
    const char* name
);
typedef UINT_PTR (__cdecl *MJ_fn_GetGameBase)(void);
typedef void (__cdecl *MJ_fn_Log)(
    const char* owner,
    const char* fmt,
    ...
);
typedef int (__cdecl *MJ_fn_VerifyHooks)(void);
typedef int (__cdecl *MJ_fn_GetVersion)(void);
typedef struct {
    MJ_fn_InstallHook     InstallHook;
    MJ_fn_QueryHook       QueryHook;
    MJ_fn_AllocTypeIdPair AllocTypeIdPair;
    MJ_fn_RegisterName    RegisterName;
    MJ_fn_LookupName      LookupName;
    MJ_fn_GetGameBase     GetGameBase;
    MJ_fn_Log             Log;
    MJ_fn_VerifyHooks     VerifyHooks;
    MJ_fn_GetVersion      GetVersion;
} MewjectorAPI;
static inline int MJ_RequireVersion(int apiVersion, const char* owner)
{
    HMODULE hMJ = GetModuleHandleA("version.dll");
    if (!hMJ) return 0;
    MJ_fn_GetVersion GetVersion = (MJ_fn_GetVersion)GetProcAddress(hMJ, "MJ_GetVersion");
    MJ_fn_Log Log = (MJ_fn_Log)GetProcAddress(hMJ, "MJ_Log");
    if (!GetVersion) return 0;
    if (apiVersion < 3 || apiVersion > MJ_API_VERSION)
    {
        if (Log)
        {
            Log(owner, "This mod tried to request a Mewjector API version unknown to its copy of mewjector.h");
            Log(owner, "(if you are a player please report this issue to the mod's developer)");
            Log(owner, "GetVersion(): %d, MJ_API_VERSION: %d, apiVersion: %d", GetVersion(), MJ_API_VERSION, apiVersion);
        }
        return 0;
    }
    else if (GetVersion() < apiVersion)
    {
        if(Log)
        {
            Log(owner, "This mod requires a newer version of Mewjector than currently installed.");
            Log(owner, "Available API version: %d, Requested API version: %d", GetVersion(), apiVersion);
            Log(owner, "Please check for a Mewjector update at:");

        }
        return 0;
    }
    return 1;
}
static inline int MJ_Require(const char* owner)
{
    return MJ_RequireVersion(MJ_API_VERSION, owner);
}
static inline int MJ_ResolveVersion(int apiVersion, MewjectorAPI* api)
{
    if (!api) return 0;
    memset(api, 0, sizeof(MewjectorAPI));
    HMODULE hMJ = GetModuleHandleA("version.dll");
    if (!hMJ) return 0;
    api->GetVersion = (MJ_fn_GetVersion)GetProcAddress(hMJ, "MJ_GetVersion");
    if (apiVersion < 3 || apiVersion > MJ_API_VERSION) return 0;
    if (!api->GetVersion) return 0;
    if (api->GetVersion() < apiVersion) return 0;
    #define MJ__RESOLVE(field, name) \
        api->field = (MJ_fn_##field)GetProcAddress(hMJ, "MJ_" name); \
        if (!api->field) return 0;
    MJ__RESOLVE(InstallHook,     "InstallHook");
    MJ__RESOLVE(QueryHook,       "QueryHook");
    MJ__RESOLVE(AllocTypeIdPair, "AllocTypeIdPair");
    MJ__RESOLVE(RegisterName,    "RegisterName");
    MJ__RESOLVE(LookupName,      "LookupName");
    MJ__RESOLVE(GetGameBase,     "GetGameBase");
    MJ__RESOLVE(Log,             "Log");
    MJ__RESOLVE(VerifyHooks,     "VerifyHooks");
    #undef MJ__RESOLVE
    return 1;
}
static inline int MJ_Resolve(MewjectorAPI* api)
{
    return MJ_ResolveVersion(MJ_API_VERSION, api);
}
#endif 
