//=============================================================================
// DeterminismTests.cpp
// 「同じ入力なら、どのPC・どのコンパイラでも同じ結果になるか」のテスト
//
// ★GitHub Actions で Linux(GCC) と Windows(MSVC) の両方でこのテストを動かす。
//   どちらでも同じハッシュ値になれば、サーバー(Linux)とクライアント(Windows)の
//   計算結果が一致することの証明になる。
//=============================================================================
#include "TestFramework.h"
#include "Game/World.h"
#include "Util/ByteStream.h"
#include <cstdio>

namespace
{
    // rand() は OS によって結果が違うので、自分で書いた疑似乱数を使う
    struct Lcg
    {
        uint32_t s;
        uint8_t Next() { s = s * 1103515245u + 12345u; return (uint8_t)((s >> 16) & 0x7F); }
    };

    void InitAll(World& w)
    {
        const bool parts[MAX_PLAYERS] = { true, true, true, true };
        w.Init(0, parts);
    }

    // 決まった入力で 20000 フレーム動かして、途中の状態もすべて混ぜたハッシュを返す
    uint32_t RunScript()
    {
        World w;
        InitAll(w);
        Lcg rng{ 2024 };
        uint32_t combined = 0;
        int matches = 0;
        for (int i = 0; i < 20000; ++i)
        {
            uint8_t in[MAX_PLAYERS];
            for (int p = 0; p < MAX_PLAYERS; ++p) in[p] = rng.Next();
            // ときどき入力を止めて、殴り合いが起きやすくする
            if ((i / 90) % 3 == 0) in[1] = in[3] = 0;
            w.Step(in);
            if (i % 100 == 0) combined = combined * 31u + w.Hash();
            if (w.IsFinished()) { ++matches; InitAll(w); }
        }
        return combined * 31u + w.Hash() + (uint32_t)matches;
    }
}

TEST(Determinism_SameInputsSameResult)
{
    CHECK_EQ(RunScript(), RunScript());
}

TEST(Determinism_MatchesGoldenHash)
{
    // ★この値は Linux(GCC) で計算したもの。Windows(MSVC) でも同じになるはず。
    //   ゲームのルール（FighterParams.h など）を変えたら値も変わるので、
    //   新しい値を確認して書き換えること（失敗メッセージに今の値が出る）。
    const uint32_t kGolden = 0xA49315B5u;
    const uint32_t actual  = RunScript();
    std::printf("    determinism hash = 0x%08X\n", actual);
    CHECK_EQ(actual, kGolden);
}

TEST(Determinism_SerializeRoundTrip)
{
    World a;
    InitAll(a);
    Lcg rng{ 7 };
    for (int i = 0; i < 600; ++i)
    {
        uint8_t in[MAX_PLAYERS];
        for (int p = 0; p < MAX_PLAYERS; ++p) in[p] = rng.Next();
        a.Step(in);
    }

    // バイト列にして読み戻す ＝ サーバーからクライアントへ送るのと同じ
    ByteWriter w;
    a.Serialize(w);
    ByteReader r(w.Data(), w.Size());
    World b;
    CHECK(b.Deserialize(r));
    CHECK_EQ(r.Remaining(), (size_t)0);
    CHECK_EQ(a.Hash(), b.Hash());

    // 読み戻した World から続けても、元の World と同じ結果になる（クライアント予測の前提）
    World c = a; // コピーも同じ
    for (int i = 0; i < 600; ++i)
    {
        uint8_t in[MAX_PLAYERS];
        for (int p = 0; p < MAX_PLAYERS; ++p) in[p] = rng.Next();
        a.Step(in);
        b.Step(in);
        c.Step(in);
    }
    CHECK_EQ(a.Hash(), b.Hash());
    CHECK_EQ(a.Hash(), c.Hash());
}

TEST(Determinism_SnapshotIsSmall)
{
    World a;
    InitAll(a);
    ByteWriter w;
    a.Serialize(w);
    std::printf("    world snapshot = %u bytes (4 players)\n", (unsigned)w.Size());
    CHECK(w.Size() < 300);
}
