//=============================================================================
// StageRenderer.cpp
//=============================================================================
#include "StageRenderer.h"
#include <cmath>

namespace
{
    //=========================================================================
    // 共通：左右の壁
    //=========================================================================
    void DrawWalls(Graphics& g, const Stage& stage)
    {
        const float lw = (float)stage.GetLeftWall();
        const float rw = (float)stage.GetRightWall();
        g.DrawRect(0, 0, lw, 720, Color(0.08f, 0.06f, 0.12f));
        g.DrawRect(rw, 0, 1280.0f - rw, 720, Color(0.08f, 0.06f, 0.12f));
        g.DrawRect(lw - 4, 0, 4, 720, Color(0.5f, 0.4f, 0.6f));
        g.DrawRect(rw, 0, 4, 720, Color(0.5f, 0.4f, 0.6f));
    }

    //=========================================================================
    // 自動の見た目（表に登録されていないステージ用）
    //=========================================================================
    void DrawGenericBack(Graphics& g, const Stage& stage, int frame)
    {
        (void)frame;
        for (int i = 0; i < 24; ++i)
        {
            const float t = i / 23.0f;
            g.DrawRect(0, i * 30.0f, 1280, 31, Color(0.12f, 0.16f, 0.30f).Lerp(Color(0.45f, 0.60f, 0.85f), t));
        }
        for (const Platform& p : stage.GetPlatforms())
        {
            g.DrawRect((float)p.x, (float)p.y, (float)p.w, 24, Color(0.35f, 0.32f, 0.40f));
            g.DrawRect((float)p.x, (float)p.y, (float)p.w, 5, Color(0.80f, 0.75f, 0.70f));
        }
    }

    //=========================================================================
    // FLAT ARENA（夕焼けの街）
    //=========================================================================
    void DrawFlatBack(Graphics& g, const Stage& stage, int frame)
    {
        const float groundY = stage.GetPlatforms().empty() ? 600.0f : (float)stage.GetPlatforms()[0].y;

        // 夕焼けの空（グラデーション）
        const Color skyTop(0.10f, 0.08f, 0.24f);
        const Color skyBottom(0.95f, 0.50f, 0.35f);
        const int bands = 30;
        for (int i = 0; i < bands; ++i)
        {
            const float t = (float)i / (bands - 1);
            g.DrawRect(0, i * (groundY / bands), 1280, groundY / bands + 1, skyTop.Lerp(skyBottom, t));
        }

        // 太陽（横線を重ねて円にする）
        const float sunX = 640, sunY = 430, sunR = 110;
        for (int dy = -(int)sunR; dy <= (int)sunR; dy += 4)
        {
            const float half = std::sqrt(sunR * sunR - (float)dy * dy);
            g.DrawRect(sunX - half, sunY + dy, half * 2, 4, Color(1.0f, 0.78f, 0.45f, 0.85f));
        }

        // 遠くのビル（ゆっくり点滅する窓）
        static const int kBuildings[][2] = // {幅, 高さ}
        {
            {90, 190}, {60, 260}, {110, 160}, {70, 300}, {100, 220}, {80, 170},
            {120, 280}, {60, 200}, {90, 250}, {110, 180}, {70, 230}, {100, 290}, {90, 210},
        };
        float bx = 0;
        int idx = 0;
        while (bx < 1280)
        {
            const int w = kBuildings[idx % 13][0];
            const int h = kBuildings[idx % 13][1];
            const float top = groundY - h;
            g.DrawRect(bx, top, (float)w - 6, (float)h, Color(0.16f, 0.10f, 0.22f));
            for (int wy = 0; wy < h / 30; ++wy)
            {
                for (int wx = 0; wx < (w - 20) / 22; ++wx)
                {
                    const int seed = (idx * 31 + wy * 7 + wx * 13);
                    if (((seed + frame / 120) % 5) == 0)
                        g.DrawRect(bx + 10 + wx * 22, top + 14 + wy * 30, 10, 12, Color(1.0f, 0.85f, 0.4f, 0.8f));
                }
            }
            bx += w;
            ++idx;
        }

        // 地面
        g.DrawRect(0, groundY, 1280, 720 - groundY, Color(0.22f, 0.20f, 0.24f));
        g.DrawRect(0, groundY, 1280, 6, Color(0.70f, 0.62f, 0.55f));
        for (int i = 0; i < 16; ++i)
            g.DrawRect(i * 80.0f + 20, groundY + 50.0f, 40, 6, Color(0.35f, 0.32f, 0.36f));
    }

    //=========================================================================
    // ★ステージの見た目一覧（並びは Shared/Stage/StageList.cpp と同じステージ番号）
    //   nullptr のところは自動の見た目になる
    //=========================================================================
    struct StageArt
    {
        void (*back)(Graphics&, const Stage&, int);
        void (*front)(Graphics&, const Stage&, int);
    };

    const StageArt kArt[] =
    {
        { &DrawFlatBack, nullptr },   // 0: FLAT ARENA
        // { &DrawSkyBack, nullptr }, // 1: SKY GARDEN
    };
    constexpr int kArtCount = (int)(sizeof(kArt) / sizeof(kArt[0]));
}

void StageRenderer::DrawBackground(Graphics& g, int stageId, const Stage& stage, int frame)
{
    if (stageId >= 0 && stageId < kArtCount && kArt[stageId].back) kArt[stageId].back(g, stage, frame);
    else DrawGenericBack(g, stage, frame);
}

void StageRenderer::DrawForeground(Graphics& g, int stageId, const Stage& stage, int frame)
{
    if (stageId >= 0 && stageId < kArtCount && kArt[stageId].front) kArt[stageId].front(g, stage, frame);
    DrawWalls(g, stage);
}
