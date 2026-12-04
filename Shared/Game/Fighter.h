//=============================================================================
// Fighter.h
// キャラクター1人分の状態と動き（描画はクライアントの FighterRenderer が担当）
//
// ★サーバーとクライアントの両方がこのコードで計算する。
//   ・サーバー     … 正しい結果を決める（サーバー権威）
//   ・クライアント … 結果を待たずに先回りして計算する（予測）
//   同じ入力なら必ず同じ結果になるよう、整数だけで計算し、乱数や時間を使わない。
//=============================================================================
#pragma once
#include "FighterParams.h"
#include <cstdint>

class Stage;
class ByteWriter;
class ByteReader;

enum class FighterState : uint8_t
{
    Idle,       // 立ち
    Walk,       // 歩き
    Crouch,     // しゃがみ
    Guard,      // ガード
    Jump,       // 空中
    Attack,     // パンチ中
    Hitstun,    // 殴られてのけぞり中
    Blockstun,  // ガードで固まっている
    KO,         // 倒れた
    Count
};

// 当たり判定の箱（内部単位：1ピクセル=FP::FIX）
struct Box
{
    int left, top, right, bottom;
    bool Overlaps(const Box& o) const
    {
        return left < o.right && o.left < right && top < o.bottom && o.top < bottom;
    }
};

enum class HitOutcome { Hit, Guarded, KO };

struct Fighter
{
    // --- 状態（これがすべて一致していれば、どのPCでも同じ画面になる）---
    bool         active  = false;        // この試合に参加しているか
    int          index   = 0;            // 0〜3（1P〜4P）
    int          x = 0, y = 0;           // 足元の中心（内部単位）
    int          vx = 0, vy = 0;         // 速度（内部単位/フレーム）
    int          facing  = 1;            // 向き 1=右 -1=左
    int          hp      = FP::MAX_HP;
    FighterState state   = FighterState::Idle;
    int          stateTimer = 0;         // 今の状態になってからのフレーム数
    int          stunTimer  = 0;         // のけぞり・ガード硬直の残り
    int          hitstop    = 0;         // ヒットストップ（殴った・殴られた瞬間の停止）の残り
    Posture      attackPosture = Posture::Stand;
    Hand         attackHand    = Hand::Left;
    bool         attackHit     = false;  // 今のパンチがもう当たったか（1回の攻撃で1ヒット）
    int          lastPressedDir = 0;     // 最後に押した左右キー（-1 / 1）
    uint8_t      prevBits = 0;           // 前フレームの入力（押した瞬間の判定用）
    uint8_t      bufferedPress = 0;      // ヒットストップ中に押されたボタン（止まっている間も取りこぼさない）
    bool         onGround = false;
    int          flashTimer = 0;         // 被弾時の白い点滅
    uint8_t      hitCount   = 0;         // 殴られた回数（クライアントがエフェクトを出す合図に使う）
    uint8_t      guardCount = 0;         // ガードした回数（同上）

    void Init(int playerIndex, int spawnXpx, int spawnYpx, int startFacing);

    // 1フレーム進める
    void Update(uint8_t inputBits, const Stage& stage);

    // 攻撃を受けた。dir = 押し出される向き（攻撃した側から見て相手がいる方向）
    HitOutcome TakeHit(const AttackData& atk, int dir);

    Box  GetHurtbox() const;               // やられ判定
    bool GetHitbox(Box& out) const;        // 攻撃判定（出ていなければ false）
    bool IsAttackActive() const;           // 攻撃判定が出ているフレームか
    const AttackData& CurrentAttack() const { return GetAttackData(attackPosture, attackHand); }
    bool IsCrouchingPose() const;
    bool IsActionable() const;             // 自由に動ける状態か
    bool IsAlive() const { return active && state != FighterState::KO; }

    // 通信用：状態をバイト列に書く / 読む
    void Serialize(ByteWriter& w) const;
    void Deserialize(ByteReader& r);

private:
    void SetState(FighterState s);
    void StartAttack(Hand hand, uint8_t bits);
    void ApplyPhysics(const Stage& stage);
};
