/*
 * samp-mobile-cef.inc
 * Pawn include untuk plugin samp-mobile-cef
 *
 * Cara pakai di init.pwn / gamemode:
 *   #include <samp-mobile-cef>
 *
 * Load order di config.json:
 *   "legacy_plugins": ["pawnraknet", "samp-mobile-cef"]
 *
 * Packet interception:
 *   Plugin menangkap packet ID 252 dari Nevermore Mobile Client secara otomatis.
 *   Tidak perlu IPacket handler manual di Pawn — cukup implement callback di bawah.
 *
 * CATATAN: Untuk kirim packet ke mobile client, plugin menggunakan Pawn.RakNet
 *   SendPacket. Pastikan pawnraknet di-load SEBELUM samp-mobile-cef.
 */

#if defined _INC_samp_mobile_cef
    #endinput
#endif
#define _INC_samp_mobile_cef

// ── Packet & Browser constants ────────────────────────────────────────
#define MOBILE_CEF_PACKET_ID     252
#define MOBILE_CEF_BROWSER_ALL   0xFFFF

// ── Natives (implemented in samp-mobile-cef.dll / .so) ───────────────

/**
 * Cek apakah player menggunakan Nevermore Mobile Client.
 * Returns: 1 = mobile, 0 = PC / belum terdeteksi
 */
native MobileCef_IsMobile(playerid);

/**
 * Buka browser di mobile client.
 *   browserid : ID browser (0..65534), bebas pilih asal tidak bentrok
 *   url        : URL yang akan dimuat (http://, https://, atau file lokal)
 *   focused    : true = tangkap input, false = overlay saja
 */
native MobileCef_CreateBrowser(playerid, browserid, const url[], bool:focused = false);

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
 * Ganti URL browser yang sedang aktif.
 */
native MobileCef_SetBrowserUrl(playerid, browserid, const url[]);

/**
 * Set fokus input ke browser (true) atau kembalikan ke game (false).
 */
native MobileCef_FocusBrowser(playerid, browserid, bool:focused);

/**
 * Kirim event ke JavaScript di dalam browser.
 *   event : nama event, didengar di JS dengan: cef.on("nama", fn)
 *   data  : string data (JSON direkomendasikan)
 *
 * Di sisi JS:
 *   cef.on("namaEvent", function(data) {
 *       var obj = JSON.parse(data);
 *   });
 */
native MobileCef_EmitEvent(playerid, browserid, const event[], const data[] = "");

/**
 * Reset state mobile client untuk player (panggil di OnPlayerDisconnect).
 * Akan memanggil OnMobileCefDisconnect sebelum membersihkan state.
 */
native MobileCef_ResetPlayer(playerid);

// ── Callbacks ──────────────────────────────────────────────────────────

/**
 * Dipanggil ketika mobile client berhasil terdeteksi (packet RPC_LibraryInit diterima).
 * Gunakan ini sebagai pengganti / pelengkap OnCefInitialize (Aurora).
 */
forward OnMobileCefConnect(playerid);

/**
 * Dipanggil ketika player disconnect dan state mobile dibersihkan.
 */
forward OnMobileCefDisconnect(playerid);

/**
 * Dipanggil ketika mobile client selesai membuat browser (berhasil atau gagal).
 *   success   : true = browser berhasil dibuat
 *   errorCode : kode error jika gagal (0 jika berhasil)
 */
forward OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode);

/**
 * Dipanggil ketika JavaScript di browser mengirim event ke server.
 *   cef.emit("namaEvent", "data string");
 */
forward OnMobileCefEvent(playerid, browserid, const event[], const data[]);

// ── Helper macros ──────────────────────────────────────────────────────

/**
 * Kirim event JSON sederhana (key=value satu level).
 * Contoh: MobileCef_EmitJSON(playerid, 1, "update", "score", "100")
 */
#define MobileCef_EmitJSON(%0,%1,%2,%3,%4) \
    MobileCef_EmitEvent(%0, %1, %2, "{\"" %3 "\":\"" %4 "\"}")

/**
 * Buka browser dan langsung sembunyikan (pre-load agar pertama buka lebih cepat).
 */
#define MobileCef_PreloadBrowser(%0,%1,%2) \
    do { MobileCef_CreateBrowser(%0, %1, %2, false); MobileCef_HideBrowser(%0, %1); } while(0)

// ── Packet intercept via Pawn.RakNet ──────────────────────────────────
// Plugin menangkap packet secara otomatis dari C++.
// Namun jika ingin debug atau intercept manual dari Pawn, gunakan ini:
//
//   IPacket:OnMobileCefRaw(playerid, BitStream:bs)
//   {
//       // baca manual jika diperlukan
//       new packetId = PR_ReadUint16(bs);
//       if(packetId == MOBILE_CEF_PACKET_ID) { ... }
//       return 1;
//   }
