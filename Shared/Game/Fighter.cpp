//=============================================================================
// Fighter.cpp
//=============================================================================
#include "Fighter.h"
#include "InputBits.h"
#include "Stage/Stage.h"
#include "Util/ByteStream.h"

using namespace FP;

//-----------------------------------------------------------------------------
void Fighter::Init(int playerIndex, int spawnXpx, int spawnYpx, int startFacing)
{
    *this    = Fighter();
    active   = true;
    index    = playerIndex;
    x        = spawnXpx * FIX;
    y        = spawnYpx * FIX;
    facing   = startFacing;
    hp       = MAX_HP;
    onGround = true;
}

void Fighter::SetState(FighterState s)
{
    if (state != s)
    {
        state      = s;
        stateTimer = 0;
    }
}

bool Fighter::IsActionable() const
{
    return state == FighterState::Idle   || state == FighterState::Walk  ||
           state == FighterState::Crouch || state == FighterState::Guard ||
           state == FighterState::Jump;
}

bool Fighter::IsCrouchingPose() const
{
    return state == FighterState::Crouch ||
           (state == FighterState::Attack && attackPosture == Posture::Crouch);
}

//-----------------------------------------------------------------------------
// 1フレーム分の処理
//-----------------------------------------------------------------------------
void Fighter::Update(uint8_t bits, const Stage& stage)
{
    if (!active) return;

    // 押した瞬間のボタン
    uint8_t pressed = (uint8_t)(bits & ~prevBits);
    prevBits = bits;

    // ヒットストップ中は止まる。その間に押されたボタンは覚えておき、動けるようになったら使う
    if (hitstop > 0)
    {
        bufferedPress |= (uint8_t)(pressed & BTN_PRESS_MASK);
        if (pressed & BTN_LEFT)  lastPressedDir = -1;
        if (pressed & BTN_RIGHT) lastPressedDir = 1;
        --hitstop;
        return;
    }
    pressed |= bufferedPress;
    bufferedPress = 0;

    // 「最後に押した方向」を覚えておく（A と D を両方押していても後から押した方が優先）
    if (pressed & BTN_LEFT)  lastPressedDir = -1;
    if (pressed & BTN_RIGHT) lastPressedDir = 1;

    const bool left  = (bits & BTN_LEFT) != 0;
    const bool right = (bits & BTN_RIGHT) != 0;
    int moveDir = 0;
    if (left && right) moveDir = lastPressedDir;
    else if (left)     moveDir = -1;
    else if (right)    moveDir = 1;

    if (flashTimer > 0) --flashTimer;
    ++stateTimer;

    // --- 硬直・攻撃の時間経過 ---
    switch (state)
    {
    case FighterState::Hitstun:
    case FighterState::Blockstun:
        if (stunTimer > 0) --stunTimer;
        if (stunTimer <= 0 && onGround) SetState(FighterState::Idle);
        break;

    case FighterState::Attack:
    {
        const AttackData& a = CurrentAttack();
        if (stateTimer >= a.startup + a.active + a.recovery)
            SetState(onGround ? FighterState::Idle : FighterState::Jump);
        break;
    }
    default:
        break;
    }

    // --- 操作できる状態なら入力を反映 ---
    if (IsActionable())
    {
        // 最後に押した方向を向く
        if (lastPressedDir != 0) facing = lastPressedDir;

        if (pressed & BTN_LPUNCH)
        {
            StartAttack(Hand::Left, bits);
        }
        else if (pressed & BTN_RPUNCH)
        {
            StartAttack(Hand::Right, bits);
        }
        else if (onGround)
        {
            if (pressed & BTN_JUMP)
            {
                vy = JUMP_VELOCITY;
                vx = moveDir * AIR_SPEED;
                onGround = false;
                SetState(FighterState::Jump);
            }
            else if (bits & BTN_GUARD)
            {
                SetState(FighterState::Guard);
                vx = 0;
            }
            else if (bits & BTN_CROUCH)
            {
                SetState(FighterState::Crouch);
                vx = 0;
            }
            else if (moveDir != 0)
            {
                SetState(FighterState::Walk);
                vx = moveDir * WALK_SPEED;
            }
            else
            {
                SetState(FighterState::Idle);
                vx = 0;
            }
        }
        else
        {
            // 空中：少しだけ左右に動ける
            SetState(FighterState::Jump);
            if (moveDir != 0) vx = moveDir * AIR_SPEED;
        }
    }

    ApplyPhysics(stage);
}

//-----------------------------------------------------------------------------
void Fighter::StartAttack(Hand hand, uint8_t bits)
{
    if (!onGround)              attackPosture = Posture::Air;
    else if (bits & BTN_CROUCH) attackPosture = Posture::Crouch;
    else                        attackPosture = Posture::Stand;

    attackHand = hand;
    attackHit  = false;
    state      = FighterState::Attack;
    stateTimer = 0;
    if (onGround) vx = 0;
}

//-----------------------------------------------------------------------------
// 移動・重力・足場・壁
//-----------------------------------------------------------------------------
void Fighter::ApplyPhysics(const Stage& stage)
{
    const int halfW = BODY_WIDTH * FIX / 2;

    // 自分で動かしていない時（吹っ飛び・攻撃中・KO）は摩擦で止まっていく
    if (!IsActionable())
    {
        const int friction = onGround ? GROUND_FRICTION : AIR_FRICTION;
        if (vx > 0)      { vx -= friction; if (vx < 0) vx = 0; }
        else if (vx < 0) { vx += friction; if (vx > 0) vx = 0; }
    }

    // 足場の上にいるか確認（歩いて端から出たら落ちる）
    if (onGround)
    {
        bool supported = false;
        for (const Platform& p : stage.GetPlatforms())
        {
            if (y == p.y * FIX && x >= p.x * FIX && x <= (p.x + p.w) * FIX) { supported = true; break; }
        }
        if (!supported) onGround = false;
    }

    if (!onGround)
    {
        vy += GRAVITY;
        if (vy > MAX_FALL_SPEED) vy = MAX_FALL_SPEED;
    }

    const int oldY = y;
    x += vx;
    y += vy;

    // 左右の壁
    const int minX = stage.GetLeftWall() * FIX + halfW;
    const int maxX = stage.GetRightWall() * FIX - halfW;
    if (x < minX) { x = minX; if (vx < 0) vx = 0; }
    if (x > maxX) { x = maxX; if (vx > 0) vx = 0; }

    // 着地（足場は上からだけ乗れる）
    if (!onGround && vy >= 0)
    {
        for (const Platform& p : stage.GetPlatforms())
        {
            const int top = p.y * FIX;
            if (x >= p.x * FIX && x <= (p.x + p.w) * FIX && oldY <= top && y >= top)
            {
                y = top;
                vy = 0;
                onGround = true;

                if (state == FighterState::Jump) SetState(FighterState::Idle);
                if (state == FighterState::Attack && attackPosture == Posture::Air) SetState(FighterState::Idle);
                if (state == FighterState::Hitstun && stunTimer <= 0) SetState(FighterState::Idle);
                break;
            }
        }
    }

    // ステージ外に落ちた → ダメージを受けて出現位置に戻る
    if (y > stage.GetFallLine() * FIX)
    {
        x  = stage.GetSpawnX(index) * FIX;
        y  = stage.GetSpawnY(index) * FIX;
        vx = vy = 0;
        onGround = true;
        hp -= FALL_DAMAGE;
        if (hp <= 0) { hp = 0; state = FighterState::KO; stateTimer = 0; }
        else         { SetState(FighterState::Idle); }
    }
}

//-----------------------------------------------------------------------------
// 攻撃を受けた時
//-----------------------------------------------------------------------------
HitOutcome Fighter::TakeHit(const AttackData& atk, int dir)
{
    // 攻撃してきた相手の方を向いてガードしていれば防げる
    const bool facingAttacker = (facing == -dir);
    const bool guarding = (state == FighterState::Guard || state == FighterState::Blockstun) && facingAttacker;
    if (guarding)
    {
        state      = FighterState::Blockstun;
        stateTimer = 0;
        stunTimer  = atk.blockstun;
        vx         = dir * atk.guardPush;
        hitstop    = GUARD_HITSTOP;
        ++guardCount;
        return HitOutcome::Guarded;
    }

    hp -= atk.damage;
    flashTimer = 8;
    onGround   = false;
    stateTimer = 0;
    hitstop    = atk.hitstop;
    ++hitCount;

    if (hp <= 0)
    {
        hp    = 0;
        state = FighterState::KO;
        vx    = dir * KO_KNOCKBACK_X;
        vy    = -KO_KNOCKBACK_Y;
        hitstop = atk.hitstop * 3; // KO の瞬間は長めに止める
        return HitOutcome::KO;
    }

    // 殴られた方向と反対へ少し吹っ飛ぶ
    state     = FighterState::Hitstun;
    stunTimer = atk.hitstun;
    vx        = dir * atk.knockbackX;
    vy        = -atk.knockbackY;
    return HitOutcome::Hit;
}

//-----------------------------------------------------------------------------
Box Fighter::GetHurtbox() const
{
    const int halfW  = BODY_WIDTH * FIX / 2;
    const int height = (IsCrouchingPose() ? CROUCH_HEIGHT : STAND_HEIGHT) * FIX;
    return Box{ x - halfW, y - height, x + halfW, y };
}

bool Fighter::IsAttackActive() const
{
    if (state != FighterState::Attack) return false;
    const AttackData& a = CurrentAttack();
    return stateTimer >= a.startup && stateTimer < a.startup + a.active;
}

bool Fighter::GetHitbox(Box& out) const
{
    if (!IsAttackActive()) return false;
    const AttackData& a = CurrentAttack();
    const int nearX = a.boxX * FIX;
    const int farX  = (a.boxX + a.boxW) * FIX;
    if (facing > 0) { out.left = x + nearX; out.right = x + farX; }
    else            { out.left = x - farX;  out.right = x - nearX; }
    out.top    = y + a.boxY * FIX;
    out.bottom = out.top + a.boxH * FIX;
    return true;
}

//-----------------------------------------------------------------------------
// 通信用の読み書き（項目を増やしたら、Serialize と Deserialize の両方に同じ順番で足すこと）
//-----------------------------------------------------------------------------
void Fighter::Serialize(ByteWriter& w) const
{
    w.WriteBool(active);
    if (!active) return; // 参加していない枠は1バイトだけ
    w.WriteI32(x);
    w.WriteI32(y);
    w.WriteI32(vx);
    w.WriteI32(vy);
    w.WriteI8((int8_t)facing);
    w.WriteU8((uint8_t)hp);
    w.WriteU8((uint8_t)state);
    w.WriteU16((uint16_t)stateTimer);
    w.WriteU16((uint16_t)stunTimer);
    w.WriteU8((uint8_t)hitstop);
    w.WriteU8((uint8_t)attackPosture);
    w.WriteU8((uint8_t)attackHand);
    w.WriteBool(attackHit);
    w.WriteI8((int8_t)lastPressedDir);
    w.WriteU8(prevBits);
    w.WriteU8(bufferedPress);
    w.WriteBool(onGround);
    w.WriteU8((uint8_t)flashTimer);
    w.WriteU8(hitCount);
    w.WriteU8(guardCount);
}

void Fighter::Deserialize(ByteReader& r)
{
    const int keepIndex = index;
    *this  = Fighter();
    index  = keepIndex;
    active = r.ReadBool();
    if (!active) return;
    x  = r.ReadI32();
    y  = r.ReadI32();
    vx = r.ReadI32();
    vy = r.ReadI32();
    facing = r.ReadI8();
    hp     = r.ReadU8();
    const uint8_t s = r.ReadU8();
    state  = (s < (uint8_t)FighterState::Count) ? (FighterState)s : FighterState::Idle;
    stateTimer = r.ReadU16();
    stunTimer  = r.ReadU16();
    hitstop    = r.ReadU8();
    attackPosture  = (Posture)(r.ReadU8() % 3);
    attackHand     = (Hand)(r.ReadU8() % 2);
    attackHit      = r.ReadBool();
    lastPressedDir = r.ReadI8();
    prevBits       = r.ReadU8();
    bufferedPress  = r.ReadU8();
    onGround       = r.ReadBool();
    flashTimer     = r.ReadU8();
    hitCount       = r.ReadU8();
    guardCount     = r.ReadU8();
}
