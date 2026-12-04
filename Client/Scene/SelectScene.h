//=============================================================================
// SelectScene.h
// セレクト：サーバーに接続（マッチング）して、ロビーで準備する
//
//  [Browse]     LAN内で見つかったサーバーの一覧 / アドレスを手入力 / 戻る
//  [Address]    アドレス入力（例 192.168.0.10 / 127.0.0.1 / example.com:50000）
//  [Connecting] 接続中
//  [Lobby]      最大4人。全員（2人以上）が準備OKになるとサーバーが試合を始める
//               ・リーダー（一番若い番号の人）は A/D でステージを選べる
//=============================================================================
#pragma once
#include "Scene.h"
#include <string>

class SelectScene : public Scene
{
public:
    // goToLobby = true なら、つながったままロビーから始める（リザルトで再戦を選んだ時）
    SelectScene(App& app, bool goToLobby = false) : Scene(app), startInLobby_(goToLobby) {}

    void Init() override;
    void Update() override;
    void Draw() override;

private:
    enum class Phase { Browse, Address, Connecting, Lobby };

    void ChangePhase(Phase next);
    void BackToBrowse(const std::string& notice);
    void ShowNotice(const std::string& text);
    void ConnectTo(const std::string& address);

    void UpdateBrowse();
    void UpdateAddress();
    void UpdateConnecting();
    void UpdateLobby();

    void DrawBrowse();
    void DrawAddress();
    void DrawConnecting();
    void DrawLobby();

    bool  startInLobby_ = false;
    Phase phase_  = Phase::Browse;
    int   cursor_ = 0;
    int   timer_  = 0;
    std::string notice_;
    int   noticeTimer_ = 0;
    std::string addressText_;
};
