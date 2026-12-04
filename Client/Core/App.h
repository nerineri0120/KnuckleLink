//=============================================================================
// App.h
// ゲーム全体で共有するもの（描画・入力・通信・シーン間で受け渡すデータ）
//=============================================================================
#pragma once
#include "Common.h"
#include "Graphics.h"
#include "Input.h"
#include "Net/ClientConnection.h"
#include "Net/LanBrowser.h"
#include <string>

class SceneManager;

// シーンをまたいで受け渡すデータ
struct GameContext
{
    std::string playerName;            // サーバーに送る名前（PC名から自動で決める）
    std::string lastAddress = "127.0.0.1"; // 最後に入力したサーバーのアドレス
    int         winner = -2;           // 前の試合の勝者（0〜3 / -1 引き分け）
    std::string winnerName;
    std::string notice;                // 次のシーンで表示するお知らせ（「切断されました」など）
};

struct App
{
    HWND             hwnd = nullptr;
    Graphics         gfx;
    Input            input;
    ClientConnection conn;
    LanBrowser       lan;
    GameContext      ctx;
    SceneManager*    scenes = nullptr;
    bool             quitRequested = false;
};
