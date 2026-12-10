/*
 * samp-mobile-cef  —  open.mp Component  v2
 *
 * Menyediakan:
 *   - HTTP server embedded yang serve scriptfiles/cef/<resource>/
 *   - Native MobileCef_AddResource() — register resource, build URL otomatis
 *   - Native MobileCef_CreateBrowser() — kirim URL http://ip:port/cef/... ke client
 *   - Semua native dan callback yang sudah ada sebelumnya
 *
 * Alur mirip Aurora CEF:
 *   1. OnGameModeInit: MobileCef_AddResource("icon")
 *                      → server tahu ada resource "icon" di scriptfiles/cef/icon/
 *   2. OnPlayerSpawn:  MobileCef_CreateBrowser(playerid, 1, "icon")
 *                      → plugin build URL: http://IP:7108/cef/icon/index.html
 *                      → kirim RPC_InitBrowser ke client
 *   3. Client Android: WebView.loadUrl("http://IP:7108/cef/icon/index.html")
 *                      → fetch HTML dari server game
 */

#include <sdk.hpp>
#include <Server/Components/Pawn/pawn.hpp>
#include "mobile_cef.h"
#include "http_server.h"
#include <cstring>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <filesystem>

// ── Globals ───────────────────────────────────────────────────────────
static constexpr int   MAX_PLAYERS_CEF = 1024;
static bool            s_isMobile[MAX_PLAYERS_CEF] = {};
static IPawnComponent* gPawn    = nullptr;
static IPlayerPool*    gPlayers = nullptr;
static ICore*          gCore    = nullptr;

// HTTP server config — bisa di-set via native sebelum OnGameModeInit
static std::string   s_serverPublicIp   = "";   // kosong = auto-detect dari bind addr
static uint16_t      s_httpPort         = cef_http::DEFAULT_PORT;
static std::string   s_scriptfilesPath  = "scriptfiles";

// Resource registry: nama → entry file (default "index.html")
static std::unordered_map<std::string, std::string> s_resources;

void* pAMXFunctions = nullptr;

// ── Helpers ───────────────────────────────────────────────────────────
static std::string get_public_ip()
{
    if (!s_serverPublicIp.empty()) return s_serverPublicIp;
    // Ambil dari config open.mp kalau ada
    if (gCore) {
        // ICore tidak expose public IP secara langsung — gunakan bind address
        // User harus set via MobileCef_SetConfig("ip", "x.x.x.x")
    }
    return "127.0.0.1"; // fallback
}

static std::string build_resource_url(const std::string& resource_name)
{
    auto it = s_resources.find(resource_name);
    std::string entry = (it != s_resources.end()) ? it->second : "index.html";
    return cef_http::build_url(get_public_ip(), resource_name, entry);
}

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
            amx_Push(amx, (cell)err);
            amx_Push(amx, (cell)(ok ? 1 : 0));
            amx_Push(amx, (cell)bid);
            amx_Push(amx, (cell)pid);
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
            amx_Push(amx, (cell)bid);
            amx_Push(amx, (cell)pid);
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
    Span<uint8_t> data(const_cast<uint8_t*>(buf), lenBytes * 8);
    p->sendPacket(data, OrderingChannel_Reliable);
}

// ── Pawn Natives ──────────────────────────────────────────────────────

// MobileCef_HandlePacket(playerid, data[], dataLen)
static cell AMX_NATIVE_CALL n_HandlePacket(AMX* amx, cell* p)
{
    int     pid    = (int)p[1];
    cell*   arrPtr = nullptr;
    int     arrLen = (int)p[3];

    if (pid < 0 || pid >= MAX_PLAYERS_CEF) return 0;
    if (arrLen < 4) return 0;
    if (amx_GetAddr(amx, p[2], &arrPtr) != AMX_ERR_NONE || !arrPtr) return 0;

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
        uint16_t bid = 0; uint8_t ok = 0; int16_t ec = 0;
        if (!r.u16(bid) || !r.u8(ok) || !r.i16(ec)) return 0;
        Pawn_BrowserInit(pid, (int)bid, ok != 0, (int)ec);
        return 1;
    }

    case RPC_ClientEvent: {
        uint16_t bid = 0, nl = 0, dl = 0;
        char en[128] = {}, ed[4096] = {};
        if (!r.u16(bid) || !r.u16(nl) || !r.str(en, sizeof(en), nl)) return 0;
        if (!r.u16(dl) || !r.str(ed, sizeof(ed), dl)) return 0;
        Pawn_Event(pid, (int)bid, en, ed);
        return 1;
    }
    default: return 0;
    }
}

// MobileCef_IsMobile(playerid)
static cell AMX_NATIVE_CALL n_IsMobile(AMX*, cell* p) {
    return (p[1] >= 0 && p[1] < MAX_PLAYERS_CEF && s_isMobile[p[1]]) ? 1 : 0;
}

/*
 * MobileCef_AddResource(const name[], const entry_file[] = "index.html")
 *
 * Register resource dari scriptfiles/cef/<name>/
 * Setelah ini MobileCef_CreateBrowserFromResource() bisa pakai nama ini.
 */
static cell AMX_NATIVE_CALL n_AddResource(AMX* amx, cell* p) {
    char* name = nullptr;
    char* entry = nullptr;
    amx_StrParam(amx, p[1], name);
    amx_StrParam(amx, p[2], entry);
    if (!name || name[0] == '\0') return 0;

    std::string entryStr = (entry && entry[0] != '\0') ? entry : "index.html";
    s_resources[name] = entryStr;

    if (gCore) {
        gCore->logLn(LogLevel::Message,
            "[MobileCEF] Resource registered: '%s' (entry: %s)", name, entryStr.c_str());
    }
    return 1;
}

/*
 * MobileCef_CreateBrowser(playerid, browserid, const url[], bool:focused = false)
 *
 * url bisa berupa:
 *   - Nama resource yang sudah di-AddResource: "icon" → http://IP:7108/cef/icon/index.html
 *   - URL lengkap: "http://...", "https://...", "file://..."
 */
static cell AMX_NATIVE_CALL n_CreateBrowser(AMX* amx, cell* p) {
    char* url = nullptr;
    amx_StrParam(amx, p[3], url);
    if (!url) return 0;

    std::string resolvedUrl = url;

    // Kalau bukan URL lengkap, anggap nama resource
    if (resolvedUrl.find("://") == std::string::npos) {
        auto it = s_resources.find(resolvedUrl);
        if (it != s_resources.end()) {
            resolvedUrl = cef_http::build_url(get_public_ip(), resolvedUrl, it->second);
        } else {
            // Resource belum di-register — coba build URL langsung
            resolvedUrl = cef_http::build_url(get_public_ip(), resolvedUrl);
            if (gCore) {
                gCore->logLn(LogLevel::Warning,
                    "[MobileCEF] CreateBrowser: resource '%s' belum di-AddResource, "
                    "building URL anyway: %s", url, resolvedUrl.c_str());
            }
        }
    }

    uint8_t buf[2048];
    SendToPlayer((int)p[1], buf,
        BuildPacket_InitBrowser(buf, sizeof(buf),
            (uint16_t)p[2], (bool)p[4], resolvedUrl.c_str()));
    return 1;
}

// MobileCef_CreateBrowserUrl(playerid, browserid, const url[], bool:focused = false)
// Versi eksplisit dengan URL penuh — tidak melalui resource registry
static cell AMX_NATIVE_CALL n_CreateBrowserUrl(AMX* amx, cell* p) {
    char* url = nullptr;
    amx_StrParam(amx, p[3], url);
    if (!url) return 0;
    uint8_t buf[2048];
    SendToPlayer((int)p[1], buf,
        BuildPacket_InitBrowser(buf, sizeof(buf), (uint16_t)p[2], (bool)p[4], url));
    return 1;
}

// MobileCef_DestroyBrowser(playerid, browserid)
static cell AMX_NATIVE_CALL n_DestroyBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1], b, BuildPacket_Simple(b, 16, RPC_DestroyBrowser, (uint16_t)p[2]));
    return 1;
}

// MobileCef_ShowBrowser(playerid, browserid)
static cell AMX_NATIVE_CALL n_ShowBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1], b, BuildPacket_Simple(b, 16, RPC_ShowBrowser, (uint16_t)p[2]));
    return 1;
}

// MobileCef_HideBrowser(playerid, browserid)
static cell AMX_NATIVE_CALL n_HideBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1], b, BuildPacket_Simple(b, 16, RPC_HideBrowser, (uint16_t)p[2]));
    return 1;
}

// MobileCef_SetBrowserUrl(playerid, browserid, const url[])
static cell AMX_NATIVE_CALL n_SetBrowserUrl(AMX* amx, cell* p) {
    char* url = nullptr;
    amx_StrParam(amx, p[3], url);
    if (!url) return 0;

    std::string resolvedUrl = url;
    if (resolvedUrl.find("://") == std::string::npos) {
        resolvedUrl = cef_http::build_url(get_public_ip(), resolvedUrl);
    }

    uint8_t b[2048];
    SendToPlayer((int)p[1], b, BuildPacket_SetUrl(b, sizeof(b), (uint16_t)p[2], resolvedUrl.c_str()));
    return 1;
}

// MobileCef_FocusBrowser(playerid, browserid, bool:focused)
static cell AMX_NATIVE_CALL n_FocusBrowser(AMX*, cell* p) {
    uint8_t b[16];
    SendToPlayer((int)p[1], b, BuildPacket_ChangeFocus(b, 16, (uint16_t)p[2], (bool)p[3]));
    return 1;
}

// MobileCef_EmitEvent(playerid, browserid, const event[], const data[] = "")
static cell AMX_NATIVE_CALL n_EmitEvent(AMX* amx, cell* p) {
    char* ev   = nullptr;
    char* data = nullptr;
    amx_StrParam(amx, p[3], ev);
    amx_StrParam(amx, p[4], data);
    if (!ev) return 0;
    if (!data) data = (char*)"";
    uint8_t b[8192];
    SendToPlayer((int)p[1], b,
        BuildPacket_ServerEvent(b, sizeof(b), (uint16_t)p[2], ev, data));
    return 1;
}

// MobileCef_ResetPlayer(playerid)
static cell AMX_NATIVE_CALL n_ResetPlayer(AMX*, cell* p) {
    int pid = (int)p[1];
    if (pid >= 0 && pid < MAX_PLAYERS_CEF && s_isMobile[pid]) {
        s_isMobile[pid] = false;
        Pawn_1i("OnMobileCefDisconnect", pid);
    }
    return 1;
}

/*
 * MobileCef_SetConfig(const key[], const value[])
 *
 * key yang dikenali:
 *   "ip"     — public IP server yang dikirim ke client untuk HTTP
 *   "port"   — port HTTP server (default 7108)
 *   "dir"    — path ke scriptfiles (default "scriptfiles")
 *
 * Harus dipanggil di OnGameModeInit SEBELUM MobileCef_AddResource().
 */
static cell AMX_NATIVE_CALL n_SetConfig(AMX* amx, cell* p) {
    char* key = nullptr;
    char* val = nullptr;
    amx_StrParam(amx, p[1], key);
    amx_StrParam(amx, p[2], val);
    if (!key || !val) return 0;

    if (strcmp(key, "ip") == 0) {
        s_serverPublicIp = val;
    } else if (strcmp(key, "port") == 0) {
        int port = atoi(val);
        if (port > 0 && port < 65536) s_httpPort = (uint16_t)port;
    } else if (strcmp(key, "dir") == 0) {
        s_scriptfilesPath = val;
    }
    return 1;
}

/*
 * MobileCef_GetResourceUrl(const resource[], url[], maxlen)
 *
 * Ambil URL lengkap untuk sebuah resource yang sudah di-register.
 * Berguna kalau mau buka browser dengan URL yang sudah diketahui sebelumnya.
 */
static cell AMX_NATIVE_CALL n_GetResourceUrl(AMX* amx, cell* p) {
    char* resource = nullptr;
    amx_StrParam(amx, p[1], resource);
    if (!resource) return 0;

    std::string url = build_resource_url(resource);

    cell* dest = nullptr;
    int   maxlen = (int)p[3];
    if (amx_GetAddr(amx, p[2], &dest) != AMX_ERR_NONE || !dest || maxlen <= 0) return 0;

    // Tulis string ke AMX cell array secara manual (amx_SetString tidak ada di semua SDK)
    int len = (int)url.size();
    if (len >= maxlen) len = maxlen - 1;
    for (int i = 0; i < len; i++) dest[i] = (cell)(unsigned char)url[i];
    dest[len] = 0;
    return 1;
}

// ── Native table ─────────────────────────────────────────────────────
static const AMX_NATIVE_INFO kNatives[] = {
    // Core
    {"MobileCef_HandlePacket",    n_HandlePacket},
    {"MobileCef_IsMobile",        n_IsMobile},
    // Resource system (seperti Aurora CEF)
    {"MobileCef_AddResource",     n_AddResource},
    {"MobileCef_GetResourceUrl",  n_GetResourceUrl},
    {"MobileCef_SetConfig",       n_SetConfig},
    // Browser management
    {"MobileCef_CreateBrowser",   n_CreateBrowser},
    {"MobileCef_CreateBrowserUrl",n_CreateBrowserUrl},
    {"MobileCef_DestroyBrowser",  n_DestroyBrowser},
    {"MobileCef_ShowBrowser",     n_ShowBrowser},
    {"MobileCef_HideBrowser",     n_HideBrowser},
    {"MobileCef_SetBrowserUrl",   n_SetBrowserUrl},
    {"MobileCef_FocusBrowser",    n_FocusBrowser},
    {"MobileCef_EmitEvent",       n_EmitEvent},
    {"MobileCef_ResetPlayer",     n_ResetPlayer},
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
    SemanticVersion componentVersion() const override { return SemanticVersion(1, 2, 0, 0); }

    void onLoad(ICore* c) override {
        gCore    = c;
        gPlayers = &c->getPlayers();

        // Baca config dari config.json omp:
        //   "mobile_cef": { "ip": "1.2.3.4", "port": 7010, "dir": "scriptfiles" }
        IConfig& cfg = c->getConfig();

        StringView ipSv = cfg.getString("mobile_cef.ip");
        if (ipSv.data() && ipSv.length()) s_serverPublicIp = std::string(ipSv.data(), ipSv.length());

        int* portPtr = cfg.getInt("mobile_cef.port");
        if (portPtr && *portPtr > 0 && *portPtr < 65536) s_httpPort = (uint16_t)*portPtr;

        StringView dirSv = cfg.getString("mobile_cef.dir");
        if (dirSv.data() && dirSv.length()) s_scriptfilesPath = std::string(dirSv.data(), dirSv.length());

        c->logLn(LogLevel::Message,
            "[MobileCEF] Component loaded. Packet ID: %d  HTTP port: %d",
            (int)MOBILE_CEF_PACKET_ID, (int)s_httpPort);
    }

    void onInit(IComponentList* comps) override {
        gPawn = comps->queryComponent<IPawnComponent>();
        if (gPawn) {
            pAMXFunctions = (void*)gPawn->getAmxFunctions().data();
            gPawn->getEventDispatcher().addEventHandler(this);
        }
        gCore->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);

        // Mulai HTTP server
        // scriptfiles_path dideteksi relatif terhadap working directory server
        namespace fs = std::filesystem;
        std::string scriptfiles = fs::absolute(s_scriptfilesPath).string();

        // Pastikan scriptfiles/cef/ ada
        fs::path cefDir = fs::path(scriptfiles) / "cef";
        if (!fs::exists(cefDir)) {
            fs::create_directories(cefDir);
            gCore->logLn(LogLevel::Message,
                "[MobileCEF] Created directory: %s", cefDir.string().c_str());
        }

        bool started = cef_http::start(scriptfiles, "0.0.0.0", s_httpPort);
        if (started) {
            gCore->logLn(LogLevel::Message,
                "[MobileCEF] HTTP server started on port %d", (int)cef_http::active_port());
            gCore->logLn(LogLevel::Message,
                "[MobileCEF] Serving resources from: %s/cef/", scriptfiles.c_str());
            gCore->logLn(LogLevel::Message,
                "[MobileCEF] Set public IP via: MobileCef_SetConfig(\"ip\", \"YOUR_IP\")");
        } else {
            gCore->logLn(LogLevel::Error,
                "[MobileCEF] FAILED to start HTTP server on port %d! "
                "Check if port is already in use.", (int)s_httpPort);
        }
    }

    void onReady() override {}

    void onFree(IComponent* c) override {
        if (c == gPawn) gPawn = nullptr;
    }

    void free() override {
        cef_http::stop();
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
        if (pid >= 0 && pid < MAX_PLAYERS_CEF) s_isMobile[pid] = false;
    }
};

COMPONENT_ENTRY_POINT() { return new MobileCefComponent(); }
