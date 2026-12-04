//=============================================================================
// Stage.h
// ステージの基底クラス（★ゲームの計算に使うデータだけ。見た目は持たない）
//
// サーバーには画面がないので、ステージの「形（足場・壁・出現位置）」と
// 「見た目」を分けている。
//   形   … このクラス（Shared。サーバーとクライアントの両方で使う）
//   見た目 … Client/Render/StageRenderer（クライアントだけ）
//
// ★新しいステージの作り方は README の「ステージの追加方法」を参照
//=============================================================================
#pragma once
#include "Game/FighterParams.h"
#include <vector>

// 足場：上からだけ乗れる板（ピクセル単位）。y が足場の上面。
struct Platform
{
    int x; // 左端
    int y; // 上面の高さ
    int w; // 幅
};

class Stage
{
public:
    virtual ~Stage() = default;

    // 動く足場などのギミック（毎フレーム、サーバーとクライアントの両方で呼ばれる）
    //  ★ルール：platforms_ の位置は「frame から直接計算して代入」すること。
    //    （前のフレームの値に足していく書き方は禁止）
    //    クライアントは途中のフレームからステージを作り直すことがあるため、
    //    frame だけで状態が決まる必要がある。乱数・時間・float も使わない。
    virtual void Update(int frame) { (void)frame; }

    const std::vector<Platform>& GetPlatforms() const { return platforms_; }
    int GetLeftWall() const         { return leftWall_; }
    int GetRightWall() const        { return rightWall_; }
    int GetFallLine() const         { return fallLine_; }
    int GetSpawnX(int player) const { return spawnX_[player]; }
    int GetSpawnY(int player) const { return spawnY_[player]; }

protected:
    std::vector<Platform> platforms_;
    int leftWall_  = 0;     // これより左には行けない
    int rightWall_ = 1280;  // これより右には行けない
    int fallLine_  = 900;   // これより下に落ちたら落下（ダメージを受けて復帰）
    int spawnX_[MAX_PLAYERS] = { 260, 1020, 500, 780 };
    int spawnY_[MAX_PLAYERS] = { 600, 600, 600, 600 };
};
