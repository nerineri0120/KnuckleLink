//=============================================================================
// UI.h
// メニューや背景など、複数のシーンで使う描画・操作の部品
//=============================================================================
#pragma once
#include "Graphics.h"
#include "Input.h"
#include <string>
#include <vector>

namespace UI
{
    // 上から下へのグラデーション背景
    void DrawGradient(Graphics& g, const Color& top, const Color& bottom, int bands = 36);

    // 枠付きパネル
    void DrawPanel(Graphics& g, float x, float y, float w, float h, const Color& fill, const Color& border);

    // 縦並びのメニュー（選択中の項目に ">" を付けて強調）
    void DrawMenu(Graphics& g, const std::vector<std::string>& items, int cursor,
                  float centerX, float y, float scale, float spacing, int timer);

    // W/S でカーソルを上下に動かす（端まで行くと反対側へ）
    int UpdateCursor(const Input& input, int cursor, int count);

    // 画面下の操作説明
    void DrawFooter(Graphics& g, const std::string& text);

    // 画面中央のお知らせ帯
    void DrawNotice(Graphics& g, float y, const std::string& text, const Color& band);
}
