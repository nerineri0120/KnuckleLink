//=============================================================================
// Scene.h
// シーンの基底クラス
//=============================================================================
#pragma once
#include "Core/App.h"

class Scene
{
public:
    explicit Scene(App& app) : app_(app) {}
    virtual ~Scene() = default;

    virtual void Init() {}        // 前のシーンが消えた後に呼ばれる
    virtual void Update() = 0;    // 1/60秒ごと
    virtual void Draw() = 0;

protected:
    App& app_;
};
