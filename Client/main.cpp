//=============================================================================
// main.cpp（クライアント）
// ウィンドウ作成とメインループ
//=============================================================================
#include "Core/App.h"
#include "Scene/SceneManager.h"
#include "Scene/TitleScene.h"
#include "Net/Protocol.h"
#include <imm.h>
#include <objbase.h>
#include <timeapi.h>

#ifdef _MSC_VER
#pragma comment(lib, "imm32.lib")
#pragma comment(lib, "winmm.lib")
#endif

namespace
{
    App* g_app = nullptr;

    //-------------------------------------------------------------------------
    // Shift を5回押す / 長押しすると出る「固定キー」「フィルターキー」の確認画面を
    // ゲーム中だけ出ないようにする（Shift をガードに使うため）。終了時に元へ戻す。
    //-------------------------------------------------------------------------
    STICKYKEYS g_oldSticky = {};
    FILTERKEYS g_oldFilter = {};

    void DisableAccessibilityShortcuts()
    {
        g_oldSticky.cbSize = sizeof(STICKYKEYS);
        g_oldFilter.cbSize = sizeof(FILTERKEYS);
        SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof(STICKYKEYS), &g_oldSticky, 0);
        SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof(FILTERKEYS), &g_oldFilter, 0);

        STICKYKEYS sk = g_oldSticky;
        if ((sk.dwFlags & SKF_STICKYKEYSON) == 0)
        {
            sk.dwFlags &= ~(SKF_HOTKEYACTIVE | SKF_CONFIRMHOTKEY);
            SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &sk, 0);
        }
        FILTERKEYS fk = g_oldFilter;
        if ((fk.dwFlags & FKF_FILTERKEYSON) == 0)
        {
            fk.dwFlags &= ~(FKF_HOTKEYACTIVE | FKF_CONFIRMHOTKEY);
            SystemParametersInfoW(SPI_SETFILTERKEYS, sizeof(FILTERKEYS), &fk, 0);
        }
    }

    void RestoreAccessibilityShortcuts()
    {
        SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &g_oldSticky, 0);
        SystemParametersInfoW(SPI_SETFILTERKEYS, sizeof(FILTERKEYS), &g_oldFilter, 0);
    }

    // サーバーに送る名前（PC名を使う）
    std::string MakePlayerName()
    {
        char name[64] = {};
        DWORD size = sizeof(name);
        if (!GetComputerNameA(name, &size)) return "PLAYER";
        return Protocol::SanitizeName(name);
    }

    //-------------------------------------------------------------------------
    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_CHAR:
            if (g_app) g_app->input.OnChar((wchar_t)wp);
            return 0;
        case WM_LBUTTONDOWN:
            if (g_app) g_app->input.OnMouseDown(0);
            return 0;
        case WM_RBUTTONDOWN:
            if (g_app) g_app->input.OnMouseDown(1);
            return 0;
        case WM_SYSKEYDOWN:
            if (wp == VK_F10) return 0; // F10 でメニューに入ってゲームが止まるのを防ぐ
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

//-----------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); // 画像読み込み(WIC)用
    timeBeginPeriod(1);                                // Sleep の精度を上げる
    DisableAccessibilityShortcuts();

    // --- ウィンドウ作成 ---
    WNDCLASSEXW wc = {};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon         = LoadIcon(nullptr, IDI_APPLICATION);
    wc.lpszClassName = L"KnuckleLinkWindow";
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
    AdjustWindowRect(&rc, style, FALSE);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"KNUCKLE LINK", style,
                                CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                                nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) return 1;

    // 日本語入力(IME)をこのウィンドウでは無効にする（キー操作が取られないように）
    ImmAssociateContext(hwnd, nullptr);

    // --- 初期化 ---
    App app;
    g_app    = &app;
    app.hwnd = hwnd;
    app.ctx.playerName = MakePlayerName();

    if (!app.gfx.Init(hwnd, SCREEN_WIDTH, SCREEN_HEIGHT))
    {
        MessageBoxW(hwnd, L"DirectX11 の初期化に失敗しました。", L"エラー", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!NetStartup())
    {
        MessageBoxW(hwnd, L"Winsock の初期化に失敗しました。", L"エラー", MB_OK | MB_ICONERROR);
        return 1;
    }

    SceneManager scenes;
    app.scenes = &scenes;
    scenes.Change(std::make_unique<TitleScene>(app));

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    // --- メインループ（ゲームの更新はサーバーと同じ 1/60 秒ごと）---
    LARGE_INTEGER freq, prev, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);
    const double step = 1.0 / TICK_RATE;
    double accumulator = 0;

    MSG msg = {};
    bool running = true;
    while (running)
    {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT) { running = false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        QueryPerformanceCounter(&now);
        accumulator += (double)(now.QuadPart - prev.QuadPart) / freq.QuadPart;
        prev = now;
        if (accumulator > 0.25) accumulator = 0.25; // ウィンドウをドラッグして止まった時など

        bool updated = false;
        while (accumulator >= step)
        {
            app.input.Update(hwnd);
            app.conn.Update();         // 受信
            scenes.Update();           // ゲームの処理（入力の登録もここ）
            app.conn.SendTick();       // 送信（毎フレーム1回）
            app.input.TakeTypedText(); // 使われなかった文字入力は捨てる
            accumulator -= step;
            updated = true;

            if (app.quitRequested) { running = false; break; }
        }
        if (!running) break;

        if (updated)
        {
            app.gfx.BeginFrame(Colors::Black);
            scenes.Draw();
            app.gfx.EndFrame();
        }
        else
        {
            Sleep(1);
        }
    }

    // --- 終了処理 ---
    scenes.Clear();
    app.conn.Disconnect();
    app.lan.Stop();
    NetShutdown();
    app.gfx.Uninit();
    g_app = nullptr;
    if (IsWindow(hwnd)) DestroyWindow(hwnd);

    RestoreAccessibilityShortcuts();
    timeEndPeriod(1);
    CoUninitialize();
    return 0;
}
