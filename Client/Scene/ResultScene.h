//=============================================================================
// ResultScene.h
// リザルト：勝った人をたたえる → 再戦(ロビーへ) / やめる(タイトルへ)
//  サーバーはもうロビーに戻っているので、接続はつないだまま。
//=============================================================================
#pragma once
#include "Scene.h"
#include <vector>

class ResultScene : public Scene
{
public:
    using Scene::Scene;
    void Init() override;
    void Update() override;
    void Draw() override;

private:
    static constexpr int INPUT_LOCK_FRAMES = 60; // 連打で勝手に選ばれないよう、少し入力を受け付けない

    struct Confetti { float x, y, vx, vy, rot; Color color; };

    int  winner_ = -1;
    int  mySlot_ = 0;
    int  cursor_ = 0;
    int  timer_  = 0;
    std::vector<Confetti> confetti_;
};
