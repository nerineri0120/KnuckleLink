//=============================================================================
// Input.h
// キーボード・マウス入力
//  ・IsDown    : 押している間ずっと true
//  ・IsPressed : 押した瞬間の1フレームだけ true
// ウィンドウがアクティブな時だけ反応する（1台のPCで複数起動してテストできる）
//=============================================================================
#pragma once
#include "Common.h"
#include <string>

enum class Key : int
{
    W, A, S, D,
    Space, Ctrl, Shift,
    Enter, Escape, Backspace,
    F1, F2, F3, F4, F5, F6,
    MouseLeft, MouseRight,
    Count
};

class Input
{
public:
    void Update(HWND hwnd);

    bool IsDown(Key k) const     { return cur_[(int)k]; }
    bool IsPressed(Key k) const  { return cur_[(int)k] && !prev_[(int)k]; }
    bool IsReleased(Key k) const { return !cur_[(int)k] && prev_[(int)k]; }

    // --- UI 操作（W=上 S=下 A=左 D=右, 決定=Enter/Space, 戻る=Esc）---
    bool MenuUp() const     { return IsPressed(Key::W); }
    bool MenuDown() const   { return IsPressed(Key::S); }
    bool MenuLeft() const   { return IsPressed(Key::A); }
    bool MenuRight() const  { return IsPressed(Key::D); }
    bool MenuDecide() const { return IsPressed(Key::Enter) || IsPressed(Key::Space); }
    bool MenuCancel() const { return IsPressed(Key::Escape); }

    // ウィンドウメッセージから呼ぶ
    void OnMouseDown(int button); // 0:左 1:右（1フレームより短いクリックも拾うため）
    void OnChar(wchar_t ch);      // 文字入力（アドレス入力用）

    // このフレームまでに入力された文字を取り出す（'\b' はバックスペース）
    std::string TakeTypedText();

private:
    bool cur_[(int)Key::Count]  = {};
    bool prev_[(int)Key::Count] = {};
    bool mouseLatch_[2]         = {};
    std::string typed_;
};
