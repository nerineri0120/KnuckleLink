//=============================================================================
// TestMain.cpp
//=============================================================================
#include "TestFramework.h"
#include "Net/Socket.h"
#include <cstring>

#ifdef _WIN32
    #ifndef NOMINMAX
    #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <timeapi.h>
    #ifdef _MSC_VER
    #pragma comment(lib, "winmm.lib")
    #endif
#endif

int main(int argc, char** argv)
{
    // 引数で名前の一部を渡すと、そのテストだけ実行する（例: KnuckleLinkTests Loopback）
    const char* filter = argc > 1 ? argv[1] : nullptr;

#ifdef _WIN32
    timeBeginPeriod(1); // サーバーのループを正確な間隔で回すため
#endif
    NetStartup();
    int run = 0;
    for (const Test::Case& c : Test::Registry())
    {
        if (filter && !std::strstr(c.name, filter)) continue;
        const int before = Test::Failures();
        std::printf("[ RUN  ] %s\n", c.name);
        std::fflush(stdout);
        c.func();
        std::printf("%s %s\n", Test::Failures() == before ? "[  OK  ]" : "[ FAIL ]", c.name);
        ++run;
    }
    NetShutdown();

    std::printf("\n%d tests, %d failures\n", run, Test::Failures());
    return Test::Failures() == 0 ? 0 : 1;
}
