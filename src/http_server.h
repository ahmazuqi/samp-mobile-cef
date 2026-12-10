#pragma once
/*
 * http_server.h — Embedded HTTP server untuk serve CEF resources
 *
 * Server ini serve file statis dari scriptfiles/cef/<resource>/
 * URL scheme yang dipakai client: http://<server_ip>:<port>/cef/<resource>/file
 *
 * Persis seperti Aurora CEF PC, tapi untuk mobile client.
 */

#include <string>
#include <cstdint>

namespace cef_http
{
    // Default port. Bisa diubah via MobileCef_SetHttpPort() atau config.
    static constexpr uint16_t DEFAULT_PORT = 7108;

    // Mulai HTTP server di background thread.
    // scriptfiles_path : path absolut ke folder scriptfiles server
    // bind_addr        : bind ke IP ini (default "0.0.0.0")
    // port             : port yang dipakai (default DEFAULT_PORT)
    // Returns true jika berhasil start.
    bool start(const std::string& scriptfiles_path,
               const std::string& bind_addr = "0.0.0.0",
               uint16_t port = DEFAULT_PORT);

    // Stop server dan bebaskan resource.
    void stop();

    // True jika server sedang berjalan.
    bool is_running();

    // Port yang aktif dipakai (berguna kalau port dipilih otomatis).
    uint16_t active_port();

    // Build URL lengkap untuk resource tertentu.
    // Contoh: build_url("160.191.77.60", "icon") → "http://160.191.77.60:7108/cef/icon/index.html"
    std::string build_url(const std::string& server_public_ip,
                          const std::string& resource_name);

    // Sama tapi dengan custom entry file.
    std::string build_url(const std::string& server_public_ip,
                          const std::string& resource_name,
                          const std::string& entry_file);
}
