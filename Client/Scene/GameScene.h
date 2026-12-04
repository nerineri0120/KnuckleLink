//=============================================================================
// GameScene.h
// 対戦（サーバー権威＋クライアント予測）
//
//  毎フレームの流れ
//   1. サーバーから新しい状態が届いていたら、予測を照合する（Predictor::OnServerState）
//   2. 自分の入力を登録してサーバーへ送る（ClientConnection::PushInput → main で SendTick）
//   3. 同じ入力で、手元の World を1フレーム先回りして進める（Predictor::LocalTick）
//   4. 予測した World を描画する
//  サーバーが試合を終えてロビーに戻ったら、リザルトへ移る。
//
//  デモ・デバッグ用キー
//   F1 当たり判定   F2 予測ON/OFF   F3 サーバーの本当の位置（枠）   F4 通信情報
//   F5 わざと遅延を足す(0/50/100/200/300ms)   F6 わざとパケットロス(0/5/10/20%)
//=============================================================================
#pragma once
#include "Scene.h"
#include "Sync/Predictor.h"
#include <string>
#include <vector>

class GameScene : public Scene
{
public:
    using Scene::Scene;
    void Init() override;
    void Update() override;
    void Draw() override;

private:
    uint8_t SampleLocalInput() const;
    void    HandleDebugKeys();
    void    GoToResult(const StateMsg& s);
    void    Disconnect(const std::string& reason);
    const World& DisplayWorld() const;

    void SpawnEffects();
    void UpdateEffects();
    void DrawHud();
    void DrawHpBar(int player, float x, float y);
    void DrawNetInfo();

    Predictor predictor_;
    int       mySlot_       = 0;
    uint16_t  matchCounter_ = 0;
    uint32_t  lastSerial_   = 0;

    // 切断
    bool        lost_ = false;
    int         lostTimer_ = 0;
    std::string lostReason_;

    // デバッグ表示
    bool showBoxes_   = false;
    bool prediction_  = true;
    bool showGhost_   = false;
    bool showNetInfo_ = true;

    // 演出（見た目だけ）
    struct Particle { float x, y, vx, vy, life, maxLife, size; Color color; };
    std::vector<Particle> particles_;
    uint8_t prevHit_[MAX_PLAYERS]   = {};
    uint8_t prevGuard_[MAX_PLAYERS] = {};
    bool    prevKO_[MAX_PLAYERS]    = {};
    float   shake_ = 0;
    float   shownHp_[MAX_PLAYERS] = {};
    int     timer_ = 0;
};
