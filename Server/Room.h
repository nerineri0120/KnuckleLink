//=============================================================================
// Room.h
// 部屋（ロビー → 試合 → ロビー …）の進行と、試合中のゲーム計算
//
// ★ソケットを一切使わない作りにしている
//   通信は Server.cpp が担当し、このクラスは「届いた入力」と「送る状態」だけを扱う。
//   そのため、本物のネットワークがなくてもテスト（Tests/）から動かせる。
//
// 【入力キュー（ジッターバッファ）】
//   クライアントは毎フレーム入力を送るが、ネットワークの揺らぎで届く間隔はバラバラになる。
//   サーバーはプレイヤーごとに入力を溜めておき、1フレームに1つずつ取り出して使う。
//   ・溜まっていない時（入力切れ）… 最後の入力をそのまま使い、少し溜まるまで待つ
//   ・溜まりすぎた時             … 古い入力をまとめて捨てる（押した瞬間のボタンは残す）
//=============================================================================
#pragma once
#include "Game/World.h"
#include "Net/Protocol.h"
#include <cstdint>
#include <deque>
#include <functional>
#include <string>

class Room
{
public:
    static constexpr int JITTER_BUFFER = 2;  // 入力をいくつ溜めてから使い始めるか
    static constexpr int MAX_QUEUE     = 8;  // これより溜まったら古いものを捨てる

    // ログ出力先（サーバーでは画面に表示、テストでは無視）
    std::function<void(const std::string&)> onLog;

    int  AddPlayer(const std::string& name); // 入れた枠の番号。満員なら -1
    void RemovePlayer(int slot);
    void OnInput(int slot, const InputMsg& msg);
    void Tick();                              // 1/60秒ごとに呼ぶ

    void BuildState(int slot, StateMsg& out) const; // slot の人に送る状態を作る

    RoomPhase GetPhase() const        { return phase_; }
    int       GetPlayerCount() const;
    bool      IsConnected(int slot) const { return slot >= 0 && slot < MAX_PLAYERS && players_[slot].connected; }
    uint32_t  GetTick() const         { return tick_; }
    const World& GetWorld() const     { return world_; }
    uint16_t  GetMatchCounter() const { return matchCounter_; }

    // 統計（テスト・ログ用）
    int GetStarvedTicks(int slot) const   { return players_[slot].starvedTicks; }
    int GetDroppedInputs(int slot) const  { return players_[slot].droppedInputs; }

private:
    struct QueuedInput { uint32_t seq; uint8_t bits; };

    struct Player
    {
        bool        connected    = false;
        std::string name;
        bool        ready        = false;
        uint16_t    readyFor     = 0;
        uint8_t     desiredStage = 0;
        uint32_t    lastReceivedSeq = 0;
        uint32_t    ackSeq       = 0;
        uint32_t    echoTime     = 0;
        std::deque<QueuedInput> queue;
        bool        buffering    = true;
        uint8_t     lastBits     = 0;
        bool        participant  = false;
        int         starvedTicks  = 0;
        int         droppedInputs = 0;
    };

    void Log(const std::string& text) const { if (onLog) onLog(text); }
    int  GetLeader() const;
    void TickLobby();
    void TickMatch();
    void StartMatch();
    void EndMatch();
    uint8_t TakeInput(Player& p);

    Player    players_[MAX_PLAYERS];
    RoomPhase phase_        = RoomPhase::Lobby;
    World     world_;
    uint32_t  tick_         = 0;
    uint16_t  matchCounter_ = 0;
    int       stageId_      = 0;
    int       lastWinner_   = -2;
};
