//=============================================================================
// TestFramework.h
// 最小限のテストの仕組み（外部ライブラリなし）
//
//   TEST(名前) { CHECK(条件); CHECK_EQ(a, b); }
//   実行すると全テストを順に動かし、失敗があれば終了コード 1 を返す。
//   （CI＝GitHub Actions は終了コードで成功/失敗を判断する）
//=============================================================================
#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace Test
{
    struct Case { const char* name; std::function<void()> func; };

    inline std::vector<Case>& Registry() { static std::vector<Case> r; return r; }
    inline int& Failures()               { static int f = 0; return f; }

    struct Registrar
    {
        Registrar(const char* name, std::function<void()> f) { Registry().push_back(Case{ name, f }); }
    };

    inline void Fail(const char* file, int line, const std::string& what)
    {
        std::printf("    FAILED %s:%d  %s\n", file, line, what.c_str());
        ++Failures();
    }
}

#define TEST_CONCAT2(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT2(a, b)
#define TEST(name)                                                                  \
    static void name();                                                             \
    static Test::Registrar TEST_CONCAT(reg_, name)(#name, &name);                   \
    static void name()

#define CHECK(cond)                                                                 \
    do { if (!(cond)) Test::Fail(__FILE__, __LINE__, "CHECK(" #cond ")"); } while (0)

#define CHECK_EQ(a, b)                                                              \
    do {                                                                            \
        const auto va_ = (a); const auto vb_ = (b);                                 \
        if (!(va_ == vb_))                                                          \
            Test::Fail(__FILE__, __LINE__, std::string(#a " == " #b "  (") +        \
                       std::to_string(va_) + " vs " + std::to_string(vb_) + ")");   \
    } while (0)
