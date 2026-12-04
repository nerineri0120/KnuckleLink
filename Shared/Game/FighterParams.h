//=============================================================================
// FighterParams.h
// キャラクターの調整用パラメータ（ゲームバランスはここを触るだけで変えられる）
//
// ★ゲーム内の位置や速度はすべて「整数」で計算する。
//   float は コンパイラ(MSVC / GCC)やCPUによって計算結果がわずかに変わることがあり、
//   Windowsのクライアントの予測と Linuxのサーバーの結果がズレる原因になるため。
//   位置は 1ピクセル = 100 として扱う（FIX）。例：速度 450 = 1フレームに4.5ピクセル
//=============================================================================
#pragma once

constexpr int MAX_PLAYERS = 4; // 1試合の最大人数

namespace FP
{
    constexpr int FIX = 100; // 1ピクセルあたりの内部単位

    // --- 体力 ---
    constexpr int MAX_HP      = 100;
    constexpr int FALL_DAMAGE = 10;   // ステージから落ちた時のダメージ

    // --- 移動（内部単位 / フレーム）---
    constexpr int WALK_SPEED      = 450;
    constexpr int AIR_SPEED       = 400;
    constexpr int JUMP_VELOCITY   = -1850; // マイナスが上方向
    constexpr int GRAVITY         = 90;
    constexpr int MAX_FALL_SPEED  = 2000;
    constexpr int GROUND_FRICTION = 70;    // 吹っ飛び中の地上での減速
    constexpr int AIR_FRICTION    = 8;     // 吹っ飛び中の空中での減速

    // --- 体の大きさ（ピクセル）---
    constexpr int BODY_WIDTH    = 60;
    constexpr int STAND_HEIGHT  = 150;
    constexpr int CROUCH_HEIGHT = 90;

    // --- KO ---
    constexpr int KO_KNOCKBACK_X = 1600;
    constexpr int KO_KNOCKBACK_Y = 1500;
    constexpr int GUARD_HITSTOP  = 4;

    // --- 試合の流れ（フレーム）---
    constexpr int INTRO_FRAMES   = 100; // 「READY → FIGHT!」の間は操作できない
    constexpr int KO_WAIT_FRAMES = 150; // 決着してからロビーへ戻るまで
}

// 攻撃1種類ぶんのデータ
struct AttackData
{
    int startup;    // 発生までのフレーム
    int active;     // 当たり判定が出ているフレーム
    int recovery;   // 戻りのフレーム
    int damage;
    int hitstun;    // 当たった相手が動けないフレーム
    int blockstun;  // ガードさせた相手が動けないフレーム
    int knockbackX; // 当たった相手を押し出す横の速さ（相手は殴られた方向と反対へ飛ぶ）
    int knockbackY; // 当たった相手を浮かせる縦の速さ
    int guardPush;  // ガードされた時に相手を押す速さ
    int hitstop;    // 当たった瞬間に両者が止まるフレーム（手応え）
    // 攻撃の当たり判定（ピクセル。X=体の中心から前方向、Y=足元からの高さ。上がマイナス）
    int boxX, boxY, boxW, boxH;
};

enum class Posture : int { Stand = 0, Crouch = 1, Air = 2 };
enum class Hand    : int { Left = 0, Right = 1 };

// [姿勢][手] → 攻撃データ
//  左パンチ = 速くて弱いジャブ / 右パンチ = 遅くて強いストレート
//  立ちパンチは高い位置を殴るので、しゃがんだ相手には当たらない
inline const AttackData& GetAttackData(Posture posture, Hand hand)
{
    static const AttackData kTable[3][2] =
    {
        { // 立ち
            //  st act rec dmg hit blk  kbX  kbY  push stop   bx    by  bw  bh
            {   4,  3,  9,   6, 16, 10,  700, 500, 500,  6,   20, -140, 72, 26 }, // 左ジャブ
            {   9,  4, 18,  12, 24, 14, 1300, 800, 800,  9,   20, -140, 92, 26 }, // 右ストレート
        },
        { // しゃがみ
            {   4,  3, 10,   4, 14,  9,  500, 300, 400,  5,   20,  -78, 70, 24 },
            {   8,  4, 18,   9, 20, 12, 1000, 600, 700,  8,   20,  -78, 88, 24 },
        },
        { // 空中
            {   5,  4, 10,   6, 16, 10,  700, 400, 500,  6,   18, -120, 74, 40 },
            {   8,  5, 16,  10, 22, 12, 1200, 600, 700,  8,   18, -120, 90, 40 },
        },
    };
    return kTable[(int)posture][(int)hand];
}
