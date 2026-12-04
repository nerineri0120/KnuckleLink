//=============================================================================
// TitleScene.cpp
//=============================================================================
#include "TitleScene.h"
#include "SceneManager.h"
#include "SelectScene.h"
#include "Core/UI.h"
#include "Render/FighterRenderer.h"

void TitleScene::Init()
{
    // 前のシーンからのお知らせ（切断されました 等）
    notice_ = app_.ctx.notice;
    app_.ctx.notice.clear();
    noticeTimer_ = notice_.empty() ? 0 : 60 * 5;

    // タイトルに戻ってきたら通信は必ず切っておく
    app_.conn.Disconnect();
    app_.lan.Stop();

    demo_[0].Init(0, 560, 640, 1);
    demo_[1].Init(1, 720, 640, -1);
}

void TitleScene::Update()
{
    ++timer_;
    if (noticeTimer_ > 0) --noticeTimer_;
    UpdateDemo();

    const Input& in = app_.input;
    cursor_ = UI::UpdateCursor(in, cursor_, 2);
    if (in.MenuDecide())
    {
        if (cursor_ == 0) app_.scenes->Change(std::make_unique<SelectScene>(app_));
        else              app_.quitRequested = true;
    }
}

// 背景デモ：交互にパンチ（見た目だけなので Fighter の値を直接いじる）
void TitleScene::UpdateDemo()
{
    for (int i = 0; i < 2; ++i)
    {
        Fighter& f = demo_[i];
        ++f.stateTimer;
        if (f.flashTimer > 0) --f.flashTimer;

        if (f.state == FighterState::Attack)
        {
            const AttackData& a = f.CurrentAttack();
            if (f.stateTimer == a.startup) demo_[1 - i].flashTimer = 8;
            if (f.stateTimer >= a.startup + a.active + a.recovery) { f.state = FighterState::Idle; f.stateTimer = 0; }
        }
    }

    const int cycle = timer_ % 160;
    if (cycle == 40 || cycle == 120)
    {
        Fighter& f = demo_[cycle == 40 ? 0 : 1];
        f.state         = FighterState::Attack;
        f.stateTimer    = 0;
        f.attackPosture = Posture::Stand;
        f.attackHand    = ((timer_ / 160) % 2 == 0) ? Hand::Left : Hand::Right;
    }
}

void TitleScene::Draw()
{
    Graphics& g = app_.gfx;
    UI::DrawGradient(g, Color(0.07f, 0.05f, 0.16f), Color(0.55f, 0.22f, 0.30f));

    // 床
    g.DrawRect(0, 640, 1280, 80, Color(0.10f, 0.07f, 0.14f));
    g.DrawRect(0, 640, 1280, 4, Color(0.8f, 0.5f, 0.5f));

    FighterRenderer::Draw(g, demo_[0], Colors::Player[0], 1.2f);
    FighterRenderer::Draw(g, demo_[1], Colors::Player[1], 1.2f);

    // タイトルロゴ
    const float logoY = 110 + ((timer_ / 30) % 2 == 0 ? 0.0f : 3.0f);
    g.DrawStringCentered(646, logoY + 8, "KNUCKLE LINK", 12, Color(0, 0, 0, 0.5f));
    g.DrawStringCentered(640, logoY, "KNUCKLE LINK", 12, Colors::Yellow);
    g.DrawStringCentered(640, logoY + 106, "4 PLAYER ONLINE FIST FIGHT", 3, Color(1, 0.85f, 0.8f));

    // メニュー
    UI::DrawMenu(g, { "START", "EXIT" }, cursor_, 640, 330, 5, 64, timer_);

    if (noticeTimer_ > 0) UI::DrawNotice(g, 470, notice_, Color(0, 0, 0, 0.6f));

    UI::DrawFooter(g, "W/S: SELECT     ENTER / SPACE: DECIDE");
}
