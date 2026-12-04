//=============================================================================
// Protocol.h
// クライアントとサーバーが送り合うパケットの定義
//
// ★UDP を使い、「再送の仕組み」を作らずに済むように設計している
//   UDP はパケットが消えたり、順番が入れ替わったりする。そこで、
//   ・クライアントは毎フレーム「まだ確認されていない入力」をまとめて送る（1つ消えても次で届く）
//   ・サーバーは毎フレーム「今の状態を丸ごと」送る（1つ消えても次の状態で上書きされる）
//   ・ロビーの準備OKなども「状態」として毎回送る（「押した」という出来事は送らない）
//   → どのパケットが消えても問題にならないので、TCP のような再送待ちが起きない。
//
// パケットの先頭は必ず [MAGIC 4byte][種類 1byte]。関係ないデータは MAGIC で弾く。
// 詳しい説明は docs/NETWORK.md
//=============================================================================
#pragma once
#include "Game/World.h"
#include <cstdint>
#include <string>

class ByteWriter;
class ByteReader;

constexpr uint16_t DEFAULT_PORT     = 50000; // サーバーの UDP ポート
constexpr uint16_t DISCOVERY_PORT   = 50001; // LAN 内のサーバー検索用 UDP ポート
constexpr uint32_t PROTOCOL_MAGIC   = 0x4B4E4C32; // "KNL2"
constexpr uint16_t PROTOCOL_VERSION = 2;          // 仕様を変えたら数字を上げる（違う版とは接続しない）
constexpr int      TICK_RATE        = 60;         // サーバーとクライアントの1秒あたりの更新回数
constexpr int      MAX_PACKET_SIZE  = 1200;       // 1パケットの最大サイズ（分割されにくい大きさ）
constexpr int      MAX_NAME_LENGTH  = 12;
constexpr int      MAX_INPUTS_PER_PACKET = 32;    // 1パケットに入れる入力の最大数
constexpr uint32_t TIMEOUT_MS       = 5000;       // これだけ何も届かなければ切断扱い

enum class PacketType : uint8_t
{
    Connect = 1, // C→S 接続したい
    Accept,      // S→C 接続OK（何番の枠に入ったか）
    Reject,      // S→C 接続NG（満員・バージョン違い）
    Input,       // C→S 毎フレーム：入力とロビーの状態
    State,       // S→C 毎フレーム：部屋とゲームの状態（スナップショット）
    Disconnect,  // 両方向：切断
    Beacon,      // S→LAN全体 「ここにサーバーがあるよ」
};

enum class RejectReason : uint8_t { Full = 1, VersionMismatch = 2 };

enum class RoomPhase : uint8_t { Lobby = 0, Match = 1 };

//--- C→S -------------------------------------------------------------------
struct ConnectMsg
{
    uint16_t    version = PROTOCOL_VERSION;
    std::string name;
};

struct InputMsg
{
    uint32_t clientTime   = 0;     // 送った時刻（サーバーがそのまま返す → 往復時間(RTT)を測る）
    bool     ready        = false; // ロビーで準備OKか
    uint16_t readyFor     = 0;     // どの試合に向けた準備OKか（前の試合の準備OKを使い回さないため）
    uint8_t  desiredStage = 0;     // リーダーが選んだステージ
    uint32_t lastSeq      = 0;     // bits の最後の入力の通し番号
    uint8_t  count        = 0;     // 入力の数（0 なら入力なし＝ロビー中）
    uint8_t  bits[MAX_INPUTS_PER_PACKET] = {}; // 古い順。bits[count-1] が lastSeq 番
};

//--- S→C -------------------------------------------------------------------
struct AcceptMsg { uint8_t slot = 0; };
struct RejectMsg { RejectReason reason = RejectReason::Full; };

struct SlotInfo
{
    bool        connected   = false;
    bool        ready       = false;
    bool        participant = false; // 今の試合に出ているか
    uint8_t     lastBits    = 0;     // サーバーが最後に使った入力（他人の動きの予測に使う）
    std::string name;
};

struct StateMsg
{
    uint32_t  serverTick   = 0;   // サーバーのフレーム番号（古いパケットを捨てるのに使う）
    RoomPhase phase        = RoomPhase::Lobby;
    uint16_t  matchCounter = 0;   // 終わった試合の数
    uint8_t   stageId      = 0;
    int8_t    leader       = -1;  // ステージを選べる人（一番若い番号の人）
    int8_t    lastWinner   = -2;  // 前の試合の勝者（-1 引き分け / -2 まだ試合なし）
    // ↓ 受け取る人ごとに違う値
    uint8_t   yourSlot     = 0;
    uint32_t  ackSeq       = 0;   // あなたの入力を何番まで使ったか
    uint32_t  echoTime     = 0;   // あなたが最後に送った clientTime
    uint8_t   queueLength  = 0;   // サーバーに溜まっているあなたの入力の数（デバッグ表示用）
    SlotInfo  slots[MAX_PLAYERS];
    bool      hasWorld     = false; // 試合中ならゲームの状態が付いている
    World     world;
};

struct BeaconMsg
{
    uint16_t    port = DEFAULT_PORT;
    std::string name;
    uint8_t     players    = 0;
    uint8_t     maxPlayers = MAX_PLAYERS;
    RoomPhase   phase      = RoomPhase::Lobby;
};

//--- 読み書き ----------------------------------------------------------------
namespace Protocol
{
    void WriteHeader(ByteWriter& w, PacketType type);
    bool ReadHeader(ByteReader& r, PacketType& type); // MAGIC が違えば false

    void Write(ByteWriter& w, const ConnectMsg& m);
    void Write(ByteWriter& w, const InputMsg& m);
    void Write(ByteWriter& w, const AcceptMsg& m);
    void Write(ByteWriter& w, const RejectMsg& m);
    void Write(ByteWriter& w, const StateMsg& m);
    void Write(ByteWriter& w, const BeaconMsg& m);
    void WriteDisconnect(ByteWriter& w);

    // ヘッダーを読んだ後に呼ぶ。壊れていたら false
    bool Read(ByteReader& r, ConnectMsg& m);
    bool Read(ByteReader& r, InputMsg& m);
    bool Read(ByteReader& r, AcceptMsg& m);
    bool Read(ByteReader& r, RejectMsg& m);
    bool Read(ByteReader& r, StateMsg& m);
    bool Read(ByteReader& r, BeaconMsg& m);

    // 名前を画面に出せる文字（英大文字・数字・-_ と空白）だけにする
    std::string SanitizeName(const std::string& name);
}
