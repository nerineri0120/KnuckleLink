//=============================================================================
// TitleScene.h
// タイトル：START でセレクトへ / EXIT で終了
//=============================================================================
#pragma once
#include "Scene.h"
#include "Game/Fighter.h"
#include <string>

class TitleScene : public Scene
{
public:
    using Scene::Scene;
    void Init() override;
    void Update() override;
    void Draw() override;

private:
    void UpdateDemo();

    int cursor_ = 0;
    int timer_  = 0;
    std::string notice_;
    int noticeTimer_ = 0;
    Fighter demo_[2]; // 背景で殴り合うデモ用キャラ
};
