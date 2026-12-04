//=============================================================================
// Input.cpp
//=============================================================================
#include "Input.h"

void Input::Update(HWND hwnd)
{
    // Key の並び順に対応する仮想キーコード
    static const int kVirtualKeys[(int)Key::Count] =
    {
        'W', 'A', 'S', 'D',
        VK_SPACE, VK_CONTROL, VK_SHIFT,
        VK_RETURN, VK_ESCAPE, VK_BACK,
        VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6,
        VK_LBUTTON, VK_RBUTTON,
    };

    const bool focused = (GetForegroundWindow() == hwnd);

    // マウスの左右ボタンを入れ替えている人向け
    const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;

    for (int i = 0; i < (int)Key::Count; ++i)
    {
        prev_[i] = cur_[i];
        int vk = kVirtualKeys[i];
        if (swapped && vk == VK_LBUTTON)      vk = VK_RBUTTON;
        else if (swapped && vk == VK_RBUTTON) vk = VK_LBUTTON;
        cur_[i] = focused && (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    // 短いクリックの取りこぼし防止
    if (focused)
    {
        if (mouseLatch_[0]) cur_[(int)Key::MouseLeft]  = true;
        if (mouseLatch_[1]) cur_[(int)Key::MouseRight] = true;
    }
    mouseLatch_[0] = mouseLatch_[1] = false;

    if (!focused) typed_.clear();
}

void Input::OnMouseDown(int button)
{
    if (button == 0 || button == 1) mouseLatch_[button] = true;
}

void Input::OnChar(wchar_t ch)
{
    if (ch == L'\b') { typed_ += '\b'; return; }
    if (ch >= 0x20 && ch < 0x7F) typed_ += (char)ch; // 半角英数記号のみ
}

std::string Input::TakeTypedText()
{
    std::string s;
    s.swap(typed_);
    return s;
}
