//=============================================================================
// World.cpp
//=============================================================================
#include "World.h"
#include "Stage/StageList.h"
#include "Util/ByteStream.h"
#include <algorithm>
#include <vector>

using namespace FP;

//-----------------------------------------------------------------------------
World::World()
{
    SetStage(0);
    for (int i = 0; i < MAX_PLAYERS; ++i) fighters_[i].index = i;
}

World::World(const World& other)
{
    *this = other;
}

// unique_ptr はコピーできないので、ステージは番号から作り直す。
// ステージの状態は frame だけで決まる決まりなので、Update(frame) すれば同じ状態になる。
World& World::operator=(const World& other)
{
    if (this == &other) return *this;
    if (!stage_ || stageId_ != other.stageId_) SetStage(other.stageId_);
    stage_->Update(other.frame_);
    for (int i = 0; i < MAX_PLAYERS; ++i) fighters_[i] = other.fighters_[i];
    frame_    = other.frame_;
    koTimer_  = other.koTimer_;
    winner_   = other.winner_;
    finished_ = other.finished_;
    return *this;
}

void World::SetStage(int stageId)
{
    stageId_ = StageList::Clamp(stageId);
    stage_   = StageList::Create(stageId_);
}

//-----------------------------------------------------------------------------
void World::Init(int stageId, const bool participants[MAX_PLAYERS])
{
    SetStage(stageId);
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        fighters_[i] = Fighter();
        fighters_[i].index = i;
        if (!participants[i]) continue;
        const int sx = stage_->GetSpawnX(i);
        fighters_[i].Init(i, sx, stage_->GetSpawnY(i), sx < 640 ? 1 : -1); // 画面の中央を向く
    }
    frame_    = 0;
    koTimer_  = 0;
    winner_   = -1;
    finished_ = false;
    stage_->Update(frame_);
}

void World::RemoveFighter(int index)
{
    if (index < 0 || index >= MAX_PLAYERS) return;
    fighters_[index].active = false;
}

int World::CountAlive() const
{
    int n = 0;
    for (const Fighter& f : fighters_) if (f.IsAlive()) ++n;
    return n;
}

//-----------------------------------------------------------------------------
void World::Step(const uint8_t inputs[MAX_PLAYERS])
{
    if (finished_) return;
    ++frame_;

    stage_->Update(frame_);

    // ★更新順は必ず 1P → 4P（サーバーとクライアントで同じ順番にする）
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const uint8_t bits = InIntro() ? 0 : inputs[i]; // 開始演出中は操作できない
        fighters_[i].Update(bits, *stage_);
    }

    PushApart();
    ResolveHits();
    CheckWinner();
}

//-----------------------------------------------------------------------------
// 勝敗：生き残りが1人以下になったら決着
//-----------------------------------------------------------------------------
void World::CheckWinner()
{
    if (koTimer_ == 0)
    {
        if (CountAlive() <= 1)
        {
            koTimer_ = 1;
            winner_  = -1;
            for (int i = 0; i < MAX_PLAYERS; ++i)
                if (fighters_[i].IsAlive()) winner_ = i;
        }
    }
    else if (++koTimer_ > KO_WAIT_FRAMES)
    {
        finished_ = true;
    }
}

//-----------------------------------------------------------------------------
// 体が重ならないように押し合う（2人ずつ、決まった順番で）
//-----------------------------------------------------------------------------
void World::PushApart()
{
    const int halfW   = BODY_WIDTH * FIX / 2;
    const int minDist = BODY_WIDTH * FIX;
    const int minX    = stage_->GetLeftWall() * FIX + halfW;
    const int maxX    = stage_->GetRightWall() * FIX - halfW;

    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        for (int j = i + 1; j < MAX_PLAYERS; ++j)
        {
            Fighter& a = fighters_[i];
            Fighter& b = fighters_[j];
            if (!a.IsAlive() || !b.IsAlive()) continue;

            // 高さが重なっていなければ（ジャンプで飛び越えている）押さない
            const int aTop = a.y - STAND_HEIGHT * FIX;
            const int bTop = b.y - STAND_HEIGHT * FIX;
            if (a.y <= bTop || b.y <= aTop) continue;

            const int dx  = b.x - a.x;
            const int adx = dx >= 0 ? dx : -dx;
            if (adx >= minDist) continue;

            // b が a の右にいるなら +1（同じ位置なら番号の小さい方を左にする）
            const int side = (dx >= 0) ? 1 : -1;
            const int push = minDist - adx;
            a.x -= side * (push / 2);
            b.x += side * (push - push / 2);

            // 壁にめり込んだ分は相手側へ押し返す
            if (a.x < minX)      { a.x = minX; b.x = a.x + side * minDist; }
            else if (a.x > maxX) { a.x = maxX; b.x = a.x + side * minDist; }
            if (b.x < minX)      { b.x = minX; a.x = b.x - side * minDist; }
            else if (b.x > maxX) { b.x = maxX; a.x = b.x - side * minDist; }
        }
    }
}

//-----------------------------------------------------------------------------
// 攻撃の当たり判定
//  先に「誰が誰に当たったか」を全部調べてから、まとめて結果を反映する。
//  （反映しながら調べると、番号の小さいプレイヤーが有利になってしまうため）
//-----------------------------------------------------------------------------
bool World::CheckHit(int attacker, int defender) const
{
    const Fighter& a = fighters_[attacker];
    const Fighter& d = fighters_[defender];
    if (!a.IsAlive() || !d.IsAlive() || a.attackHit) return false;

    Box hitbox;
    if (!a.GetHitbox(hitbox)) return false;
    return hitbox.Overlaps(d.GetHurtbox());
}

void World::ResolveHits()
{
    struct HitPair { int attacker, defender; };
    HitPair hits[MAX_PLAYERS * MAX_PLAYERS];
    int count = 0;

    for (int a = 0; a < MAX_PLAYERS; ++a)
        for (int d = 0; d < MAX_PLAYERS; ++d)
            if (a != d && CheckHit(a, d)) hits[count++] = HitPair{ a, d };

    bool attacked[MAX_PLAYERS] = {};
    for (int k = 0; k < count; ++k)
    {
        Fighter& a = fighters_[hits[k].attacker];
        Fighter& d = fighters_[hits[k].defender];
        const AttackData& atk = a.CurrentAttack();

        // 押し出す向き：攻撃した側から見て相手がいる方向
        const int dir = (d.x > a.x) ? 1 : (d.x < a.x ? -1 : a.facing);
        const HitOutcome outcome = d.TakeHit(atk, dir);

        const int stop = (outcome == HitOutcome::Guarded) ? GUARD_HITSTOP : atk.hitstop;
        a.hitstop = std::max(a.hitstop, stop);
        attacked[hits[k].attacker] = true;
    }
    // 1回のパンチは1回だけ当たる（同じフレームに複数人に当たるのはOK）
    for (int i = 0; i < MAX_PLAYERS; ++i)
        if (attacked[i]) fighters_[i].attackHit = true;
}

//-----------------------------------------------------------------------------
// 通信用の読み書き
//-----------------------------------------------------------------------------
void World::Serialize(ByteWriter& w) const
{
    w.WriteU8((uint8_t)stageId_);
    w.WriteI32(frame_);
    w.WriteU16((uint16_t)koTimer_);
    w.WriteI8((int8_t)winner_);
    w.WriteBool(finished_);
    for (const Fighter& f : fighters_) f.Serialize(w);
}

bool World::Deserialize(ByteReader& r)
{
    const int stageId = r.ReadU8();
    frame_    = r.ReadI32();
    koTimer_  = r.ReadU16();
    winner_   = r.ReadI8();
    finished_ = r.ReadBool();
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        fighters_[i].index = i;
        fighters_[i].Deserialize(r);
    }
    if (!stage_ || stageId_ != StageList::Clamp(stageId)) SetStage(stageId);
    stage_->Update(frame_);
    return r.Ok();
}

uint32_t World::Hash() const
{
    ByteWriter w;
    Serialize(w);
    uint32_t h = 2166136261u; // FNV-1a
    for (size_t i = 0; i < w.Size(); ++i)
    {
        h ^= w.Data()[i];
        h *= 16777619u;
    }
    return h;
}
