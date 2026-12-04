//=============================================================================
// InputBits.h
// 対戦中の入力を 1byte にまとめたもの。クライアントはこれだけをサーバーに送る。
//=============================================================================
#pragma once
#include <cstdint>

enum InputBit : uint8_t
{
    BTN_LEFT   = 1 << 0, // A        : 左へ移動
    BTN_RIGHT  = 1 << 1, // D        : 右へ移動
    BTN_JUMP   = 1 << 2, // Space    : ジャンプ
    BTN_CROUCH = 1 << 3, // Ctrl     : しゃがみ
    BTN_GUARD  = 1 << 4, // Shift    : ガード
    BTN_LPUNCH = 1 << 5, // 左クリック : 左パンチ
    BTN_RPUNCH = 1 << 6, // 右クリック : 右パンチ
};

// 「押した瞬間」に意味があるボタン（取りこぼすと操作が消えてしまうもの）
constexpr uint8_t BTN_PRESS_MASK = BTN_JUMP | BTN_LPUNCH | BTN_RPUNCH;
