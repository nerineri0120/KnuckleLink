//=============================================================================
// SceneManager.h
// シーンの切り替え
//  使い方： app_.scenes->Change(std::make_unique<GameScene>(app_));
//  切り替えは Update() の最後に行われる（更新中に自分が消えないように）
//=============================================================================
#pragma once
#include "Scene.h"
#include <memory>

class SceneManager
{
public:
    void Change(std::unique_ptr<Scene> next) { next_ = std::move(next); }

    void Update()
    {
        ApplyChange();
        if (current_) current_->Update();
        ApplyChange();
    }

    void Draw()
    {
        if (current_) current_->Draw();
    }

    void Clear()
    {
        next_.reset();
        current_.reset();
    }

private:
    void ApplyChange()
    {
        if (!next_) return;
        current_.reset();              // 先に古いシーンを片付けてから
        current_ = std::move(next_);
        current_->Init();              // 新しいシーンを開始
    }

    std::unique_ptr<Scene> current_;
    std::unique_ptr<Scene> next_;
};
