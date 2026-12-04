//=============================================================================
// Font.h
// 内蔵の5x7ドットフォント（英大文字・数字・一部記号）
// 小文字は自動で大文字として表示。足りない文字は Font.cpp に追加できる。
//=============================================================================
#pragma once

namespace Font
{
    constexpr int GLYPH_W = 5;
    constexpr int GLYPH_H = 7;

    struct Glyph
    {
        char        ch;
        const char* rows[GLYPH_H]; // '#' が点、'.' が空白
    };

    // 文字に対応するドット絵を返す（無ければ nullptr）
    const Glyph* Find(char ch);
}
