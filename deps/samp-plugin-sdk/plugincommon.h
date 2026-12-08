/*
 * SA-MP Plugin SDK — plugincommon.h (minimal, sufficient for samp-mobile-cef)
 * Based on the original SA-MP plugin SDK by SA-MP Team / Zeex.
 */
#ifndef PLUGINCOMMON_H
#define PLUGINCOMMON_H

#include <stdint.h>

#define PLUGIN_VERSION 0x0200

/* Supported features bitmask */
#define SUPPORTS_VERSION        0x00000200
#define SUPPORTS_VERSION_MASK   0x0000ffff
#define SUPPORTS_AMX_NATIVES    0x00010000
#define SUPPORTS_PROCESS_TICK   0x00020000

/* ppData indices */
#define PLUGIN_DATA_LOGPRINTF        0
#define PLUGIN_DATA_AMX_EXPORTS      4
#define PLUGIN_DATA_CALLPUBLIC_FS    5
#define PLUGIN_DATA_CALLPUBLIC_GM    6
#define PLUGIN_DATA_RAKSERVER        25

/* AMX exports */
enum {
    PLUGIN_AMX_EXPORT_Align16 = 0,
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

#ifdef __cplusplus
extern "C" {
#endif

#if defined _WIN32 || defined __CYGWIN__
    #define PLUGIN_CALL __stdcall
#else
    #define PLUGIN_CALL
#endif

typedef void* (*AMX_EXPORT)(void);
extern void** pAMXFunctions;

#ifdef __cplusplus
}
#endif

#endif /* PLUGINCOMMON_H */
