//=============================================================================
// Socket.cpp
// ★OSごとの違いはこのファイルの中だけ
//
//  | Windows (Winsock)          | Linux                         |
//  |----------------------------|-------------------------------|
//  | WSAStartup() が必要         | 不要                          |
//  | SOCKET 型 / INVALID_SOCKET | int 型 / -1                   |
//  | closesocket()              | close()                       |
//  | ioctlsocket(FIONBIO)       | fcntl(O_NONBLOCK)             |
//  | WSAGetLastError()          | errno                         |
//=============================================================================
#include "Socket.h"
#include <cstdio>
#include <cstring>

#ifdef _WIN32
    #ifndef NOMINMAX
    #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #ifdef _MSC_VER
    #pragma comment(lib, "ws2_32.lib")
    #endif
    using NativeSocket = SOCKET;
    using SockLen      = int;
    static int  LastError()              { return WSAGetLastError(); }
    static bool IsWouldBlock(int e)      { return e == WSAEWOULDBLOCK; }
    // Windows の UDP は「相手のポートが閉じていた」通知で受信がエラーになることがある。無視してよい
    static bool IsIgnorableRecvError(int e) { return e == WSAECONNRESET || e == WSAEMSGSIZE; }
    static void CloseNative(NativeSocket s) { closesocket(s); }
    static bool SetNonBlocking(NativeSocket s)
    {
        u_long mode = 1;
        return ioctlsocket(s, FIONBIO, &mode) == 0;
    }
#else
    #include <arpa/inet.h>
    #include <cerrno>
    #include <fcntl.h>
    #include <ifaddrs.h>
    #include <net/if.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
    using NativeSocket = int;
    using SockLen      = socklen_t;
    static int  LastError()              { return errno; }
    static bool IsWouldBlock(int e)      { return e == EWOULDBLOCK || e == EAGAIN; }
    static bool IsIgnorableRecvError(int e) { return e == ECONNREFUSED || e == EINTR; }
    static void CloseNative(NativeSocket s) { close(s); }
    static bool SetNonBlocking(NativeSocket s)
    {
        const int flags = fcntl(s, F_GETFL, 0);
        return flags != -1 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
    }
#endif

namespace
{
    NativeSocket ToNative(intptr_t h) { return (NativeSocket)h; }

    sockaddr_in ToSockAddr(const NetAddress& a)
    {
        sockaddr_in sa;
        std::memset(&sa, 0, sizeof(sa));
        sa.sin_family      = AF_INET;
        sa.sin_port        = htons(a.port);
        sa.sin_addr.s_addr = htonl(a.ip);
        return sa;
    }

    NetAddress FromSockAddr(const sockaddr_in& sa)
    {
        NetAddress a;
        a.ip   = ntohl(sa.sin_addr.s_addr);
        a.port = ntohs(sa.sin_port);
        return a;
    }
}

//=============================================================================
// NetAddress
//=============================================================================
std::string NetAddress::IpString() const
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u",
                  (ip >> 24) & 0xFF, (ip >> 16) & 0xFF, (ip >> 8) & 0xFF, ip & 0xFF);
    return buf;
}

std::string NetAddress::ToString() const
{
    return IpString() + ":" + std::to_string(port);
}

NetAddress NetAddress::Loopback(uint16_t port)  { NetAddress a; a.ip = 0x7F000001; a.port = port; return a; }
NetAddress NetAddress::Broadcast(uint16_t port) { NetAddress a; a.ip = 0xFFFFFFFF; a.port = port; return a; }

bool NetAddress::Resolve(const std::string& text, uint16_t defaultPort, NetAddress& out)
{
    std::string host = text;
    uint16_t port = defaultPort;

    // "ホスト:ポート" の形ならポートを分ける
    const size_t colon = text.rfind(':');
    if (colon != std::string::npos)
    {
        host = text.substr(0, colon);
        const std::string portText = text.substr(colon + 1);
        if (portText.empty() || portText.size() > 5) return false;
        unsigned long p = 0;
        for (char c : portText)
        {
            if (c < '0' || c > '9') return false;
            p = p * 10 + (unsigned long)(c - '0');
        }
        if (p == 0 || p > 65535) return false;
        port = (uint16_t)p;
    }
    if (host.empty()) return false;

    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* result = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &result) != 0 || !result) return false;

    out = FromSockAddr(*(const sockaddr_in*)result->ai_addr);
    out.port = port;
    freeaddrinfo(result);
    return true;
}

//=============================================================================
bool NetStartup()
{
#ifdef _WIN32
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#else
    return true;
#endif
}

void NetShutdown()
{
#ifdef _WIN32
    WSACleanup();
#endif
}

//=============================================================================
// UdpSocket
//=============================================================================
bool UdpSocket::Open(uint16_t port, bool reuse)
{
    Close();
    NativeSocket s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (s == INVALID_SOCKET) return false;
#else
    if (s < 0) return false;
#endif

    if (reuse)
    {
        int on = 1;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&on, sizeof(on));
#ifdef SO_REUSEPORT
        setsockopt(s, SOL_SOCKET, SO_REUSEPORT, (const char*)&on, sizeof(on));
#endif
    }

    NetAddress any;
    any.port = port; // ip = 0 は「このPCのどのIPで届いても受け取る」
    sockaddr_in sa = ToSockAddr(any);
    if (bind(s, (const sockaddr*)&sa, sizeof(sa)) != 0 || !SetNonBlocking(s))
    {
        CloseNative(s);
        return false;
    }
    handle_ = (intptr_t)s;
    return true;
}

void UdpSocket::Close()
{
    if (handle_ != -1)
    {
        CloseNative(ToNative(handle_));
        handle_ = -1;
    }
}

void UdpSocket::EnableBroadcast()
{
    if (!IsOpen()) return;
    int on = 1;
    setsockopt(ToNative(handle_), SOL_SOCKET, SO_BROADCAST, (const char*)&on, sizeof(on));
}

bool UdpSocket::SendTo(const NetAddress& to, const void* data, int size)
{
    if (!IsOpen()) return false;
    sockaddr_in sa = ToSockAddr(to);
    const int n = (int)sendto(ToNative(handle_), (const char*)data, size, 0, (const sockaddr*)&sa, sizeof(sa));
    return n == size;
}

int UdpSocket::ReceiveFrom(NetAddress& from, void* buffer, int bufferSize)
{
    if (!IsOpen()) return 0;
    for (;;)
    {
        sockaddr_in sa;
        SockLen len = sizeof(sa);
        const int n = (int)recvfrom(ToNative(handle_), (char*)buffer, bufferSize, 0, (sockaddr*)&sa, &len);
        if (n >= 0)
        {
            from = FromSockAddr(sa);
            return n;
        }
        const int e = LastError();
        if (IsWouldBlock(e)) return 0;        // 何も届いていない
        if (IsIgnorableRecvError(e)) continue; // 無視して次を読む
        return 0;
    }
}

uint16_t UdpSocket::GetLocalPort() const
{
    if (!IsOpen()) return 0;
    sockaddr_in sa;
    SockLen len = sizeof(sa);
    if (getsockname(ToNative(handle_), (sockaddr*)&sa, &len) != 0) return 0;
    return ntohs(sa.sin_port);
}

//=============================================================================
std::string GetLocalHostName()
{
    char name[256] = {};
    if (gethostname(name, sizeof(name) - 1) != 0) return "UNKNOWN";
    return name;
}

std::vector<std::string> GetLocalAddresses()
{
    std::vector<std::string> result;
    auto add = [&](const sockaddr_in& sa)
    {
        const NetAddress a = FromSockAddr(sa);
        if ((a.ip >> 24) == 127) return; // 自分自身(ループバック)は除く
        const std::string s = a.IpString();
        for (const std::string& r : result) if (r == s) return;
        result.push_back(s);
    };

#ifdef _WIN32
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    addrinfo* info = nullptr;
    if (getaddrinfo(GetLocalHostName().c_str(), nullptr, &hints, &info) == 0)
    {
        for (addrinfo* p = info; p; p = p->ai_next) add(*(const sockaddr_in*)p->ai_addr);
        freeaddrinfo(info);
    }
#else
    // Linux では gethostname からは 127.0.1.1 しか取れないことが多いので、ネットワーク装置を直接調べる
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0)
    {
        for (ifaddrs* p = list; p; p = p->ifa_next)
        {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
            if (!(p->ifa_flags & IFF_UP)) continue;
            add(*(const sockaddr_in*)p->ifa_addr);
        }
        freeifaddrs(list);
    }
#endif
    return result;
}
