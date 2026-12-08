# samp-mobile-cef

Server plugin untuk **open.mp / SA-MP** yang memungkinkan server mendeteksi dan berkomunikasi dengan **Nevermore SAMP Mobile Client** via sistem CEF custom.

## Cara Kerja

Nevermore Mobile Client mengirim packet custom (ID 252) ke server saat connect. Plugin ini:

1. Menangkap packet tersebut (via Pawn.RakNet intercept)
2. Mendeteksi player mobile → memanggil `OnMobileCefConnect`
3. Meneruskan event dari JS browser ke Pawn (`OnMobileCefEvent`)
4. Menyediakan native Pawn untuk kirim perintah ke browser mobile

## Instalasi

### 1. Build plugin

```bash
# Clone SA-MP plugin SDK dulu
git clone https://github.com/Zeex/samp-plugin-sdk deps/samp-plugin-sdk

# Build (Linux 32-bit)
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make

# Output: build/samp-mobile-cef.so (Linux) atau build/samp-mobile-cef.dll (Windows)
```

### 2. Copy file

```
server/
├── plugins/
│   ├── pawnraknet.so        ← harus ada
│   └── samp-mobile-cef.so  ← copy ke sini
└── gamemodes/
    └── qawno/include/
        └── samp-mobile-cef.inc  ← copy ke sini
```

### 3. Konfigurasi open.mp (`config.json`)

```json
{
    "pawn": {
        "legacy_plugins": ["pawnraknet", "samp-mobile-cef"]
    }
}
```

**Urutan penting:** `pawnraknet` harus sebelum `samp-mobile-cef`.

### 4. Include di gamemode

```pawn
#include <samp-mobile-cef>
```

---

## Natives

| Native | Deskripsi |
|--------|-----------|
| `MobileCef_IsMobile(playerid)` | Cek apakah player mobile |
| `MobileCef_CreateBrowser(playerid, browserid, url[], focused)` | Buka browser |
| `MobileCef_DestroyBrowser(playerid, browserid)` | Tutup browser |
| `MobileCef_ShowBrowser(playerid, browserid)` | Tampilkan browser |
| `MobileCef_HideBrowser(playerid, browserid)` | Sembunyikan browser |
| `MobileCef_SetBrowserUrl(playerid, browserid, url[])` | Ganti URL |
| `MobileCef_FocusBrowser(playerid, browserid, focused)` | Set fokus input |
| `MobileCef_EmitEvent(playerid, browserid, event[], data[])` | Kirim event ke JS |
| `MobileCef_ResetPlayer(playerid)` | Reset state (panggil di disconnect) |

## Callbacks

```pawn
// Player terdeteksi sebagai mobile client
public OnMobileCefConnect(playerid) { }

// Player disconnect
public OnMobileCefDisconnect(playerid) { }

// Browser selesai dibuat
public OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode) { }

// Event dari JavaScript
public OnMobileCefEvent(playerid, browserid, const event[], const data[]) { }
```

---

## Contoh penggunaan 2 jalur (Aurora PC + Mobile)

```pawn
#include <cef>               // Aurora untuk PC
#include <samp-mobile-cef>   // plugin ini untuk mobile

#define HUD_BROWSER_ID  1

// ── Deteksi ─────────────────────────────────────────────────────
public OnCefInitialize(playerid, bool:success, E_CEF_INIT_REASON:reason, const message[])
{
    // PC dengan Aurora sudah ready
    if(success) CEF_CreateBrowser(playerid, HUD_BROWSER_ID, "http://cef/hud/index.html", false);
    return 1;
}

public OnMobileCefConnect(playerid)
{
    // Mobile client terdeteksi
    printf("[Mobile CEF] Player %d connected via mobile", playerid);
    // Buka HUD untuk mobile
    MobileCef_CreateBrowser(playerid, HUD_BROWSER_ID, "https://your-server.com/hud/index.html");
    return 1;
}

// ── Disconnect ─────────────────────────────────────────────────
public OnPlayerDisconnect(playerid, reason)
{
    MobileCef_ResetPlayer(playerid);  // wajib
    return 1;
}

// ── Wrapper — otomatis pilih jalur ─────────────────────────────
stock Cef_EmitEvent(playerid, browserid, const event[], const data[] = "")
{
    if(MobileCef_IsMobile(playerid)) {
        MobileCef_EmitEvent(playerid, browserid, event, data);
    } else if(CEF_PlayerHasPlugin(playerid)) {
        CEF_EmitEvent(playerid, browserid, event, data);
    }
}

// ── Event dari JS ───────────────────────────────────────────────
public OnMobileCefEvent(playerid, browserid, const event[], const data[])
{
    if(browserid != HUD_BROWSER_ID) return 0;

    if(!strcmp(event, "hud:ready", true)) {
        // HUD siap, kirim data awal
        new str[128];
        format(str, sizeof str, "{\"name\":\"%s\",\"health\":100}", GetPlayerNameEx(playerid));
        MobileCef_EmitEvent(playerid, browserid, "hud:init", str);
    }
    return 1;
}
```

---

## Protokol packet (referensi)

Semua nilai little-endian.

| Packet | Arah | Format |
|--------|------|--------|
| `RPC_LibraryInit` (8) | Client→Server | `u16 packetId` + `u32 rpcId` |
| `RPC_BrowserInit` (9) | Client→Server | header + `u16 browserId` + `u8 success` + `i16 errorCode` |
| `RPC_ClientEvent` (10) | Client→Server | header + `u16 browserId` + `u16 nameLen` + name + `u16 dataLen` + data |
| `RPC_InitBrowser` (1) | Server→Client | header + `u16 browserId` + `u8 focused` + `u16 urlLen` + url |
| `RPC_DestroyBrowser` (2) | Server→Client | header + `u16 browserId` |
| `RPC_ShowBrowser` (3) | Server→Client | header + `u16 browserId` |
| `RPC_HideBrowser` (4) | Server→Client | header + `u16 browserId` |
| `RPC_SetBrowserUrl` (5) | Server→Client | header + `u16 browserId` + `u16 urlLen` + url |
| `RPC_ChangeFocus` (6) | Server→Client | header + `u16 browserId` + `u8 focused` |
| `RPC_ServerEvent` (7) | Server→Client | header + `u16 browserId` + `u16 nameLen` + name + `u16 dataLen` + data |

Header: `u16 packetId (252)` + `u32 rpcId`
