//=============================================================================
// FighterRenderer.cpp
//=============================================================================
#include "FighterRenderer.h"
#include <cmath>

using namespace FP;

namespace
{
    const Color kPants(0.18f, 0.18f, 0.26f);
    const Color kSkin(1.00f, 0.82f, 0.66f);
    const Color kEye(0.10f, 0.10f, 0.15f);

    // 向きを考慮して四角形を描くヘルパー
    //  lx : 体の中心から「前方向」への距離（左右反転は自動）
    //  ly : 足元からの高さ（上がマイナス）
    struct Painter
    {
        Graphics& g;
        float fx, fy;   // 足元の画面座標
        float dir;      // 1=右向き -1=左向き
        float s;        // 拡大率

        void Rect(float lx, float ly, float w, float h, const Color& c) const
        {
            const float left = (dir > 0) ? fx + lx * s : fx - (lx + w) * s;
            g.DrawRect(left, fy + ly * s, w * s, h * s, c);
        }
    };

    float Lerp(float a, float b, float t) { return a + (b - a) * t; }

    // 腕（肩から拳まで）と拳を描く
    void DrawArm(const Painter& p, float shoulderX, float shoulderY, float fistX, float fistY,
                 const Color& armColor, const Color& gloveColor)
    {
        const float x0 = (fistX < shoulderX) ? fistX + 8 : shoulderX;
        const float x1 = (fistX < shoulderX) ? shoulderX : fistX + 8;
        const float y  = Lerp(shoulderY, fistY, 0.5f);
        p.Rect(x0, y + 3, x1 - x0, 10, armColor);
        p.Rect(fistX, fistY, 16, 16, gloveColor);
    }
}

//-----------------------------------------------------------------------------
void FighterRenderer::Draw(Graphics& g, const Fighter& f, const Color& color, float scale,
                           float offsetX, float offsetY)
{
    if (!f.active) return;
    Painter p{ g, (float)f.x / FIX + offsetX, (float)f.y / FIX + offsetY, (float)f.facing, scale };

    // 被弾時は白く点滅
    const bool flash = f.flashTimer > 0 && (f.flashTimer / 2) % 2 == 0;
    const Color shirt      = flash ? Colors::White : color;
    const Color pants      = flash ? Colors::White : kPants;
    const Color skin       = flash ? Colors::White : kSkin;
    const Color gloveFront = flash ? Colors::White : color.Lerp(Colors::White, 0.35f); // 左手
    const Color gloveRear  = flash ? Colors::White : color.Scaled(0.65f);             // 右手

    // 影
    if (f.onGround)
        g.DrawRect(p.fx - 36 * scale, p.fy - 4 * scale, 72 * scale, 8 * scale, Color(0, 0, 0, 0.35f));

    //--- 倒れている（KOで着地後）---
    if (f.state == FighterState::KO && f.onGround)
    {
        p.Rect(-16, -18, 56, 16, pants);      // 足
        p.Rect(-62, -26, 50, 24, shirt);      // 胴
        p.Rect(-96, -32, 34, 30, skin);       // 頭
        p.Rect(-96, -28, 34, 6, color);       // ハチマキ
        p.Rect(-40, -40, 16, 16, gloveFront); // 拳
        p.Rect(-20, -12, 16, 12, gloveRear);
        return;
    }

    //--- 姿勢ごとの体の寸法 ---
    const bool crouch = f.IsCrouchingPose();
    float legH     = crouch ? 24.0f : 50.0f;
    float torsoTop = crouch ? -68.0f : -110.0f;
    float torsoH   = crouch ? 46.0f : 62.0f;
    float headTop  = crouch ? -92.0f : -150.0f;
    float headSize = crouch ? 28.0f : 34.0f;
    float lean     = 0;   // 体の傾き（前+ / 後ろ-）
    float bob      = 0;   // 呼吸の上下

    if (f.state == FighterState::Idle || f.state == FighterState::Guard)
        bob = ((f.stateTimer / 18) % 2 == 0) ? 0.0f : 2.0f;
    if (f.state == FighterState::Hitstun || f.state == FighterState::KO)
        lean = -10;
    if (f.state == FighterState::Attack && f.IsAttackActive())
        lean = 6;

    //--- 脚 ---
    if (!f.onGround)
    {
        p.Rect(-20, -40, 15, 30, pants); // 空中：脚をたたむ
        p.Rect(4, -46, 15, 30, pants);
    }
    else if (f.state == FighterState::Walk)
    {
        const bool phase = (f.stateTimer / 8) % 2 == 0;
        p.Rect(phase ? -24.0f : -14.0f, -legH, 15, legH, pants);
        p.Rect(phase ? 8.0f : -2.0f, -legH, 15, legH, pants);
    }
    else
    {
        p.Rect(-20, -legH, 15, legH, pants);
        p.Rect(5, -legH, 15, legH, pants);
    }

    //--- 胴 ---
    p.Rect(-22 + lean * 0.5f, torsoTop + bob, 44, torsoH, shirt);

    //--- 拳の位置を決める ---
    const float shoulderX = 0 + lean * 0.5f;
    const float shoulderY = torsoTop + 8 + bob;
    float frontX = 22 + lean, frontY = torsoTop - 14 + bob; // 左手（前の手）
    float rearX  = 8 + lean,  rearY  = torsoTop - 4 + bob;  // 右手（後ろの手）

    switch (f.state)
    {
    case FighterState::Attack:
    {
        const AttackData& a = f.CurrentAttack();
        // 伸びる割合 0〜1（発生中は少しずつ、判定中は全開、戻りで縮む）
        float e;
        if (f.stateTimer < a.startup)                 e = 0.25f * f.stateTimer / (float)a.startup;
        else if (f.stateTimer < a.startup + a.active) e = 1.0f;
        else e = 1.0f - (f.stateTimer - a.startup - a.active) / (float)a.recovery;
        if (e < 0) e = 0;

        const float targetX = (float)(a.boxX + a.boxW - 16);
        const float targetY = (float)(a.boxY + a.boxH / 2 - 8);
        if (f.attackHand == Hand::Left) { frontX = Lerp(frontX, targetX, e); frontY = Lerp(frontY, targetY, e); }
        else                            { rearX  = Lerp(rearX,  targetX, e); rearY  = Lerp(rearY,  targetY, e); }
        break;
    }
    case FighterState::Guard:
    case FighterState::Blockstun:
        frontX = 30; frontY = torsoTop - 24;
        rearX  = 26; rearY  = torsoTop - 6;
        break;
    case FighterState::Hitstun:
    case FighterState::KO:
        frontX = -6;  frontY = torsoTop - 26;
        rearX  = -20; rearY  = torsoTop - 10;
        break;
    default:
        break;
    }

    //--- 後ろの腕（右手）→ 頭 → 前の腕（左手）の順で重ねる ---
    DrawArm(p, shoulderX - 6, shoulderY, rearX, rearY, shirt.Scaled(0.8f), gloveRear);

    const float headX = -headSize * 0.5f + lean;
    p.Rect(headX, headTop + bob, headSize, headSize, skin);
    p.Rect(headX, headTop + 6 + bob, headSize, 6, flash ? Colors::White : color); // ハチマキ
    p.Rect(headX - 12, headTop + 8 + bob, 12, 4, flash ? Colors::White : color);  // ハチマキのしっぽ
    if (f.state == FighterState::Hitstun || f.state == FighterState::KO)
        p.Rect(headX + headSize - 12, headTop + 16 + bob, 8, 3, kEye); // つぶった目
    else
        p.Rect(headX + headSize - 11, headTop + 15 + bob, 6, 7, kEye);  // 目（向いている方）

    DrawArm(p, shoulderX + 6, shoulderY, frontX, frontY, shirt, gloveFront);

    //--- ガードの光 ---
    if (f.state == FighterState::Guard || f.state == FighterState::Blockstun)
    {
        const float alpha = (f.state == FighterState::Blockstun) ? 0.6f : 0.25f;
        const float h = crouch ? (float)CROUCH_HEIGHT : (float)STAND_HEIGHT;
        p.Rect(46, -h, 6, h, Color(0.6f, 0.9f, 1.0f, alpha));
    }
}

//-----------------------------------------------------------------------------
void FighterRenderer::DrawGhost(Graphics& g, const Fighter& f, const Color& color)
{
    if (!f.active) return;
    const Box b = f.GetHurtbox();
    g.DrawRectOutline((float)b.left / FIX, (float)b.top / FIX,
                      (float)(b.right - b.left) / FIX, (float)(b.bottom - b.top) / FIX,
                      2, color.Lerp(Colors::White, 0.5f).WithAlpha(0.8f));
    // 向きの印
    const float cx = (float)f.x / FIX + f.facing * 18.0f;
    g.DrawRect(cx - 4, (float)b.top / FIX + 10, 8, 8, color.WithAlpha(0.8f));
}

void FighterRenderer::DrawDebugBoxes(Graphics& g, const Fighter& f)
{
    if (!f.active) return;
    const Box hurt = f.GetHurtbox();
    g.DrawRectOutline((float)hurt.left / FIX, (float)hurt.top / FIX,
                      (float)(hurt.right - hurt.left) / FIX, (float)(hurt.bottom - hurt.top) / FIX,
                      2, Color(0.2f, 1.0f, 0.3f, 0.9f));
    Box hit;
    if (f.GetHitbox(hit))
    {
        g.DrawRectOutline((float)hit.left / FIX, (float)hit.top / FIX,
                          (float)(hit.right - hit.left) / FIX, (float)(hit.bottom - hit.top) / FIX,
                          2, Color(1.0f, 0.2f, 0.2f, 0.95f));
    }
}

//-----------------------------------------------------------------------------
void FighterRenderer::DrawVictory(Graphics& g, float x, float feetY, float scale, const Color& color, int timer)
{
    // 跳ねるアニメーション
    const float hop = std::fabs(std::sin(timer * 0.08f)) * 24.0f;
    Painter p{ g, x, feetY, 1.0f, scale };

    g.DrawRect(x - 40 * scale, feetY - 5 * scale, 80 * scale, 10 * scale, Color(0, 0, 0, 0.35f));

    p.fy = feetY - hop * scale;
    p.Rect(-26, -50, 16, 50, kPants);
    p.Rect(10, -50, 16, 50, kPants);
    p.Rect(-22, -110, 44, 62, color);
    // 両腕を突き上げる
    p.Rect(-34, -170, 12, 66, color.Scaled(0.85f));
    p.Rect(22, -170, 12, 66, color.Scaled(0.85f));
    p.Rect(-38, -188, 20, 20, color.Lerp(Colors::White, 0.35f));
    p.Rect(18, -188, 20, 20, color.Lerp(Colors::White, 0.35f));
    // 頭
    p.Rect(-17, -148, 34, 34, kSkin);
    p.Rect(-17, -142, 34, 6, color);
    p.Rect(-10, -132, 6, 6, kEye);
    p.Rect(4, -132, 6, 6, kEye);
    p.Rect(-6, -122, 12, 3, kEye); // 口
}
