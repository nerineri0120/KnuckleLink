//=============================================================================
// Room.cpp
//=============================================================================
#include "Room.h"
#include "Game/InputBits.h"
#include "Stage/StageList.h"

//-----------------------------------------------------------------------------
int Room::AddPlayer(const std::string& name)
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (players_[i].connected) continue;
        players_[i] = Player();
        players_[i].connected = true;
        players_[i].name      = name;
        Log("JOIN  slot " + std::to_string(i + 1) + " \"" + name + "\"" +
            (phase_ == RoomPhase::Match ? " (waiting for next match)" : ""));
        return i;
    }
    return -1;
}

void Room::RemovePlayer(int slot)
{
    if (!IsConnected(slot)) return;
    Log("LEAVE slot " + std::to_string(slot + 1) + " \"" + players_[slot].name + "\"");
    if (phase_ == RoomPhase::Match && players_[slot].participant)
        world_.RemoveFighter(slot); // 試合中なら、そのキャラを取り除く
    players_[slot] = Player();
}

int Room::GetPlayerCount() const
{
    int n = 0;
    for (const Player& p : players_) if (p.connected) ++n;
    return n;
}

int Room::GetLeader() const
{
    for (int i = 0; i < MAX_PLAYERS; ++i) if (players_[i].connected) return i;
    return -1;
}

//-----------------------------------------------------------------------------
// クライアントから入力が届いた
//-----------------------------------------------------------------------------
void Room::OnInput(int slot, const InputMsg& msg)
{
    if (!IsConnected(slot)) return;
    Player& p = players_[slot];

    p.echoTime     = msg.clientTime;
    p.ready        = msg.ready;
    p.readyFor     = msg.readyFor;
    p.desiredStage = msg.desiredStage;

    if (msg.count == 0) return;

    const bool useInputs = (phase_ == RoomPhase::Match && p.participant);
    const uint32_t firstSeq = msg.lastSeq - msg.count + 1;
    for (int k = 0; k < msg.count; ++k)
    {
        const uint32_t seq = firstSeq + (uint32_t)k;
        if (seq <= p.lastReceivedSeq) continue; // もう受け取った入力（再送分）は無視
        p.lastReceivedSeq = seq;
        if (useInputs) p.queue.push_back(QueuedInput{ seq, msg.bits[k] });
    }

    if (!useInputs)
    {
        p.ackSeq = p.lastReceivedSeq; // 試合に出ていない時は、受け取った時点で使い終わったことにする
        return;
    }

    // 溜まりすぎ：古い入力を捨てる。ただし「押した瞬間」のボタンは次の入力に引き継ぐ
    while ((int)p.queue.size() > MAX_QUEUE)
    {
        const uint8_t pressed = (uint8_t)(p.queue[0].bits & BTN_PRESS_MASK);
        p.queue.pop_front();
        p.queue.front().bits |= pressed;
        ++p.droppedInputs;
    }
}

//-----------------------------------------------------------------------------
void Room::Tick()
{
    ++tick_;
    if (phase_ == RoomPhase::Lobby) TickLobby();
    else                            TickMatch();
}

void Room::TickLobby()
{
    const int leader = GetLeader();
    if (leader >= 0) stageId_ = StageList::Clamp(players_[leader].desiredStage);

    // 2人以上いて、全員が「この試合に向けて」準備OKなら開始
    int connected = 0, ready = 0;
    for (const Player& p : players_)
    {
        if (!p.connected) continue;
        ++connected;
        if (p.ready && p.readyFor == matchCounter_) ++ready;
    }
    if (connected >= 2 && ready == connected) StartMatch();
}

void Room::StartMatch()
{
    bool participants[MAX_PLAYERS] = {};
    std::string names;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player& p = players_[i];
        participants[i] = p.connected;
        p.participant   = p.connected;
        p.queue.clear();
        p.buffering     = true;
        p.lastBits      = 0;
        p.ackSeq        = p.lastReceivedSeq;
        p.starvedTicks  = 0;
        p.droppedInputs = 0;
        if (p.connected) names += (names.empty() ? "" : ", ") + p.name;
    }
    world_.Init(stageId_, participants);
    phase_ = RoomPhase::Match;
    Log("MATCH START  stage \"" + std::string(StageList::GetName(stageId_)) + "\"  players: " + names);
}

void Room::TickMatch()
{
    uint8_t inputs[MAX_PLAYERS] = {};
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player& p = players_[i];
        if (p.connected && p.participant) inputs[i] = TakeInput(p);
    }
    world_.Step(inputs);

    if (world_.IsFinished()) EndMatch();
}

// プレイヤーの入力キューから、このフレームで使う入力を1つ取り出す
uint8_t Room::TakeInput(Player& p)
{
    if (p.buffering)
    {
        if ((int)p.queue.size() < JITTER_BUFFER) return p.lastBits; // まだ溜まっていない
        p.buffering = false;
    }
    if (p.queue.empty())
    {
        // 入力切れ：最後の入力を押し続けていることにして、また少し溜まるまで待つ
        ++p.starvedTicks;
        p.buffering = true;
        return p.lastBits;
    }
    const QueuedInput q = p.queue.front();
    p.queue.pop_front();
    p.ackSeq   = q.seq;
    p.lastBits = q.bits;
    return q.bits;
}

void Room::EndMatch()
{
    lastWinner_ = world_.GetWinner();
    ++matchCounter_; // これで前の試合の「準備OK」は無効になる
    phase_ = RoomPhase::Lobby;

    std::string stats;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player& p = players_[i];
        if (p.participant)
        {
            stats += "  [" + p.name + " starved:" + std::to_string(p.starvedTicks) +
                     " dropped:" + std::to_string(p.droppedInputs) + "]";
        }
        p.participant = false;
        p.ready       = false;
        p.queue.clear();
        p.ackSeq      = p.lastReceivedSeq;
    }
    const std::string winner = (lastWinner_ >= 0 && players_[lastWinner_].connected)
                                   ? players_[lastWinner_].name
                                   : (lastWinner_ >= 0 ? "slot " + std::to_string(lastWinner_ + 1) : "DRAW");
    Log("MATCH END    winner: " + winner + stats);
}

//-----------------------------------------------------------------------------
void Room::BuildState(int slot, StateMsg& out) const
{
    out.serverTick   = tick_;
    out.phase        = phase_;
    out.matchCounter = matchCounter_;
    out.stageId      = (uint8_t)stageId_;
    out.leader       = (int8_t)GetLeader();
    out.lastWinner   = (int8_t)lastWinner_;
    out.yourSlot     = (uint8_t)slot;

    const Player& me = players_[slot];
    out.ackSeq      = me.ackSeq;
    out.echoTime    = me.echoTime;
    out.queueLength = (uint8_t)me.queue.size();

    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player& p = players_[i];
        SlotInfo& s = out.slots[i];
        s = SlotInfo();
        s.connected   = p.connected;
        s.ready       = p.connected && p.ready && p.readyFor == matchCounter_;
        s.participant = p.participant;
        s.lastBits    = p.lastBits;
        s.name        = p.name;
    }

    out.hasWorld = (phase_ == RoomPhase::Match);
    if (out.hasWorld) out.world = world_;
}
