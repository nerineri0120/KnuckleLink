//=============================================================================
// LagSimulator.h
// わざと「遅延」と「パケットロス」を起こす仕組み（テストとデモ用）
//
//  LANでは遅延がほぼ0なので、そのままでは予測の効果が見えない。
//  クライアントで F5 / F6 を押すと、インターネット越しのような悪い回線を再現できる。
//  パケットを一度ここに預け、指定した時間が経ってから取り出す。
//=============================================================================
#pragma once
#include "Socket.h"
#include <cstdint>
#include <deque>
#include <vector>

class LagSimulator
{
public:
    struct Packet
    {
        NetAddress           address;
        std::vector<uint8_t> data;
        uint32_t             releaseTime = 0;
    };

    void SetLagMs(int ms)        { lagMs_ = ms < 0 ? 0 : ms; }
    void SetLossPercent(int pct) { lossPercent_ = pct < 0 ? 0 : (pct > 100 ? 100 : pct); }
    int  GetLagMs() const        { return lagMs_; }
    int  GetLossPercent() const  { return lossPercent_; }
    bool IsActive() const        { return lagMs_ > 0 || lossPercent_ > 0; }

    // パケットを預ける（ロスの確率に当たったら捨てる）
    void Push(const NetAddress& addr, const uint8_t* data, int size, uint32_t nowMs);

    // 時間が来たパケットを1つ取り出す（無ければ false）
    bool Pop(uint32_t nowMs, Packet& out);

    void Clear() { queue_.clear(); }

private:
    uint32_t NextRandom(); // 再現性のある疑似乱数（テストで同じ結果になるように）

    int lagMs_       = 0;
    int lossPercent_ = 0;
    uint32_t seed_   = 12345;
    std::deque<Packet> queue_;
};
