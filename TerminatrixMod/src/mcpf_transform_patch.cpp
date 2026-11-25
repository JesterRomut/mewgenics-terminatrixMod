#include "mcpf_transform_patch.h"
#include <windows.h>
#include <cstdint>
#include <cstring>

typedef bool (__cdecl* MCPF_ResolvePart_t)(const char* partName, const char* kind, int32_t* outFrame);
typedef bool (__cdecl* MCPF_ResolvePartForField_t)(const char* partName, const char* kind, const char* fieldName, int32_t* outFrame);

static MCPF_ResolvePart_t fnResolvePart = nullptr;
static MCPF_ResolvePartForField_t fnResolvePartForField = nullptr;

static bool ResolveMCPFPart(const char* partName, const char* kind, const char* fieldName, int32_t* outFrame) {
    if (!partName || !kind || !outFrame) return false;
    if (!fnResolvePartForField && !fnResolvePart) {
        HMODULE hMCPF = GetModuleHandleA("MewCatPartFramework.dll");
        if (hMCPF) {
            fnResolvePartForField = (MCPF_ResolvePartForField_t)GetProcAddress(hMCPF, "MewCatPartFramework_ResolvePartForField");
            fnResolvePart = (MCPF_ResolvePart_t)GetProcAddress(hMCPF, "MewCatPartFramework_ResolvePart");
        }
    }
    if (fnResolvePartForField && fieldName) {
        if (fnResolvePartForField(partName, kind, fieldName, outFrame)) {
            return true;
        }
    }
    if (fnResolvePart) {
        if (fnResolvePart(partName, kind, outFrame)) {
            return true;
        }
    }
    return false;
}

static bool MapTransformKeyToMCPF(const char* key, const char*& outKind, const char*& outField) {
    if (!key) return false;
    if (strcmp(key, "head") == 0) {
        outKind = "head";
        outField = "head";
        return true;
    }
    if (strcmp(key, "body") == 0) {
        outKind = "body";
        outField = "body";
        return true;
    }
    if (strcmp(key, "tail") == 0) {
        outKind = "tail";
        outField = "tail";
        return true;
    }
    if (strcmp(key, "mouth") == 0) {
        outKind = "mouth";
        outField = "mouth";
        return true;
    }
    if (strcmp(key, "texture") == 0) {
        outKind = "texture";
        outField = "texture";
        return true;
    }
    if (strcmp(key, "eye1") == 0) {
        outKind = "eye";
        outField = "lefteye";
        return true;
    }
    if (strcmp(key, "eye2") == 0) {
        outKind = "eye";
        outField = "righteye";
        return true;
    }
    if (strcmp(key, "eyes") == 0) {
        outKind = "eye";
        outField = "lefteye";
        return true;
    }
    if (strcmp(key, "ear1") == 0) {
        outKind = "ear";
        outField = "leftear";
        return true;
    }
    if (strcmp(key, "ear2") == 0) {
        outKind = "ear";
        outField = "rightear";
        return true;
    }
    if (strcmp(key, "ears") == 0) {
        outKind = "ear";
        outField = "leftear";
        return true;
    }
    if (strcmp(key, "eyebrow1") == 0) {
        outKind = "eyebrow";
        outField = "lefteyebrow";
        return true;
    }
    if (strcmp(key, "eyebrow2") == 0) {
        outKind = "eyebrow";
        outField = "righteyebrow";
        return true;
    }
    if (strcmp(key, "eyebrows") == 0) {
        outKind = "eyebrow";
        outField = "lefteyebrow";
        return true;
    }
    if (strcmp(key, "leg1") == 0 || strcmp(key, "leg2") == 0 ||
        strcmp(key, "arm1") == 0 || strcmp(key, "arm2") == 0) {
        outKind = "leg";
        outField = key;
        return true;
    }
    if (strcmp(key, "legs") == 0 || strcmp(key, "arms") == 0 || strcmp(key, "limbs") == 0) {
        outKind = "leg";
        outField = "leg1";
        return true;
    }
    return false;
}

static const char* GetGonStdString(const void* pStr, size_t* outLen) {
    if (outLen) *outLen = 0;
    if (!pStr) return nullptr;
    size_t len = *(const size_t*)((const char*)pStr + 0x10);
    size_t cap = *(const size_t*)((const char*)pStr + 0x18);
    if (len == 0 || len > 1024 || cap < len) return nullptr;
    const char* ptr = (cap > 15) ? *(const char* const*)pStr : (const char*)pStr;
    if (!ptr) return nullptr;
    if (outLen) *outLen = len;
    return ptr;
}

static void ProcessCatPartsTransformNode(void* pGon) {
    if (!pGon) return;
    int32_t type = *(int32_t*)((char*)pGon + 0xa8);
    char* begin = nullptr;
    char* end = nullptr;
    if (type == 3 || type == 4) {
        begin = *(char**)((char*)pGon + 0x38);
        end = *(char**)((char*)pGon + 0x40);
    } else if (type != 0) {
        begin = (char*)pGon;
        end = (char*)pGon + 0xb0;
    }
    if (!begin || !end || begin >= end) return;
    size_t totalBytes = (size_t)(end - begin);
    if (totalBytes % 0xb0 != 0 || totalBytes > 0x10000) return;

    for (char* child = begin; child + 0xb0 <= end; child += 0xb0) {
        int32_t childType = *(int32_t*)(child + 0xa8);
        const char* key = GetGonStdString(child + 0x88, nullptr);
        if (!key) continue;

        if (childType == 1) {
            size_t valLen = 0;
            const char* valStr = GetGonStdString(child + 0x68, &valLen);
            if (valStr && valLen > 1 && valStr[0] == '@') {
                const char* kind = nullptr;
                const char* field = nullptr;
                if (MapTransformKeyToMCPF(key, kind, field)) {
                    int32_t frameId = 0;
                    if (ResolveMCPFPart(valStr, kind, field, &frameId)) {
                        *(double*)(child + 0x58) = (double)frameId;
                        *(int32_t*)(child + 0x50) = frameId;
                        *(int32_t*)(child + 0xa8) = 2;
                    }
                }
            }
        } else if (childType == 3 || childType == 4) {
            char* subBegin = *(char**)(child + 0x38);
            char* subEnd = *(char**)(child + 0x40);
            if (subBegin && subEnd && subBegin < subEnd && ((size_t)(subEnd - subBegin) % 0xb0 == 0)) {
                for (char* sub = subBegin; sub + 0xb0 <= subEnd; sub += 0xb0) {
                    if (*(int32_t*)(sub + 0xa8) == 1) {
                        const char* subKey = GetGonStdString(sub + 0x88, nullptr);
                        if (subKey && strcmp(subKey, "frame") == 0) {
                            size_t frameLen = 0;
                            const char* frameStr = GetGonStdString(sub + 0x68, &frameLen);
                            if (frameStr && frameLen > 1 && frameStr[0] == '@') {
                                const char* kind = nullptr;
                                const char* field = nullptr;
                                if (MapTransformKeyToMCPF(key, kind, field)) {
                                    int32_t frameId = 0;
                                    if (ResolveMCPFPart(frameStr, kind, field, &frameId)) {
                                        *(double*)(sub + 0x58) = (double)frameId;
                                        *(int32_t*)(sub + 0x50) = frameId;
                                        *(int32_t*)(sub + 0xa8) = 2;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

typedef void (__fastcall* CatPartsTransform_Apply_t)(void* p1, void* cat, void* p3, void* p4, void* pGon);
static CatPartsTransform_Apply_t fnCatPartsTransform_Apply_Trampoline = nullptr;

static void __fastcall Hook_CatPartsTransform_Apply(void* p1, void* cat, void* p3, void* p4, void* pGon) {
    ProcessCatPartsTransformNode(pGon);

    if (fnCatPartsTransform_Apply_Trampoline) {
        fnCatPartsTransform_Apply_Trampoline(p1, cat, p3, p4, pGon);
    }
}

bool InitMCPFTransformPatch(uintptr_t gameBase, MewjectorAPI* mj) {
    if (!gameBase || !mj || !mj->InstallHook) return false;

    /*
     * CatPartsTransform status applicator in Mewgenics v1.1.21239.
     * RVA 0x902A40, called from 0x5C63A8 when CatPartsTransform status executes.
     * Prologue: 48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 (15 bytes, mov rbx/rsi/rdi to rsp).
     */
    uint8_t* pFunc = (uint8_t*)(gameBase + 0x902A40);
    if (*(uint32_t*)pFunc == 0x245C8948) {
        mj->InstallHook(0x902A40, 0xF, (void*)Hook_CatPartsTransform_Apply, (void**)&fnCatPartsTransform_Apply_Trampoline, 20, "Terminatrix");
        return true;
    }
    return false;
}
