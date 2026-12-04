//=============================================================================
// ClientConnection.h
// クライアント側の通信（サーバーとの接続・入力の送信・状態の受信）
//
//  Connect("192.168.0.10")  → Connecting → Accept が届いたら Connected
//  毎フレーム：
//    Update()    … 届いたパケットを読む（最新の状態を GetLatest() で見られる）
//    PushInput() … 試合中、このフレームの入力を登録する
//    SendTick()  … 「まだサーバーに確認されていない入力」とロビーの状態をまとめて送る
//
//  F5 / F6 用に、遅延とパケットロスをわざと起こす機能（LagSimulator）を内蔵している。
//=============================================================================
#pragma once
#include "LagSimulator.h"
#include "Protocol.h"
#include "Socket.h"
#include <cstdint>
#include <deque>
#include <string>

enum class ConnState { Idle, Connecting, Connected, Error };

// ロビーでの自分の状態（毎フレームの入力パケットに入れて送る）
struct LobbyRequest
{
    bool     ready        = false;
    uint16_t readyFor     = 0;
    uint8_t  desiredStage = 0;
};

class ClientConnection
{
public:
    bool Connect(const std::string& address, const std::string& playerName);
    void Disconnect();   // サーバーに切断を知らせて閉じる
    void Update();
    void SendTick();

    // 試合中の入力を登録して、その通し番号を返す
    uint32_t PushInput(uint8_t bits);

    ConnState          GetState() const      { return state_; }
    bool               IsConnected() const   { return state_ == ConnState::Connected; }
    const std::string& GetError() const      { return error_; }
    const std::string& GetServerText() const { return serverText_; }
    int                GetSlot() const       { return slot_; }

    bool            HasState() const       { return hasState_; }
    const StateMsg& GetLatest() const      { return latest_; }
    uint32_t        GetStateSerial() const { return stateSerial_; } // 新しい状態が届くたびに増える

    // 通信の様子（デバッグ表示用）
    int GetRttMs() const       { return rttMs_; }
    int GetLossPercent() const { return lossPercent_; }

    // わざと回線を悪くする（往復の遅延 ms / パケットロス %）
    void SetSimulatedLag(int rttMs);
    void SetSimulatedLoss(int percent);
    int  GetSimulatedLag() const  { return simLagMs_; }
    int  GetSimulatedLoss() const { return simLossPercent_; }

    LobbyRequest lobby;

private:
    struct SentInput { uint32_t seq; uint8_t bits; };

    void Send(const ByteWriter& w);
    void SendConnect();
    void HandlePacket(const uint8_t* data, int size, uint32_t now);
    void OnState(const StateMsg& s, uint32_t now);
    void Fail(const std::string& message);

    UdpSocket    socket_;
    NetAddress   server_;
    ConnState    state_ = ConnState::Idle;
    std::string  error_;
    std::string  serverText_;
    std::string  name_;
    int          slot_ = -1;

    uint32_t connectStart_    = 0;
    uint32_t lastConnectSend_ = 0;
    uint32_t lastHeard_       = 0;

    StateMsg latest_;
    bool     hasState_       = false;
    uint32_t stateSerial_    = 0;
    uint32_t lastServerTick_ = 0;

    std::deque<SentInput> unacked_;   // サーバーにまだ使われていない入力
    uint32_t nextSeq_ = 1;

    int rttMs_       = 0;
    int lossPercent_ = 0;
    int lossExpected_ = 0, lossReceived_ = 0;

    LagSimulator outSim_, inSim_;
    int simLagMs_ = 0, simLossPercent_ = 0;
};
