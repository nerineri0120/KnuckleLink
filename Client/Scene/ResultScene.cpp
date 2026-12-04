//=============================================================================
// ResultScene.cpp
//=============================================================================
#include "ResultScene.h"
#include "SceneManager.h"
#include "SelectScene.h"
#include "TitleScene.h"
#include "Core/UI.h"
#include "Render/FighterRenderer.h"
#include <cmath>
#include <cstdlib>

void ResultScene::Init()
{
    winner_ = app_.ctx.winner;
    mySlot_ = app_.conn.GetSlot();
    app_.conn.lobby.ready = false;

    // 紙吹雪
    for (int i = 0; i < 160; ++i)
    {
        Confetti c;
        c.x  = (float)(std::rand() % SCREEN_WIDTH);
        c.y  = -(float)(std::rand() % 900);
        c.vx = (std::rand() % 100 - 50) / 50.0f;
        c.vy = 1.5f + (std::rand() % 100) / 40.0f;
        c.rot = (float)(std::rand() % 628) / 100.0f;
        c.color = (i % 5 == 4) ? Colors::White : Colors::Player[i % 4];
        confetti_.push_back(c);
    }
}

void ResultScene::Update()
{
    ++timer_;
    for (Confetti& c : confetti_)
    {
        c.x += c.vx + std::sin(c.rot) * 0.8f;
        c.y += c.vy;
        c.rot += 0.08f;
        if (c.y > SCREEN_HEIGHT) { c.y = -20; c.x = (float)(std::rand() % SCREEN_WIDTH); }
    }

    if (timer_ < INPUT_LOCK_FRAMES) return;

    const Input& in = app_.input;
    cursor_ = UI::UpdateCursor(in, cursor_, 2);
    if (!in.MenuDecide()) return;

    if (cursor_ == 0)
    {
        // 再戦：つながったままロビーへ（サーバーが切れていたら、サーバー探しから）
        const bool connected = app_.conn.IsConnected();
        if (!connected) app_.ctx.notice = app_.conn.GetError().empty() ? "CONNECTION LOST" : app_.conn.GetError();
        app_.scenes->Change(std::make_unique<SelectScene>(app_, connected));
    }
    else
    {
        // やめる：サーバーに知らせてタイトルへ
        app_.conn.Disconnect();
        app_.scenes->Change(std::make_unique<TitleScene>(app_));
    }
}

void ResultScene::Draw()
{
    Graphics& g = app_.gfx;
    const bool  draw     = (winner_ < 0 || winner_ >= MAX_PLAYERS);
    const Color winColor = draw ? Colors::Gray : Colors::Player[winner_];

    UI::DrawGradient(g, Color(0.05f, 0.04f, 0.10f), winColor.Scaled(0.45f));

    // スポットライト
    for (int i = 0; i < 6; ++i)
    {
        const float w = 120.0f + i * 50;
        g.DrawRect(640 - w * 0.5f, 0, w, 540, Color(1, 1, 0.9f, 0.035f));
    }

    // 表彰台
    g.DrawRect(380, 520, 520, 24, Color(0.85f, 0.7f, 0.3f));
    g.DrawRect(380, 544, 520, 176, Color(0.45f, 0.35f, 0.15f));

    if (!draw) FighterRenderer::DrawVictory(g, 640, 520, 1.8f, winColor, timer_);

    // 紙吹雪
    for (const Confetti& c : confetti_)
    {
        const float w = 4 + std::fabs(std::sin(c.rot)) * 8;
        g.DrawRect(c.x, c.y, w, 10, c.color);
    }

    // 勝者の表示
    std::string title = draw ? "DRAW GAME" : "PLAYER " + std::to_string(winner_ + 1) + " WINS!";
    g.DrawStringCentered(646, 46, title, 9, Color(0, 0, 0, 0.6f));
    g.DrawStringCentered(640, 40, title, 9, draw ? Colors::White : winColor.Lerp(Colors::White, 0.3f));
    if (!draw && !app_.ctx.winnerName.empty())
        g.DrawStringCentered(640, 120, app_.ctx.winnerName, 4, Colors::White);

    std::string sub;
    Color subColor = Colors::White;
    if (draw)                   { sub = "WHAT A FIGHT!"; }
    else if (winner_ == mySlot_) { sub = "YOU WIN!  CONGRATULATIONS!"; subColor = Colors::Yellow; }
    else                        { sub = "YOU LOSE...  NICE TRY!";     subColor = Color(0.75f, 0.75f, 0.85f); }
    g.DrawStringCentered(640, 168, sub, 3, subColor);

    if (timer_ >= INPUT_LOCK_FRAMES)
    {
        const bool connected = app_.conn.IsConnected();
        UI::DrawMenu(g, { connected ? "REMATCH" : "FIND SERVER", "QUIT TO TITLE" }, cursor_, 640, 566, 3, 44, timer_);
        if (!connected) g.DrawStringCentered(640, 652, "DISCONNECTED FROM SERVER", 2, Color(1.0f, 0.6f, 0.5f));
    }

    UI::DrawFooter(g, "W/S: SELECT     ENTER / SPACE: DECIDE");
}
