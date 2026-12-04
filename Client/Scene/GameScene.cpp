//=============================================================================
// GameScene.cpp
//=============================================================================
#include "GameScene.h"
#include "SceneManager.h"
#include "TitleScene.h"
#include "ResultScene.h"
#include "Core/UI.h"
#include "Game/InputBits.h"
#include "Render/FighterRenderer.h"
#include "Render/StageRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace FP;

namespace
{
    const int kLagSteps[]  = { 0, 50, 100, 200, 300 }; // F5
    const int kLossSteps[] = { 0, 5, 10, 20 };         // F6
}

//-----------------------------------------------------------------------------
void GameScene::Init()
{
    const StateMsg& s = app_.conn.GetLatest();
    mySlot_       = s.yourSlot;
    matchCounter_ = s.matchCounter;
    lastSerial_   = app_.conn.GetStateSerial();
    predictor_.Start(s.world, mySlot_);
    app_.conn.lobby.ready = false;

    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Fighter& f = s.world.GetFighter(i);
        prevHit_[i]   = f.hitCount;
        prevGuard_[i] = f.guardCount;
        prevKO_[i]    = f.state == FighterState::KO;
        shownHp_[i]   = (float)f.hp;
    }
}

const World& GameScene::DisplayWorld() const
{
    return prediction_ ? predictor_.GetPredicted() : predictor_.GetAuthoritative();
}

//-----------------------------------------------------------------------------
void GameScene::Update()
{
    ++timer_;
    UpdateEffects();
    HandleDebugKeys();

    // 切断された：少し待ってタイトルへ
    if (lost_)
    {
        if (++lostTimer_ > 180)
        {
            app_.ctx.notice = lostReason_;
            app_.scenes->Change(std::make_unique<TitleScene>(app_));
        }
        return;
    }

    ClientConnection& conn = app_.conn;
    if (!conn.IsConnected())
    {
        Disconnect(conn.GetError().empty() ? "CONNECTION LOST" : conn.GetError());
        return;
    }

    // サーバーが試合を終えた → リザルトへ
    const StateMsg& s = conn.GetLatest();
    if (s.phase == RoomPhase::Lobby || s.matchCounter != matchCounter_)
    {
        GoToResult(s);
        return;
    }

    // 1. 新しいサーバーの状態が届いていたら照合
    if (conn.GetStateSerial() != lastSerial_ && s.hasWorld)
    {
        uint8_t lastBits[MAX_PLAYERS];
        for (int i = 0; i < MAX_PLAYERS; ++i) lastBits[i] = s.slots[i].lastBits;
        predictor_.OnServerState(s.world, s.ackSeq, lastBits);
        lastSerial_ = conn.GetStateSerial();
    }

    // 2〜3. 自分の入力を登録（送信は main のループで SendTick）して、先回りして計算
    const uint8_t bits = SampleLocalInput();
    const uint32_t seq = conn.PushInput(bits);
    predictor_.LocalTick(seq, bits);
    predictor_.UpdateSmoothing();

    SpawnEffects();
}

uint8_t GameScene::SampleLocalInput() const
{
    const Input& in = app_.input;
    uint8_t bits = 0;
    if (in.IsDown(Key::A))          bits |= BTN_LEFT;
    if (in.IsDown(Key::D))          bits |= BTN_RIGHT;
    if (in.IsDown(Key::Space))      bits |= BTN_JUMP;
    if (in.IsDown(Key::Ctrl))       bits |= BTN_CROUCH;
    if (in.IsDown(Key::Shift))      bits |= BTN_GUARD;
    if (in.IsDown(Key::MouseLeft))  bits |= BTN_LPUNCH;
    if (in.IsDown(Key::MouseRight)) bits |= BTN_RPUNCH;
    return bits;
}

void GameScene::HandleDebugKeys()
{
    const Input& in = app_.input;
    if (in.IsPressed(Key::F1)) showBoxes_   = !showBoxes_;
    if (in.IsPressed(Key::F2)) prediction_  = !prediction_;
    if (in.IsPressed(Key::F3)) showGhost_   = !showGhost_;
    if (in.IsPressed(Key::F4)) showNetInfo_ = !showNetInfo_;

    ClientConnection& conn = app_.conn;
    if (in.IsPressed(Key::F5))
    {
        int next = 0;
        for (int i = 0; i < 5; ++i) if (kLagSteps[i] == conn.GetSimulatedLag()) next = (i + 1) % 5;
        conn.SetSimulatedLag(kLagSteps[next]);
    }
    if (in.IsPressed(Key::F6))
    {
        int next = 0;
        for (int i = 0; i < 4; ++i) if (kLossSteps[i] == conn.GetSimulatedLoss()) next = (i + 1) % 4;
        conn.SetSimulatedLoss(kLossSteps[next]);
    }
}

void GameScene::GoToResult(const StateMsg& s)
{
    GameContext& ctx = app_.ctx;
    ctx.winner = s.lastWinner;
    ctx.winnerName.clear();
    if (s.lastWinner >= 0 && s.lastWinner < MAX_PLAYERS)
        ctx.winnerName = s.slots[s.lastWinner].connected ? s.slots[s.lastWinner].name : "";
    app_.scenes->Change(std::make_unique<ResultScene>(app_));
}

void GameScene::Disconnect(const std::string& reason)
{
    lost_       = true;
    lostTimer_  = 0;
    lostReason_ = reason;
    app_.conn.Disconnect();
}

//-----------------------------------------------------------------------------
// 演出：殴られた回数などが増えたらエフェクトを出す（見た目だけなので乱数を使ってよい）
//-----------------------------------------------------------------------------
void GameScene::SpawnEffects()
{
    const World& w = DisplayWorld();
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Fighter& f = w.GetFighter(i);
        if (!f.active) continue;

        const bool hit   = (uint8_t)(f.hitCount - prevHit_[i]) > 0 && (uint8_t)(f.hitCount - prevHit_[i]) < 128;
        const bool guard = (uint8_t)(f.guardCount - prevGuard_[i]) > 0 && (uint8_t)(f.guardCount - prevGuard_[i]) < 128;
        const bool ko    = (f.state == FighterState::KO) && !prevKO_[i];
        prevHit_[i]   = f.hitCount;
        prevGuard_[i] = f.guardCount;
        prevKO_[i]    = (f.state == FighterState::KO);
        if (!hit && !guard && !ko) continue;

        const float ex = (float)f.x / FIX - f.facing * 6.0f;
        const float ey = (float)f.y / FIX - (f.IsCrouchingPose() ? 60.0f : 110.0f);
        int   count = 14;
        float power = 7;
        Color c1 = Colors::Yellow, c2 = Colors::White;
        if (ko)         { count = 60; power = 12; c2 = Color(1.0f, 0.5f, 0.2f); shake_ = 18; }
        else if (hit)   { shake_ = std::max(shake_, 6.0f); }
        else            { count = 8; power = 4; c1 = Color(0.5f, 0.85f, 1.0f); shake_ = std::max(shake_, 2.0f); }

        for (int k = 0; k < count; ++k)
        {
            const float angle = (std::rand() % 628) / 100.0f;
            const float speed = power * (0.3f + (std::rand() % 100) / 100.0f);
            Particle p;
            p.x = ex; p.y = ey;
            p.vx = std::cos(angle) * speed;
            p.vy = std::sin(angle) * speed;
            p.maxLife = p.life = 14.0f + std::rand() % 14;
            p.size  = 4.0f + std::rand() % 6;
            p.color = (k % 2 == 0) ? c1 : c2;
            particles_.push_back(p);
        }
    }
}

void GameScene::UpdateEffects()
{
    for (Particle& p : particles_)
    {
        p.x += p.vx;
        p.y += p.vy;
        p.vx *= 0.9f;
        p.vy = p.vy * 0.9f + 0.15f;
        p.life -= 1;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
                                    [](const Particle& p) { return p.life <= 0; }),
                     particles_.end());
    shake_ *= 0.85f;
    if (shake_ < 0.3f) shake_ = 0;

    // HPバーの赤い部分がゆっくり減る
    const World& w = DisplayWorld();
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const float hp = (float)w.GetFighter(i).hp;
        if (shownHp_[i] > hp) shownHp_[i] = std::max(hp, shownHp_[i] - 0.6f);
        else shownHp_[i] = hp;
    }
}

//=============================================================================
// 描画
//=============================================================================
void GameScene::Draw()
{
    Graphics& g = app_.gfx;
    const World& w = DisplayWorld();
    const int frame = w.GetFrame();

    g.SetOffset(std::sin(timer_ * 2.3f) * shake_, std::cos(timer_ * 3.1f) * shake_);

    StageRenderer::DrawBackground(g, w.GetStageId(), w.GetStage(), frame);

    // 攻撃していない人 → 攻撃している人 の順に描く（パンチが手前に見えるように）
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Fighter& f = w.GetFighter(i);
            if ((f.state == FighterState::Attack) != (pass == 1)) continue;
            const float ox = prediction_ ? predictor_.GetVisualOffsetX(i) : 0;
            const float oy = prediction_ ? predictor_.GetVisualOffsetY(i) : 0;
            FighterRenderer::Draw(g, f, Colors::Player[i], 1.0f, ox, oy);
        }
    }

    // サーバーの本当の位置（F3）
    if (showGhost_)
    {
        const World& server = predictor_.GetAuthoritative();
        for (int i = 0; i < MAX_PLAYERS; ++i) FighterRenderer::DrawGhost(g, server.GetFighter(i), Colors::Player[i]);
    }

    // 自分のキャラの上に「YOU」
    const Fighter& me = w.GetFighter(mySlot_);
    if (me.IsAlive())
    {
        const float mx = (float)me.x / FIX + (prediction_ ? predictor_.GetVisualOffsetX(mySlot_) : 0);
        const float my = (float)me.y / FIX - (me.IsCrouchingPose() ? CROUCH_HEIGHT : STAND_HEIGHT) - 40;
        const float bounce = ((timer_ / 15) % 2) ? 3.0f : 0.0f;
        g.DrawStringCentered(mx, my - bounce, "YOU", 2, Colors::Yellow);
        g.DrawRect(mx - 6, my + 16 - bounce, 12, 4, Colors::Yellow);
        g.DrawRect(mx - 3, my + 20 - bounce, 6, 4, Colors::Yellow);
    }

    for (const Particle& p : particles_)
    {
        const float a = p.life / p.maxLife;
        const float sz = p.size * (0.5f + a * 0.5f);
        g.DrawRect(p.x - sz * 0.5f, p.y - sz * 0.5f, sz, sz, p.color.WithAlpha(a));
    }

    if (showBoxes_)
        for (int i = 0; i < MAX_PLAYERS; ++i) FighterRenderer::DrawDebugBoxes(g, w.GetFighter(i));

    StageRenderer::DrawForeground(g, w.GetStageId(), w.GetStage(), frame);
    g.SetOffset(0, 0);

    DrawHud();
}

void GameScene::DrawHpBar(int player, float x, float y)
{
    Graphics& g = app_.gfx;
    const World& w = DisplayWorld();
    const Fighter& f = w.GetFighter(player);
    const float bw = 270, bh = 22;

    g.DrawRect(x - 3, y - 3, bw + 6, bh + 6, Color(0, 0, 0, 0.7f));
    g.DrawRect(x, y, bw, bh, Color(0.2f, 0.05f, 0.08f));
    const float ratio  = f.hp / (float)MAX_HP;
    const float shownR = shownHp_[player] / (float)MAX_HP;
    g.DrawRect(x, y, bw * shownR, bh, Color(0.9f, 0.15f, 0.15f));
    g.DrawRect(x, y, bw * ratio, bh, ratio > 0.3f ? Color(1.0f, 0.85f, 0.2f) : Color(1.0f, 0.35f, 0.2f));
    g.DrawRect(x, y, bw, 5, Color(1, 1, 1, 0.25f));

    const StateMsg& s = app_.conn.GetLatest();
    std::string label = "P" + std::to_string(player + 1) + " " + s.slots[player].name;
    if (player == mySlot_) label += " (YOU)";
    if (f.state == FighterState::KO) label += "  K.O.";
    g.DrawString(x, y + bh + 8, label, 2, Colors::Player[player]);
}

void GameScene::DrawHud()
{
    Graphics& g = app_.gfx;
    const World& w = DisplayWorld();

    for (int i = 0; i < MAX_PLAYERS; ++i)
        if (w.GetFighter(i).active) DrawHpBar(i, 30.0f + i * 310.0f, 24);

    const int frame = w.GetFrame();
    if (frame < 50)
    {
        g.DrawStringCentered(644, 284, "READY?", 9, Color(0, 0, 0, 0.5f));
        g.DrawStringCentered(640, 280, "READY?", 9, Colors::White);
    }
    else if (frame < INTRO_FRAMES + 25)
    {
        g.DrawStringCentered(646, 276, "FIGHT!", 12, Color(0, 0, 0, 0.5f));
        g.DrawStringCentered(640, 270, "FIGHT!", 12, Colors::Yellow);
    }

    if (w.IsKO())
    {
        const std::string text = (w.GetWinner() < 0) ? "DOUBLE K.O." : "K.O.!";
        const float scale = 14.0f + ((timer_ / 6) % 2);
        g.DrawStringCentered(648, 258, text, scale, Color(0, 0, 0, 0.6f));
        g.DrawStringCentered(640, 250, text, scale, Colors::Red);
    }
    else if (!w.GetFighter(mySlot_).IsAlive() && w.GetFighter(mySlot_).active)
    {
        g.DrawStringCentered(640, 120, "YOU ARE OUT!  WATCH THE REST OF THE FIGHT", 2, Color(1.0f, 0.7f, 0.6f));
    }

    if (showNetInfo_) DrawNetInfo();
    g.DrawString(12, 700, "F1 HITBOX  F2 PREDICT  F3 SERVER GHOST  F4 NET INFO  F5 +LAG  F6 +LOSS", 1.5f, Color(1, 1, 1, 0.5f));

    if (lost_)
    {
        g.DrawRect(0, 0, 1280, 720, Color(0, 0, 0, 0.7f));
        g.DrawStringCentered(640, 300, lostReason_, 4, Colors::Yellow);
        g.DrawStringCentered(640, 370, "RETURNING TO TITLE...", 2, Colors::White);
    }
}

void GameScene::DrawNetInfo()
{
    Graphics& g = app_.gfx;
    const ClientConnection& conn = app_.conn;
    const StateMsg& s = conn.GetLatest();

    const float x = 960, y = 560;
    g.DrawRect(x - 10, y - 10, 320, 132, Color(0, 0, 0, 0.55f));
    const Color label(0.7f, 0.8f, 0.9f);
    g.DrawString(x, y,       "PING " + std::to_string(conn.GetRttMs()) + "MS   LOSS " + std::to_string(conn.GetLossPercent()) + "%", 2, label);
    g.DrawString(x, y + 20,  "PREDICTED FRAMES " + std::to_string(predictor_.GetPendingCount()), 2, label);
    g.DrawString(x, y + 40,  "SERVER QUEUE " + std::to_string(s.queueLength), 2, label);
    g.DrawString(x, y + 60,  "CORRECTIONS " + std::to_string(predictor_.GetCorrectionCount()), 2, label);
    g.DrawString(x, y + 80,  std::string("PREDICTION ") + (prediction_ ? "ON" : "OFF"), 2, prediction_ ? Colors::Green : Colors::Red);
    if (conn.GetSimulatedLag() > 0 || conn.GetSimulatedLoss() > 0)
        g.DrawString(x, y + 100, "SIM +" + std::to_string(conn.GetSimulatedLag()) + "MS " + std::to_string(conn.GetSimulatedLoss()) + "%", 2, Colors::Yellow);
}
