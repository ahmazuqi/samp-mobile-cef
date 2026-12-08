/*
 * AMX header — minimal for samp-mobile-cef plugin
 * Based on the Pawn Abstract Machine (AMX) interface.
 */
#ifndef AMX_H_INCLUDED
#define AMX_H_INCLUDED

#include <stdint.h>
#include <stdlib.h>

/* cell type */
#if defined _WIN64 || defined __amd64__
    typedef int64_t  cell;
    typedef uint64_t ucell;
#else
    typedef int32_t  cell;
    typedef uint32_t ucell;
#endif

typedef float REAL;

/* AMX error codes */
#define AMX_ERR_NONE         0
#define AMX_ERR_EXIT         1
#define AMX_ERR_ASSERT       2
#define AMX_ERR_STACKERR     3
#define AMX_ERR_BOUNDS       4
#define AMX_ERR_MEMACCESS    5
#define AMX_ERR_INVINSTR     6
#define AMX_ERR_STACKLOW     7
#define AMX_ERR_HEAPLOW      8
#define AMX_ERR_CALLBACK     9
#define AMX_ERR_NATIVE       10
#define AMX_ERR_DIVIDE       11
#define AMX_ERR_SLEEP        12
#define AMX_ERR_INVSTATE     13
#define AMX_ERR_MEMORY       16
#define AMX_ERR_FORMAT       17
#define AMX_ERR_VERSION      18
#define AMX_ERR_NOTFOUND     19
#define AMX_ERR_INDEX        20
#define AMX_ERR_DEBUG        21
#define AMX_ERR_INIT         22
#define AMX_ERR_USERDATA     23
#define AMX_ERR_INIT_JIT     24
#define AMX_ERR_PARAMS       25
#define AMX_ERR_DOMAIN       26
#define AMX_ERR_GENERAL      27

/* AMX structure */
typedef struct tagAMX {
    unsigned char _FAR *base;
    unsigned char _FAR *data;
    void  *callback;
    void  *debug;
    cell  cip;
    cell  frm;
    cell  hea;
    cell  hlw;
    cell  stk;
    cell  stp;
    int   flags;
    long  usertags[4];
    void  *userdata[4];
    int   error;
    int   paramcount;
    cell  pri;
    cell  alt;
    cell  reset_stk;
    cell  reset_hea;
    cell  _FAR *syscall_d;
} AMX;

typedef struct tagAMX_NATIVE_INFO {
    const char _FAR *name;
    cell (_FAR *func)(AMX *amx, cell *params);
} AMX_NATIVE_INFO;

typedef cell (*AMX_NATIVE)(AMX *amx, cell *params);
typedef int  (*AMX_CALLBACK)(AMX *amx, cell index, cell *result, cell *params);
typedef int  (*AMX_DEBUG)(AMX *amx);

#ifndef _FAR
    #define _FAR
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Function pointer table set by plugin Load() */
extern void **pAMXFunctions;

#define DEFINE_AMX_FUNC(ret, name, ...) \
    typedef ret (AMXAPI *type_##name)(__VA_ARGS__); \
    static inline ret amx_##name(__VA_ARGS__) { \
        return ((type_##name)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_##name]))(__VA_ARGS__); \
    }

/* Core AMX functions — implemented via function pointer table */
#include "../plugincommon.h"

typedef int   (AMXAPI *AMX_FindPublic_t) (AMX*,const char*,int*);
typedef int   (AMXAPI *AMX_Push_t)       (AMX*,cell);
typedef int   (AMXAPI *AMX_PushString_t) (AMX*,cell*,cell**,const char*,int,int);
typedef int   (AMXAPI *AMX_Exec_t)       (AMX*,cell*,int);
typedef int   (AMXAPI *AMX_Release_t)    (AMX*,cell);
typedef int   (AMXAPI *AMX_Register_t)   (AMX*,const AMX_NATIVE_INFO*,int);
typedef int   (AMXAPI *AMX_GetString_t)  (char*,const cell*,int,size_t);
typedef int   (AMXAPI *AMX_StrLen_t)     (const cell*,int*);

#ifndef AMXAPI
    #if defined _WIN32 || defined __CYGWIN__
        #define AMXAPI __stdcall
    #else
        #define AMXAPI
    #endif
#endif

static inline int amx_FindPublic(AMX *amx, const char *name, int *index) {
    return ((AMX_FindPublic_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_FindPublic]))(amx, name, index);
}
static inline int amx_Push(AMX *amx, cell value) {
    return ((AMX_Push_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Push]))(amx, value);
}
static inline int amx_PushString(AMX *amx, cell *amx_addr, cell **phys_addr, const char *string, int pack, int use_wchar) {
    return ((AMX_PushString_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_PushString]))(amx, amx_addr, phys_addr, string, pack, use_wchar);
}
static inline int amx_Exec(AMX *amx, cell *retval, int index) {
    return ((AMX_Exec_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Exec]))(amx, retval, index);
}
static inline int amx_Release(AMX *amx, cell amx_addr) {
    return ((AMX_Release_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Release]))(amx, amx_addr);
}
static inline int amx_Register(AMX *amx, const AMX_NATIVE_INFO *nativelist, int number) {
    return ((AMX_Register_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_Register]))(amx, nativelist, number);
}

/* amx_StrParam macro */
#define amx_StrParam(amx,param,result)                                        \
    do {                                                                       \
        cell *amx_cstr_; int amx_length_;                                     \
        amx_GetAddr((amx), (param), &amx_cstr_);                             \
        amx_StrLen(amx_cstr_, &amx_length_);                                  \
        if (amx_length_ > 0 &&                                                \
            ((result) = (char*)alloca((amx_length_ + 1) * sizeof(*(result)))) \
                != NULL)                                                       \
            amx_GetString((char*)(result), amx_cstr_, sizeof(*(result))>1,    \
                amx_length_ + 1);                                              \
        else (result) = NULL;                                                  \
    } while (0)

typedef int (AMXAPI *AMX_GetAddr_t)(AMX*, cell, cell**);
typedef int (AMXAPI *AMX_StrLen_t2)(const cell*, int*);
typedef int (AMXAPI *AMX_GetString_t2)(char*, const cell*, int, size_t);

static inline int amx_GetAddr(AMX *amx, cell amx_addr, cell **phys_addr) {
    return ((AMX_GetAddr_t)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_GetAddr]))(amx, amx_addr, phys_addr);
}
static inline int amx_StrLen(const cell *cstring, int *length) {
    return ((AMX_StrLen_t2)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_StrLen]))(cstring, length);
}
static inline int amx_GetString(char *dest, const cell *source, int use_wchar, size_t size) {
    return ((AMX_GetString_t2)(((void**)pAMXFunctions)[PLUGIN_AMX_EXPORT_GetString]))(dest, source, use_wchar, size);
}

#ifdef __cplusplus
}
#endif

#endif /* AMX_H_INCLUDED */
