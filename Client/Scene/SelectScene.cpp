//=============================================================================
// SelectScene.cpp
//=============================================================================
#include "SelectScene.h"
#include "SceneManager.h"
#include "TitleScene.h"
#include "GameScene.h"
#include "Core/UI.h"
#include "Render/FighterRenderer.h"
#include "Stage/StageList.h"
#include <vector>

void SelectScene::Init()
{
    if (!app_.ctx.notice.empty())
    {
        ShowNotice(app_.ctx.notice);
        app_.ctx.notice.clear();
    }
    addressText_ = app_.ctx.lastAddress;

    if (startInLobby_ && app_.conn.IsConnected()) ChangePhase(Phase::Lobby);
    else
    {
        app_.conn.Disconnect();
        ChangePhase(Phase::Browse);
    }
}

//-----------------------------------------------------------------------------
void SelectScene::ChangePhase(Phase next)
{
    phase_  = next;
    cursor_ = 0;

    switch (next)
    {
    case Phase::Browse:
        if (!app_.lan.IsRunning()) app_.lan.Start();
        break;
    case Phase::Address:
        app_.input.TakeTypedText(); // 古い入力を捨てる
        break;
    case Phase::Connecting:
        break;
    case Phase::Lobby:
        app_.lan.Stop();
        app_.conn.lobby.ready = false;
        if (app_.conn.HasState()) app_.conn.lobby.desiredStage = app_.conn.GetLatest().stageId;
        break;
    }
}

void SelectScene::BackToBrowse(const std::string& notice)
{
    app_.conn.Disconnect();
    if (!notice.empty()) ShowNotice(notice);
    ChangePhase(Phase::Browse);
}

void SelectScene::ShowNotice(const std::string& text)
{
    notice_      = text;
    noticeTimer_ = 60 * 5;
}

void SelectScene::ConnectTo(const std::string& address)
{
    app_.ctx.lastAddress = address;
    if (app_.conn.Connect(address, app_.ctx.playerName)) ChangePhase(Phase::Connecting);
    else ShowNotice(app_.conn.GetError());
}

//-----------------------------------------------------------------------------
void SelectScene::Update()
{
    ++timer_;
    if (noticeTimer_ > 0) --noticeTimer_;

    switch (phase_)
    {
    case Phase::Browse:     UpdateBrowse();     break;
    case Phase::Address:    UpdateAddress();    break;
    case Phase::Connecting: UpdateConnecting(); break;
    case Phase::Lobby:      UpdateLobby();      break;
    }
}

//--- サーバー一覧 ------------------------------------------------------------
void SelectScene::UpdateBrowse()
{
    app_.lan.Update();
    const Input& in = app_.input;
    const auto& servers = app_.lan.GetServers();
    const int count = (int)servers.size() + 2; // サーバーの数 + 「アドレス入力」+「戻る」
    cursor_ = UI::UpdateCursor(in, cursor_, count);

    if (in.MenuCancel())
    {
        app_.scenes->Change(std::make_unique<TitleScene>(app_));
        return;
    }
    if (!in.MenuDecide()) return;

    if (cursor_ < (int)servers.size())          ConnectTo(servers[cursor_].address.ToString());
    else if (cursor_ == (int)servers.size())    ChangePhase(Phase::Address);
    else app_.scenes->Change(std::make_unique<TitleScene>(app_));
}

//--- アドレスを手入力 ----------------------------------------------------------
void SelectScene::UpdateAddress()
{
    for (char c : app_.input.TakeTypedText())
    {
        if (c == '\b') { if (!addressText_.empty()) addressText_.pop_back(); continue; }
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        c == '.' || c == ':' || c == '-';
        if (ok && addressText_.size() < 40) addressText_ += c;
    }

    if (app_.input.MenuCancel()) { ChangePhase(Phase::Browse); return; }
    if (app_.input.IsPressed(Key::Enter) && !addressText_.empty()) ConnectTo(addressText_);
}

//--- 接続中 ------------------------------------------------------------------
void SelectScene::UpdateConnecting()
{
    ClientConnection& conn = app_.conn;
    if (conn.GetState() == ConnState::Error) { BackToBrowse(conn.GetError()); return; }
    if (conn.IsConnected() && conn.HasState()) { ChangePhase(Phase::Lobby); return; }
    if (app_.input.MenuCancel()) BackToBrowse("");
}

//--- ロビー ------------------------------------------------------------------
void SelectScene::UpdateLobby()
{
    ClientConnection& conn = app_.conn;
    if (!conn.IsConnected())
    {
        BackToBrowse(conn.GetError().empty() ? "CONNECTION LOST" : conn.GetError());
        return;
    }
    if (!conn.HasState()) return;

    const StateMsg& s = conn.GetLatest();
    const int me = s.yourSlot;

    // サーバーが試合を始めた → 自分が参加者ならゲームへ
    if (s.phase == RoomPhase::Match && s.slots[me].participant)
    {
        app_.scenes->Change(std::make_unique<GameScene>(app_));
        return;
    }

    const Input& in = app_.input;
    if (in.MenuCancel())
    {
        BackToBrowse("");
        return;
    }
    if (s.phase != RoomPhase::Lobby) return; // 他の人の試合が終わるのを待っている

    // 前の試合に向けた準備OKは無効
    if (conn.lobby.ready && conn.lobby.readyFor != s.matchCounter) conn.lobby.ready = false;

    // リーダーはステージを選べる
    if (s.leader == me && StageList::Count() > 1)
    {
        const int n = StageList::Count();
        int stage = conn.lobby.desiredStage;
        if (in.MenuLeft())  stage = (stage + n - 1) % n;
        if (in.MenuRight()) stage = (stage + 1) % n;
        conn.lobby.desiredStage = (uint8_t)stage;
    }

    if (in.MenuDecide())
    {
        conn.lobby.ready    = !conn.lobby.ready;
        conn.lobby.readyFor = s.matchCounter;
    }
}

//=============================================================================
// 描画
//=============================================================================
void SelectScene::Draw()
{
    Graphics& g = app_.gfx;
    UI::DrawGradient(g, Color(0.06f, 0.07f, 0.16f), Color(0.16f, 0.10f, 0.26f));

    // 斜めのライン模様
    for (int i = 0; i < 12; ++i)
        g.DrawRect((float)((i * 140 + timer_) % 1500) - 200, 0, 50, 720, Color(1, 1, 1, 0.02f));

    switch (phase_)
    {
    case Phase::Browse:     DrawBrowse();     break;
    case Phase::Address:    DrawAddress();    break;
    case Phase::Connecting: DrawConnecting(); break;
    case Phase::Lobby:      DrawLobby();      break;
    }

    if (noticeTimer_ > 0 && !notice_.empty())
        UI::DrawNotice(g, 612, notice_, Color(0.5f, 0.1f, 0.1f, 0.85f));
}

void SelectScene::DrawBrowse()
{
    Graphics& g = app_.gfx;
    g.DrawStringCentered(640, 60, "FIND SERVER", 7, Colors::Yellow);

    const auto& servers = app_.lan.GetServers();
    std::vector<std::string> items;
    for (const FoundServer& s : servers)
    {
        std::string item = s.name + "  " + std::to_string(s.players) + "/" + std::to_string(s.maxPlayers);
        if (s.phase == RoomPhase::Match) item += "  IN MATCH";
        items.push_back(item);
    }
    items.push_back("ENTER ADDRESS");
    items.push_back("BACK");

    if (servers.empty())
    {
        const std::string dots(1 + (timer_ / 20) % 3, '.');
        g.DrawStringCentered(640, 140, "SEARCHING FOR SERVERS ON THE NETWORK" + dots, 2, Color(0.8f, 0.8f, 0.9f));
    }
    else
    {
        g.DrawStringCentered(640, 140, "SERVERS FOUND: " + std::to_string(servers.size()), 2, Colors::Green);
    }

    UI::DrawMenu(g, items, cursor_, 640, 210, 3, 52, timer_);

    g.DrawStringCentered(640, 560, "START KnuckleLinkServer FIRST (SEE README)", 2, Color(0.6f, 0.6f, 0.7f));
    UI::DrawFooter(g, "W/S: SELECT     ENTER: CONNECT     ESC: BACK");
}

void SelectScene::DrawAddress()
{
    Graphics& g = app_.gfx;
    g.DrawStringCentered(640, 70, "SERVER ADDRESS", 6, Colors::Yellow);
    g.DrawStringCentered(640, 150, "TYPE THE ADDRESS SHOWN IN THE SERVER'S WINDOW", 2, Color(0.8f, 0.8f, 0.9f));

    UI::DrawPanel(g, 240, 250, 800, 100, Color(0, 0, 0, 0.6f), Colors::Yellow);
    std::string shown = addressText_;
    if ((timer_ / 20) % 2 == 0) shown += "_";
    g.DrawStringCentered(640, 282, shown.empty() ? " " : shown, 5, Colors::White);

    g.DrawStringCentered(640, 400, "SAME PC: 127.0.0.1", 2, Color(0.6f, 0.6f, 0.7f));
    g.DrawStringCentered(640, 430, "LAN: 192.168.0.10     CLOUD: example.com:50000", 2, Color(0.6f, 0.6f, 0.7f));

    UI::DrawFooter(g, "TYPE: ADDRESS     BACKSPACE: DELETE     ENTER: CONNECT     ESC: BACK");
}

void SelectScene::DrawConnecting()
{
    Graphics& g = app_.gfx;
    const std::string dots(1 + (timer_ / 20) % 3, '.');
    g.DrawStringCentered(640, 280, "CONNECTING" + dots, 6, Colors::Yellow);
    g.DrawStringCentered(640, 360, app_.conn.GetServerText(), 3, Colors::White);
    UI::DrawFooter(g, "ESC: CANCEL");
}

void SelectScene::DrawLobby()
{
    Graphics& g = app_.gfx;
    const ClientConnection& conn = app_.conn;
    if (!conn.HasState()) return;
    const StateMsg& s = conn.GetLatest();
    const int me = s.yourSlot;

    g.DrawStringCentered(640, 30, "LOBBY", 6, Colors::Yellow);
    g.DrawStringCentered(640, 86, "SERVER " + conn.GetServerText() + "   PING " + std::to_string(conn.GetRttMs()) + "MS",
                         2, Color(0.7f, 0.9f, 0.7f));

    // 4人分のパネル
    int connected = 0, ready = 0;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const SlotInfo& slot = s.slots[i];
        const float px = 40.0f + i * 305.0f;
        const Color col = Colors::Player[i];
        if (slot.connected) { ++connected; if (slot.ready) ++ready; }

        const Color border = !slot.connected ? Color(0.3f, 0.3f, 0.4f) : (slot.ready ? Colors::Green : col.Scaled(0.8f));
        UI::DrawPanel(g, px, 120, 285, 300, Color(0, 0, 0, slot.connected ? 0.45f : 0.2f), border);
        g.DrawString(px + 14, 134, "P" + std::to_string(i + 1), 3, col);
        if (i == me)       g.DrawString(px + 200, 134, "YOU", 3, Colors::Yellow);
        if (i == s.leader) g.DrawString(px + 60, 138, "LEADER", 2, Color(1.0f, 0.8f, 0.4f));

        if (!slot.connected)
        {
            g.DrawStringCentered(px + 142, 260, "EMPTY", 3, Color(0.4f, 0.4f, 0.5f));
            continue;
        }
        g.DrawStringCentered(px + 142, 172, slot.name, 2, Colors::White);

        Fighter preview;
        preview.Init(i, (int)px + 142, 360, (i % 2 == 0) ? 1 : -1);
        preview.stateTimer = timer_;
        if (slot.ready) preview.state = FighterState::Guard;
        FighterRenderer::Draw(g, preview, col, 0.9f);

        if (s.phase == RoomPhase::Match)
            g.DrawStringCentered(px + 142, 385, slot.participant ? "IN MATCH" : "WAITING", 2, Color(0.8f, 0.8f, 0.6f));
        else if (slot.ready)
            g.DrawStringCentered(px + 142, 385, "READY!", 3, Colors::Green);
        else if ((timer_ / 25) % 2 == 0)
            g.DrawStringCentered(px + 142, 385, i == me ? "PRESS ENTER" : "NOT READY", 2, Color(0.7f, 0.7f, 0.75f));
    }

    // ステージ
    const bool canChoose = (s.leader == me) && StageList::Count() > 1 && s.phase == RoomPhase::Lobby;
    std::string stage = StageList::GetName(s.stageId);
    if (canChoose) stage = "<  " + stage + "  >";
    g.DrawStringCentered(640, 436, "STAGE", 2, Color(0.7f, 0.7f, 0.8f));
    g.DrawStringCentered(640, 456, stage, 4, Colors::White);

    // 状況
    std::string status;
    Color statusColor = Colors::Yellow;
    if (s.phase == RoomPhase::Match)   status = "A MATCH IS IN PROGRESS. YOU WILL JOIN THE NEXT ONE.";
    else if (connected < 2)            status = "WAITING FOR PLAYERS... (2 TO 4 PLAYERS)";
    else
    {
        status = "READY " + std::to_string(ready) + " / " + std::to_string(connected) + "   (STARTS WHEN EVERYONE IS READY)";
        statusColor = Colors::Green;
    }
    g.DrawStringCentered(640, 500, status, 2, statusColor);

    // 操作説明
    UI::DrawPanel(g, 140, 530, 1000, 76, Color(0, 0, 0, 0.45f), Color(0.4f, 0.4f, 0.55f));
    g.DrawStringCentered(640, 542, "A/D: MOVE    SPACE: JUMP    CTRL: CROUCH    SHIFT: GUARD", 2, Colors::White);
    g.DrawStringCentered(640, 570, "LEFT CLICK: LEFT PUNCH (FAST)    RIGHT CLICK: RIGHT PUNCH (STRONG)", 2, Colors::White);

    UI::DrawFooter(g, canChoose ? "ENTER: READY     A/D: STAGE     ESC: LEAVE" : "ENTER: READY     ESC: LEAVE");
}
