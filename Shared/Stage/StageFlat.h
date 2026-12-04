//=============================================================================
// StageFlat.h
// 平らな地面だけのステージ（新しいステージを作る時のお手本）
//=============================================================================
#pragma once
#include "Stage.h"

class StageFlat : public Stage
{
public:
    static constexpr int GROUND_Y = 600;

    StageFlat()
    {
        // 画面の端から端までの地面1枚 {左端X, 上面Y, 幅}
        platforms_.push_back(Platform{ 0, GROUND_Y, 1280 });

        leftWall_  = 40;
        rightWall_ = 1240;
        fallLine_  = 900;

        // 4人分の出現位置（1P 左端 / 2P 右端 / 3P 左寄り / 4P 右寄り）
        const int xs[MAX_PLAYERS] = { 260, 1020, 500, 780 };
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            spawnX_[i] = xs[i];
            spawnY_[i] = GROUND_Y;
        }
    }
};
