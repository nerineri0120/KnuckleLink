//=============================================================================
// GameplayTests.cpp
// ゲームのルール（殴る・吹っ飛ぶ・ガード・しゃがみ・向き・勝敗）のテスト
//=============================================================================
#include "TestFramework.h"
#include "Game/InputBits.h"
#include "Game/World.h"

using namespace FP;

namespace
{
    void InitWorld(World& w, int players)
    {
        bool parts[MAX_PLAYERS] = {};
        for (int i = 0; i < players; ++i) parts[i] = true;
        w.Init(0, parts);
    }

    void Step(World& w, uint8_t p0, uint8_t p1 = 0, uint8_t p2 = 0, uint8_t p3 = 0)
    {
        const uint8_t in[MAX_PLAYERS] = { p0, p1, p2, p3 };
        w.Step(in);
    }

    void SkipIntro(World& w)
    {
        while (w.InIntro()) Step(w, 0);
    }

    // P1 を P2 の近くまで歩かせる
    void WalkP1ToP2(World& w, uint8_t p2Input = 0)
    {
        for (int i = 0; i < 600 && w.GetFighter(1).x - w.GetFighter(0).x > 100 * FIX; ++i)
            Step(w, BTN_RIGHT, p2Input);
    }
}

TEST(Gameplay_JabDamagesAndKnocksBack)
{
    World w;
    InitWorld(w, 2);
    SkipIntro(w);
    WalkP1ToP2(w);

    const int hpBefore = w.GetFighter(1).hp;
    const int xBefore  = w.GetFighter(1).x;
    bool pushedAway = false;
    for (int i = 0; i < 30; ++i)
    {
        Step(w, i == 0 ? BTN_LPUNCH : 0);
        if (w.GetFighter(1).x > xBefore) pushedAway = true;
    }
    CHECK(w.GetFighter(1).hp < hpBefore);
    CHECK(pushedAway); // 殴られた方は、殴った方と反対へ吹っ飛ぶ
    CHECK_EQ(w.GetFighter(1).hitCount, 1);
}

TEST(Gameplay_KnockoutEndsMatch)
{
    World w;
    InitWorld(w, 2);
    SkipIntro(w);
    int frames = 0;
    while (!w.IsFinished() && frames < 10000)
    {
        const bool far = w.GetFighter(1).x - w.GetFighter(0).x > 100 * FIX;
        Step(w, far ? BTN_RIGHT : ((frames % 20) < 2 ? BTN_LPUNCH : 0));
        ++frames;
    }
    CHECK(w.IsFinished());
    CHECK_EQ(w.GetWinner(), 0);
    CHECK(w.GetFighter(1).state == FighterState::KO);
}

TEST(Gameplay_GuardBlocksDamage)
{
    World w;
    InitWorld(w, 2);
    SkipIntro(w);
    WalkP1ToP2(w, BTN_GUARD);
    for (int i = 0; i < 200; ++i) Step(w, (i % 25 == 0) ? BTN_RPUNCH : 0, BTN_GUARD);
    CHECK_EQ(w.GetFighter(1).hp, MAX_HP);
    CHECK(w.GetFighter(1).guardCount > 0);
}

TEST(Gameplay_CrouchDodgesStandingPunch)
{
    World w;
    InitWorld(w, 2);
    SkipIntro(w);
    WalkP1ToP2(w);
    for (int i = 0; i < 40; ++i) Step(w, i == 0 ? BTN_LPUNCH : 0, BTN_CROUCH);
    CHECK_EQ(w.GetFighter(1).hp, MAX_HP); // 立ちパンチはしゃがみに当たらない
    for (int i = 0; i < 40; ++i) Step(w, i == 0 ? (BTN_LPUNCH | BTN_CROUCH) : BTN_CROUCH, BTN_CROUCH);
    CHECK(w.GetFighter(1).hp < MAX_HP);   // しゃがみパンチは当たる
}

TEST(Gameplay_FacingFollowsLastPressedDirection)
{
    World w;
    InitWorld(w, 2);
    SkipIntro(w);
    Step(w, BTN_LEFT);
    CHECK_EQ(w.GetFighter(0).facing, -1);
    Step(w, BTN_LEFT | BTN_RIGHT); // A を押したまま D → D が優先
    CHECK_EQ(w.GetFighter(0).facing, 1);
    CHECK(w.GetFighter(0).vx > 0);
    Step(w, 0);
    CHECK_EQ(w.GetFighter(0).facing, 1);
}

TEST(Gameplay_JumpAndLand)
{
    World w;
    InitWorld(w, 2);
    SkipIntro(w);
    Step(w, BTN_JUMP);
    CHECK(!w.GetFighter(0).onGround);
    for (int i = 0; i < 120; ++i) Step(w, 0);
    CHECK(w.GetFighter(0).onGround);
    CHECK(w.GetFighter(0).state == FighterState::Idle);
}

TEST(Gameplay_IntroBlocksInput)
{
    World w;
    InitWorld(w, 2);
    const int x = w.GetFighter(0).x;
    for (int i = 0; i < INTRO_FRAMES - 1; ++i) Step(w, BTN_RIGHT);
    CHECK_EQ(w.GetFighter(0).x, x);
}

TEST(Gameplay_FourPlayersLastOneStanding)
{
    World w;
    InitWorld(w, 4);
    CHECK_EQ(w.CountAlive(), 4);
    SkipIntro(w);
    w.RemoveFighter(3); // 切断
    CHECK_EQ(w.CountAlive(), 3);
    CHECK(!w.IsKO());

    // P3(slot 2) が P1(slot 0) を殴り続ける。P2(slot 1) は離れたところでガード
    int frames = 0;
    while (w.GetFighter(0).IsAlive() && frames < 10000)
    {
        const bool far = w.GetFighter(2).x - w.GetFighter(0).x > 100 * FIX;
        const uint8_t p2 = far ? BTN_LEFT : ((frames % 20) < 2 ? BTN_LPUNCH : 0);
        Step(w, 0, BTN_GUARD, p2);
        ++frames;
    }
    CHECK(!w.GetFighter(0).IsAlive());
    CHECK(!w.IsKO()); // まだ2人残っているので決着しない
    CHECK_EQ(w.CountAlive(), 2);

    // 残り2人のうち P2 が切断 → P3 の勝ち
    w.RemoveFighter(1);
    for (int i = 0; i < KO_WAIT_FRAMES + 5; ++i) Step(w, 0);
    CHECK(w.IsFinished());
    CHECK_EQ(w.GetWinner(), 2);
}

TEST(Gameplay_StaysInsideStage)
{
    World w;
    InitWorld(w, 4);
    uint32_t seed = 99;
    for (int i = 0; i < 30000; ++i)
    {
        uint8_t in[MAX_PLAYERS];
        for (int p = 0; p < MAX_PLAYERS; ++p) { seed = seed * 1103515245u + 12345u; in[p] = (uint8_t)((seed >> 16) & 0x7F); }
        w.Step(in);
        for (int p = 0; p < MAX_PLAYERS; ++p)
        {
            const Fighter& f = w.GetFighter(p);
            if (!f.active) continue;
            if (f.x < 70 * FIX || f.x > 1210 * FIX || f.y > 600 * FIX)
            {
                CHECK(false);
                return;
            }
        }
        if (w.IsFinished()) InitWorld(w, 4);
    }
}
