//=============================================================================
// main.cpp（サーバー）
// 画面を持たないコンソールプログラム。Linux でも Windows でも同じソースで動く。
//
//   使い方:  KnuckleLinkServer [--port 50000] [--name "MY SERVER"] [--no-beacon]
//   止め方:  Ctrl + C（Docker / systemd からの停止命令 SIGTERM にも対応）
//=============================================================================
#include "Log.h"
#include "Server.h"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
    #ifndef NOMINMAX
    #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <timeapi.h>
    #ifdef _MSC_VER
    #pragma comment(lib, "winmm.lib")
    #endif
#endif

namespace
{
    Server* g_server = nullptr;

    void OnSignal(int)
    {
        if (g_server) g_server->Stop(); // ループを抜けて、きれいに終了する
    }

    void PrintUsage()
    {
        std::printf("usage: KnuckleLinkServer [--port N] [--name NAME] [--no-beacon]\n"
                    "  --port N     UDP port to listen on (default %u)\n"
                    "  --name NAME  server name shown in the client's server list\n"
                    "  --no-beacon  do not announce the server on the LAN\n",
                    (unsigned)DEFAULT_PORT);
    }

    bool ParseArgs(int argc, char** argv, ServerConfig& config)
    {
        for (int i = 1; i < argc; ++i)
        {
            const std::string arg = argv[i];
            if (arg == "--port" && i + 1 < argc)
            {
                const long p = std::strtol(argv[++i], nullptr, 10);
                if (p <= 0 || p > 65535) { Log::Error("invalid port"); return false; }
                config.port = (uint16_t)p;
            }
            else if (arg == "--name" && i + 1 < argc)
            {
                config.name = Protocol::SanitizeName(argv[++i]);
            }
            else if (arg == "--no-beacon")
            {
                config.lanBeacon = false;
            }
            else
            {
                PrintUsage();
                return false;
            }
        }
        return true;
    }
}

int main(int argc, char** argv)
{
    ServerConfig config;
    config.name = Protocol::SanitizeName(GetLocalHostName());
    if (!ParseArgs(argc, argv, config)) return 1;

#ifdef _WIN32
    timeBeginPeriod(1); // Windows の Sleep を 1ms 単位で正確にする
#endif
    if (!NetStartup())
    {
        Log::Error("network startup failed");
        return 1;
    }

    Server server;
    g_server = &server;
    std::signal(SIGINT, OnSignal);  // Ctrl + C
    std::signal(SIGTERM, OnSignal); // docker stop / systemctl stop

    int result = 0;
    if (server.Start(config))
    {
        server.Run();
        server.Shutdown();
    }
    else
    {
        result = 1;
    }

    g_server = nullptr;
    NetShutdown();
#ifdef _WIN32
    timeEndPeriod(1);
#endif
    return result;
}
