/*
 * samp-mobile-cef.inc  v2
 * Pawn include untuk plugin samp-mobile-cef
 *
 * Cara pakai di init.pwn:
 *   #include <samp-mobile-cef>
 *
 * Load di config.json:
 *   "components": ["samp-mobile-cef"]
 *
 * Alur mirip Aurora CEF:
 *   1. OnGameModeInit:
 *        MobileCef_SetConfig("ip",   "160.191.77.60");   // IP publik server
 *        MobileCef_SetConfig("port", "7108");             // port HTTP (opsional)
 *        MobileCef_AddResource("icon");                   // register scriptfiles/cef/icon/
 *        MobileCef_AddResource("radial");
 *
 *   2. OnPlayerSpawn (mobile player):
 *        MobileCef_CreateBrowser(playerid, 1, "icon");   // nama resource
 *        // atau URL lengkap:
 *        MobileCef_CreateBrowserUrl(playerid, 1, "http://example.com/page.html");
 *
 *   3. HTML di scriptfiles/cef/icon/index.html bisa pakai:
 *        cef.emit("event_name", "data")   // kirim event ke server → OnMobileCefEvent
 *        cef.on("event_name", fn)         // terima event dari server ← MobileCef_EmitEvent
 */

#if defined _INC_samp_mobile_cef
    #endinput
#endif
#define _INC_samp_mobile_cef

// ── Constants ─────────────────────────────────────────────────────────
#define MOBILE_CEF_PACKET_ID     252
#define MOBILE_CEF_BROWSER_ALL   0xFFFF
#define MOBILE_CEF_HTTP_PORT     7108

// ── Configuration ─────────────────────────────────────────────────────

/**
 * Set konfigurasi plugin. Panggil di OnGameModeInit SEBELUM AddResource.
 *
 *   "ip"   — IP publik server yang dikirim ke Android client untuk HTTP resource fetch
 *            Contoh: MobileCef_SetConfig("ip", "160.191.77.60")
 *   "port" — Port HTTP server (default 7108)
 *            Contoh: MobileCef_SetConfig("port", "7108")
 *   "dir"  — Path ke folder scriptfiles (default "scriptfiles")
 */
native MobileCef_SetConfig(const key[], const value[]);

/**
 * Register resource dari scriptfiles/cef/<name>/
 * Setelah ini MobileCef_CreateBrowser(playerid, bid, "name") bisa dipakai.
 *
 *   name       — nama folder resource, contoh: "icon"
 *   entry_file — file HTML utama (default "index.html")
 */
native MobileCef_AddResource(const name[], const entry_file[] = "index.html");

/**
 * Ambil URL lengkap untuk resource yang sudah di-register.
 * Contoh: MobileCef_GetResourceUrl("icon", url, 256)
 *         → url berisi "http://160.191.77.60:7108/cef/icon/index.html"
 */
native MobileCef_GetResourceUrl(const resource[], url[], maxlen = sizeof(url));

// ── Detection ─────────────────────────────────────────────────────────

/**
 * Cek apakah player menggunakan Nevermore Mobile Client.
 */
native MobileCef_IsMobile(playerid);

/**
 * Internal: dipanggil ui_mobile_packet.pwn setelah OnIncomingPacket ID 252.
 * Jangan panggil manual.
 */
native MobileCef_HandlePacket(playerid, data[], dataLen);

// ── Browser Management ────────────────────────────────────────────────

/**
 * Buka browser di mobile client.
 *
 *   browserid — ID browser bebas (0..65534), tidak boleh bentrok antar UI
 *   url       — Nama resource yang sudah di-AddResource ("icon"),
 *               atau URL lengkap ("http://...", "https://...", "file:///...")
 *   focused   — true = tangkap input touchscreen, false = overlay pass-through
 *
 * Contoh:
 *   MobileCef_CreateBrowser(playerid, 1, "icon");                    // pakai resource
 *   MobileCef_CreateBrowser(playerid, 2, "http://example.com/");     // URL langsung
 */
native MobileCef_CreateBrowser(playerid, browserid, const url[], bool:focused = false);

/**
 * Versi eksplisit dengan URL penuh — tidak melalui resource registry.
 * Gunakan ini kalau URL-nya dinamis atau remote.
 */
native MobileCef_CreateBrowserUrl(playerid, browserid, const url[], bool:focused = false);

/**
 * Tutup dan hapus browser.
 */
native MobileCef_DestroyBrowser(playerid, browserid);

/**
 * Tampilkan browser yang sebelumnya disembunyikan.
 */
native MobileCef_ShowBrowser(playerid, browserid);

/**
 * Sembunyikan browser (tidak dihapus, URL tetap dimuat di background).
 */
native MobileCef_HideBrowser(playerid, browserid);

/**
 * Ganti URL browser. Menerima nama resource atau URL lengkap — sama seperti CreateBrowser.
 */
native MobileCef_SetBrowserUrl(playerid, browserid, const url[]);

/**
 * Set/unset fokus input ke browser.
 *   focused = true  → WebView menerima sentuhan, keyboard muncul kalau ada <input>
 *   focused = false → sentuhan tembus ke game
 */
native MobileCef_FocusBrowser(playerid, browserid, bool:focused);

/**
 * Kirim event ke JavaScript di dalam browser.
 *   event — nama event, didengar di JS: cef.on("nama", fn)
 *   data  — string payload (JSON direkomendasikan)
 *
 * Di HTML:
 *   cef.on("update_score", function(data) {
 *       document.getElementById("score").textContent = JSON.parse(data).score;
 *   });
 */
native MobileCef_EmitEvent(playerid, browserid, const event[], const data[] = "");

/**
 * Reset state mobile player (panggil di OnPlayerDisconnect).
 */
native MobileCef_ResetPlayer(playerid);

// ── Callbacks ──────────────────────────────────────────────────────────

/**
 * Player terdeteksi sebagai Nevermore Mobile Client.
 * Ini saat yang tepat untuk MobileCef_CreateBrowser() pertama kali.
 */
forward OnMobileCefConnect(playerid);

/**
 * Player disconnect — state mobile dibersihkan.
 */
forward OnMobileCefDisconnect(playerid);

/**
 * Browser selesai load halaman (atau gagal).
 *   success   = true berarti halaman berhasil dimuat
 *   errorCode = kode error WebView kalau gagal (0 jika sukses)
 */
forward OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode);

/**
 * JavaScript di browser memanggil cef.emit("event", "data").
 */
forward OnMobileCefEvent(playerid, browserid, const event[], const data[]);

// ── Helper Macros ──────────────────────────────────────────────────────

/**
 * Setup lengkap satu langkah. Panggil di OnGameModeInit.
 * MobileCef_Setup("160.191.77.60", 7108)
 */
#define MobileCef_Setup(%0,%1) \
    do { \
        new _ip[] = %0, _port[8]; \
        format(_port, 8, "%d", %1); \
        MobileCef_SetConfig("ip", _ip); \
        MobileCef_SetConfig("port", _port); \
    } while(0)

/**
 * Kirim event JSON sederhana key=value.
 * MobileCef_EmitSimple(playerid, 1, "setScore", "value", "100")
 */
#define MobileCef_EmitSimple(%0,%1,%2,%3,%4) \
    MobileCef_EmitEvent(%0, %1, %2, "{\"" %3 "\":\"" %4 "\"}")

/**
 * Buat browser dari resource + langsung hide (pre-load).
 * Browser tetap load di background, sehingga saat Show() pertama lebih cepat.
 */
#define MobileCef_Preload(%0,%1,%2) \
    do { MobileCef_CreateBrowser(%0, %1, %2); MobileCef_HideBrowser(%0, %1); } while(0)
