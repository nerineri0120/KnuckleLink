//=============================================================================
// StageList.h
// ステージの一覧（番号 → ステージを作る関数）
// 通信では「ステージ番号」だけを送り、サーバーとクライアントがこの表から
// 同じステージを作る。
//=============================================================================
#pragma once
#include "Stage.h"
#include <memory>

namespace StageList
{
    int                    Count();
    int                    Clamp(int id);   // 範囲外の番号は 0 にする
    const char*            GetName(int id);
    std::unique_ptr<Stage> Create(int id);
}
