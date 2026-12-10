/*
 * http_server.cpp — Simple HTTP/1.1 file server untuk CEF resources
 *
 * Zero external dependency — hanya Winsock (Windows) / POSIX sockets (Linux).
 * Serve file statis dari  scriptfiles/cef/<resource>/<path>
 * Route: GET /cef/<resource>/<path>
 */

#ifdef _WIN32
#  ifndef _WIN32_WINNT
#    define _WIN32_WINNT 0x0601
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  pragma comment(lib, "ws2_32.lib")
   typedef SOCKET sock_t;
#  define SOCK_INVALID INVALID_SOCKET
#  define SOCK_ERR     SOCKET_ERROR
#  define sock_close   closesocket
#  define SOCK_EINTR   WSAEINTR
   static inline int sock_errno() { return WSAGetLastError(); }
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <arpa/inet.h>
#  include <unistd.h>
#  include <fcntl.h>
#  include <errno.h>
   typedef int sock_t;
#  define SOCK_INVALID (-1)
#  define SOCK_ERR     (-1)
#  define sock_close   close
#  define SOCK_EINTR   EINTR
   static inline int sock_errno() { return errno; }
#endif

#include "http_server.h"

#include <string>
#include <thread>
#include <atomic>
#include <unordered_map>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstring>
#include <cstdio>

namespace cef_http
{
    // ── MIME types ──────────────────────────────────────────────────
    static std::string mime_for(const std::string& path)
    {
        auto dot = path.rfind('.');
        if (dot == std::string::npos) return "application/octet-stream";
        std::string ext = path.substr(dot);
        for (auto& c : ext) c = (char)tolower((unsigned char)c);

        if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
        if (ext == ".css")  return "text/css; charset=utf-8";
        if (ext == ".js")   return "application/javascript; charset=utf-8";
        if (ext == ".json") return "application/json; charset=utf-8";
        if (ext == ".png")  return "image/png";
        if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
        if (ext == ".gif")  return "image/gif";
        if (ext == ".svg")  return "image/svg+xml";
        if (ext == ".ico")  return "image/x-icon";
        if (ext == ".woff") return "font/woff";
        if (ext == ".woff2")return "font/woff2";
        if (ext == ".ttf")  return "font/ttf";
        if (ext == ".webp") return "image/webp";
        if (ext == ".mp3")  return "audio/mpeg";
        if (ext == ".wav")  return "audio/wav";
        if (ext == ".ogg")  return "audio/ogg";
        return "application/octet-stream";
    }

    // ── State ────────────────────────────────────────────────────────
    static std::thread       s_thread;
    static std::atomic<bool> s_running{false};
    static sock_t            s_listenSock{SOCK_INVALID};
    static uint16_t          s_port{DEFAULT_PORT};
    static std::string       s_scriptfiles_path;

    // ── Security: prevent path traversal ────────────────────────────
    static bool is_safe_segment(const std::string& s)
    {
        return !s.empty() && s != ".." && s != "." &&
               s.find('/') == std::string::npos &&
               s.find('\\') == std::string::npos;
    }

    // ── HTTP helpers ─────────────────────────────────────────────────
    static void send_all(sock_t s, const char* buf, size_t len)
    {
        size_t sent = 0;
        while (sent < len) {
            int n = (int)send(s, buf + sent, (int)(len - sent), 0);
            if (n <= 0) break;
            sent += n;
        }
    }

    static void send_response(sock_t s, int status, const std::string& reason,
                               const std::string& contentType, const std::string& body)
    {
        std::ostringstream hdr;
        hdr << "HTTP/1.1 " << status << " " << reason << "\r\n"
            << "Content-Type: " << contentType << "\r\n"
            << "Content-Length: " << body.size() << "\r\n"
            << "Access-Control-Allow-Origin: *\r\n"
            << "Cache-Control: public, max-age=300\r\n"
            << "Connection: close\r\n"
            << "\r\n";
        std::string h = hdr.str();
        send_all(s, h.c_str(), h.size());
        send_all(s, body.c_str(), body.size());
    }

    static void send_redirect(sock_t s, const std::string& location)
    {
        std::ostringstream r;
        r << "HTTP/1.1 302 Found\r\n"
          << "Location: " << location << "\r\n"
          << "Content-Length: 0\r\n"
          << "Connection: close\r\n"
          << "\r\n";
        std::string rs = r.str();
        send_all(s, rs.c_str(), rs.size());
    }

    // ── Handle one client connection ─────────────────────────────────
    static void handle_client(sock_t client)
    {
        // Read request line + headers (up to 8KB, good enough for static file server)
        char buf[8192] = {};
        int  total = 0;
        while (total < (int)sizeof(buf) - 1) {
            int n = (int)recv(client, buf + total, (int)sizeof(buf) - 1 - total, 0);
            if (n <= 0) break;
            total += n;
            // Check if we have full header block
            if (strstr(buf, "\r\n\r\n")) break;
        }

        if (total == 0) { sock_close(client); return; }

        // Parse request line: "GET /path HTTP/1.1"
        std::string req(buf, total);
        size_t sp1 = req.find(' ');
        size_t sp2 = req.find(' ', sp1 + 1);
        if (sp1 == std::string::npos || sp2 == std::string::npos) {
            send_response(client, 400, "Bad Request", "text/plain", "Bad Request");
            sock_close(client);
            return;
        }

        std::string method = req.substr(0, sp1);
        std::string url    = req.substr(sp1 + 1, sp2 - sp1 - 1);

        // Strip query string
        auto qpos = url.find('?');
        if (qpos != std::string::npos) url = url.substr(0, qpos);

        // Only GET/HEAD
        if (method != "GET" && method != "HEAD") {
            send_response(client, 405, "Method Not Allowed", "text/plain", "Method Not Allowed");
            sock_close(client);
            return;
        }

        // Health check
        if (url == "/" || url.empty()) {
            send_response(client, 200, "OK", "text/plain", "SAMP Mobile CEF HTTP Server OK");
            sock_close(client);
            return;
        }

        // Expect /cef/<resource>/<path>
        // or     /cef/<resource>  (redirect to /cef/<resource>/index.html)
        if (url.rfind("/cef/", 0) != 0) {
            send_response(client, 404, "Not Found", "text/plain", "Not Found");
            sock_close(client);
            return;
        }

        // Parse segments after /cef/
        std::string rest = url.substr(5); // skip "/cef/"
        auto slash = rest.find('/');

        std::string resource, filepath;
        if (slash == std::string::npos || slash == rest.size() - 1) {
            // /cef/resource or /cef/resource/
            resource  = rest.substr(0, slash == std::string::npos ? rest.size() : slash);
            filepath  = "";
        } else {
            resource = rest.substr(0, slash);
            filepath = rest.substr(slash + 1);
        }

        if (!is_safe_segment(resource)) {
            send_response(client, 400, "Bad Request", "text/plain", "Bad Request");
            sock_close(client);
            return;
        }

        // Empty filepath → redirect to index.html
        if (filepath.empty()) {
            send_redirect(client, "/cef/" + resource + "/index.html");
            sock_close(client);
            return;
        }

        // Validate each path segment
        {
            std::string tmp = filepath;
            bool safe = true;
            size_t p = 0;
            while (p < tmp.size()) {
                auto e = tmp.find('/', p);
                std::string seg = (e == std::string::npos) ? tmp.substr(p) : tmp.substr(p, e - p);
                if (!seg.empty() && !is_safe_segment(seg)) { safe = false; break; }
                if (e == std::string::npos) break;
                p = e + 1;
            }
            if (!safe) {
                send_response(client, 400, "Bad Request", "text/plain", "Bad Request");
                sock_close(client);
                return;
            }
        }

        // Build filesystem path
        namespace fs = std::filesystem;
        fs::path full = fs::path(s_scriptfiles_path) / "cef" / resource / filepath;

        if (!fs::exists(full) || fs::is_directory(full)) {
            send_response(client, 404, "Not Found", "text/plain", "Not Found");
            sock_close(client);
            return;
        }

        // Read file
        std::ifstream f(full, std::ios::binary);
        if (!f) {
            send_response(client, 500, "Internal Server Error", "text/plain", "Read Error");
            sock_close(client);
            return;
        }
        std::string body((std::istreambuf_iterator<char>(f)),
                          std::istreambuf_iterator<char>());

        if (method == "HEAD") {
            // HEAD — headers only, no body
            std::ostringstream hdr;
            hdr << "HTTP/1.1 200 OK\r\n"
                << "Content-Type: " << mime_for(filepath) << "\r\n"
                << "Content-Length: " << body.size() << "\r\n"
                << "Access-Control-Allow-Origin: *\r\n"
                << "Cache-Control: public, max-age=300\r\n"
                << "Connection: close\r\n\r\n";
            std::string h = hdr.str();
            send_all(client, h.c_str(), h.size());
        } else {
            send_response(client, 200, "OK", mime_for(filepath), body);
        }

        sock_close(client);
    }

    // ── Server accept loop ───────────────────────────────────────────
    static void server_loop()
    {
        while (s_running.load()) {
            sockaddr_in addr{};
            socklen_t   addrlen = sizeof(addr);
            sock_t client = accept(s_listenSock, (sockaddr*)&addr, &addrlen);
            if (client == SOCK_INVALID) {
                if (!s_running.load()) break;
                int e = sock_errno();
                (void)e;
                continue;
            }
            // Handle in a detached thread (connections are fast — static files only)
            std::thread([client]() { handle_client(client); }).detach();
        }
    }

    // ── Public API ───────────────────────────────────────────────────
    bool start(const std::string& scriptfiles_path,
               const std::string& bind_addr,
               uint16_t port)
    {
        if (s_running.load()) return true;

        s_scriptfiles_path = scriptfiles_path;
        s_port = port;

#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif

        s_listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s_listenSock == SOCK_INVALID) return false;

        int reuse = 1;
        setsockopt(s_listenSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));

        sockaddr_in saddr{};
        saddr.sin_family      = AF_INET;
        saddr.sin_port        = htons(port);
        saddr.sin_addr.s_addr = inet_addr(bind_addr.c_str());
        if (saddr.sin_addr.s_addr == INADDR_NONE)
            saddr.sin_addr.s_addr = INADDR_ANY;

        if (bind(s_listenSock, (sockaddr*)&saddr, sizeof(saddr)) == SOCK_ERR) {
            sock_close(s_listenSock);
            s_listenSock = SOCK_INVALID;
            return false;
        }

        if (listen(s_listenSock, SOMAXCONN) == SOCK_ERR) {
            sock_close(s_listenSock);
            s_listenSock = SOCK_INVALID;
            return false;
        }

        s_running.store(true);
        s_thread = std::thread(server_loop);
        s_thread.detach();
        return true;
    }

    void stop()
    {
        s_running.store(false);
        if (s_listenSock != SOCK_INVALID) {
            sock_close(s_listenSock);
            s_listenSock = SOCK_INVALID;
        }
#ifdef _WIN32
        WSACleanup();
#endif
    }

    bool is_running() { return s_running.load(); }
    uint16_t active_port() { return s_port; }

    std::string build_url(const std::string& ip, const std::string& res)
    {
        return build_url(ip, res, "index.html");
    }

    std::string build_url(const std::string& ip, const std::string& res,
                          const std::string& entry)
    {
        return "http://" + ip + ":" + std::to_string(s_port) +
               "/cef/" + res + "/" + entry;
    }
}
