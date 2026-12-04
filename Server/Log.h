//=============================================================================
// Log.h
// サーバーのログ出力（画面がないので、何が起きたかは文字で確認する）
//   [   12.345] JOIN  slot 1 "TARO"
//=============================================================================
#pragma once
#include <string>

namespace Log
{
    void Info(const std::string& text);
    void Error(const std::string& text);
}
