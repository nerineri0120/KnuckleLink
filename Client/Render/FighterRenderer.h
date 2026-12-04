//=============================================================================
// FighterRenderer.h
// キャラクターの描画（四角形の組み合わせ）
//  ゲームの計算(Fighter)と見た目を分けているので、
//  あとで画像(スプライト)に差し替える時はこのファイルだけ直せばよい。
//=============================================================================
#pragma once
#include "Core/Graphics.h"
#include "Game/Fighter.h"

namespace FighterRenderer
{
    // 対戦中の描画。offsetX/Y は予測の補正を滑らかに見せるための描画位置のずらし量（ピクセル）
    void Draw(Graphics& g, const Fighter& f, const Color& color, float scale = 1.0f,
              float offsetX = 0, float offsetY = 0);

    // サーバーが決めた本当の位置を枠だけで表示（F3。予測とのズレを見る）
    void DrawGhost(Graphics& g, const Fighter& f, const Color& color);

    // 当たり判定の表示（F1）
    void DrawDebugBoxes(Graphics& g, const Fighter& f);

    // リザルト用：勝ちポーズ（両腕を上げて跳ねる）
    void DrawVictory(Graphics& g, float x, float feetY, float scale, const Color& color, int timer);
}
