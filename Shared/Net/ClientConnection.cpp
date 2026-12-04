//=============================================================================
// ClientConnection.cpp
//=============================================================================
#include "ClientConnection.h"
#include "Util/ByteStream.h"
#include "Util/Clock.h"

namespace
{
    constexpr uint32_t CONNECT_RETRY_MS   = 250;  // Connect を送り直す間隔（UDP なので届かないことがある）
    constexpr uint32_t CONNECT_TIMEOUT_MS = 5000;
}

//-----------------------------------------------------------------------------
bool ClientConnection::Connect(const std::string& address, const std::string& playerName)
{
    Disconnect();
    error_.clear();
    serverText_ = address;
    name_       = playerName;

    if (!NetAddress::Resolve(address, DEFAULT_PORT, server_))
    {
        Fail("ADDRESS NOT FOUND");
        return false;
    }
    if (!socket_.Open(0))
    {
        Fail("CANNOT OPEN SOCKET");
        return false;
    }
    serverText_ = server_.ToString();

    state_        = ConnState::Connecting;
    connectStart_ = NowMs();
    hasState_     = false;
    lastServerTick_ = 0;
    unacked_.clear();
    lobby = LobbyRequest();
    outSim_.Clear();
    inSim_.Clear();
    SendConnect();
    return true;
}

void ClientConnection::Disconnect()
{
    if (state_ == ConnState::Connected || state_ == ConnState::Connecting)
    {
        ByteWriter w;
        Protocol::WriteDisconnect(w);
        for (int i = 0; i < 3; ++i) socket_.SendTo(server_, w.Data(), (int)w.Size()); // 遅延なしで直接送る
    }
    socket_.Close();
    state_    = ConnState::Idle;
    slot_     = -1;
    hasState_ = false;
    unacked_.clear();
    outSim_.Clear();
    inSim_.Clear();
}

void ClientConnection::Fail(const std::string& message)
{
    socket_.Close();
    state_ = ConnState::Error;
    error_ = message;
    unacked_.clear();
}

void ClientConnection::SendConnect()
{
    ConnectMsg msg;
    msg.name = name_;
    ByteWriter w;
    Protocol::Write(w, msg);
    Send(w);
    lastConnectSend_ = NowMs();
}

//-----------------------------------------------------------------------------
void ClientConnection::Send(const ByteWriter& w)
{
    // いったん LagSimulator に預ける（遅延0なら Update/SendTick ですぐ送られる）
    outSim_.Push(server_, w.Data(), (int)w.Size(), NowMs());
    LagSimulator::Packet p;
    while (outSim_.Pop(NowMs(), p)) socket_.SendTo(p.address, p.data.data(), (int)p.data.size());
}

void ClientConnection::SetSimulatedLag(int rttMs)
{
    simLagMs_ = rttMs;
    outSim_.SetLagMs(rttMs / 2); // 行きと帰りに半分ずつ
    inSim_.SetLagMs(rttMs - rttMs / 2);
}

void ClientConnection::SetSimulatedLoss(int percent)
{
    simLossPercent_ = percent;
    outSim_.SetLossPercent(percent);
    inSim_.SetLossPercent(percent);
}

//-----------------------------------------------------------------------------
void ClientConnection::Update()
{
    if (state_ != ConnState::Connecting && state_ != ConnState::Connected) return;
    const uint32_t now = NowMs();

    // 遅延させていた送信パケットのうち、時間が来たものを送る
    LagSimulator::Packet p;
    while (outSim_.Pop(now, p)) socket_.SendTo(p.address, p.data.data(), (int)p.data.size());

    // 受信 → LagSimulator に預ける → 時間が来たものを処理
    uint8_t buffer[MAX_PACKET_SIZE];
    NetAddress from;
    for (int guard = 0; guard < 256; ++guard)
    {
        const int n = socket_.ReceiveFrom(from, buffer, sizeof(buffer));
        if (n <= 0) break;
        if (from != server_) continue; // サーバー以外からのパケットは無視
        inSim_.Push(from, buffer, n, now);
    }
    while (inSim_.Pop(now, p))
    {
        HandlePacket(p.data.data(), (int)p.data.size(), now);
        if (state_ != ConnState::Connecting && state_ != ConnState::Connected) return;
    }

    if (state_ == ConnState::Connecting)
    {
        if (now - connectStart_ > CONNECT_TIMEOUT_MS) { Fail("NO RESPONSE FROM SERVER"); return; }
        if (now - lastConnectSend_ >= CONNECT_RETRY_MS) SendConnect();
    }
    else if (now - lastHeard_ > TIMEOUT_MS)
    {
        Fail("SERVER NOT RESPONDING");
    }
}

void ClientConnection::HandlePacket(const uint8_t* data, int size, uint32_t now)
{
    ByteReader r(data, (size_t)size);
    PacketType type;
    if (!Protocol::ReadHeader(r, type)) return;

    switch (type)
    {
    case PacketType::Accept:
    {
        AcceptMsg msg;
        if (!Protocol::Read(r, msg)) return;
        if (state_ == ConnState::Connecting)
        {
            state_     = ConnState::Connected;
            slot_      = msg.slot;
            lastHeard_ = now;
        }
        break;
    }
    case PacketType::Reject:
    {
        RejectMsg msg;
        if (!Protocol::Read(r, msg)) return;
        Fail(msg.reason == RejectReason::VersionMismatch ? "GAME VERSION MISMATCH" : "SERVER IS FULL");
        break;
    }
    case PacketType::State:
    {
        StateMsg msg;
        if (!Protocol::Read(r, msg)) return;
        OnState(msg, now);
        break;
    }
    case PacketType::Disconnect:
        Fail("SERVER CLOSED THE CONNECTION");
        break;
    default:
        break;
    }
}

void ClientConnection::OnState(const StateMsg& s, uint32_t now)
{
    // Accept が消えても、状態が届けば接続できている
    if (state_ == ConnState::Connecting)
    {
        state_ = ConnState::Connected;
        slot_  = s.yourSlot;
    }
    lastHeard_ = now;

    // 順番が入れ替わって届いた古い状態は捨てる
    if (hasState_ && (int32_t)(s.serverTick - lastServerTick_) <= 0) return;

    // パケットロス率（試合中は毎フレーム送られてくるので、抜けた番号の数で分かる）
    if (hasState_ && s.phase == RoomPhase::Match && latest_.phase == RoomPhase::Match)
    {
        lossExpected_ += (int)(s.serverTick - lastServerTick_);
        lossReceived_ += 1;
        if (lossExpected_ >= 120)
        {
            lossPercent_  = 100 - lossReceived_ * 100 / lossExpected_;
            lossExpected_ = lossReceived_ = 0;
        }
    }

    lastServerTick_ = s.serverTick;
    latest_   = s;
    hasState_ = true;
    slot_     = s.yourSlot;
    ++stateSerial_;

    // 往復時間：自分が送った時刻がサーバーから返ってくるまで（なめらかにする）
    if (s.echoTime != 0)
    {
        const int sample = (int)(now - s.echoTime);
        if (sample >= 0 && sample < 5000) rttMs_ = (rttMs_ == 0) ? sample : (rttMs_ * 7 + sample) / 8;
    }

    // サーバーが使い終わった入力は、もう送らなくてよい
    while (!unacked_.empty() && unacked_.front().seq <= s.ackSeq) unacked_.pop_front();
}

//-----------------------------------------------------------------------------
uint32_t ClientConnection::PushInput(uint8_t bits)
{
    const uint32_t seq = nextSeq_++;
    unacked_.push_back(SentInput{ seq, bits });
    while (unacked_.size() > 120) unacked_.pop_front(); // 返事が来なさすぎる時は古いものを諦める
    return seq;
}

void ClientConnection::SendTick()
{
    if (state_ != ConnState::Connected) return;

    InputMsg msg;
    msg.clientTime   = NowMs();
    if (msg.clientTime == 0) msg.clientTime = 1; // 0 は「未送信」の意味で使うので避ける
    msg.ready        = lobby.ready;
    msg.readyFor     = lobby.readyFor;
    msg.desiredStage = lobby.desiredStage;

    // 確認されていない入力のうち、新しいものから最大 MAX_INPUTS_PER_PACKET 個を送る
    // （パケットが1つ消えても、次のパケットに同じ入力が入っているので届く）
    const size_t count = unacked_.size() < (size_t)MAX_INPUTS_PER_PACKET ? unacked_.size() : (size_t)MAX_INPUTS_PER_PACKET;
    const size_t start = unacked_.size() - count;
    msg.count = (uint8_t)count;
    for (size_t i = 0; i < count; ++i) msg.bits[i] = unacked_[start + i].bits;
    msg.lastSeq = count > 0 ? unacked_.back().seq : 0;

    ByteWriter w;
    Protocol::Write(w, msg);
    Send(w);
}
