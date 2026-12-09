/*
 * AMX header — minimal, for open.mp component development
 * No _FAR macro, clean C++17 compatible
 */
#ifndef AMX_H_INCLUDED
#define AMX_H_INCLUDED

#include <stdint.h>
#include <stdlib.h>

/* calling convention */
#if defined _WIN32 || defined __CYGWIN__
    #define AMXAPI          __stdcall
    #define AMX_NATIVE_CALL __stdcall
#else
    #define AMXAPI
    #define AMX_NATIVE_CALL
#endif

/* cell type — 32-bit signed */
typedef int32_t  cell;
typedef uint32_t ucell;

/* float conversion */
#define amx_ctof(c) (*(float*)&(c))
#define amx_ftoc(f) (*(cell*)&(f))

/* AMX error codes */
enum {
    AMX_ERR_NONE         = 0,
    AMX_ERR_EXIT         = 1,
    AMX_ERR_ASSERT       = 2,
    AMX_ERR_STACKERR     = 3,
    AMX_ERR_BOUNDS       = 4,
    AMX_ERR_MEMACCESS    = 5,
    AMX_ERR_INVINSTR     = 6,
    AMX_ERR_STACKLOW     = 7,
    AMX_ERR_HEAPLOW      = 8,
    AMX_ERR_CALLBACK     = 9,
    AMX_ERR_NATIVE       = 10,
    AMX_ERR_DIVIDE       = 11,
    AMX_ERR_SLEEP        = 12,
    AMX_ERR_INVSTATE     = 13,
    AMX_ERR_MEMORY       = 16,
    AMX_ERR_FORMAT       = 17,
    AMX_ERR_VERSION      = 18,
    AMX_ERR_NOTFOUND     = 19,
    AMX_ERR_INDEX        = 20,
    AMX_ERR_DEBUG        = 21,
    AMX_ERR_INIT         = 22,
    AMX_ERR_USERDATA     = 23,
    AMX_ERR_INIT_JIT     = 24,
    AMX_ERR_PARAMS       = 25,
    AMX_ERR_DOMAIN       = 26,
    AMX_ERR_GENERAL      = 27
};

/* AMX structure */
struct tagAMX;

typedef int   (AMXAPI *AMX_NATIVE)(struct tagAMX* amx, cell* params);
typedef int   (AMXAPI *AMX_CALLBACK)(struct tagAMX* amx, cell index, cell* result, cell* params);
typedef int   (AMXAPI *AMX_DEBUG)(struct tagAMX* amx);

typedef struct tagAMX_NATIVE_INFO {
    const char* name;
    AMX_NATIVE  func;
} AMX_NATIVE_INFO;

typedef struct tagAMX {
    unsigned char*  base;
    unsigned char*  data;
    AMX_CALLBACK    callback;
    AMX_DEBUG       debug;
    cell  cip;
    cell  frm;
    cell  hea;
    cell  hlw;
    cell  stk;
    cell  stp;
    int   flags;
    long  usertags[4];
    void* userdata[4];
    int   error;
    int   paramcount;
    cell  pri;
    cell  alt;
    cell  reset_stk;
    cell  reset_hea;
    cell* syscall_d;
} AMX;

/* AMX export table indices */
enum {
    PLUGIN_AMX_EXPORT_Align16      = 0,
    PLUGIN_AMX_EXPORT_Align32,
    PLUGIN_AMX_EXPORT_Align64,
    PLUGIN_AMX_EXPORT_Allot,
    PLUGIN_AMX_EXPORT_Callback,
    PLUGIN_AMX_EXPORT_Cleanup,
    PLUGIN_AMX_EXPORT_Clone,
    PLUGIN_AMX_EXPORT_Exec,
    PLUGIN_AMX_EXPORT_FindNative,
    PLUGIN_AMX_EXPORT_FindPublic,
    PLUGIN_AMX_EXPORT_FindPubVar,
    PLUGIN_AMX_EXPORT_FindTagId,
    PLUGIN_AMX_EXPORT_Flags,
    PLUGIN_AMX_EXPORT_GetAddr,
    PLUGIN_AMX_EXPORT_GetNative,
    PLUGIN_AMX_EXPORT_GetPublic,
    PLUGIN_AMX_EXPORT_GetPubVar,
    PLUGIN_AMX_EXPORT_GetString,
    PLUGIN_AMX_EXPORT_GetTag,
    PLUGIN_AMX_EXPORT_GetUserData,
    PLUGIN_AMX_EXPORT_Init,
    PLUGIN_AMX_EXPORT_InitJIT,
    PLUGIN_AMX_EXPORT_MemInfo,
    PLUGIN_AMX_EXPORT_NameLength,
    PLUGIN_AMX_EXPORT_NativeInfo,
    PLUGIN_AMX_EXPORT_NumNatives,
    PLUGIN_AMX_EXPORT_NumPublics,
    PLUGIN_AMX_EXPORT_NumPubVars,
    PLUGIN_AMX_EXPORT_NumTags,
    PLUGIN_AMX_EXPORT_Push,
    PLUGIN_AMX_EXPORT_PushArray,
    PLUGIN_AMX_EXPORT_PushString,
    PLUGIN_AMX_EXPORT_RaiseError,
    PLUGIN_AMX_EXPORT_Register,
    PLUGIN_AMX_EXPORT_Release,
    PLUGIN_AMX_EXPORT_SetCallback,
    PLUGIN_AMX_EXPORT_SetDebugHook,
    PLUGIN_AMX_EXPORT_SetString,
    PLUGIN_AMX_EXPORT_SetUserData,
    PLUGIN_AMX_EXPORT_StrLen,
    PLUGIN_AMX_EXPORT_UTF8Check,
    PLUGIN_AMX_EXPORT_UTF8Get,
    PLUGIN_AMX_EXPORT_UTF8Len,
    PLUGIN_AMX_EXPORT_UTF8Put
};

/* Global function table — set by Pawn component */
extern void* pAMXFunctions;

/* Inline wrappers */
static inline int AMXAPI amx_Register(AMX* amx, const AMX_NATIVE_INFO* list, int n) {
    typedef int (AMXAPI* fn)(AMX*, const AMX_NATIVE_INFO*, int);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Register])(amx, list, n);
}
static inline int AMXAPI amx_FindPublic(AMX* amx, const char* name, int* idx) {
    typedef int (AMXAPI* fn)(AMX*, const char*, int*);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_FindPublic])(amx, name, idx);
}
static inline int AMXAPI amx_Push(AMX* amx, cell v) {
    typedef int (AMXAPI* fn)(AMX*, cell);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Push])(amx, v);
}
static inline int AMXAPI amx_PushString(AMX* amx, cell* addr, cell** phys, const char* s, int pack, int wchar) {
    typedef int (AMXAPI* fn)(AMX*, cell*, cell**, const char*, int, int);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_PushString])(amx, addr, phys, s, pack, wchar);
}
static inline int AMXAPI amx_Exec(AMX* amx, cell* ret, int idx) {
    typedef int (AMXAPI* fn)(AMX*, cell*, int);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Exec])(amx, ret, idx);
}
static inline int AMXAPI amx_Release(AMX* amx, cell addr) {
    typedef int (AMXAPI* fn)(AMX*, cell);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Release])(amx, addr);
}
static inline int AMXAPI amx_GetAddr(AMX* amx, cell amx_addr, cell** phys) {
    typedef int (AMXAPI* fn)(AMX*, cell, cell**);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_GetAddr])(amx, amx_addr, phys);
}
static inline int AMXAPI amx_StrLen(const cell* cstr, int* length) {
    typedef int (AMXAPI* fn)(const cell*, int*);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_StrLen])(cstr, length);
}
static inline int AMXAPI amx_GetString(char* dest, const cell* src, int wchar, size_t size) {
    typedef int (AMXAPI* fn)(char*, const cell*, int, size_t);
    return ((fn)((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_GetString])(dest, src, wchar, size);
}

/* amx_StrParam macro */
#define amx_StrParam(amx, param, result) \
    do { \
        cell* _cstr; int _len; \
        amx_GetAddr((amx), (param), &_cstr); \
        amx_StrLen(_cstr, &_len); \
        if (_len > 0 && ((result) = (char*)alloca((_len+1)*sizeof(*(result)))) != nullptr) \
            amx_GetString((char*)(result), _cstr, sizeof(*(result))>1, _len+1); \
        else (result) = nullptr; \
    } while(0)

#endif /* AMX_H_INCLUDED */
