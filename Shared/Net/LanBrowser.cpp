//=============================================================================
// LanBrowser.cpp
//=============================================================================
#include "LanBrowser.h"
#include "Util/ByteStream.h"
#include "Util/Clock.h"
#include <algorithm>

namespace
{
    constexpr uint32_t EXPIRE_MS = 3500; // これだけ Beacon が来なければ一覧から消す
}

bool LanBrowser::Start()
{
    servers_.clear();
    // 同じPCで複数のクライアントを起動しても受け取れるように reuse = true
    return socket_.Open(DISCOVERY_PORT, true);
}

void LanBrowser::Stop()
{
    socket_.Close();
    servers_.clear();
}

void LanBrowser::Update()
{
    if (!socket_.IsOpen()) return;
    const uint32_t now = NowMs();

    uint8_t buffer[MAX_PACKET_SIZE];
    NetAddress from;
    for (int guard = 0; guard < 64; ++guard)
    {
        const int n = socket_.ReceiveFrom(from, buffer, sizeof(buffer));
        if (n <= 0) break;

        ByteReader r(buffer, (size_t)n);
        PacketType type;
        BeaconMsg msg;
        if (!Protocol::ReadHeader(r, type) || type != PacketType::Beacon || !Protocol::Read(r, msg)) continue;

        // 送ってきた相手のIP ＋ サーバーが知らせてきたポート がサーバーの住所
        NetAddress addr = from;
        addr.port = msg.port;

        // 同じPCから届いた場合（127.0.0.1 とLANのIPの両方で届く）は1つにまとめる
        auto it = std::find_if(servers_.begin(), servers_.end(), [&](const FoundServer& s)
        {
            return s.address == addr || (s.name == msg.name && s.address.port == addr.port);
        });
        if (it == servers_.end())
        {
            servers_.push_back(FoundServer());
            it = servers_.end() - 1;
            it->address = addr;
        }
        it->name       = msg.name;
        it->players    = msg.players;
        it->maxPlayers = msg.maxPlayers;
        it->phase      = msg.phase;
        it->lastSeen   = now;
    }

    servers_.erase(std::remove_if(servers_.begin(), servers_.end(),
                                  [&](const FoundServer& s) { return now - s.lastSeen > EXPIRE_MS; }),
                   servers_.end());
}
