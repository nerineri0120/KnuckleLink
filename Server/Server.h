//=============================================================================
// Server.h
// 専用サーバー本体：UDP で受け取ったパケットを Room に渡し、Room の状態を全員に送る
//
//  毎フレーム（1/60秒）の流れ
//   1. 届いたパケットをすべて読む（接続 / 入力 / 切断）
//   2. しばらく何も届かないクライアントを切断する
//   3. Room を1フレーム進める（ゲームの計算）
//   4. 全員に状態を送る
//   5. 1秒ごとに LAN へ「ここにサーバーがあるよ」を知らせる
//=============================================================================
#pragma once
#include "Net/Socket.h"
#include "Room.h"
#include <atomic>
#include <cstdint>
#include <string>

class ByteWriter;

struct ServerConfig
{
    uint16_t    port = DEFAULT_PORT;
    std::string name = "KNUCKLE SERVER";
    bool        lanBeacon = true;
};

class Server
{
public:
    bool Start(const ServerConfig& config);
    void Run();       // Stop() されるまで戻らない
    void Stop()       { running_ = false; } // 別スレッドやシグナルから呼んでよい
    void Shutdown();  // 全員に切断を知らせて終了

private:
    struct Client
    {
        bool       active   = false;
        NetAddress address;
        uint32_t   lastHeard = 0;
    };

    void ReceivePackets(uint32_t now);
    void HandlePacket(const NetAddress& from, const uint8_t* data, int size, uint32_t now);
    void CheckTimeouts(uint32_t now);
    void SendStates();
    void SendBeacon(uint32_t now);
    void Send(const NetAddress& to, const ByteWriter& w);
    int  FindClient(const NetAddress& addr) const;
    void DropClient(int slot, const char* reason);

    ServerConfig config_;
    UdpSocket    socket_;
    UdpSocket    beaconSocket_;
    Room         room_;
    Client       clients_[MAX_PLAYERS];
    std::atomic<bool> running_{ false };
    uint32_t     lastBeacon_ = 0;
    uint64_t     bytesSent_  = 0;
    uint64_t     bytesRecv_  = 0;
};
