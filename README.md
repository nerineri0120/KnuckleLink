# KNUCKLE LINK

**専用サーバー型・最大4人のオンライン殴り合いゲーム**（C++17 / DirectX11 / UDP）

クライアントは Windows（DirectX11）、サーバーは **Linux でも Windows でも同じソースで動く専用サーバー**です。
ゲームエンジンや通信ライブラリは使わず、描画・通信・同期をすべて自作しています。

## この作品のポイント

- **サーバー権威**：ゲームの正しい結果はサーバーだけが決めます。
- **クライアント予測＋サーバー照合**：遅延があっても、自分のキャラはキーを押した瞬間に動きます。予測が外れた時は、正しい位置へ滑らかに戻ります。
- **再送不要の UDP プロトコル**：パケットが消えても困らない設計なので、TCP のような再送待ちが起きません。
- **入力キュー（ジッターバッファ）**：回線の揺らぎを吸収します。溜まりすぎて入力を捨てる時も、パンチやジャンプの「押した瞬間」は消さずに残します。
- **決定性**：Windows（MSVC）と Linux（GCC）で計算結果がビット単位で一致することを、CI で毎回確かめています。
- **クロスプラットフォーム**：Winsock と BSD ソケットの違いは、1つのファイルの中だけで吸収しています。
- **テストとデプロイ**：仮想の悪い回線（遅延100ms・ロス10%）でのテスト、本物の UDP を使ったテスト、GitHub Actions、Docker、systemd に対応しています。
- **デモ機能**：F2 で予測を ON/OFF、F5/F6 でわざと遅延やパケットロスを起こせるので、仕組みを目で見て確かめられます。

設計の詳しい説明は **[docs/NETWORK.md](docs/NETWORK.md)** にあります。

---

## 1. ビルド

### Windows（クライアント・サーバー・テスト）
1. **Visual Studio 2022**（「C++ によるデスクトップ開発」）をインストールします。
2. `KnuckleLink.sln` を開き、構成を **x64** にしてビルドします（Ctrl+Shift+B）。
3. `Bin\Release\`（Debug の場合は `Bin\Debug\`）に次の3つができます。

| ファイル | 内容 |
|---|---|
| `KnuckleLinkClient.exe` | ゲーム本体 |
| `KnuckleLinkServer.exe` | 専用サーバー（Windows 版） |
| `KnuckleLinkTests.exe` | テスト |

### Linux（サーバー・テスト）
```bash
sudo apt install -y g++ cmake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure   # テスト
./build/KnuckleLinkServer                     # サーバー起動
```

---

## 2. 遊び方

### まずは1台の PC で試す
1. `KnuckleLinkServer.exe` を起動します。黒い画面にログが流れれば、サーバーが動いています。
2. `KnuckleLinkClient.exe` を **2つ** 起動します。
3. それぞれで **START** を押します。一覧にサーバーが出てくるので、選んで Enter を押します（出てこない時は **ENTER ADDRESS** で `127.0.0.1`）。
4. ロビーで2人とも **Enter（準備OK）** を押すと、試合が始まります。

操作できるのは手前（アクティブ）のウィンドウだけです。

### 同じネットワークの PC 同士で遊ぶ
1. どれか1台で `KnuckleLinkServer` を起動します（サーバー専用の PC でも、プレイヤーの PC でも構いません）。
2. 初回は Windows ファイアウォールの確認が出るので、**プライベートネットワークで許可**してください。
3. 各 PC でクライアントを起動します。サーバーは自動で一覧に出ます。出ない時は、サーバーのログに表示された `address: 192.168.x.x:50000` を入力してください。

### 画面の流れ
```
タイトル ─START─▶ セレクト（サーバーを探す → ロビーで準備）─全員準備OK─▶ ゲーム ─決着─▶ リザルト
   ▲                    ▲                                                            │
   └─── QUIT ───────────┼────────────────────────────────────────────────────────────┤
                        └────────────────────────── REMATCH ─────────────────────────┘
```

### 操作
| 場面 | キー | 動作 |
|---|---|---|
| メニュー | W / S / A / D | 上 / 下 / 左 / 右 |
| メニュー | Enter（または Space） | 決定・準備OK |
| メニュー | Esc | 戻る |
| 対戦 | A / D | 左右に移動（**最後に押した方向を向く**） |
| 対戦 | Space | ジャンプ |
| 対戦 | Ctrl | しゃがむ |
| 対戦 | Shift | ガード（攻撃してくる相手の方を向いている時だけ有効） |
| 対戦 | 左クリック / 右クリック | 左パンチ（速い・弱い） / 右パンチ（遅い・強い） |

### デバッグ・デモ用キー（対戦中）
| キー | 機能 |
|---|---|
| F1 | 当たり判定を表示 |
| F2 | **予測 ON/OFF**（OFF にすると、サーバーの返事を待ってから動く） |
| F3 | サーバーの本当の位置を枠で表示 |
| F4 | 通信情報（PING・ロス率・予測フレーム数など） |
| F5 | **わざと遅延を足す**（0 → 50 → 100 → 200 → 300ms） |
| F6 | **わざとパケットロスを起こす**（0 → 5 → 10 → 20%） |

おすすめのデモ：F5 で遅延を 200ms にしてから、F2 で予測を ON/OFF してみてください。予測の効果がはっきり分かります。

### ルール
- 2〜4人で殴り合い、**最後まで立っていた人の勝ち**です（HP 100）。
- 殴られると、**殴られた方と反対へ吹っ飛び**ます。
- 立ちパンチは、しゃがんでいる相手には当たりません。

---

## 3. Linux でサーバーを動かす

### WSL2（Windows の中で Linux を動かす）
1. PowerShell を**管理者として**開き、`wsl --install` を実行して再起動します（Ubuntu が入ります）。
2. Ubuntu を開いて、ビルドして起動します。
   ```bash
   sudo apt update && sudo apt install -y g++ cmake git
   git clone https://github.com/<あなたのユーザー名>/KnuckleLink.git
   cd KnuckleLink
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
   ./build/KnuckleLinkServer
   ```
3. Windows のクライアントから、サーバーのログに表示されたアドレス（`172.x.x.x:50000` など）に接続します。
   - WSL2 の中のサーバーは、LAN の自動検索には出てきません。アドレスを手入力してください。
   - 他の PC からも接続したい場合は、`C:\Users\<名前>\.wslconfig` に次の内容を書いて `wsl --shutdown` すると、WSL2 が Windows と同じネットワークに出ます（Windows 11 のミラーモード）。
     ```ini
     [wsl2]
     networkingMode=mirrored
     ```

### クラウド（VPS など）に公開する
```bash
# Docker を使う場合
docker build -t knucklelink-server .
docker run -d --name knuckle --restart unless-stopped -p 50000:50000/udp knucklelink-server
docker logs -f knuckle
```
- Docker を使わない場合は、`deploy/knucklelink-server.service`（systemd の設定）の手順を見てください。
- クラウドのファイアウォール（セキュリティグループ）で **UDP 50000** を開けてください。
- クライアントからは `サーバーのIP` または `ドメイン名:50000` で接続します。

### サーバーのオプション
```
KnuckleLinkServer [--port 50000] [--name "MY SERVER"] [--no-beacon]
```
Ctrl+C（または `docker stop` / `systemctl stop`）で、接続中のクライアントに切断を知らせてから終了します。

---

## 4. フォルダ構成

```
KnuckleLink/
├─ Shared/                 ★サーバーとクライアントの共通部分（OSに依存しない）
│   ├─ Game/               World（1試合）・Fighter（キャラ）・FighterParams（調整用の数値）
│   ├─ Stage/              ステージの形（足場・壁・出現位置）・StageList
│   ├─ Net/                Socket（Win/Linux）・Protocol・ClientConnection・LanBrowser・LagSimulator
│   ├─ Sync/               Predictor（クライアント予測と照合）
│   └─ Util/               ByteStream（通信用の読み書き）・Clock
├─ Server/                 専用サーバー（Linux / Windows）
│   ├─ Room                部屋の進行・入力キュー（ソケットを使わない）
│   ├─ Server              UDP の送受信・タイムアウト・LAN への告知
│   └─ main.cpp            起動オプション・シグナル処理
├─ Client/                 Windows クライアント（DirectX11）
│   ├─ Core/               描画・入力・フォント・UI
│   ├─ Render/             FighterRenderer・StageRenderer（見た目）
│   └─ Scene/              Title / Select / Game / Result
├─ Tests/                  ルール・決定性・通信のテスト
├─ docs/NETWORK.md         ネットワーク設計書
├─ deploy/                 systemd の設定
├─ .github/workflows/      GitHub Actions（Linux と Windows で自動ビルド・テスト）
├─ Dockerfile              サーバーの Docker イメージ
├─ CMakeLists.txt          Linux 用ビルド設定
└─ KnuckleLink.sln         Visual Studio 用（Client / Server / Tests）
```

---

## 5. ステージの追加方法

ステージは「形」（Shared。サーバーも使う）と「見た目」（Client だけ）に分かれています。

**① 形：`Shared/Stage/StageSky.h` を作る**
```cpp
#pragma once
#include "Stage.h"

class StageSky : public Stage
{
public:
    StageSky()
    {
        platforms_.push_back(Platform{ 0,   600, 1280 }); // 地面   {左端X, 上面Y, 幅}
        platforms_.push_back(Platform{ 200, 430, 260 });  // 左の足場
        platforms_.push_back(Platform{ 820, 430, 260 });  // 右の足場
        leftWall_ = 40;  rightWall_ = 1240;
        const int xs[MAX_PLAYERS] = { 260, 1020, 500, 780 };
        for (int i = 0; i < MAX_PLAYERS; ++i) { spawnX_[i] = xs[i]; spawnY_[i] = 600; }
    }
};
```

**② 一覧に登録：`Shared/Stage/StageList.cpp`**
```cpp
#include "StageSky.h"
...
    { "FLAT ARENA", &Make<StageFlat> },
    { "SKY GARDEN", &Make<StageSky> },   // ← 追加（ステージ番号 1）
```

ここまでで遊べます。見た目は、足場の形から自動で描かれます。

**③ 見た目（任意）：`Client/Render/StageRenderer.cpp`**
背景を描く関数を作り、`kArt[]` の同じ番号の位置に登録します。

**④ Visual Studio でファイルを追加**：ソリューションエクスプローラーの `Shared\Stage` を右クリック →「追加」→「既存の項目」で、**Client と Server と Tests の3つのプロジェクトすべてに**追加してください（CMake は自動で見つけます）。

- ロビーで、リーダーが A/D でステージを選べるようになります。
- **動く足場**：`Update(int frame)` をオーバーライドして、`platforms_` の位置を `frame` から直接計算します（前の値に足していく書き方は禁止です）。
- ステージを変えたら、サーバーとクライアントの両方を新しいビルドにしてください。

---

## 6. テストと CI

```bash
./build/KnuckleLinkTests              # すべてのテスト
./build/KnuckleLinkTests NetSim       # 名前に NetSim が付くテストだけ
```

| テスト | 内容 |
|---|---|
| `Gameplay_*` | パンチ・吹っ飛び・ガード・しゃがみ・向き・4人の勝敗 |
| `Determinism_*` | 同じ入力で同じ結果になるか。固定のハッシュと一致するか。バイト列にして戻しても同じか |
| `NetSim_*` | 仮想の回線（遅延・ロス）で、サーバーとクライアント予測を動かす |
| `Room_*` | ロビーのルール・入力キュー |
| `Loopback_*` | 本物のサーバーを起動して、127.0.0.1 の UDP で接続 |

GitHub に push すると、GitHub Actions が **Linux（GCC）と Windows（MSVC）の両方で**ビルドとテストを行います。できた exe は、Actions の実行結果ページからダウンロードできます。

ゲームのルール（`FighterParams.h` など）を変えると、`Determinism_MatchesGoldenHash` の値が変わってテストが失敗します。テストの出力に表示される新しい値を、`Tests/DeterminismTests.cpp` の `kGolden` に書き写してください。

---

## 7. つながらない時

| 症状 | 確認すること |
|---|---|
| サーバーが一覧に出ない | 学校などのネットワークでは、ブロードキャストが禁止されていることがあります。アドレスを手入力してください |
| NO RESPONSE FROM SERVER | サーバーが起動しているか、アドレスとポートが合っているか、ファイアウォールで **UDP 50000** が許可されているかを確認してください |
| GAME VERSION MISMATCH | サーバーとクライアントのビルドが違います。同じソースからビルドしてください |
| SERVER IS FULL | 1部屋4人までです |
| 動きがガクガクする | F4 の通信情報で PING と LOSS を確認してください。CORRECTIONS が増え続ける時は、サーバーとクライアントのビルドが違う可能性があります |
