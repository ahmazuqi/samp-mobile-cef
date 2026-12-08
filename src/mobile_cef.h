#pragma once
#include <cstdint>
#include <cstring>

// ───────────────────────────────────────────────────────────────────
//  Mobile CEF Protocol — packet format (little-endian)
//
//  HEADER (all packets):
//    u16  packetId        (default: 252)
//    u32  rpcId
//
//  Client → Server:
//    RPC_LibraryInit  (8): header only (6 bytes) — "I am a mobile client"
//    RPC_BrowserInit  (9): header + u16 browserId + u8 success + i16 errorCode
//    RPC_ClientEvent (10): header + u16 browserId + u16 nameLen + name + u16 dataLen + data
//
//  Server → Client:
//    RPC_InitBrowser    (1): header + u16 browserId + u8 focused + u16 urlLen + url
//    RPC_DestroyBrowser (2): header + u16 browserId
//    RPC_ShowBrowser    (3): header + u16 browserId
//    RPC_HideBrowser    (4): header + u16 browserId
//    RPC_SetBrowserUrl  (5): header + u16 browserId + u16 urlLen + url
//    RPC_ChangeFocus    (6): header + u16 browserId + u8 focused
//    RPC_ServerEvent    (7): header + u16 browserId + u16 nameLen + name + u16 dataLen + data
// ───────────────────────────────────────────────────────────────────

static constexpr uint8_t  MOBILE_CEF_PACKET_ID  = 252;
static constexpr uint16_t MOBILE_CEF_BROWSER_ALL = 0xFFFF;

enum MobileCefRpc : uint32_t
{
    RPC_InitBrowser     = 1,
    RPC_DestroyBrowser  = 2,
    RPC_ShowBrowser     = 3,
    RPC_HideBrowser     = 4,
    RPC_SetBrowserUrl   = 5,
    RPC_ChangeFocus     = 6,
    RPC_ServerEvent     = 7,
    RPC_LibraryInit     = 8,   // client handshake — "I am mobile"
    RPC_BrowserInit     = 9,   // browser created ack
    RPC_ClientEvent     = 10,  // JS → server
};

// ── Helpers ─────────────────────────────────────────────────────────

struct Reader
{
    const uint8_t* p;
    size_t         len;
    size_t         off;

    bool u8 (uint8_t&  v) { if (off+1 > len) return false; v = p[off]; off+=1; return true; }
    bool u16(uint16_t& v) { if (off+2 > len) return false; memcpy(&v,p+off,2); off+=2; return true; }
    bool i16(int16_t&  v) { if (off+2 > len) return false; memcpy(&v,p+off,2); off+=2; return true; }
    bool u32(uint32_t& v) { if (off+4 > len) return false; memcpy(&v,p+off,4); off+=4; return true; }

    bool str(char* out, size_t cap, uint16_t n)
    {
        if ((size_t)n >= cap || off+n > len) return false;
        memcpy(out, p+off, n);
        out[n] = '\0';
        off += n;
        return true;
    }
};

// Build a server→client packet into buf (caller owns buf).
// Returns bytes written, or 0 on error.
inline size_t BuildPacket_InitBrowser(uint8_t* buf, size_t cap,
    uint16_t browserId, bool focused, const char* url)
{
    size_t urlLen = url ? strlen(url) : 0;
    size_t total  = 2+4+2+1+2+urlLen;
    if (total > cap) return 0;
    size_t o = 0;
    uint16_t pid = MOBILE_CEF_PACKET_ID;
    memcpy(buf+o, &pid,            2); o+=2;
    uint32_t rid = RPC_InitBrowser;
    memcpy(buf+o, &rid,            4); o+=4;
    memcpy(buf+o, &browserId,      2); o+=2;
    buf[o++] = focused ? 1 : 0;
    uint16_t ul = (uint16_t)urlLen;
    memcpy(buf+o, &ul,             2); o+=2;
    if (urlLen) memcpy(buf+o, url, urlLen); o+=urlLen;
    return o;
}

inline size_t BuildPacket_Simple(uint8_t* buf, size_t cap,
    uint32_t rpcId, uint16_t browserId)
{
    size_t total = 2+4+2;
    if (total > cap) return 0;
    size_t o = 0;
    uint16_t pid = MOBILE_CEF_PACKET_ID;
    memcpy(buf+o, &pid,       2); o+=2;
    memcpy(buf+o, &rpcId,     4); o+=4;
    memcpy(buf+o, &browserId, 2); o+=2;
    return o;
}

inline size_t BuildPacket_SetUrl(uint8_t* buf, size_t cap,
    uint16_t browserId, const char* url)
{
    size_t urlLen = url ? strlen(url) : 0;
    size_t total  = 2+4+2+2+urlLen;
    if (total > cap) return 0;
    size_t o = 0;
    uint16_t pid = MOBILE_CEF_PACKET_ID;
    memcpy(buf+o, &pid,       2); o+=2;
    uint32_t rid = RPC_SetBrowserUrl;
    memcpy(buf+o, &rid,       4); o+=4;
    memcpy(buf+o, &browserId, 2); o+=2;
    uint16_t ul = (uint16_t)urlLen;
    memcpy(buf+o, &ul,        2); o+=2;
    if (urlLen) memcpy(buf+o, url, urlLen); o+=urlLen;
    return o;
}

inline size_t BuildPacket_ChangeFocus(uint8_t* buf, size_t cap,
    uint16_t browserId, bool focused)
{
    size_t total = 2+4+2+1;
    if (total > cap) return 0;
    size_t o = 0;
    uint16_t pid = MOBILE_CEF_PACKET_ID;
    memcpy(buf+o, &pid,       2); o+=2;
    uint32_t rid = RPC_ChangeFocus;
    memcpy(buf+o, &rid,       4); o+=4;
    memcpy(buf+o, &browserId, 2); o+=2;
    buf[o++] = focused ? 1 : 0;
    return o;
}

inline size_t BuildPacket_ServerEvent(uint8_t* buf, size_t cap,
    uint16_t browserId, const char* eventName, const char* data)
{
    size_t nameLen = eventName ? strlen(eventName) : 0;
    size_t dataLen = data      ? strlen(data)      : 0;
    size_t total   = 2+4+2+2+nameLen+2+dataLen;
    if (total > cap) return 0;
    size_t o = 0;
    uint16_t pid = MOBILE_CEF_PACKET_ID;
    memcpy(buf+o, &pid,       2); o+=2;
    uint32_t rid = RPC_ServerEvent;
    memcpy(buf+o, &rid,       4); o+=4;
    memcpy(buf+o, &browserId, 2); o+=2;
    uint16_t nl = (uint16_t)nameLen;
    memcpy(buf+o, &nl,        2); o+=2;
    if (nameLen) memcpy(buf+o, eventName, nameLen); o+=nameLen;
    uint16_t dl = (uint16_t)dataLen;
    memcpy(buf+o, &dl,        2); o+=2;
    if (dataLen) memcpy(buf+o, data, dataLen); o+=dataLen;
    return o;
}
