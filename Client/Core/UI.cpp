//=============================================================================
// UI.cpp
//=============================================================================
#include "UI.h"

void UI::DrawGradient(Graphics& g, const Color& top, const Color& bottom, int bands)
{
    const float h = (float)SCREEN_HEIGHT / bands;
    for (int i = 0; i < bands; ++i)
    {
        float t = (float)i / (bands - 1);
        g.DrawRect(0, i * h, (float)SCREEN_WIDTH, h + 1, top.Lerp(bottom, t));
    }
}

void UI::DrawPanel(Graphics& g, float x, float y, float w, float h, const Color& fill, const Color& border)
{
    g.DrawRect(x, y, w, h, fill);
    g.DrawRectOutline(x, y, w, h, 3, border);
}

void UI::DrawMenu(Graphics& g, const std::vector<std::string>& items, int cursor,
                  float centerX, float y, float scale, float spacing, int timer)
{
    for (int i = 0; i < (int)items.size(); ++i)
    {
        const float iy = y + i * spacing;
        if (i == cursor)
        {
            const float w = g.MeasureString(items[i], scale);
            // 選択中の項目：背景の帯と点滅する矢印
            g.DrawRect(centerX - w * 0.5f - 40, iy - scale * 2, w + 80, scale * 11, Color(1, 1, 1, 0.12f));
            if ((timer / 15) % 2 == 0)
                g.DrawString(centerX - w * 0.5f - 34, iy, ">", scale, Colors::Yellow);
            g.DrawStringCentered(centerX, iy, items[i], scale, Colors::Yellow);
        }
        else
        {
            g.DrawStringCentered(centerX, iy, items[i], scale, Color(0.8f, 0.8f, 0.85f));
        }
    }
}

int UI::UpdateCursor(const Input& input, int cursor, int count)
{
    if (count <= 0) return 0;
    if (input.MenuUp())   cursor = (cursor + count - 1) % count;
    if (input.MenuDown()) cursor = (cursor + 1) % count;
    if (cursor >= count)  cursor = count - 1;
    return cursor;
}

void UI::DrawFooter(Graphics& g, const std::string& text)
{
    g.DrawRect(0, SCREEN_HEIGHT - 40.0f, (float)SCREEN_WIDTH, 40, Color(0, 0, 0, 0.55f));
    g.DrawStringCentered(SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 27.0f, text, 2, Color(0.85f, 0.85f, 0.9f));
}

void UI::DrawNotice(Graphics& g, float y, const std::string& text, const Color& band)
{
    g.DrawRect(0, y, (float)SCREEN_WIDTH, 44, band);
    g.DrawStringCentered(SCREEN_WIDTH * 0.5f, y + 14, text, 2, Colors::White);
}
