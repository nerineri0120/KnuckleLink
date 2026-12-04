//=============================================================================
// Clock.h
// ミリ秒単位の時計（Windows / Linux 共通）
//=============================================================================
#pragma once
#include <chrono>
#include <cstdint>

// プログラム起動からの経過ミリ秒（約49日で一周するが、差を取る使い方なら問題ない）
inline uint32_t NowMs()
{
    using namespace std::chrono;
    static const steady_clock::time_point start = steady_clock::now();
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now() - start).count();
}
