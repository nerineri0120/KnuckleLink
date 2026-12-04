//=============================================================================
// Protocol.cpp
//=============================================================================
#include "Protocol.h"
#include "Util/ByteStream.h"

namespace Protocol
{
//-----------------------------------------------------------------------------
void WriteHeader(ByteWriter& w, PacketType type)
{
    w.WriteU32(PROTOCOL_MAGIC);
    w.WriteU8((uint8_t)type);
}

bool ReadHeader(ByteReader& r, PacketType& type)
{
    if (r.ReadU32() != PROTOCOL_MAGIC) return false;
    const uint8_t t = r.ReadU8();
    if (!r.Ok() || t < (uint8_t)PacketType::Connect || t > (uint8_t)PacketType::Beacon) return false;
    type = (PacketType)t;
    return true;
}

//--- Connect -----------------------------------------------------------------
void Write(ByteWriter& w, const ConnectMsg& m)
{
    WriteHeader(w, PacketType::Connect);
    w.WriteU16(m.version);
    w.WriteString(m.name, MAX_NAME_LENGTH);
}

bool Read(ByteReader& r, ConnectMsg& m)
{
    m.version = r.ReadU16();
    m.name    = SanitizeName(r.ReadString(MAX_NAME_LENGTH));
    return r.Ok();
}

//--- Input -------------------------------------------------------------------
void Write(ByteWriter& w, const InputMsg& m)
{
    WriteHeader(w, PacketType::Input);
    w.WriteU32(m.clientTime);
    w.WriteBool(m.ready);
    w.WriteU16(m.readyFor);
    w.WriteU8(m.desiredStage);
    w.WriteU32(m.lastSeq);
    const uint8_t count = m.count <= MAX_INPUTS_PER_PACKET ? m.count : (uint8_t)MAX_INPUTS_PER_PACKET;
    w.WriteU8(count);
    for (int i = 0; i < count; ++i) w.WriteU8(m.bits[i]);
}

bool Read(ByteReader& r, InputMsg& m)
{
    m.clientTime   = r.ReadU32();
    m.ready        = r.ReadBool();
    m.readyFor     = r.ReadU16();
    m.desiredStage = r.ReadU8();
    m.lastSeq      = r.ReadU32();
    m.count        = r.ReadU8();
    if (m.count > MAX_INPUTS_PER_PACKET) return false;
    if (m.count > 0 && m.lastSeq < m.count) return false; // 通し番号は1から始まる
    for (int i = 0; i < m.count; ++i) m.bits[i] = r.ReadU8();
    return r.Ok();
}

//--- Accept / Reject / Disconnect -----------------------------------------------
void Write(ByteWriter& w, const AcceptMsg& m)
{
    WriteHeader(w, PacketType::Accept);
    w.WriteU8(m.slot);
}

bool Read(ByteReader& r, AcceptMsg& m)
{
    m.slot = r.ReadU8();
    return r.Ok() && m.slot < MAX_PLAYERS;
}

void Write(ByteWriter& w, const RejectMsg& m)
{
    WriteHeader(w, PacketType::Reject);
    w.WriteU8((uint8_t)m.reason);
}

bool Read(ByteReader& r, RejectMsg& m)
{
    m.reason = (RejectReason)r.ReadU8();
    return r.Ok();
}

void WriteDisconnect(ByteWriter& w)
{
    WriteHeader(w, PacketType::Disconnect);
}

//--- State -------------------------------------------------------------------
void Write(ByteWriter& w, const StateMsg& m)
{
    WriteHeader(w, PacketType::State);
    w.WriteU32(m.serverTick);
    w.WriteU8((uint8_t)m.phase);
    w.WriteU16(m.matchCounter);
    w.WriteU8(m.stageId);
    w.WriteI8(m.leader);
    w.WriteI8(m.lastWinner);
    w.WriteU8(m.yourSlot);
    w.WriteU32(m.ackSeq);
    w.WriteU32(m.echoTime);
    w.WriteU8(m.queueLength);
    for (const SlotInfo& s : m.slots)
    {
        const uint8_t flags = (uint8_t)((s.connected ? 1 : 0) | (s.ready ? 2 : 0) | (s.participant ? 4 : 0));
        w.WriteU8(flags);
        if (!s.connected) continue;
        w.WriteU8(s.lastBits);
        w.WriteString(s.name, MAX_NAME_LENGTH);
    }
    w.WriteBool(m.hasWorld);
    if (m.hasWorld) m.world.Serialize(w);
}

bool Read(ByteReader& r, StateMsg& m)
{
    m.serverTick   = r.ReadU32();
    m.phase        = (r.ReadU8() == 1) ? RoomPhase::Match : RoomPhase::Lobby;
    m.matchCounter = r.ReadU16();
    m.stageId      = r.ReadU8();
    m.leader       = r.ReadI8();
    m.lastWinner   = r.ReadI8();
    m.yourSlot     = r.ReadU8();
    m.ackSeq       = r.ReadU32();
    m.echoTime     = r.ReadU32();
    m.queueLength  = r.ReadU8();
    for (SlotInfo& s : m.slots)
    {
        const uint8_t flags = r.ReadU8();
        s = SlotInfo();
        s.connected   = (flags & 1) != 0;
        s.ready       = (flags & 2) != 0;
        s.participant = (flags & 4) != 0;
        if (!s.connected) continue;
        s.lastBits = r.ReadU8();
        s.name     = SanitizeName(r.ReadString(MAX_NAME_LENGTH));
    }
    m.hasWorld = r.ReadBool();
    if (m.hasWorld && !m.world.Deserialize(r)) return false;
    return r.Ok() && m.yourSlot < MAX_PLAYERS;
}

//--- Beacon ------------------------------------------------------------------
void Write(ByteWriter& w, const BeaconMsg& m)
{
    WriteHeader(w, PacketType::Beacon);
    w.WriteU16(m.port);
    w.WriteString(m.name, MAX_NAME_LENGTH);
    w.WriteU8(m.players);
    w.WriteU8(m.maxPlayers);
    w.WriteU8((uint8_t)m.phase);
}

bool Read(ByteReader& r, BeaconMsg& m)
{
    m.port       = r.ReadU16();
    m.name       = SanitizeName(r.ReadString(MAX_NAME_LENGTH));
    m.players    = r.ReadU8();
    m.maxPlayers = r.ReadU8();
    m.phase      = (r.ReadU8() == 1) ? RoomPhase::Match : RoomPhase::Lobby;
    return r.Ok();
}

//-----------------------------------------------------------------------------
std::string SanitizeName(const std::string& name)
{
    std::string out;
    for (char c : name)
    {
        if (out.size() >= (size_t)MAX_NAME_LENGTH) break;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ' ';
        if (ok) out += c;
    }
    if (out.empty()) out = "PLAYER";
    return out;
}
} // namespace Protocol
