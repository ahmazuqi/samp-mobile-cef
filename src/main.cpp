/*
 * samp-mobile-cef  —  open.mp Component
 *
 * Packet interception dilakukan dari Pawn via Pawn.RakNet IPacket handler.
 * Component ini menyediakan:
 *   - Natives untuk kirim packet ke mobile client
 *   - MobileCef_HandlePacket() untuk dipanggil dari Pawn setelah IPacket intercept
 *   - State management per-player
 */

#include <sdk.hpp>
#include <Server/Components/Pawn/pawn.hpp>
#include "mobile_cef.h"
#include <cstring>
#include <cstdio>

// ── Globals ───────────────────────────────────────────────────────────
static constexpr int   MAX_PLAYERS_CEF = 1024;
static bool            s_isMobile[MAX_PLAYERS_CEF] = {};
static IPawnComponent* gPawn    = nullptr;
static IPlayerPool*    gPlayers = nullptr;
static ICore*          gCore    = nullptr;

// pAMXFunctions — diisi oleh Pawn component saat onInit
void* pAMXFunctions = nullptr;

// ── Pawn callbacks ────────────────────────────────────────────────────
static void Pawn_1i(const char* fn, int a)
{
    if (!gPawn) return;
    auto callAmx = [&](AMX* amx) {
        int idx = 0;
        if (amx_FindPublic(amx, fn, &idx) == AMX_ERR_NONE) {
            amx_Push(amx, (cell)a);
            amx_Exec(amx, nullptr, idx);
        }
    };
    if (auto* ms = gPawn->mainScript()) callAmx(ms->GetAMX());
    for (auto* ss : gPawn->sideScripts()) if (ss) callAmx(ss->GetAMX());
}

static void Pawn_BrowserInit(int pid, int bid, bool ok, int err)
{
    if (!gPawn) return;
    auto callAmx = [&](AMX* amx) {
        int idx = 0;
        if (amx_FindPublic(amx, "OnMobileCefBrowserInit", &idx) == AMX_ERR_NONE) {
            amx_Push(amx,(cell)err);
            amx_Push(amx,(cell)(ok?1:0));
            amx_Push(amx,(cell)bid);
            amx_Push(amx,(cell)pid);
            amx_Exec(amx, nullptr, idx);
        }
    };
    if (auto* ms = gPawn->mainScript()) callAmx(ms->GetAMX());
    for (auto* ss : gPawn->sideScripts()) if (ss) callAmx(ss->GetAMX());
}

static void Pawn_Event(int pid, int bid, const char* ev, const char* data)
{
    if (!gPawn) return;
    auto callAmx = [&](AMX* amx) {
        int idx = 0;
        if (amx_FindPublic(amx, "OnMobileCefEvent", &idx) == AMX_ERR_NONE) {
            cell a1, a2;
            amx_PushString(amx, &a1, nullptr, data, 0, 0);
            amx_PushString(amx, &a2, nullptr, ev,   0, 0);
            amx_Push(amx,(cell)bid);
            amx_Push(amx,(cell)pid);
            amx_Exec(amx, nullptr, idx);
            amx_Release(amx, a1);
            amx_Release(amx, a2);
        }
    };
    if (auto* ms = gPawn->mainScript()) callAmx(ms->GetAMX());
    for (auto* ss : gPawn->sideScripts()) if (ss) callAmx(ss->GetAMX());
}

// ── Send ──────────────────────────────────────────────────────────────
static void SendToPlayer(int pid, const uint8_t* buf, size_t lenBytes)
{
    if (!gPlayers || !lenBytes) return;
    IPlayer* p = gPlayers->get(pid);
    if (!p) return;
    // IPlayer::sendPacket - length in BITS
    Span<uint8_t> data(const_cast<uint8_t*>(buf), lenBytes * 8);
    p->sendPacket(data, OrderingChannel_Reliable);
}

// ── Pawn Natives ──────────────────────────────────────────────────────

/*
 * MobileCef_HandlePacket(playerid, data[], dataLen)
 *
 * Dipanggil dari Pawn setelah IPacket intercept via Pawn.RakNet.
 * data[] berisi raw bytes packet (setelah u16 packetId) mulai dari u32 rpcId.
 *
 * Contoh Pawn:
 *   IPacket:OnMobileCefRaw(playerid, BitStream:bs) {
 *       new data[256], len = PR_GetNumberOfBytesUsed(bs) - 2;
 *       PR_ReadValue(bs, PR_BYTES_TO_BITS(len), data, len);
 *       MobileCef_HandlePacket(playerid, data, len);
 *       return 0; // consume
 *   }
 */
static cell AMX_NATIVE_CALL n_HandlePacket(AMX* amx, cell* p)
{
    int     pid    = (int)p[1];
    cell*   arrPtr = nullptr;
    int     arrLen = (int)p[3];

    if (pid < 0 || pid >= MAX_PLAYERS_CEF) return 0;
    if (arrLen < 4) return 0;
    if (amx_GetAddr(amx, p[2], &arrPtr) != AMX_ERR_NONE || !arrPtr) return 0;

    // Convert AMX cell array to byte buffer
    // arrPtr[0..arrLen-1] are cells, each holding one byte
    uint8_t buf[8192];
    int byteLen = arrLen < (int)sizeof(buf) ? arrLen : (int)sizeof(buf);
    for (int i = 0; i < byteLen; i++)
        buf[i] = (uint8_t)(arrPtr[i] & 0xFF);

    Reader r = { buf, (size_t)byteLen, 0 };

    uint32_t rpcId = 0;
    if (!r.u32(rpcId)) return 0;

    switch ((MobileCefRpc)rpcId)
    {
    case RPC_LibraryInit:
        if (!s_isMobile[pid]) {
            s_isMobile[pid] = true;
            Pawn_1i("OnMobileCefConnect", pid);
        }
        return 1;

    case RPC_BrowserInit: {
        uint16_t bid=0; uint8_t ok=0; int16_t ec=0;
        if (!r.u16(bid) || !r.u8(ok) || !r.i16(ec)) return 0;
        Pawn_BrowserInit(pid, (int)bid, ok!=0, (int)ec);
        return 1;
    }

    case RPC_ClientEvent: {
        uint16_t bid=0, nl=0, dl=0;
        char en[128]={}, ed[4096]={};
        if (!r.u16(bid) || !r.u16(nl) || !r.str(en, sizeof(en), nl)) return 0;
        if (!r.u16(dl) || !r.str(ed, sizeof(ed), dl)) return 0;
        Pawn_Event(pid, (int)bid, en, ed);
        return 1;
    }
    default: return 0;
    }
}

static cell AMX_NATIVE_CALL n_IsMobile(AMX*, cell* p) {
    return (p[1]>=0 && p[1]<MAX_PLAYERS_CEF && s_isMobile[p[1]]) ? 1 : 0;
}

static cell AMX_NATIVE_CALL n_CreateBrowser(AMX* amx, cell* p) {
    char* url=nullptr; amx_StrParam(amx,p[3],url); if(!url) return 0;
    uint8_t b[2048];
    SendToPlayer((int)p[1],b,BuildPacket_InitBrowser(b,sizeof(b),(uint16_t)p[2],(bool)p[4],url));
    return 1;
}

static cell AMX_NATIVE_CALL n_DestroyBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1],b,BuildPacket_Simple(b,16,RPC_DestroyBrowser,(uint16_t)p[2]));
    return 1;
}

static cell AMX_NATIVE_CALL n_ShowBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1],b,BuildPacket_Simple(b,16,RPC_ShowBrowser,(uint16_t)p[2]));
    return 1;
}

static cell AMX_NATIVE_CALL n_HideBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1],b,BuildPacket_Simple(b,16,RPC_HideBrowser,(uint16_t)p[2]));
    return 1;
}

static cell AMX_NATIVE_CALL n_SetBrowserUrl(AMX* amx, cell* p) {
    char* url=nullptr; amx_StrParam(amx,p[3],url); if(!url) return 0;
    uint8_t b[2048];
    SendToPlayer((int)p[1],b,BuildPacket_SetUrl(b,sizeof(b),(uint16_t)p[2],url));
    return 1;
}

static cell AMX_NATIVE_CALL n_FocusBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1],b,BuildPacket_ChangeFocus(b,16,(uint16_t)p[2],(bool)p[3]));
    return 1;
}

static cell AMX_NATIVE_CALL n_EmitEvent(AMX* amx, cell* p) {
    char* ev=nullptr; char* data=nullptr;
    amx_StrParam(amx,p[3],ev);
    amx_StrParam(amx,p[4],data);
    if(!ev) return 0;
    if(!data) data=(char*)"";
    uint8_t b[8192];
    SendToPlayer((int)p[1],b,BuildPacket_ServerEvent(b,sizeof(b),(uint16_t)p[2],ev,data));
    return 1;
}

static cell AMX_NATIVE_CALL n_ResetPlayer(AMX*, cell* p) {
    int pid=(int)p[1];
    if(pid>=0 && pid<MAX_PLAYERS_CEF && s_isMobile[pid]) {
        s_isMobile[pid]=false;
        Pawn_1i("OnMobileCefDisconnect",pid);
    }
    return 1;
}

static const AMX_NATIVE_INFO kNatives[] = {
    {"MobileCef_HandlePacket",   n_HandlePacket},
    {"MobileCef_IsMobile",       n_IsMobile},
    {"MobileCef_CreateBrowser",  n_CreateBrowser},
    {"MobileCef_DestroyBrowser", n_DestroyBrowser},
    {"MobileCef_ShowBrowser",    n_ShowBrowser},
    {"MobileCef_HideBrowser",    n_HideBrowser},
    {"MobileCef_SetBrowserUrl",  n_SetBrowserUrl},
    {"MobileCef_FocusBrowser",   n_FocusBrowser},
    {"MobileCef_EmitEvent",      n_EmitEvent},
    {"MobileCef_ResetPlayer",    n_ResetPlayer},
    {nullptr, nullptr}
};

// ── Component ─────────────────────────────────────────────────────────
class MobileCefComponent final
    : public IComponent
    , public PawnEventHandler
    , public PlayerConnectEventHandler
{
public:
    PROVIDE_UID(0x4D6F62436566ULL)

    StringView      componentName()    const override {
        static const nonstd::string_view name("MobileCEF", 9);
        return name;
    }
    SemanticVersion componentVersion() const override { return SemanticVersion(1, 0, 0, 0); }

    void onLoad(ICore* c) override {
        gCore    = c;
        gPlayers = &c->getPlayers();
        c->logLn(LogLevel::Message,
            "[MobileCEF] Loaded. Packet ID: %d", (int)MOBILE_CEF_PACKET_ID);
    }

    void onInit(IComponentList* comps) override {
        gPawn = comps->queryComponent<IPawnComponent>();
        if (gPawn) {
            // Set pAMXFunctions dari Pawn component
            pAMXFunctions = (void*)gPawn->getAmxFunctions().data();
            gPawn->getEventDispatcher().addEventHandler(this);
        }
        gCore->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);
    }

    void onReady() override {}

    void onFree(IComponent* c) override { if (c==gPawn) gPawn=nullptr; }

    void free() override {
        if (gPawn) gPawn->getEventDispatcher().removeEventHandler(this);
        gCore->getPlayers().getPlayerConnectDispatcher().removeEventHandler(this);
        delete this;
    }

    void reset() override {}

    // PawnEventHandler
    void onAmxLoad  (IPawnScript& s) override { amx_Register(s.GetAMX(), kNatives, -1); }
    void onAmxUnload(IPawnScript&)   override {}

    // PlayerConnectEventHandler
    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason) override {
        int pid = player.getID();
        if (pid>=0 && pid<MAX_PLAYERS_CEF) s_isMobile[pid] = false;
    }
};

COMPONENT_ENTRY_POINT() { return new MobileCefComponent(); }
