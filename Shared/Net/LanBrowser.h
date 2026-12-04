//=============================================================================
// LanBrowser.h
// 同じネットワーク(LAN)にあるサーバーを自動で探す
//  サーバーは1秒ごとに「ここにいるよ」(Beacon) をブロードキャストしている。
//  それを DISCOVERY_PORT で受け取って一覧にする。
//  学校などのネットワークではブロードキャストが禁止されていることがあるので、
//  見つからない時はアドレスを手入力してもらう。
//=============================================================================
#pragma once
#include "Protocol.h"
#include "Socket.h"
#include <string>
#include <vector>

struct FoundServer
{
    NetAddress  address;
    std::string name;
    int         players    = 0;
    int         maxPlayers = MAX_PLAYERS;
    RoomPhase   phase      = RoomPhase::Lobby;
    uint32_t    lastSeen   = 0;
};

class LanBrowser
{
public:
    bool Start();   // 失敗しても、手入力で接続はできる
    void Stop();
    void Update();
    bool IsRunning() const { return socket_.IsOpen(); }
    const std::vector<FoundServer>& GetServers() const { return servers_; }

private:
    UdpSocket socket_;
    std::vector<FoundServer> servers_;
};
