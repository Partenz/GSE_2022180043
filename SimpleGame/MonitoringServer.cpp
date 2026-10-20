#include "stdafx.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#include "MonitoringServer.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <thread>
#include <utility>
#pragma comment(lib, "Ws2_32.lib")

namespace
{
    constexpr unsigned short Port = 18765;

    std::string LoadDashboard()
    {
        wchar_t executable[32768] = {};
        const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
        const std::filesystem::path base = length > 0 && length < 32768
                                               ? std::filesystem::path(executable).parent_path()
                                               : std::filesystem::path{};
        const std::filesystem::path paths[] = {base / L"Monitoring" / L"index.html",
                                               L"Monitoring/index.html",
                                               L"SimpleGame/Monitoring/index.html"};
        for (const auto& path : paths)
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file || file.tellg() <= 0 || file.tellg() > 1024 * 1024)
            {
                continue;
            }
            file.seekg(0);
            return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>{}};
        }
        return "<!doctype html><meta charset=utf-8><p>Monitoring/index.html missing. Rebuild to "
               "copy dashboard. JSON: <a href=/api/state>/api/state</a></p>";
    }

    void Respond(SOCKET client,
                 const std::string& status,
                 const std::string& type,
                 const std::string& body)
    {
        const std::string response =
            "HTTP/1.1 " + status + "\r\nContent-Type: " + type +
            "\r\nContent-Length: " + std::to_string(body.size()) +
            "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff"
            "\r\nConnection: close\r\n\r\n" +
            body;
        size_t sent = 0;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
        while (sent < response.size() && std::chrono::steady_clock::now() < deadline)
        {
            const int bytes =
                send(client,
                     response.data() + sent,
                     static_cast<int>((std::min)(response.size() - sent, size_t{65536})),
                     0);
            if (bytes <= 0)
            {
                break;
            }
            sent += bytes;
        }
    }
} // namespace

struct MonitoringServer::Impl
{
    SOCKET listener = INVALID_SOCKET;
    std::atomic<bool> stop{false};
    std::thread worker;
    std::mutex mutex;
    std::string snapshot = "{\"type\":\"world.waiting\",\"schemaVersion\":1}";
    std::string html;

    void Serve()
    {
        while (!stop.load())
        {
            fd_set ready;
            FD_ZERO(&ready);
            FD_SET(listener, &ready);
            timeval timeout{0, 100000};
            if (select(0, &ready, nullptr, nullptr, &timeout) <= 0)
            {
                continue;
            }
            const SOCKET client = accept(listener, nullptr, nullptr);
            if (client == INVALID_SOCKET)
            {
                continue;
            }
            const DWORD timeoutMs = 250;
            setsockopt(client,
                       SOL_SOCKET,
                       SO_RCVTIMEO,
                       reinterpret_cast<const char*>(&timeoutMs),
                       sizeof(timeoutMs));
            setsockopt(client,
                       SOL_SOCKET,
                       SO_SNDTIMEO,
                       reinterpret_cast<const char*>(&timeoutMs),
                       sizeof(timeoutMs));
            std::string request;
            char buffer[1024];
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
            while (request.size() < 4096 && request.find("\r\n\r\n") == std::string::npos &&
                   std::chrono::steady_clock::now() < deadline && !stop.load())
            {
                const int bytes = recv(client, buffer, sizeof(buffer), 0);
                if (bytes <= 0)
                {
                    break;
                }
                request.append(buffer, bytes);
            }
            const size_t lineEnd = request.find("\r\n");
            const std::string line = request.substr(0, lineEnd);
            if (request.find("\r\n\r\n") == std::string::npos)
            {
                Respond(
                    client, "400 Bad Request", "text/plain; charset=utf-8", "Incomplete request");
            }
            else if (line == "GET /api/state HTTP/1.1" || line == "GET /api/state HTTP/1.0")
            {
                std::string json;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    json = snapshot;
                }
                Respond(client, "200 OK", "application/json; charset=utf-8", json);
            }
            else if (line == "GET / HTTP/1.1" || line == "GET /index.html HTTP/1.1" ||
                     line == "GET / HTTP/1.0" || line == "GET /index.html HTTP/1.0")
            {
                Respond(client, "200 OK", "text/html; charset=utf-8", html);
            }
            else
            {
                Respond(client, "404 Not Found", "text/plain; charset=utf-8", "Not found");
            }
            closesocket(client);
        }
    }
};

MonitoringServer::MonitoringServer() = default;

MonitoringServer::~MonitoringServer()
{
    Stop();
}

bool MonitoringServer::Start()
{
    if (m_Impl)
    {
        return true;
    }
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
    {
        return false;
    }
    auto server = std::make_unique<Impl>();
    server->listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    const BOOL exclusive = TRUE;
    if (server->listener != INVALID_SOCKET)
    {
        setsockopt(server->listener,
                   SOL_SOCKET,
                   SO_EXCLUSIVEADDRUSE,
                   reinterpret_cast<const char*>(&exclusive),
                   sizeof(exclusive));
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(Port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (server->listener == INVALID_SOCKET ||
        bind(server->listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(server->listener, 8) != 0)
    {
        std::cerr << "[Monitor] Cannot bind 127.0.0.1:" << Port << " error=" << WSAGetLastError()
                  << '\n';
        if (server->listener != INVALID_SOCKET)
        {
            closesocket(server->listener);
        }
        WSACleanup();
        return false;
    }
    try
    {
        server->html = LoadDashboard();
        server->worker = std::thread(
            [state = server.get()]
            {
                state->Serve();
            });
    }
    catch (...)
    {
        closesocket(server->listener);
        WSACleanup();
        return false;
    }
    m_Impl = std::move(server);
    std::cout << "[Monitor] Dashboard: http://127.0.0.1:" << Port << "/ | JSON: /api/state\n";
    return true;
}

void MonitoringServer::Publish(std::string json)
{
    if (m_Impl)
    {
        std::lock_guard<std::mutex> lock(m_Impl->mutex);
        m_Impl->snapshot = std::move(json);
    }
}

void MonitoringServer::Stop()
{
    if (!m_Impl)
    {
        return;
    }
    m_Impl->stop.store(true);
    if (m_Impl->worker.joinable())
    {
        m_Impl->worker.join();
    }
    closesocket(m_Impl->listener);
    m_Impl.reset();
    WSACleanup();
}
