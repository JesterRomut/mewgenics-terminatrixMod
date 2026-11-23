#ifndef CSF_CORE_API_H
#define CSF_CORE_API_H
#include <windows.h>
#include <stdint.h>
#include <stdio.h>   
#include <string.h>  
#define CSF_CORE_API_VERSION     0
#define CSF_CORE_API_MIN_VERSION 0
#define CSF_CHAIN_AFTER    0   
#define CSF_CHAIN_REPLACE  1   
#define CSF_APPLY_ACCUMULATE   0   
#define CSF_APPLY_PRESENCE     1   
#define CSF_APPLY_OVERWRITE    2   
#define CSF_APPLY_CLONE_DONOR -1   
#define CSF_VIEW_MAX_PARAMS 8
typedef struct CSFSidecarView {
    uint32_t struct_size;
    void*    instance;
    void*    entity;
    int      status_def_idx;
    int      int_params[CSF_VIEW_MAX_PARAMS];
    double   dbl_params[CSF_VIEW_MAX_PARAMS];
} CSFSidecarView;
#define CSF_CONFIG_MAX_PARAMS 4
typedef struct CSFStatusConfigView {
    uint32_t    struct_size;
    const char* name;
    const char* donor_name;
    const char* display;
    const char* category;
    int         apply_mode;
    int         int_defaults[CSF_CONFIG_MAX_PARAMS];
    double      dbl_defaults[CSF_CONFIG_MAX_PARAMS];
} CSFStatusConfigView;
typedef struct CSF_ElementMask {
    uint32_t w0;   
    uint32_t w1;   
} CSF_ElementMask;
#define CSF_ELEMENT_FIRE            0x00000004u  
#define CSF_ELEMENT_WATER           0x00000008u  
#define CSF_ELEMENT_COLD            0x00000020u  
#define CSF_ELEMENT_FIRE_FUEL       0x00000080u  
#define CSF_ELEMENT_OBSERVED_BIT_26 0x04000000u  
#define CSF_ELEMENT_HEAT            0x00000002u  
typedef struct CSF_ImmunityMask {
    uint32_t w0;   
    uint32_t w1;   
} CSF_ImmunityMask;
#define CSF_IMMUNITY_BURN           0x00000004u  
#define CSF_IMMUNITY_WET            0x00000008u  
#define CSF_IMMUNITY_COLD           0x00000020u  
#define CSF_IMMUNITY_PETRIFY        0x00000200u  
#define CSF_IMMUNITY_BLEED          0x00004000u  
#define CSF_IMMUNITY_IMMOBILIZE     0x00100000u  
#define CSF_IMMUNITY_INCAPACITATE   0x00200000u  
#define CSF_IMMUNITY_INCAP_GROUP    (CSF_IMMUNITY_IMMOBILIZE | CSF_IMMUNITY_INCAPACITATE)               
#define CSF_IMMUNITY_PETRIFY_MASK   (CSF_IMMUNITY_INCAP_GROUP | CSF_IMMUNITY_PETRIFY)                   
#define CSF_IMMUNITY_FREEZE_MASK    (CSF_IMMUNITY_INCAP_GROUP | CSF_IMMUNITY_COLD)                      
#define CSF_IMMUNITY_W1_BIT_5       0x00000020u  
#define CSF_STAT_STRENGTH       0x5bc
#define CSF_STAT_DEXTERITY      0x5c0
#define CSF_STAT_CONSTITUTION   0x5c4
#define CSF_STAT_INTELLIGENCE   0x5c8
#define CSF_STAT_SPEED          0x5cc
#define CSF_STAT_CHARISMA       0x5d0
#define CSF_STAT_LUCK           0x5d4
typedef enum {
    CSF_STAT_IDX_STRENGTH     = 0,
    CSF_STAT_IDX_DEXTERITY    = 1,
    CSF_STAT_IDX_CONSTITUTION = 2,
    CSF_STAT_IDX_INTELLIGENCE = 3,
    CSF_STAT_IDX_SPEED        = 4,
    CSF_STAT_IDX_CHARISMA     = 5,
    CSF_STAT_IDX_LUCK         = 6,
    CSF_STAT_COUNT            = 7
} CSF_StatIndex;
#define CSF_STAT_BLOCK_BASE   CSF_STAT_STRENGTH  
#define CSF_STAT_BLOCK_STRIDE 4                   
#define CSF_STAT_OFFSET(idx)  (CSF_STAT_BLOCK_BASE + (int)(idx) * CSF_STAT_BLOCK_STRIDE)
#define CSF_BEARER(inst)          (*(void**)((char*)(inst) + 0x38))
#define CSF_INSTANCE_COUNTER      0x5c
typedef int (__cdecl *CSFCore_fn_GetVersion)(void);
typedef int (__cdecl *CSFCore_fn_RegisterExtension)(
    const char* statusName,
    int         slotIndex,
    void*       fnPtr
);
typedef int (__cdecl *CSFCore_fn_GetSidecarForInstance)(
    void*           instance,
    CSFSidecarView* out_view
);
typedef int (__cdecl *CSFCore_fn_GetConfig)(
    const char*          statusName,
    CSFStatusConfigView* out_view
);
typedef void (__cdecl *CSFCore_fn_Log)(
    const char* fmt,
    ...
);
typedef UINT_PTR (__cdecl *CSFCore_fn_GetGameBase)(void);
typedef void* (__cdecl *CSFCore_fn_GetDonorSlotFn)(
    const char* donorName,
    int         slotIndex
);
typedef int (__cdecl *CSFCore_fn_RegisterBehavior)(
    const char* name,
    int         slotIndex,
    int         chainMode,
    void*       fn
);
typedef void (__cdecl *CSFCore_fn_RequestRemoval)(
    void* instance
);
typedef int (__cdecl *CSFCore_fn_SidecarIntByName)(
    void*       instance,
    const char* paramName
);
typedef double (__cdecl *CSFCore_fn_SidecarDblByName)(
    void*       instance,
    const char* paramName
);
typedef struct {
    CSFCore_fn_GetVersion            GetVersion;
    CSFCore_fn_RegisterExtension     RegisterExtension;
    CSFCore_fn_GetSidecarForInstance GetSidecarForInstance;
    CSFCore_fn_GetConfig             GetConfig;
    CSFCore_fn_Log                   Log;
    CSFCore_fn_GetGameBase           GetGameBase;
    CSFCore_fn_GetDonorSlotFn        GetDonorSlotFn;
    CSFCore_fn_RegisterBehavior      RegisterBehavior;   
    CSFCore_fn_RequestRemoval        RequestRemoval;     
    CSFCore_fn_SidecarIntByName      SidecarIntByName;   
    CSFCore_fn_SidecarDblByName      SidecarDblByName;   
} CSFCoreAPI;
static HMODULE CSFCore__FindActiveModule(void)
{
    HMODULE hCore = NULL;
    {
        HMODULE hMJ = GetModuleHandleA("version.dll");
        if (hMJ) {
            typedef const char* (__cdecl *LookupFn)(const char*, const char*);
            LookupFn lookup = (LookupFn)GetProcAddress(hMJ, "MJ_LookupName");
            if (lookup) {
                const char* tok = lookup("csf_core", "active");
                if (tok) {
                    unsigned long long addr = 0;
                    if (sscanf(tok, "0x%llx", &addr) == 1 && addr) {
                        hCore = (HMODULE)(UINT_PTR)addr;
                    }
                }
            }
        }
    }
    if (hCore) return hCore;
    hCore = GetModuleHandleA("csf_core.dll");
    return hCore;
}
static int CSFCore_Resolve(CSFCoreAPI* api)
{
    HMODULE hCore;
    if (!api) return 0;
    memset(api, 0, sizeof(CSFCoreAPI));
    hCore = CSFCore__FindActiveModule();
    if (!hCore) return 0;
    api->GetVersion = (CSFCore_fn_GetVersion)GetProcAddress(hCore, "CSFCore_GetVersion");
    if (!api->GetVersion) return 0;
    if (api->GetVersion() < CSF_CORE_API_MIN_VERSION) return 0;
    #define CSF__RESOLVE(field) \
        api->field = (CSFCore_fn_##field)GetProcAddress(hCore, "CSFCore_" #field); \
        if (!api->field) return 0;
    CSF__RESOLVE(RegisterExtension);
    CSF__RESOLVE(GetSidecarForInstance);
    CSF__RESOLVE(GetConfig);
    CSF__RESOLVE(Log);
    CSF__RESOLVE(GetGameBase);
    CSF__RESOLVE(GetDonorSlotFn);
    #undef CSF__RESOLVE
    #define CSF__RESOLVE_OPT(field) \
        api->field = (CSFCore_fn_##field)GetProcAddress(hCore, "CSFCore_" #field);
    CSF__RESOLVE_OPT(RegisterBehavior);
    CSF__RESOLVE_OPT(RequestRemoval);
    CSF__RESOLVE_OPT(SidecarIntByName);
    CSF__RESOLVE_OPT(SidecarDblByName);
    #undef CSF__RESOLVE_OPT
    return 1;
}
static int CSFCore_RequestMergeFromDir(const char* modDir)
{
    HMODULE hCore;
    typedef int (__cdecl *CSFCore_fn_MergeExternalGon)(const char* modDir);
    CSFCore_fn_MergeExternalGon merge;
    if (!modDir) return 0;
    hCore = CSFCore__FindActiveModule();
    if (!hCore) return 0;
    merge = (CSFCore_fn_MergeExternalGon)
        GetProcAddress(hCore, "CSFCore_MergeExternalGon");
    if (!merge) return 0;
    return merge(modDir);
}
static int CSFCore_MergeGonFromMyDir(HMODULE hSelf)
{
    char  path[MAX_PATH];
    DWORD len;
    char* lastBack;
    char* lastFwd;
    char* lastSep;
    if (!hSelf) return 0;
    len = GetModuleFileNameA(hSelf, path, (DWORD)sizeof(path));
    if (len == 0 || len >= sizeof(path)) return 0;
    lastBack = strrchr(path, '\\');
    lastFwd  = strrchr(path, '/');
    lastSep  = (lastBack > lastFwd) ? lastBack : lastFwd;
    if (!lastSep) return 0;
    *(lastSep + 1) = '\0';
    return CSFCore_RequestMergeFromDir(path);
}
#ifndef CSF__RETRY_INTERVAL_MS
#define CSF__RETRY_INTERVAL_MS   250
#endif
#ifndef CSF__RETRY_MAX_ATTEMPTS
#define CSF__RETRY_MAX_ATTEMPTS  240   
#endif
static PTP_TIMER  csf__retryTimer    = NULL;
static int        csf__retryAttempts = 0;
static int        csf__retryDone     = 0;
static CSFCoreAPI csf__retryApi;
static int (*csf__retryInitFn)(CSFCoreAPI* api) = NULL;
static VOID CALLBACK CSFCore__RetryCallback(
    PTP_CALLBACK_INSTANCE instance, PVOID context, PTP_TIMER timer)
{
    (void)instance;
    (void)context;
    (void)timer;
    if (csf__retryDone) return;
    csf__retryAttempts++;
    if (CSFCore_Resolve(&csf__retryApi) &&
        csf__retryInitFn &&
        csf__retryInitFn(&csf__retryApi))
    {
        SetThreadpoolTimer(csf__retryTimer, NULL, 0, 0);
        csf__retryDone = 1;
        OutputDebugStringA("[csf_core_api] deferred init succeeded\n");
        return;
    }
    if (csf__retryAttempts >= CSF__RETRY_MAX_ATTEMPTS)
    {
        SetThreadpoolTimer(csf__retryTimer, NULL, 0, 0);
        csf__retryDone = 1;
        OutputDebugStringA("[csf_core_api] deferred init timed out "
                           "(csf_core never became ready, or target "
                           "status(es) never appeared)\n");
    }
}
static int CSFCore_InitOrWait(int (*initFn)(CSFCoreAPI* api))
{
    LARGE_INTEGER due;
    FILETIME      ft;
    if (!initFn) return 0;
    if (CSFCore_Resolve(&csf__retryApi))
    {
        if (initFn(&csf__retryApi))
        {
            csf__retryDone = 1;
            return 1;
        }
    }
    csf__retryInitFn   = initFn;
    csf__retryAttempts = 0;
    csf__retryDone     = 0;
    csf__retryTimer = CreateThreadpoolTimer(CSFCore__RetryCallback, NULL, NULL);
    if (!csf__retryTimer)
    {
        OutputDebugStringA("[csf_core_api] CreateThreadpoolTimer failed -"
                           "deferred init abandoned\n");
        return 0;
    }
    due.QuadPart = -((LONGLONG)CSF__RETRY_INTERVAL_MS * 10000LL);
    ft.dwLowDateTime  = (DWORD) due.u.LowPart;
    ft.dwHighDateTime = (DWORD) due.u.HighPart;
    SetThreadpoolTimer(csf__retryTimer, &ft, CSF__RETRY_INTERVAL_MS, 0);
    OutputDebugStringA("[csf_core_api] csf_core not ready at DllMain time -"
                       "scheduled retry timer (250ms interval, ~60s cap)\n");
    return 0;
}
static void CSFCore_Shutdown(void)
{
    PTP_TIMER timer;
    csf__retryDone = 1;
    timer = csf__retryTimer;
    if (!timer) return;
    SetThreadpoolTimer(timer, NULL, 0, 0);
    WaitForThreadpoolTimerCallbacks(timer, TRUE);
    CloseThreadpoolTimer(timer);
    csf__retryTimer  = NULL;
    csf__retryInitFn = NULL;
}
#endif 
