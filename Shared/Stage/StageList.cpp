//=============================================================================
// StageList.cpp
//=============================================================================
#include "StageList.h"
#include "StageFlat.h"
// #include "StageSky.h"   ← 新しいステージを作ったらここに追加

namespace
{
    template <class T>
    std::unique_ptr<Stage> Make() { return std::unique_ptr<Stage>(new T()); }

    struct Entry
    {
        const char*            name;   // ロビーに出る名前（英大文字・数字）
        std::unique_ptr<Stage> (*create)();
    };

    //=========================================================================
    // ★ステージ一覧：ステージを増やす時はここに1行足す
    //   （並び順＝ステージ番号。サーバーとクライアントで同じビルドを使うこと）
    //=========================================================================
    const Entry kStages[] =
    {
        { "FLAT ARENA", &Make<StageFlat> },
        // { "SKY GARDEN", &Make<StageSky> },
    };

    constexpr int kStageCount = (int)(sizeof(kStages) / sizeof(kStages[0]));
}

int StageList::Count()                           { return kStageCount; }
int StageList::Clamp(int id)                     { return (id < 0 || id >= kStageCount) ? 0 : id; }
const char* StageList::GetName(int id)           { return kStages[Clamp(id)].name; }
std::unique_ptr<Stage> StageList::Create(int id) { return kStages[Clamp(id)].create(); }
