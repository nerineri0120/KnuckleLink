//=============================================================================
// NetworkTests.cpp
// サーバー(Room)とクライアント予測(Predictor)を、悪い回線の上で動かすテスト
//
//  1. NetSim_*   … 本物のソケットを使わず、時間も仮想にして「遅延100ms・ロス10%」を再現する
//                  （毎回同じ結果になるので、CI でも安定して動く）
//  2. Loopback_* … 本物のサーバーを別スレッドで起動し、127.0.0.1 の UDP で接続する
//=============================================================================
#include "TestFramework.h"
#include "Game/InputBits.h"
#include "Net/ClientConnection.h"
#include "Net/LagSimulator.h"
#include "Net/Protocol.h"
#include "Room.h"
#include "Server.h"
#include "Sync/Predictor.h"
#include "Util/ByteStream.h"
#include <chrono>
#include <deque>
#include <thread>

using namespace FP;

namespace
{
    // 自分のキャラを相手に近づけて、ジャブを打ち続ける
    uint8_t AttackScript(const World& w, int me, int target, int frame)
    {
        const Fighter& a = w.GetFighter(me);
        const Fighter& b = w.GetFighter(target);
        const int dx = b.x - a.x;
        if (dx > 100 * FIX)  return BTN_RIGHT;
        if (dx < -100 * FIX) return BTN_LEFT;
        return (frame % 20) < 2 ? BTN_LPUNCH : 0;
    }

    //=========================================================================
    // 仮想クライアント（ClientConnection と同じことを、仮想の時間でやる）
    //=========================================================================
    struct VirtualClient
    {
        int          slot = -1;
        LagSimulator up, down;          // クライアント→サーバー / サーバー→クライアント
        StateMsg     latest;
        bool         hasState = false;
        bool         inMatch  = false;
        bool         matchDone = false;
        uint16_t     matchCounter = 0;
        Predictor    predictor;
        std::deque<std::pair<uint32_t, uint8_t>> unacked;
        uint32_t     nextSeq = 1;
        int          frame = 0;
        int          totalCorrections = 0;

        void ReceiveStates(uint32_t now)
        {
            LagSimulator::Packet p;
            while (down.Pop(now, p))
            {
                ByteReader r(p.data.data(), p.data.size());
                PacketType type;
                StateMsg s;
                if (!Protocol::ReadHeader(r, type) || type != PacketType::State || !Protocol::Read(r, s)) continue;
                if (hasState && (int32_t)(s.serverTick - latest.serverTick) <= 0) continue; // 古い
                latest   = s;
                hasState = true;
                while (!unacked.empty() && unacked.front().first <= s.ackSeq) unacked.pop_front();

                if (!inMatch && s.phase == RoomPhase::Match && s.slots[slot].participant)
                {
                    inMatch = true;
                    matchCounter = s.matchCounter;
                    predictor.Start(s.world, slot);
                }
                else if (inMatch && (s.phase == RoomPhase::Lobby || s.matchCounter != matchCounter))
                {
                    inMatch = false;
                    matchDone = true;
                    totalCorrections = predictor.GetCorrectionCount();
                }
                else if (inMatch && s.hasWorld)
                {
                    uint8_t bits[MAX_PLAYERS];
                    for (int i = 0; i < MAX_PLAYERS; ++i) bits[i] = s.slots[i].lastBits;
                    predictor.OnServerState(s.world, s.ackSeq, bits);
                }
            }
        }

        void SendInput(uint32_t now, uint8_t (*script)(const World&, int, int), bool ready)
        {
            InputMsg msg;
            msg.clientTime = now + 1;
            msg.ready      = ready;
            msg.readyFor   = hasState ? latest.matchCounter : 0;
            if (inMatch)
            {
                const uint8_t bits = script(predictor.GetPredicted(), slot, frame++);
                const uint32_t seq = nextSeq++;
                unacked.push_back({ seq, bits });
                predictor.LocalTick(seq, bits);
            }
            const size_t count = unacked.size() < (size_t)MAX_INPUTS_PER_PACKET ? unacked.size() : (size_t)MAX_INPUTS_PER_PACKET;
            const size_t start = unacked.size() - count;
            msg.count = (uint8_t)count;
            for (size_t i = 0; i < count; ++i) msg.bits[i] = unacked[start + i].second;
            msg.lastSeq = count ? unacked.back().first : 0;

            ByteWriter w;
            Protocol::Write(w, msg);
            up.Push(NetAddress(), w.Data(), (int)w.Size(), now);
        }
    };

    uint8_t ScriptAttackP2(const World& w, int me, int frame) { return AttackScript(w, me, 1, frame); }
    uint8_t ScriptIdle(const World&, int, int)                { return 0; }
    uint8_t ScriptRandom(const World&, int me, int frame)
    {
        uint32_t s = (uint32_t)(frame * 7919 + me * 104729);
        s = s * 1103515245u + 12345u;
        return (uint8_t)((s >> 16) & 0x7F);
    }

    struct SimResult
    {
        bool finished = false;
        int  winner = -2;
        int  corrections[2] = {};
        int  dropped0 = 0, starved0 = 0;
    };

    // サーバー1つ＋クライアント2つを、往復 rttMs・ロス lossPct の回線で動かす
    SimResult RunSimulation(int rttMs, int lossPct,
                            uint8_t (*script0)(const World&, int, int),
                            uint8_t (*script1)(const World&, int, int))
    {
        Room room;
        VirtualClient clients[2];
        for (VirtualClient& c : clients)
        {
            c.slot = room.AddPlayer("BOT");
            c.up.SetLagMs(rttMs / 2);   c.up.SetLossPercent(lossPct);
            c.down.SetLagMs(rttMs / 2); c.down.SetLossPercent(lossPct);
        }

        SimResult result;
        for (int tick = 0; tick < 60 * 120; ++tick) // 最大2分（仮想時間）
        {
            const uint32_t now = (uint32_t)(tick * 1000 / TICK_RATE);

            // サーバー：届いた入力を処理 → 1フレーム進める → 状態を送る
            for (VirtualClient& c : clients)
            {
                LagSimulator::Packet p;
                while (c.up.Pop(now, p))
                {
                    ByteReader r(p.data.data(), p.data.size());
                    PacketType type;
                    InputMsg msg;
                    if (Protocol::ReadHeader(r, type) && type == PacketType::Input && Protocol::Read(r, msg))
                        room.OnInput(c.slot, msg);
                }
            }
            room.Tick();
            if (room.GetPhase() == RoomPhase::Match)
            {
                result.dropped0 = room.GetDroppedInputs(0);
                result.starved0 = room.GetStarvedTicks(0);
            }
            for (VirtualClient& c : clients)
            {
                StateMsg s;
                room.BuildState(c.slot, s);
                ByteWriter w;
                Protocol::Write(w, s);
                c.down.Push(NetAddress(), w.Data(), (int)w.Size(), now);
            }

            // クライアント
            clients[0].ReceiveStates(now);
            clients[1].ReceiveStates(now);
            clients[0].SendInput(now, script0, !clients[0].matchDone);
            clients[1].SendInput(now, script1, !clients[1].matchDone);

            if (clients[0].matchDone && clients[1].matchDone)
            {
                result.finished = true;
                result.winner = clients[0].latest.lastWinner;
                result.corrections[0] = clients[0].totalCorrections;
                result.corrections[1] = clients[1].totalCorrections;
                break;
            }
        }
        if (!result.finished)
        {
            result.corrections[0] = clients[0].predictor.GetCorrectionCount();
            result.corrections[1] = clients[1].predictor.GetCorrectionCount();
        }
        return result;
    }
}

//=============================================================================
// 仮想ネットワークのテスト
//=============================================================================
TEST(NetSim_PerfectNetwork)
{
    const SimResult r = RunSimulation(0, 0, ScriptAttackP2, ScriptIdle);
    CHECK(r.finished);
    CHECK_EQ(r.winner, 0);
    CHECK_EQ(r.dropped0, 0);
}

TEST(NetSim_LagAndLoss_PredictionStaysCorrect)
{
    // 往復100ms・ロス10%。相手が動かない時、自分の予測はほぼ外れないはず
    const SimResult r = RunSimulation(100, 10, ScriptAttackP2, ScriptIdle);
    std::printf("    corrections: me %d / opponent view %d   server starved %d dropped %d\n",
                r.corrections[0], r.corrections[1], r.starved0, r.dropped0);
    CHECK(r.finished);
    CHECK_EQ(r.winner, 0);       // 入力が1つも失われていなければ、オフラインと同じ結末になる
    CHECK_EQ(r.dropped0, 0);     // 入力の取りこぼしなし（同じ入力を何度も送っているため）
    CHECK(r.corrections[0] <= 3);
}

TEST(NetSim_BothPlayersRandom)
{
    // 両方がでたらめに動き回る（相手の動きの予測は外れる）。止まったり壊れたりしないことを確認
    const SimResult r = RunSimulation(150, 5, ScriptRandom, ScriptRandom);
    std::printf("    finished %d  corrections: P1 %d / P2 %d  server starved %d dropped %d\n",
                r.finished ? 1 : 0, r.corrections[0], r.corrections[1], r.starved0, r.dropped0);
    CHECK_EQ(r.dropped0, 0);
}

TEST(Room_LobbyRules)
{
    Room room;
    CHECK_EQ(room.AddPlayer("A"), 0);
    CHECK_EQ(room.AddPlayer("B"), 1);
    CHECK_EQ(room.AddPlayer("C"), 2);
    CHECK_EQ(room.AddPlayer("D"), 3);
    CHECK_EQ(room.AddPlayer("E"), -1); // 満員

    InputMsg ready;
    ready.ready = true;
    ready.readyFor = 0;
    room.OnInput(0, ready);
    room.OnInput(1, ready);
    room.OnInput(2, ready);
    room.Tick();
    CHECK(room.GetPhase() == RoomPhase::Lobby); // 1人準備できていない

    InputMsg stale = ready;
    stale.readyFor = 5; // 別の試合に向けた準備OKは数えない
    room.OnInput(3, stale);
    room.Tick();
    CHECK(room.GetPhase() == RoomPhase::Lobby);

    room.RemovePlayer(3); // 準備していない人が抜けた → 残り全員準備OK
    room.Tick();
    CHECK(room.GetPhase() == RoomPhase::Match);

    StateMsg s;
    room.BuildState(1, s);
    CHECK(s.hasWorld);
    CHECK(s.slots[0].participant && s.slots[1].participant && s.slots[2].participant);
    CHECK(!s.slots[3].connected);

    // 試合中に新しく入った人は次の試合から
    CHECK_EQ(room.AddPlayer("F"), 3);
    room.BuildState(3, s);
    CHECK(!s.slots[3].participant);
}

TEST(Room_InputQueueKeepsPresses)
{
    Room room;
    room.AddPlayer("A");
    room.AddPlayer("B");
    InputMsg ready;
    ready.ready = true;
    room.OnInput(0, ready);
    room.OnInput(1, ready);
    room.Tick();
    CHECK(room.GetPhase() == RoomPhase::Match);

    // 開始演出が終わるまで進める（この間は入力が届いていない）
    while (room.GetWorld().InIntro()) room.Tick();

    // 一度に大量の入力が届いた（溜まりすぎ）→ 古いものは捨てるが「押した瞬間」は残す
    InputMsg burst;
    burst.count   = 20;
    burst.lastSeq = 20;
    for (int i = 0; i < 20; ++i) burst.bits[i] = 0;
    burst.bits[2] = BTN_JUMP; // 捨てられる側に入っているジャンプ
    room.OnInput(0, burst);
    CHECK_EQ(room.GetDroppedInputs(0), 20 - Room::MAX_QUEUE);

    // 捨てられた入力のジャンプが、残った入力に引き継がれている
    bool jumped = false;
    for (int i = 0; i < 4; ++i)
    {
        room.Tick();
        if (!room.GetWorld().GetFighter(0).onGround) jumped = true;
    }
    CHECK(jumped);
}

//=============================================================================
// 本物の UDP（127.0.0.1）を使ったテスト
//=============================================================================
TEST(Loopback_RealServerAndClients)
{
    ServerConfig config;
    config.port = 50555;
    config.name = "TEST";
    config.lanBeacon = false;

    Server server;
    if (!server.Start(config))
    {
        CHECK(false);
        return;
    }
    std::thread serverThread([&] { server.Run(); });

    ClientConnection a, b;
    CHECK(a.Connect("127.0.0.1:50555", "ALICE"));
    CHECK(b.Connect("127.0.0.1:50555", "BOB"));

    Predictor predictor;
    bool inMatch = false;
    int matchFrames = 0;
    int startX = 0;
    for (int loop = 0; loop < 60 * 15 && matchFrames < 220; ++loop)
    {
        a.Update();
        b.Update();

        if (a.HasState() && b.HasState())
        {
            const StateMsg& s = a.GetLatest();
            a.lobby.ready = b.lobby.ready = true;
            a.lobby.readyFor = s.matchCounter;
            b.lobby.readyFor = b.GetLatest().matchCounter;

            if (!inMatch && s.phase == RoomPhase::Match)
            {
                inMatch = true;
                predictor.Start(s.world, a.GetSlot());
                startX = s.world.GetFighter(a.GetSlot()).x;
            }
            static uint32_t lastSerial = 0;
            if (inMatch && a.GetStateSerial() != lastSerial && s.hasWorld)
            {
                uint8_t bits[MAX_PLAYERS];
                for (int i = 0; i < MAX_PLAYERS; ++i) bits[i] = s.slots[i].lastBits;
                predictor.OnServerState(s.world, s.ackSeq, bits);
                lastSerial = a.GetStateSerial();
            }
            if (inMatch)
            {
                const uint8_t bits = BTN_RIGHT; // A は右へ歩き続ける。B は何もしない
                predictor.LocalTick(a.PushInput(bits), bits);
                ++matchFrames;
            }
        }
        a.SendTick();
        b.SendTick();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    CHECK(inMatch);
    CHECK(a.GetSlot() != b.GetSlot());
    CHECK(a.GetLatest().slots[b.GetSlot()].name == "BOB");
    const int slot = a.GetSlot() >= 0 ? a.GetSlot() : 0;
    // サーバーが A の入力で A を動かした（=入力が届いている）
    CHECK(predictor.GetAuthoritative().GetFighter(slot).x != startX);
    std::printf("    rtt %d ms, corrections %d, pending %d\n",
                a.GetRttMs(), predictor.GetCorrectionCount(), predictor.GetPendingCount());
    CHECK(predictor.GetCorrectionCount() <= 5);

    a.Disconnect();
    b.Disconnect();
    server.Stop();
    serverThread.join();
    server.Shutdown();
}
