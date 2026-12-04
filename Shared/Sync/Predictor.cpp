//=============================================================================
// Predictor.cpp
//=============================================================================
#include "Predictor.h"
#include <cmath>

void Predictor::Start(const World& serverWorld, int mySlot)
{
    mySlot_        = mySlot;
    authoritative_ = serverWorld;
    predicted_     = serverWorld;
    pending_.clear();
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        remoteBits_[i] = 0;
        offsetX_[i] = offsetY_[i] = 0;
    }
    corrections_ = 0;
    lastResim_   = 0;
}

void Predictor::MakeInputs(uint8_t myBits, uint8_t out[MAX_PLAYERS]) const
{
    for (int i = 0; i < MAX_PLAYERS; ++i) out[i] = remoteBits_[i]; // 他人：最後の入力のまま
    out[mySlot_] = myBits;                                          // 自分：本当の入力
}

//-----------------------------------------------------------------------------
void Predictor::LocalTick(uint32_t seq, uint8_t bits)
{
    pending_.push_back(PendingInput{ seq, bits });
    while (pending_.size() > MAX_PENDING) pending_.pop_front();

    uint8_t inputs[MAX_PLAYERS];
    MakeInputs(bits, inputs);
    predicted_.Step(inputs);
}

//-----------------------------------------------------------------------------
void Predictor::OnServerState(const World& serverWorld, uint32_t ackSeq, const uint8_t lastBits[MAX_PLAYERS])
{
    // 照合前の表示位置を覚えておく（補正の見た目に使う）
    const World before = predicted_;

    authoritative_ = serverWorld;
    for (int i = 0; i < MAX_PLAYERS; ++i) remoteBits_[i] = lastBits[i];

    // サーバーが使い終わった入力はもう要らない
    while (!pending_.empty() && pending_.front().seq <= ackSeq) pending_.pop_front();

    Resimulate();

    // 予測が外れて位置が変わった分を「見た目のずれ」として足しておき、少しずつ戻す
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Fighter& a = before.GetFighter(i);
        const Fighter& b = predicted_.GetFighter(i);
        if (!a.active || !b.active) { offsetX_[i] = offsetY_[i] = 0; continue; }
        const float dx = (float)(a.x - b.x) / FP::FIX;
        const float dy = (float)(a.y - b.y) / FP::FIX;
        // 大きく飛んだ時（復帰など）は滑らかにせず、すぐその場所に出す
        if (std::fabs(dx) > 200 || std::fabs(dy) > 200) { offsetX_[i] = offsetY_[i] = 0; continue; }
        offsetX_[i] += dx;
        offsetY_[i] += dy;
    }

    // 自分のキャラの予測が外れたか（位置・状態・HP のどれかが違えば外れ）
    const Fighter& mineBefore = before.GetFighter(mySlot_);
    const Fighter& mineAfter  = predicted_.GetFighter(mySlot_);
    if (mineBefore.x != mineAfter.x || mineBefore.y != mineAfter.y ||
        mineBefore.state != mineAfter.state || mineBefore.hp != mineAfter.hp)
    {
        ++corrections_;
    }
}

// サーバーの状態から、まだ使われていない自分の入力をもう一度計算し直す
void Predictor::Resimulate()
{
    predicted_ = authoritative_;
    for (const PendingInput& p : pending_)
    {
        uint8_t inputs[MAX_PLAYERS];
        MakeInputs(p.bits, inputs);
        predicted_.Step(inputs);
    }
    lastResim_ = (int)pending_.size();
}

//-----------------------------------------------------------------------------
void Predictor::UpdateSmoothing()
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        offsetX_[i] *= 0.8f;
        offsetY_[i] *= 0.8f;
        if (std::fabs(offsetX_[i]) < 0.1f) offsetX_[i] = 0;
        if (std::fabs(offsetY_[i]) < 0.1f) offsetY_[i] = 0;
    }
}
