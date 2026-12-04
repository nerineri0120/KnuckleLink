//=============================================================================
// World.h
// 1試合分のゲームの状態（最大4人＋ステージ）
//
//  サーバー     : World を1つ持ち、全員の入力で Step() して「正しい状態」を決める
//  クライアント : サーバーから届いた World を元に、自分の入力で先回りして Step() する（予測）
//
//  World はコピーでき、バイト列にも変換できる（Serialize / Deserialize）。
//  これがサーバーからクライアントへ送る「スナップショット」の中身になる。
//=============================================================================
#pragma once
#include "Fighter.h"
#include "Stage/Stage.h"
#include <cstdint>
#include <memory>

class ByteWriter;
class ByteReader;

class World
{
public:
    World();
    World(const World& other);
    World& operator=(const World& other);

    // participants[i] が true のプレイヤーだけ参加して試合開始
    void Init(int stageId, const bool participants[MAX_PLAYERS]);

    // 1フレーム進める（inputs[i] = プレイヤー i の入力）
    void Step(const uint8_t inputs[MAX_PLAYERS]);

    // 試合中に切断したプレイヤーを取り除く
    void RemoveFighter(int index);

    bool IsFinished() const { return finished_; }
    int  GetWinner() const  { return winner_; }   // 0〜3 / -1 = 引き分け
    int  GetFrame() const   { return frame_; }
    bool IsKO() const       { return koTimer_ > 0; }
    bool InIntro() const    { return frame_ <= FP::INTRO_FRAMES; }
    int  CountAlive() const;

    int            GetStageId() const      { return stageId_; }
    const Stage&   GetStage() const        { return *stage_; }
    const Fighter& GetFighter(int i) const { return fighters_[i]; }

    // 通信用
    void Serialize(ByteWriter& w) const;
    bool Deserialize(ByteReader& r);

    // 状態のハッシュ（テストや一致確認用。Serialize したバイト列から計算する）
    uint32_t Hash() const;

private:
    void PushApart();
    void ResolveHits();
    bool CheckHit(int attacker, int defender) const;
    void CheckWinner();
    void SetStage(int stageId);

    int  stageId_  = 0;
    std::unique_ptr<Stage> stage_;
    Fighter fighters_[MAX_PLAYERS];
    int  frame_    = 0;
    int  koTimer_  = 0;
    int  winner_   = -1;
    bool finished_ = false;
};
