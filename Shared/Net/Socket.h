//=============================================================================
// Socket.h
// UDP ソケット（Windows の Winsock と Linux の BSDソケットの違いをここで吸収する）
//
//  このヘッダーには Windows や Linux 専用のヘッダーを入れない。
//  （入れると、使う側のファイルまで OS に依存してしまうため）
//  OSごとの違いは Socket.cpp の #ifdef _WIN32 の中だけに閉じ込めている。
//=============================================================================
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// 通信相手の住所（IPアドレス＋ポート番号。どちらも普通の数値の並び＝ホストバイトオーダー）
struct NetAddress
{
    uint32_t ip   = 0;
    uint16_t port = 0;

    bool operator==(const NetAddress& o) const { return ip == o.ip && port == o.port; }
    bool operator!=(const NetAddress& o) const { return !(*this == o); }
    bool IsValid() const { return ip != 0 && port != 0; }

    std::string ToString() const;      // "192.168.0.10:50000"
    std::string IpString() const;      // "192.168.0.10"

    static NetAddress Loopback(uint16_t port);   // 127.0.0.1（自分のPC）
    static NetAddress Broadcast(uint16_t port);  // 255.255.255.255（同じネットワーク全員）

    // "192.168.0.10" / "example.com:50000" などを住所に変換する（名前解決もする）
    static bool Resolve(const std::string& text, uint16_t defaultPort, NetAddress& out);
};

// 起動時・終了時に1回ずつ呼ぶ（Windows では WSAStartup / WSACleanup。Linux では何もしない）
bool NetStartup();
void NetShutdown();

class UdpSocket
{
public:
    UdpSocket() = default;
    ~UdpSocket() { Close(); }
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // port = 0 なら空いている番号を自動で使う。reuse = 同じポートを複数のプログラムで使えるようにする
    bool Open(uint16_t port = 0, bool reuse = false);
    void Close();
    bool IsOpen() const { return handle_ != -1; }

    void EnableBroadcast();

    bool SendTo(const NetAddress& to, const void* data, int size);

    // 受信：届いていればバイト数、何も届いていなければ 0（待たずにすぐ返る）
    int  ReceiveFrom(NetAddress& from, void* buffer, int bufferSize);

    uint16_t GetLocalPort() const;

private:
    intptr_t handle_ = -1; // Windows の SOCKET / Linux の int をまとめて扱う
};

// このPCの名前とIPアドレス一覧（相手に伝える用）
std::string              GetLocalHostName();
std::vector<std::string> GetLocalAddresses();
