//=============================================================================
// LagSimulator.cpp
//=============================================================================
#include "LagSimulator.h"

uint32_t LagSimulator::NextRandom()
{
    seed_ = seed_ * 1103515245u + 12345u;
    return (seed_ >> 16) & 0x7FFF;
}

void LagSimulator::Push(const NetAddress& addr, const uint8_t* data, int size, uint32_t nowMs)
{
    if (lossPercent_ > 0 && (int)(NextRandom() % 100) < lossPercent_) return; // ロス

    Packet p;
    p.address = addr;
    p.data.assign(data, data + size);
    p.releaseTime = nowMs + (uint32_t)lagMs_;
    queue_.push_back(p); // 遅延は全パケット同じなので、順番は入れ替わらない
}

bool LagSimulator::Pop(uint32_t nowMs, Packet& out)
{
    if (queue_.empty()) return false;
    if ((int32_t)(nowMs - queue_.front().releaseTime) < 0) return false;
    out = queue_.front();
    queue_.pop_front();
    return true;
}
