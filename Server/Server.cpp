//=============================================================================
// Server.cpp
//=============================================================================
#include "Server.h"
#include "Log.h"
#include "Util/ByteStream.h"
#include "Util/Clock.h"
#include <chrono>
#include <thread>

namespace
{
    constexpr int      LOBBY_SEND_INTERVAL = 3;    // ロビー中は3フレームに1回（20回/秒）送る
    constexpr uint32_t BEACON_INTERVAL_MS  = 1000;
}

//-----------------------------------------------------------------------------
bool Server::Start(const ServerConfig& config)
{
    config_ = config;
    if (!socket_.Open(config.port))
    {
        Log::Error("cannot open UDP port " + std::to_string(config.port) + " (already in use?)");
        return false;
    }
    if (config.lanBeacon && beaconSocket_.Open(0))
        beaconSocket_.EnableBroadcast();

    room_.onLog = [](const std::string& text) { Log::Info(text); };

    Log::Info("KNUCKLE LINK SERVER  \"" + config.name + "\"  protocol v" + std::to_string(PROTOCOL_VERSION));
    Log::Info("listening on UDP port " + std::to_string(config.port) + "  (" + std::to_string(TICK_RATE) + " ticks/sec)");
    for (const std::string& ip : GetLocalAddresses())
        Log::Info("  address: " + ip + ":" + std::to_string(config.port));
    running_ = true;
    return true;
}

//-----------------------------------------------------------------------------
// メインループ：1/60秒ごとに1フレーム
//-----------------------------------------------------------------------------
void Server::Run()
{
    using clock = std::chrono::steady_clock;
    const auto tickDuration = std::chrono::microseconds(1000000 / TICK_RATE);
    auto nextTick = clock::now();
    uint32_t lastStats = NowMs();

    while (running_)
    {
        const uint32_t now = NowMs();
        ReceivePackets(now);
        CheckTimeouts(now);
        room_.Tick();
        SendStates();
        SendBeacon(now);

        // 1分ごとに通信量を表示
        if (now - lastStats >= 60000)
        {
            Log::Info("stats: players " + std::to_string(room_.GetPlayerCount()) +
                      "  sent " + std::to_string(bytesSent_ / 1024) + " KB" +
                      "  received " + std::to_string(bytesRecv_ / 1024) + " KB");
            lastStats = now;
        }

        // 次のフレームの時刻まで待つ（処理が遅れた時は追いつこうとしすぎない）
        nextTick += tickDuration;
        const auto current = clock::now();
        if (nextTick < current - tickDuration * 5) nextTick = current;
        // 受信を早く拾うため、少しずつ寝ながら次のフレームを待つ
        while (running_ && clock::now() < nextTick)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void Server::Shutdown()
{
    ByteWriter w;
    Protocol::WriteDisconnect(w);
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (!clients_[i].active) continue;
        for (int k = 0; k < 3; ++k) Send(clients_[i].address, w); // UDP なので念のため3回
    }
    socket_.Close();
    beaconSocket_.Close();
    Log::Info("server stopped");
}

//-----------------------------------------------------------------------------
void Server::ReceivePackets(uint32_t now)
{
    uint8_t buffer[MAX_PACKET_SIZE];
    NetAddress from;
    for (int guard = 0; guard < 1000; ++guard) // 1フレームで読みすぎない
    {
        const int n = socket_.ReceiveFrom(from, buffer, sizeof(buffer));
        if (n <= 0) break;
        bytesRecv_ += (uint64_t)n;
        HandlePacket(from, buffer, n, now);
    }
}

void Server::HandlePacket(const NetAddress& from, const uint8_t* data, int size, uint32_t now)
{
    ByteReader r(data, (size_t)size);
    PacketType type;
    if (!Protocol::ReadHeader(r, type)) return; // 関係ないパケット

    const int slot = FindClient(from);
    if (slot >= 0) clients_[slot].lastHeard = now;

    switch (type)
    {
    case PacketType::Connect:
    {
        ConnectMsg msg;
        if (!Protocol::Read(r, msg)) return;

        ByteWriter w;
        if (slot >= 0)
        {
            // もう接続済み（Accept が届かずに再送してきた）→ もう一度 Accept を送る
            Protocol::Write(w, AcceptMsg{ (uint8_t)slot });
            Send(from, w);
            return;
        }
        if (msg.version != PROTOCOL_VERSION)
        {
            Log::Info("reject " + from.ToString() + ": version " + std::to_string(msg.version));
            RejectMsg rej; rej.reason = RejectReason::VersionMismatch;
            Protocol::Write(w, rej);
            Send(from, w);
            return;
        }
        const int newSlot = room_.AddPlayer(msg.name);
        if (newSlot < 0)
        {
            RejectMsg rej; rej.reason = RejectReason::Full;
            Protocol::Write(w, rej);
            Send(from, w);
            return;
        }
        clients_[newSlot].active    = true;
        clients_[newSlot].address   = from;
        clients_[newSlot].lastHeard = now;
        Log::Info("      from " + from.ToString());
        Protocol::Write(w, AcceptMsg{ (uint8_t)newSlot });
        Send(from, w);
        break;
    }

    case PacketType::Input:
    {
        if (slot < 0) return; // 接続していない相手からの入力は無視
        InputMsg msg;
        if (Protocol::Read(r, msg)) room_.OnInput(slot, msg);
        break;
    }

    case PacketType::Disconnect:
        if (slot >= 0) DropClient(slot, "disconnected");
        break;

    default:
        break;
    }
}

//-----------------------------------------------------------------------------
void Server::CheckTimeouts(uint32_t now)
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (clients_[i].active && now - clients_[i].lastHeard > TIMEOUT_MS)
            DropClient(i, "timed out");
    }
}

void Server::DropClient(int slot, const char* reason)
{
    Log::Info(std::string("      ") + clients_[slot].address.ToString() + " " + reason);
    room_.RemovePlayer(slot);
    clients_[slot] = Client();
}

int Server::FindClient(const NetAddress& addr) const
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
        if (clients_[i].active && clients_[i].address == addr) return i;
    return -1;
}

//-----------------------------------------------------------------------------
void Server::SendStates()
{
    // 試合中は毎フレーム、ロビー中は少し間引いて送る
    if (room_.GetPhase() == RoomPhase::Lobby && room_.GetTick() % LOBBY_SEND_INTERVAL != 0) return;

    StateMsg state;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (!clients_[i].active) continue;
        room_.BuildState(i, state);
        ByteWriter w;
        Protocol::Write(w, state);
        Send(clients_[i].address, w);
    }
}

void Server::SendBeacon(uint32_t now)
{
    if (!beaconSocket_.IsOpen()) return;
    if (lastBeacon_ != 0 && now - lastBeacon_ < BEACON_INTERVAL_MS) return;
    lastBeacon_ = now;

    BeaconMsg msg;
    msg.port    = config_.port;
    msg.name    = config_.name;
    msg.players = (uint8_t)room_.GetPlayerCount();
    msg.phase   = room_.GetPhase();
    ByteWriter w;
    Protocol::Write(w, msg);
    beaconSocket_.SendTo(NetAddress::Broadcast(DISCOVERY_PORT), w.Data(), (int)w.Size());
    beaconSocket_.SendTo(NetAddress::Loopback(DISCOVERY_PORT), w.Data(), (int)w.Size()); // 同じPCのクライアント用
}

void Server::Send(const NetAddress& to, const ByteWriter& w)
{
    if (socket_.SendTo(to, w.Data(), (int)w.Size())) bytesSent_ += w.Size();
}
