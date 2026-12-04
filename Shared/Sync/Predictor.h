//=============================================================================
// Predictor.h
// クライアント予測（Client-Side Prediction）とサーバー照合（Server Reconciliation）
//
// 【問題】サーバー権威だと、キーを押してから自分のキャラが動くまでに
//         「サーバーまでの往復時間(RTT)」だけ待たされる。100msの回線なら6フレームも遅れる。
//
// 【解決】
//  1. 予測：自分の入力はサーバーの返事を待たずに、手元の World ですぐ計算して表示する
//  2. 照合：サーバーから正しい状態（スナップショット）が届いたら、
//           ・手元の World をサーバーの状態で上書きし
//           ・サーバーがまだ使っていない自分の入力（pending）だけを、もう一度計算し直す
//     → 予測が当たっていれば見た目は何も変わらない。外れていれば正しい位置に直る。
//  3. 他のプレイヤー：入力が分からないので「最後の入力をそのまま押し続けている」と予測する
//  4. 補正の見た目：予測が外れて位置が飛んだ分は、数フレームかけて滑らかに戻す
//
// このクラスは OS に依存しないので、Linux のテストでもそのまま動かせる。
//=============================================================================
#pragma once
#include "Game/World.h"
#include <cstdint>
#include <deque>

class Predictor
{
public:
    // 試合開始（サーバーから届いた最初の状態で始める）
    void Start(const World& serverWorld, int mySlot);

    // 毎フレーム：自分の入力を記録して、予測の World を1フレーム進める
    void LocalTick(uint32_t seq, uint8_t bits);

    // サーバーの状態が届いた時
    //  ackSeq   … サーバーが使い終わった自分の入力の番号
    //  lastBits … サーバーが最後に使った全員の入力（他人の予測に使う）
    void OnServerState(const World& serverWorld, uint32_t ackSeq, const uint8_t lastBits[MAX_PLAYERS]);

    // 見た目の補正を少しずつ戻す（毎フレーム1回）
    void UpdateSmoothing();

    const World& GetPredicted() const     { return predicted_; }   // 予測した今の状態（表示用）
    const World& GetAuthoritative() const { return authoritative_; } // 最後に届いたサーバーの状態

    float GetVisualOffsetX(int i) const { return offsetX_[i]; } // 描画位置のずらし量（ピクセル）
    float GetVisualOffsetY(int i) const { return offsetY_[i]; }

    // デバッグ表示用
    int GetPendingCount() const     { return (int)pending_.size(); }
    int GetCorrectionCount() const  { return corrections_; }     // 自分の予測が外れた回数
    int GetResimulatedFrames() const { return lastResim_; }      // 最後の照合で計算し直したフレーム数

private:
    struct PendingInput { uint32_t seq; uint8_t bits; };

    void Resimulate();
    void MakeInputs(uint8_t myBits, uint8_t out[MAX_PLAYERS]) const;

    World    predicted_;
    World    authoritative_;
    int      mySlot_ = 0;
    uint8_t  remoteBits_[MAX_PLAYERS] = {};
    std::deque<PendingInput> pending_;

    float offsetX_[MAX_PLAYERS] = {};
    float offsetY_[MAX_PLAYERS] = {};
    int   corrections_ = 0;
    int   lastResim_   = 0;

    static constexpr size_t MAX_PENDING = 120; // これ以上溜まったら古いものから捨てる（2秒分）
};
