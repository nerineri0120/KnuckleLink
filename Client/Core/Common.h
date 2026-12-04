//=============================================================================
// Common.h
// クライアント全体で使う共通ヘッダー（Windows 専用）
//=============================================================================
#pragma once

#ifndef NOMINMAX
#define NOMINMAX            // windows.h の min/max マクロを無効化
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN // windows.h から古い winsock.h などを除外
#endif
#include <windows.h>
#include <cstdint>

// 画面サイズ（ゲーム内の座標もこのピクセル単位）
constexpr int SCREEN_WIDTH  = 1280;
constexpr int SCREEN_HEIGHT = 720;

// COMオブジェクト（DirectXなど）を安全に解放する
template <class T>
inline void SafeRelease(T*& p)
{
    if (p) { p->Release(); p = nullptr; }
}
