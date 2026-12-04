//=============================================================================
// Log.cpp
//=============================================================================
#include "Log.h"
#include "Util/Clock.h"
#include <cstdio>

namespace
{
    void Print(FILE* out, const char* level, const std::string& text)
    {
        const uint32_t ms = NowMs();
        std::fprintf(out, "[%6u.%03u] %s%s\n", ms / 1000, ms % 1000, level, text.c_str());
        std::fflush(out); // Docker や systemd のログにすぐ出るように
    }
}

void Log::Info(const std::string& text)  { Print(stdout, "", text); }
void Log::Error(const std::string& text) { Print(stderr, "ERROR: ", text); }
