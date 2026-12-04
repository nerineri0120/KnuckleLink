//=============================================================================
// Graphics.cpp
//=============================================================================
#include "Graphics.h"
#include "Font.h"
#include <d3dcompiler.h>
#include <wincodec.h>
#include <cstring>

#ifdef _MSC_VER
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#endif

namespace
{
    // シェーダー（外部ファイルを使わず、起動時に文字列からコンパイルする）
    const char* kShaderSource = R"(
cbuffer ScreenCB : register(b0)
{
    float2 screenSize;
    float2 padding;
};

Texture2D    tex : register(t0);
SamplerState smp : register(s0);

struct VSIn  { float2 pos : POSITION;    float2 uv : TEXCOORD; float4 col : COLOR; };
struct PSIn  { float4 pos : SV_POSITION; float2 uv : TEXCOORD; float4 col : COLOR; };

PSIn VS(VSIn i)
{
    PSIn o;
    // ピクセル座標 → -1〜1 のクリップ座標へ変換（Yは上下反転）
    float2 p = i.pos / screenSize * 2.0f - 1.0f;
    o.pos = float4(p.x, -p.y, 0.0f, 1.0f);
    o.uv  = i.uv;
    o.col = i.col;
    return o;
}

float4 PS(PSIn i) : SV_TARGET
{
    return tex.Sample(smp, i.uv) * i.col;
}
)";

    bool CompileShader(const char* entry, const char* target, ID3DBlob** out)
    {
        ID3DBlob* err = nullptr;
        HRESULT hr = D3DCompile(kShaderSource, std::strlen(kShaderSource), "SpriteShader",
                                nullptr, nullptr, entry, target, 0, 0, out, &err);
        if (FAILED(hr))
        {
            if (err) MessageBoxA(nullptr, (const char*)err->GetBufferPointer(), "Shader Error", MB_OK);
            SafeRelease(err);
            return false;
        }
        SafeRelease(err);
        return true;
    }
}

//-----------------------------------------------------------------------------
bool Graphics::Init(HWND hwnd, int width, int height)
{
    width_  = width;
    height_ = height;

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount                        = 1;
    sd.BufferDesc.Width                   = width;
    sd.BufferDesc.Height                  = height;
    sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator   = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow                       = hwnd;
    sd.SampleDesc.Count                   = 1;
    sd.Windowed                           = TRUE;
    sd.SwapEffect                         = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL featureLevel;

    UINT flags = 0;
#ifdef _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                               levels, 3, D3D11_SDK_VERSION, &sd,
                                               &swapChain_, &device_, &featureLevel, &context_);
    if (FAILED(hr) && flags != 0)
    {
        // デバッグレイヤーが入っていないPC向けにフラグなしで再挑戦
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                           levels, 3, D3D11_SDK_VERSION, &sd,
                                           &swapChain_, &device_, &featureLevel, &context_);
    }
    if (FAILED(hr))
    {
        // GPUが使えない場合はソフトウェア描画(WARP)
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                                           levels, 3, D3D11_SDK_VERSION, &sd,
                                           &swapChain_, &device_, &featureLevel, &context_);
    }
    if (FAILED(hr)) return false;

    // 描画先（バックバッファ）
    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain_->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer))) return false;
    hr = device_->CreateRenderTargetView(backBuffer, nullptr, &rtv_);
    SafeRelease(backBuffer);
    if (FAILED(hr)) return false;

    if (!CreateShaders()) return false;
    if (!CreateStates())  return false;

    vertices_.reserve(MAX_VERTICES);
    return true;
}

//-----------------------------------------------------------------------------
bool Graphics::CreateShaders()
{
    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    if (!CompileShader("VS", "vs_4_0", &vsBlob)) return false;
    if (!CompileShader("PS", "ps_4_0", &psBlob)) { SafeRelease(vsBlob); return false; }

    HRESULT hr = device_->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &vs_);
    if (SUCCEEDED(hr))
        hr = device_->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &ps_);

    const D3D11_INPUT_ELEMENT_DESC layout[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 8,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (SUCCEEDED(hr))
        hr = device_->CreateInputLayout(layout, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &layout_);

    SafeRelease(vsBlob);
    SafeRelease(psBlob);
    return SUCCEEDED(hr);
}

//-----------------------------------------------------------------------------
bool Graphics::CreateStates()
{
    HRESULT hr;

    // 頂点バッファ（毎フレーム書き換えるので DYNAMIC）
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth      = sizeof(Vertex) * MAX_VERTICES;
    bd.Usage          = D3D11_USAGE_DYNAMIC;
    bd.BindFlags      = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = device_->CreateBuffer(&bd, nullptr, &vb_);
    if (FAILED(hr)) return false;

    // 定数バッファ（画面サイズ）
    float screen[4] = { (float)width_, (float)height_, 0, 0 };
    D3D11_BUFFER_DESC cbd = {};
    cbd.ByteWidth = sizeof(screen);
    cbd.Usage     = D3D11_USAGE_IMMUTABLE;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA cbInit = { screen, 0, 0 };
    hr = device_->CreateBuffer(&cbd, &cbInit, &cb_);
    if (FAILED(hr)) return false;

    // 半透明ブレンド
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable           = TRUE;
    blend.RenderTarget[0].SrcBlend              = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend             = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp               = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha         = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha        = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha          = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    hr = device_->CreateBlendState(&blend, &blend_);
    if (FAILED(hr)) return false;

    // 裏面カリングなし（左右反転した画像も描画できるように）
    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode        = D3D11_FILL_SOLID;
    rs.CullMode        = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    hr = device_->CreateRasterizerState(&rs, &raster_);
    if (FAILED(hr)) return false;

    // ドット絵がぼやけないようにポイントサンプリング
    D3D11_SAMPLER_DESC samp = {};
    samp.Filter   = D3D11_FILTER_MIN_MAG_MIP_POINT;
    samp.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.MaxLOD   = D3D11_FLOAT32_MAX;
    hr = device_->CreateSamplerState(&samp, &sampler_);
    if (FAILED(hr)) return false;

    // 四角形描画用の白い1ピクセル画像
    uint32_t white = 0xFFFFFFFF;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = td.Height = 1;
    td.MipLevels = td.ArraySize = 1;
    td.Format    = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage     = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init = { &white, 4, 0 };
    ID3D11Texture2D* tex = nullptr;
    hr = device_->CreateTexture2D(&td, &init, &tex);
    if (FAILED(hr)) return false;
    hr = device_->CreateShaderResourceView(tex, nullptr, &whiteSrv_);
    SafeRelease(tex);
    return SUCCEEDED(hr);
}

//-----------------------------------------------------------------------------
void Graphics::Uninit()
{
    if (context_) context_->ClearState();
    SafeRelease(whiteSrv_);
    SafeRelease(sampler_);
    SafeRelease(raster_);
    SafeRelease(blend_);
    SafeRelease(cb_);
    SafeRelease(vb_);
    SafeRelease(layout_);
    SafeRelease(ps_);
    SafeRelease(vs_);
    SafeRelease(rtv_);
    SafeRelease(swapChain_);
    SafeRelease(context_);
    SafeRelease(device_);
}

//-----------------------------------------------------------------------------
void Graphics::BeginFrame(const Color& clearColor)
{
    const float clear[4] = { clearColor.r, clearColor.g, clearColor.b, clearColor.a };
    context_->OMSetRenderTargets(1, &rtv_, nullptr);
    context_->ClearRenderTargetView(rtv_, clear);

    D3D11_VIEWPORT vp = { 0, 0, (float)width_, (float)height_, 0, 1 };
    context_->RSSetViewports(1, &vp);
    context_->RSSetState(raster_);

    const float blendFactor[4] = { 0, 0, 0, 0 };
    context_->OMSetBlendState(blend_, blendFactor, 0xFFFFFFFF);

    UINT stride = sizeof(Vertex), offset = 0;
    context_->IASetVertexBuffers(0, 1, &vb_, &stride, &offset);
    context_->IASetInputLayout(layout_);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vs_, nullptr, 0);
    context_->VSSetConstantBuffers(0, 1, &cb_);
    context_->PSSetShader(ps_, nullptr, 0);
    context_->PSSetSamplers(0, 1, &sampler_);

    offsetX_ = offsetY_ = 0;
    currentSrv_ = nullptr;
}

//-----------------------------------------------------------------------------
void Graphics::EndFrame()
{
    Flush();
    swapChain_->Present(1, 0); // 垂直同期あり
}

//-----------------------------------------------------------------------------
void Graphics::Flush()
{
    if (vertices_.empty()) return;

    D3D11_MAPPED_SUBRESOURCE mapped;
    if (SUCCEEDED(context_->Map(vb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
    {
        std::memcpy(mapped.pData, vertices_.data(), sizeof(Vertex) * vertices_.size());
        context_->Unmap(vb_, 0);
        context_->PSSetShaderResources(0, 1, &currentSrv_);
        context_->Draw((UINT)vertices_.size(), 0);
    }
    vertices_.clear();
}

//-----------------------------------------------------------------------------
void Graphics::PushQuad(ID3D11ShaderResourceView* srv, float x, float y, float w, float h,
                        float u0, float v0, float u1, float v1, const Color& c)
{
    // 画像が変わったら、それまでの分を先に描く
    if (srv != currentSrv_)
    {
        Flush();
        currentSrv_ = srv;
    }
    if (vertices_.size() + 6 > MAX_VERTICES) Flush();

    x += offsetX_;
    y += offsetY_;
    const Vertex lt = { x,     y,     u0, v0, c.r, c.g, c.b, c.a };
    const Vertex rt = { x + w, y,     u1, v0, c.r, c.g, c.b, c.a };
    const Vertex lb = { x,     y + h, u0, v1, c.r, c.g, c.b, c.a };
    const Vertex rb = { x + w, y + h, u1, v1, c.r, c.g, c.b, c.a };
    vertices_.push_back(lt); vertices_.push_back(rt); vertices_.push_back(lb);
    vertices_.push_back(rt); vertices_.push_back(rb); vertices_.push_back(lb);
}

//-----------------------------------------------------------------------------
void Graphics::DrawRect(float x, float y, float w, float h, const Color& c)
{
    PushQuad(whiteSrv_, x, y, w, h, 0, 0, 1, 1, c);
}

void Graphics::DrawRectOutline(float x, float y, float w, float h, float t, const Color& c)
{
    DrawRect(x, y, w, t, c);
    DrawRect(x, y + h - t, w, t, c);
    DrawRect(x, y + t, t, h - t * 2, c);
    DrawRect(x + w - t, y + t, t, h - t * 2, c);
}

void Graphics::DrawSprite(const Texture& tex, float x, float y, float w, float h,
                          const Color& c, bool flipX, float u0, float v0, float u1, float v1)
{
    if (!tex.srv) return;
    if (flipX) { float t = u0; u0 = u1; u1 = t; }
    PushQuad(tex.srv, x, y, w, h, u0, v0, u1, v1, c);
}

//-----------------------------------------------------------------------------
// 文字描画：5x7ドットのフォントを四角形の集まりとして描く
//-----------------------------------------------------------------------------
void Graphics::DrawString(float x, float y, const std::string& text, float scale, const Color& c)
{
    float cx = x;
    for (char ch : text)
    {
        if (ch == '\n') { cx = x; y += (Font::GLYPH_H + 3) * scale; continue; }

        const Font::Glyph* g = Font::Find(ch);
        if (g)
        {
            for (int row = 0; row < Font::GLYPH_H; ++row)
            {
                // 横に連続した点は1つの四角形にまとめて描く
                int col = 0;
                while (col < Font::GLYPH_W)
                {
                    if (g->rows[row][col] != '#') { ++col; continue; }
                    int start = col;
                    while (col < Font::GLYPH_W && g->rows[row][col] == '#') ++col;
                    DrawRect(cx + start * scale, y + row * scale, (col - start) * scale, scale, c);
                }
            }
        }
        cx += (Font::GLYPH_W + 1) * scale;
    }
}

float Graphics::MeasureString(const std::string& text, float scale) const
{
    size_t longest = 0, current = 0;
    for (char ch : text)
    {
        if (ch == '\n') { current = 0; continue; }
        if (++current > longest) longest = current;
    }
    if (longest == 0) return 0;
    return (longest * (Font::GLYPH_W + 1) - 1) * scale;
}

void Graphics::DrawStringCentered(float centerX, float y, const std::string& text, float scale, const Color& c)
{
    DrawString(centerX - MeasureString(text, scale) * 0.5f, y, text, scale, c);
}

//-----------------------------------------------------------------------------
// 画像読み込み（PNG / JPG / BMP など。Windows標準のWICを使用）
//-----------------------------------------------------------------------------
bool Graphics::LoadTexture(const wchar_t* path, Texture& out)
{
    IWICImagingFactory*    factory   = nullptr;
    IWICBitmapDecoder*     decoder   = nullptr;
    IWICBitmapFrameDecode* frame     = nullptr;
    IWICFormatConverter*   converter = nullptr;
    bool ok = false;

    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IWICImagingFactory, (void**)&factory);
    if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
    if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(hr)) hr = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                                  nullptr, 0.0, WICBitmapPaletteTypeCustom);
    UINT w = 0, h = 0;
    if (SUCCEEDED(hr)) hr = converter->GetSize(&w, &h);

    if (SUCCEEDED(hr))
    {
        std::vector<uint8_t> pixels((size_t)w * h * 4);
        hr = converter->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data());
        if (SUCCEEDED(hr))
        {
            D3D11_TEXTURE2D_DESC td = {};
            td.Width = w; td.Height = h;
            td.MipLevels = td.ArraySize = 1;
            td.Format    = DXGI_FORMAT_R8G8B8A8_UNORM;
            td.SampleDesc.Count = 1;
            td.Usage     = D3D11_USAGE_IMMUTABLE;
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA init = { pixels.data(), w * 4, 0 };
            ID3D11Texture2D* tex = nullptr;
            if (SUCCEEDED(device_->CreateTexture2D(&td, &init, &tex)))
            {
                if (SUCCEEDED(device_->CreateShaderResourceView(tex, nullptr, &out.srv)))
                {
                    out.width  = (int)w;
                    out.height = (int)h;
                    ok = true;
                }
                SafeRelease(tex);
            }
        }
    }

    SafeRelease(converter);
    SafeRelease(frame);
    SafeRelease(decoder);
    SafeRelease(factory);
    return ok;
}

void Graphics::ReleaseTexture(Texture& tex)
{
    SafeRelease(tex.srv);
    tex.width = tex.height = 0;
}
