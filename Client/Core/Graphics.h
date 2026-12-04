//=============================================================================
// Graphics.h
// DirectX11 による2D描画
//  ・四角形 / 画像(スプライト) / 文字 をまとめて描画（バッチ描画）
//  ・座標は画面左上が(0,0)、右下が(1280,720)のピクセル座標
//=============================================================================
#pragma once
#include "Common.h"
#include <d3d11.h>
#include <string>
#include <vector>

struct Color
{
    float r, g, b, a;
    constexpr Color(float r_ = 1, float g_ = 1, float b_ = 1, float a_ = 1) : r(r_), g(g_), b(b_), a(a_) {}

    // 明るさを変える（0.5で半分の暗さ）
    constexpr Color Scaled(float s) const { return Color(r * s, g * s, b * s, a); }
    // 透明度だけ変える
    constexpr Color WithAlpha(float alpha) const { return Color(r, g, b, alpha); }
    // 別の色へ t(0〜1) の割合で近づける
    constexpr Color Lerp(const Color& o, float t) const
    {
        return Color(r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t, a + (o.a - a) * t);
    }
};

namespace Colors
{
    constexpr Color White  {1.0f, 1.0f, 1.0f, 1.0f};
    constexpr Color Black  {0.0f, 0.0f, 0.0f, 1.0f};
    constexpr Color Gray   {0.5f, 0.5f, 0.55f, 1.0f};
    constexpr Color Yellow {1.0f, 0.9f, 0.25f, 1.0f};
    constexpr Color Green  {0.3f, 0.95f, 0.4f, 1.0f};
    constexpr Color Red    {1.0f, 0.25f, 0.25f, 1.0f};

    // プレイヤーの色（1P 赤 / 2P 青 / 3P 緑 / 4P 橙）
    constexpr Color Player[4] =
    {
        {0.95f, 0.33f, 0.30f, 1.0f},
        {0.30f, 0.55f, 1.00f, 1.0f},
        {0.35f, 0.85f, 0.40f, 1.0f},
        {1.00f, 0.65f, 0.20f, 1.0f},
    };
}

// 読み込んだ画像
struct Texture
{
    ID3D11ShaderResourceView* srv = nullptr;
    int width  = 0;
    int height = 0;
};

class Graphics
{
public:
    bool Init(HWND hwnd, int width, int height);
    void Uninit();

    void BeginFrame(const Color& clearColor);
    void EndFrame(); // 溜めた描画を実行して画面に表示

    // 画面揺れなどに使う描画オフセット（以降の描画すべてがずれる）
    void SetOffset(float x, float y) { offsetX_ = x; offsetY_ = y; }

    // --- 図形 ---
    void DrawRect(float x, float y, float w, float h, const Color& c);
    void DrawRectOutline(float x, float y, float w, float h, float thickness, const Color& c);

    // --- 画像 ---
    // 例) Texture tex; gfx.LoadTexture(L"Assets/player.png", tex);
    //     gfx.DrawSprite(tex, x, y, 128, 128);
    bool LoadTexture(const wchar_t* path, Texture& out);
    void ReleaseTexture(Texture& tex);
    void DrawSprite(const Texture& tex, float x, float y, float w, float h,
                    const Color& c = Colors::White, bool flipX = false,
                    float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);

    // --- 文字（英数字と一部記号のみ。ドット絵フォント内蔵）---
    void  DrawString(float x, float y, const std::string& text, float scale, const Color& c);
    void  DrawStringCentered(float centerX, float y, const std::string& text, float scale, const Color& c);
    float MeasureString(const std::string& text, float scale) const;

private:
    struct Vertex { float x, y, u, v, r, g, b, a; };

    void PushQuad(ID3D11ShaderResourceView* srv, float x, float y, float w, float h,
                  float u0, float v0, float u1, float v1, const Color& c);
    void Flush();
    bool CreateShaders();
    bool CreateStates();

    static constexpr int MAX_VERTICES = 6 * 8192;

    int width_ = 0, height_ = 0;
    float offsetX_ = 0, offsetY_ = 0;

    ID3D11Device*             device_      = nullptr;
    ID3D11DeviceContext*      context_     = nullptr;
    IDXGISwapChain*           swapChain_   = nullptr;
    ID3D11RenderTargetView*   rtv_         = nullptr;
    ID3D11VertexShader*       vs_          = nullptr;
    ID3D11PixelShader*        ps_          = nullptr;
    ID3D11InputLayout*        layout_      = nullptr;
    ID3D11Buffer*             vb_          = nullptr;
    ID3D11Buffer*             cb_          = nullptr;
    ID3D11BlendState*         blend_       = nullptr;
    ID3D11RasterizerState*    raster_      = nullptr;
    ID3D11SamplerState*       sampler_     = nullptr;
    ID3D11ShaderResourceView* whiteSrv_    = nullptr; // 四角形用の白1ピクセル画像

    std::vector<Vertex>       vertices_;
    ID3D11ShaderResourceView* currentSrv_ = nullptr;
};
