# プロジェクト全体のリファクタリング案

DirectXFrameworkVer2 全体（cpp 173本・h 214本、約5.7万行）を調べ、リファクタリングした方がよい箇所をまとめた提案書です。
この文書は提案だけで、コードはまだ変更していません。

- 基準の状態：コミット `e18d60eb` に、未コミットのNavMeshリファクタリング（[NavMeshRefactoringProposal.md](NavMeshRefactoringProposal.md) の実施分）を加えた作業ツリー
- 行番号はすべてこの作業ツリーのもの
- パスはリポジトリのルートからの相対パス

## 前提と方針

- 処理結果と既存の仕様を変えないことを最優先にする。結果が変わる可能性がある部分は、各候補の「既存機能への影響」に書いた。
- 無理な共通化はしない。条件が少しずつ違う処理は、まとめずにそのまま残す。
- コードを変えるときは、リポジトリ直下の `AGENTS.md` のコメント規約と命名規約に従う。
- NavMesh周り（NavMeshObstacle・NavMeshSurface・NavigationSystem）は、すでに別の提案書で整理したので、ここでは残っている大きな課題（候補6）だけを扱う。

## 調べた結果、問題がなかったもの

次の項目は規約どおりで、直す必要がなかった。

- 通常の `enum`（`enum class` でないもの）：なし
- 手書きのenum名前表（`case X: return "X";`）：なし。`EnumUtility` を使っている
- `m_` 接頭辞のメンバ変数：コメントアウトされた1行（候補1）だけ

## レビューしてほしい観点

1. 各候補に書いた事実（行番号、重複している箇所、使われていないという判断）が正しいか
2. 「結果は変わらない」とした候補が、本当に結果を変えないか（特に候補2・3・4）
3. 優先度と着手の順番が妥当か。見落としている候補はないか
4. 無理な共通化になっている案はないか

---

## 優先度の一覧

| 優先度 | 候補 |
|---|---|
| 高 | 1. 使われていない・中身のないコードを消す<br>2. 線分・三角形の最短距離を求める計算を CollisionMath にまとめる |
| 中 | 3. `InputAction::Init`（290行）の繰り返しをまとめる<br>4. モデルのマテリアルの色の読み取りをまとめる<br>5. Renderer の D3D オブジェクトを `ComPtr` で管理する<br>6. NavigationSystem.cpp（2403行）を分割する |
| 低 | 7. ログ出力をまとめる<br>8. デバッグ描画で毎フレーム GPU バッファを作るのをやめる<br>9. 関数内の static に持っている GPU リソースを移す<br>10. コメントアウトされたコードを消す |
| 保留 | 11. シーン内の特定コンポーネントの列挙 |

優先度の基準：
- 高：不具合の原因になり得るか、効果が大きく、結果が変わらず、安全に行える
- 中：効果はあるが、変更量が多いか、少し注意が要る
- 低：効果が小さい、または好みの範囲

## 着手の順番（案）

**1・10 → 2 → 3 → 4 → 6 → 5 → 7・8・9**

- 1と10は、どちらも使われていないコードを消すだけなので、最初にまとめて行う。動作は変わらず、後の作業で読むコードが減る。
- 2は当たり判定の中心にある計算なので、テストで確かめながら単独で行う。
- 6は、NavMeshの提案書で「別に扱う」とした候補17・18（保存失敗時の扱い、タイルの検証）に手を付けるときに一緒に行う。
- 5は影響範囲が Renderer 全体に及ぶので、ほかが落ち着いてから行う。

---

## 優先度：高

### 1. 使われていない・中身のないコードを消す

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h:59`（宣言）と `BoxCollider.cpp:226`〜257（定義とコメント）の `BoxCollider::HitCheckAABB`
  - `DirectXFrameworkVer2/Source/System/Debug/Debugger.h:62`（宣言）、`Debugger.cpp:141`（呼び出し）、`Debugger.cpp:824`〜837（定義）の `Debugger::DebugDrawRay`
  - `DirectXFrameworkVer2/Source/System/Physics/Physics.h:119` のコメントアウトされた `m_debugRays`
- **問題点**：
  - `HitCheckAABB` はどこからも呼ばれていない（ソースとテストを検索して確認）。しかも計算が誤っている。最小・最大の座標を「中心 ± 大きさ」で求めているが、正しくは「中心 ± 大きさの半分」。ローカル座標の中心をそのまま使っていて、Transform も反映していない。当たると `std::cout << "Hit"` を出すだけで、作りかけのまま残っている。
  - `DebugDrawRay` は毎フレーム呼ばれているが、本体は初期化チェックの後のブロックが丸ごとコメントアウトされていて、何もしていない。コメントの中身は、もう存在しない `Physics2D::s_DebugLines` を参照している。
  - `m_debugRays` は命名規約（`m` + Pascal）にも合っていない古いコメント。
- **再利用できる既存関数**：なし（消すだけ）
- **方法**：3つとも削除する。`DebugDrawRay` は宣言・定義・呼び出しの3か所を消す。
- **メリット**：誤った実装を後から誰かが呼んでしまう危険がなくなる。読むコードが減る。
- **既存機能への影響**：なし。

### 2. 線分・三角形の最短距離を求める計算を CollisionMath にまとめる

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp:286` `CapsuleOverlapsCapsule` の中の、2本の線分の最も近い点を求める部分（295〜318行目）
  - `DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp` の無名名前空間にある3つの関数
    - 21行目 `PointTriangleDistanceSquared`（点と三角形）
    - 93行目 `SegmentSegmentDistanceSquared`（線分と線分）
    - 161行目 `SegmentTriangleDistanceSquared`（線分と三角形。212・214・223行目で上の2つを使い、585行目から呼ばれる）
- **問題点**：
  - 線分同士の最短距離を求める同じアルゴリズム（Ericson の方法）が、CollisionMath と MeshCollider に別々に書かれている。片方だけ直すと、カプセル同士の判定とメッシュの判定で結果がずれる恐れがある。
  - MeshCollider の3つの関数は、クラスに依存しない幾何計算なのに、無名名前空間に埋まっていて、他から使えない。
  - `CapsuleOverlapsCapsule` は、`Physics.cpp:47`、`GameClearManager.cpp:186`、`CapsuleCapsulePenetration`（`CollisionMath.cpp:124`。`Physics.cpp:251` から呼ばれる）で使われている。
- **再利用できる既存関数**：CollisionMath（`PointAABBDistanceSquared`、`SegmentAABBDistanceSquared` など、同じ種類の関数がすでに並んでいる）
- **方法**：
  - MeshCollider の3つの関数を CollisionMath に移し、ヘッダーに Doxygen 付きで宣言する。
  - `CapsuleOverlapsCapsule` の線分の最近点の計算を、`SegmentSegmentDistanceSquared` の呼び出しに置き換える。
- **既存機能への影響**：
  - 2つの実装は、端の点で最も近くなるときの比較の仕方が違う。CollisionMath は `t = (b * s + f) / e` を求めてから `t < 0`・`t > 1` と比べる（316・317行目）。MeshCollider は割る前の `tNumerator <= 0`・`tNumerator >= e` で比べる（137・142行目）。
  - ちょうど境界のとき、MeshCollider は `s` を求め直し、CollisionMath は求め直さない。数学的にはどちらも同じ値になるが、浮動小数の誤差で最後の桁が変わり得る。
  - どちらの実装に合わせるかを決め、当たり判定に関わるテストを変更の前後で流して比べる。割り算の前に分子で比べる MeshCollider の形は、Ericson の本と同じ考え方（ただし本は `< 0`・`> e` で、等号の付け方は少し違う）。

---

## 優先度：中

### 3. `InputAction::Init`（290行）の繰り返しをまとめる

- **対象**：`DirectXFrameworkVer2/Source/System/Input/InputAction.cpp:12`〜302 `InputAction::Init`
- **問題点**：
  - 入力の割り当て26個（`Bind(Action::...)` の呼び出し）ごとに、`Binding` を作って `actionMap`・`actionType`・`bindingValue`・`deviceType` を設定する5〜6行が繰り返されている。
  - 18〜40行目にコメントアウトされたジャンプの割り当て、59行目にコメントアウトされたスティックの割り当てが残っている。
- **再利用できる既存関数**：なし
- **方法**：
  - 無名名前空間に `MakeBinding(ActionMap, ActionType, 割り当ての値, DeviceType)` のような関数を作り、1つの割り当てを1行で書けるようにする。
  - 割り当てごとの理由のコメント（例：ゲームパッドのダッシュを左スティック押し込みの `StartDash` にした理由）は、対応する行の上に残す。
  - コメントアウトされた割り当ては、候補10として消す。
- **メリット**：60行ほどに縮み、割り当ての一覧として読めるようになる。設定のし忘れ（`deviceType` の書き忘れなど）が起きにくくなる。
- **既存機能への影響**：割り当ての内容と `Bind` を呼ぶ順番を変えなければ、なし（順番が優先度に影響する可能性があるので、順番は保つ）。

### 4. モデルのマテリアルの色の読み取りをまとめる

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp:194`〜232（色の読み取りと、拡散テクスチャの読み込み）
  - `DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp:34` `AssimpParse::GetMaterialData`（色の読み取りは57〜80行目、テクスチャは100〜201行目）
- **問題点**：
  - マテリアルの色（環境光・拡散・鏡面・発光）を読み取る処理と、テクスチャを読み込む処理（埋め込みかファイルか、失敗したら error 画像）が2か所にある。
  - ただし、テクスチャの探し方が違う。AssimpParse は参照されたパスが無ければ親フォルダまで遡って探すが、SkeletalMesh はテクスチャフォルダの中をファイル名だけで探す。
- **再利用できる既存関数**：なし
- **方法**：
  - まずは色の読み取りだけを共通の関数にする。共通にする前に、2か所で読み取る項目と、読み取れなかったときの初期値が同じかを確かめる。
  - テクスチャの探し方をそろえると、スキンメッシュで見つかるテクスチャが変わり得るので、リファクタリングとは別に判断する。
- **メリット**：マテリアルの項目を増やすときに、1か所を直せば済む。
- **既存機能への影響**：色の読み取りだけなら、なし。

### 5. Renderer の D3D オブジェクトを `ComPtr` で管理する

- **対象**：`DirectXFrameworkVer2/Source/System/Render/Renderer.h:58`〜93 の static メンバ（`sDevice`、`sDeviceContext`、`sDepthStates[]`、`sBlendState[]`、`sBlendStateATC`、`sRasterizerSolid`・`sRasterizerSolidNoCull`・`sRasterizerWireframe` など）
- **問題点**：プロジェクト全体では `ComPtr` が92か所で使われている一方、Renderer だけは生ポインタと `SAFE_RELEASE`（プロジェクト全体27か所のうち24か所が Renderer.cpp）で管理している。解放のし忘れや、解放の順番の誤りが起きやすい。
- **再利用できる既存関数**：`Microsoft::WRL::ComPtr`（ほかのクラスで使っているもの）
- **方法**：static メンバを `ComPtr` に置き換え、`GetDevice()` などは `.Get()` を返す。解放の順番を保つため、`Uninit` では今と同じ順に `Reset()` を呼ぶ（デバイスを最後にする）。
- **メリット**：解放のし忘れがなくなり、書き方がプロジェクト全体でそろう。
- **既存機能への影響**：動作は変わらない想定だが、Renderer 全体と、`GetDevice()`・`GetDeviceContext()` を使う箇所に影響が及ぶ。static の `ComPtr` はプログラム終了時にも破棄されるので、`Uninit` で確実に `Reset()` しておく必要がある。

### 6. NavigationSystem.cpp（2403行）を分割する

- **対象**：`DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp`
- **問題点**：NavMeshのリファクタリングで `Build` は工程ごとの関数に分けたが、1つのファイルに次の内容がまだ同居している。
  - 生成：無名名前空間の工程関数（1〜920行目付近）、`CollectGeometry`（1092行目）、`Build`（1172行目）
  - 経路探索・位置検索：`FindNearestPoint`（1539行目）〜`FindPathWithPolicy`（2043行目）
  - 保存・読み込み：`SaveNavMesh`（2125行目）、`LoadNavMesh`（2255行目）
  - デバッグ用の形状：`CollectNavMeshDebugGeometry`（1343行目）
- **再利用できる既存関数**：なし
- **方法**：
  - 保存・読み込みと、そのファイル形式（`NavMeshFileHeader` など）を別の .cpp に分ける。
  - 生成の工程関数と `Build` を別の .cpp に分ける。
  - 両方から使うもの（`NavObjectPtr`、`MaxObstacleIDLength`、`IsValidObstacleIDLength`、`CreateNavMeshQuery` など）は、内部用のヘッダー（例：`NavigationSystemInternal.h`）に移す。
- **メリット**：ファイルごとに役割が1つになり、探しやすくなる。
- **既存機能への影響**：なし。NavMeshの提案書の候補17・18（保存失敗時の扱い、タイルの検証）に手を付けるときに一緒に行うのが自然。

---

## 優先度：低

### 7. ログ出力をまとめる

- **対象**：プロジェクト全体。`std::cout` 51か所、`std::cerr` 96か所、`OutputDebugString` 7か所。`NavigationSystem.cpp` だけで `std::cout` が21か所あり、焼くたびにまとめて出力される。
- **問題点**：ログの出し方がばらばらで、重要度（情報・警告・エラー）や出す場所を切り替えられない。
- **方法**：重要度とカテゴリを指定できる小さなログ関数を作り、NavigationSystem など出力の多いところから少しずつ置き換える。
- **既存機能への影響**：ログの出力の形が変わる。動作には影響しない。

### 8. デバッグ描画で毎フレーム GPU バッファを作るのをやめる

- **対象**：`DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:160` `DebugDraw::DrawVolumes`
- **問題点**：コーン1つごとに（206行目のループ）、毎フレーム頂点バッファとインデックスバッファを4つ作っている（289〜296行目）。角柱（`DrawPrisms`、327行目）は全部を1回にまとめているが、それでも毎フレーム2つ作っている（379・380行目）。
- **再利用できる既存関数**：`LineRenderer` の、作っておいたバッファを毎フレーム更新する方式（`LineRenderer.cpp:56` の `Update`）
- **方法**：コーンも角柱と同じく1回にまとめる。さらに、作っておいたバッファを更新する方式にする。
- **既存機能への影響**：なし。デバッグ表示だけの話なので、優先度は低い。

### 9. 関数内の static に持っている GPU リソースを移す

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp:37` の `static Shader shader;`
  - `DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:167` の `static Shader volumeShader;`
- **問題点**：関数内の static はプログラムの終了時に破棄されるので、Renderer の `Uninit` でデバイスを解放した**後**に破棄される。デバイスを作り直しても、シェーダーは作り直されない。どこで持っているかも外から分かりにくい。
- **方法**：クラスのメンバにするか、初期化・終了処理のあるクラス（`LineRenderer` のように Init / Uninit を持つもの）で管理する。
- **既存機能への影響**：なし。

### 10. コメントアウトされたコードを消す

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Input/InputAction.cpp:18`〜40、59行目（候補3と一緒に）
  - `DirectXFrameworkVer2/Source/System/Meta/Application.cpp:63`〜70（3つ目のウィンドウの設定）
  - `DirectXFrameworkVer2/Source/Component/Common/Transform.h:105` から始まるブロック
  - `DirectXFrameworkVer2/Source/System/Sound/SoundVisualizer.cpp:53` から始まるブロック
  - `DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp:831`〜835（候補1と一緒に）
- **問題点**：使われていないコードが残っていると、読むときに「生きているコードか」を毎回確かめる必要がある。
- **方法**：消す。必要になったら git の履歴から戻せる。
- **対象外**：`XAudio2Backend.cpp:300`・313 の引数の後ろのコメント（`/*, XAUDIO2_DEFAULT_CHANNELS, ...*/ // 本当`）は、本来の引数を残したメモの可能性があるので、作者に確かめるまで残す。
- **既存機能への影響**：なし。

---

## 保留

### 11. シーン内の特定コンポーネントの列挙

- **対象**：`GetRawCurrentSceneGameObjects()` で全オブジェクトを回している9ファイル（GameClearManager、LightSwitch、NavMeshSurface、ItemPickupMarker、GameObjectReference、PrefabUtility、Scene、Debugger、PhysicsQuery）
- **問題点**：
  - 「全オブジェクトを回して `GetComponent<T>`」という同じ形のループが多い。
  - `Scene::GetRawCurrentSceneGameObjects`（`DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp:359`）は、呼ぶたびに全オブジェクトのポインタを新しい vector にコピーする。当たり判定の問い合わせ（`DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp:24`）でも呼ばれている。
- **保留にする理由**：
  - シーン内部の vector を直接回す形にすると、走査中にオブジェクトが追加・削除されたとき（`Scene.cpp:44` の `AddPendingObjToSceneObj`、61行目の `Destroy`）に反復子が無効になる。
  - ループごとに条件（有効なものだけか、無効なものも含めるか）が違う。NavMeshの提案書でも同じ理由で保留にした。
- **見直す時期**：当たり判定の重さが問題になったとき、またはシーン全体のAPIを見直すとき。

---

## 補足

### リファクタリングではないが、気付いたこと

- TODO コメントが11件ある。そのうち次の2件は処理の重さに関するもので、性能改善の候補になる。
  - `DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp:105`：UUIDからゲームオブジェクトを取得する処理が重い
  - `DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp:120`：「ここ重い」

### 動作の確認方法

変更の前後で、関係するテストを流して結果を比べる。基準の作業ツリーでは、次の3つのテストが変更前から失敗している（NavMeshのリファクタリングの前から同じ箇所で失敗していることを確認済み）。

- `tests/RunNavMeshObstacleTests.ps1`：最後の「Reloading the shipped Alpha scene must restore the detour」だけ
- `tests/RunBottleThrowTests.ps1`：「Spawn room must have a floor and a ceiling」
- `tests/RunDebugSceneTests.ps1`：「Player feet must align with the stage floor」
