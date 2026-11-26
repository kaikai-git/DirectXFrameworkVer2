# プロジェクト全体のリファクタリング案

DirectXFrameworkVer2 全体（cpp 173本・h 214本、約5.7万行）を調べ、リファクタリングした方がよい箇所をまとめた提案書です。
この文書は提案だけで、ここに書いたリファクタリングはまだ行っていません。

- 基準のコミット：`173560d3`（メッシュコライダーバグ修正）
- 行番号はすべてこのコミット時点のもの
- パスはリポジトリのルートからの相対パス

## 改訂履歴

- 第1版：Claude が調査して作成（基準は `e18d60eb` に未コミットのNavMeshリファクタリングを加えた作業ツリー）
- 第2版：Codex のレビュー（[ProjectRefactoringReview.md](ProjectRefactoringReview.md)）を反映。主な変更は次のとおり
  - レビューで見つかった MeshCollider の押し出し深さの不具合を修正した（`173560d3`）。「修正済み」の節に移した
  - 候補2を「計算を変えずに移すだけ」に変えた。2つの実装は境界で結果が実際に変わるため（反例を記載）
  - 候補3・4・5・6・8・9・10・11の方法を、レビューの指摘に合わせて直した
  - 候補1に、Codex が見つけた未使用のものを加えた
  - Codex が挙げた候補を12〜14として加えた
  - 第1版の事実の誤り（解放順の説明、`LineRenderer` の `Uninit`、行番号の範囲など）を直した

## 前提と方針

- 処理結果と既存の仕様を変えないことを最優先にする。結果が変わる可能性がある部分は、各候補の「既存機能への影響」に書いた。動作が変わるものは「別に扱う」に分けた。
- 無理な共通化はしない。条件が少しずつ違う処理は、まとめずにそのまま残す。
- コードを変えるときは、リポジトリ直下の `AGENTS.md` のコメント規約と命名規約に従う。
- NavMesh周り（NavMeshObstacle・NavMeshSurface・NavigationSystem）は、すでに別の提案書で整理したので、ここでは残っている大きな課題（候補6）だけを扱う。

## 調べた結果、問題がなかったもの

次の項目は規約どおりで、直す必要がなかった。

- 通常の `enum`（`enum class` でないもの）：なし
- 手書きのenum名前表（`case X: return "X";`）：なし。`EnumUtility` を使っている
- `m_` 接頭辞のメンバ変数：コメントアウトされた1行（候補1）だけ

---

## 修正済み

### MeshCollider の押し出し深さの誤り（`173560d3` で修正）

- **場所**：`DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp:518` `MeshCollider::IntersectsCapsule`
- **内容**：一番近い三角形を「距離の2乗」で選んでいたのに、押し出し深さを求めるときに、その2乗の値を距離として半径から引いていた。距離が1より短いと深さを多く、長いと少なく（負なら0に）見積もっていた。この深さは、最初からめり込んでいたときの押し戻し（`KinematicMover::ResolveInitialPenetration` → `Physics::ComputePenetration`、`Physics.cpp:266`）に使われる。
- **修正**：半径と差を取る前に平方根で距離へ戻した（610行目）。2乗の値を持つ変数の名前を `distanceSquared`・`nearestDistanceSquared` にした。
- **確認**：
  - 回帰テスト `tests/MeshColliderDepthTests.cpp`（`tests/RunMeshColliderDepthTests.ps1`）を追加した。一辺2の立方体の真上にカプセルを置き、「上面まで0.5・半径1」「上面まで2・半径3」「2倍に拡大した立方体」の3つで、深さが「半径 − 距離」になること、その深さで押し出すと離れ、99%では重なったままであることを確かめる。修正前のコードでは0.5を期待して0.75が返り、失敗することを確認した。
  - 移動・当たり判定・MeshCollider・AlphaScene に関わる既存テスト33本を修正の前後で流し、結果がすべて同じであることを確認した（「補足」の既知の失敗を参照）。

---

## レビューしてほしい観点

1. 第2版で直した内容に、事実の誤りがないか（行番号、反例、「守る動き」）
2. 「結果は変わらない」とした候補が、本当に結果を変えないか
3. 優先度と着手の順番が妥当か。見落としている候補はないか
4. 無理な共通化になっている案はないか

## 優先度の一覧

| 優先度 | 候補 |
|---|---|
| 高 | 1. 使われていない・中身のないコードを消す<br>2. 線分・三角形の距離計算を CollisionMath へ移す（計算は変えない） |
| 中 | 3. `InputAction::Init`（290行）の繰り返しをまとめる<br>4. モデルのマテリアルの色の読み取りをまとめる<br>5. Renderer の D3D オブジェクトを `ComPtr` で管理する<br>6. NavigationSystem.cpp（2403行）を分割する<br>9. 関数内の static に持っている GPU リソースの寿命を整理する |
| 低 | 7. ログ出力をまとめる<br>8. デバッグ描画の GPU バッファを使い回す<br>10. コメントアウトされたコードを消す<br>12. レイ・線分と AABB の区間計算の重複<br>13. AssimpParse の解析結果を static に溜める作り |
| 保留 | 11. シーン内の特定コンポーネントの列挙 |
| 別に扱う | 14. 描画の初期化に失敗したときの扱い |

優先度の基準：
- 高：不具合の原因になり得るか、効果が大きく、結果が変わらず、安全に行える
- 中：効果はあるが、変更量が多いか、少し注意が要る
- 低：効果が小さい、または好みの範囲

第1版から、候補9を「低」から「中」に上げた。Renderer の終了処理（候補5）と寿命をそろえる必要があり、候補5と組で行うため。

## 着手の順番

**1・10 → 2 → 3 → 4 → 6 → 5・9 → 8 → 7**

- 1と10は、どちらも使われていないコードを消すだけなので、最初にまとめて行う。同じ箇所（Debugger のコメント、InputAction のコメント）は、どちらか一方でだけ扱う。
- 2は当たり判定の中心にある計算なので、テストで確かめながら単独で行う。まずは計算を変えずに移すだけにし、2つの計算を1つにするかは別に判断する。
- 3と4は、登録の順番とマテリアルの初期値を保つ小さな変更として、別々に行う。
- 6はファイルの分割だけを単独で行う。NavMeshの提案書の候補17・18（保存失敗時の扱い、タイルの検証）は、分割を確かめた後に別に扱う。
- 5と9は、Renderer の持ち方と終了処理を整理してから、共有するデバッグ用の資源の寿命を合わせる。
- 8は、実測で作成の負荷が分かった場合に、バッファの使い回しから始める。7は、出力先の決まりを定めてから範囲を絞って行う。
- 11は保留のまま。14は動作が変わるので、リファクタリングとは別に扱う。

---

## 優先度：高

### 1. 使われていない・中身のないコードを消す

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h:59`（宣言）と `BoxCollider.cpp:226`〜257（定義とコメント）の `BoxCollider::HitCheckAABB`
  - `DirectXFrameworkVer2/Source/System/Debug/Debugger.h:62`（宣言）、`Debugger.cpp:141`（呼び出し）、`Debugger.cpp:824`〜837（定義）の `Debugger::DebugDrawRay`
  - `DirectXFrameworkVer2/Source/System/Physics/Physics.h:113` のコメントアウトされた `s_DebugLines`、119行目の `m_debugRays`
  - 第2版で追加（Codex の指摘）：
    - `DirectXFrameworkVer2/Source/System/Input/InputAction.h:14` の `Binding::bindingType`（宣言だけで、登録も取得も `bindingValue` を使っている）
    - `DirectXFrameworkVer2/Source/System/Render/Renderer.h:88`（宣言）と `Renderer.cpp:160`（定義）の `sBlendStateATC`（宣言と定義だけ）
    - `Renderer.h:93`（宣言）と `Renderer.cpp:165`（定義）の `sRasterizerWireframe`（239行目で作り、`UninitDevice` で解放するだけで、どこでも使っていない。作るときの戻り値も確かめていない）
- **問題点**：
  - `HitCheckAABB` はどこからも呼ばれていない（ソースとテストを検索して確認）。しかも計算が誤っている。最小・最大の座標を「中心 ± 大きさ」で求めているが、正しくは「中心 ± 大きさの半分」。ローカル座標の中心をそのまま使い、Transform も反映していない。当たると `std::cout << "Hit"` を出すだけの作りかけ。
  - `DebugDrawRay` は、Debugger の `BeginFrame` から（デバッガが有効なときに）毎フレーム呼ばれるが、本体は初期化チェックの後のブロックが丸ごとコメントアウトされていて、何もしていない。コメントの中身は、もう存在しない `Physics2D::s_DebugLines` を参照している。レイの描画は、別の経路（`Physics::DrawRay` から `DebugDraw::AddLine`）で行われている。
  - `Physics.h` の2行は古いコメント。`m_debugRays` は static なので、今の命名規約なら `s` 接頭辞になる。
- **再利用できる既存関数**：なし（消すだけ）
- **方法**：すべて削除する。`DebugDrawRay` は宣言・定義・呼び出しの3か所、`sRasterizerWireframe` は宣言・定義・作成・解放の4か所を消す。
- **メリット**：誤った実装や使われていないメンバを、後から誰かが使ってしまう危険がなくなる。候補5（`ComPtr` 化）で移す対象も減る。
- **既存機能への影響**：なし。

### 2. 線分・三角形の距離計算を CollisionMath へ移す（計算は変えない）

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp` の無名名前空間にある3つの関数
    - 21行目 `PointTriangleDistanceSquared`（点と三角形）
    - 93行目 `SegmentSegmentDistanceSquared`（線分と線分）
    - 161行目 `SegmentTriangleDistanceSquared`（線分と三角形。212・214・223行目で上の2つを使い、586行目の `IntersectsCapsule` から呼ばれる）
  - `DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp:286` `CapsuleOverlapsCapsule` の中の、2本の線分の最も近い点を求める部分（295〜318行目）
- **問題点**：
  - 線分同士の最短距離を求める計算が、CollisionMath と MeshCollider に別々に書かれている。
  - MeshCollider の3つの関数は、クラスに依存しない幾何計算なのに、無名名前空間に埋まっていて、他から使えない。
- **2つの実装は結果が変わり得る（第1版の「数学的には同じ」は誤り）**：
  - CollisionMath は `t = (b * s + f) / e` を求めてから `t < 0`・`t > 1` と比べる（315〜317行目）。MeshCollider は割る前の `tNumerator <= 0`・`tNumerator >= e` で比べ、等号のときも `s` を求め直す（137・142行目）。
  - どちらも分母 `a * e - b * b` が `MathUtility::ZeroEpsilon`（1e-6）以下なら `s` を求めない。そのため、平行でなくても線分が短いと、最も近い点が変わる。
  - 反例：線分 `(-1/64, 0, 0) → (1/64, 0, 0)` と `(0, 0, 0) → (0, 1/32, 0)`。長さの2乗はどちらも 1/1024、分母は 1/1048576（1e-6 未満）、`t` の分子は 0。CollisionMath は `s = 0` のままで距離の2乗が 1/4096 になるが、MeshCollider は `s = 1/2` に求め直して距離が 0 になる。半径の和を 1/128 にすると、カプセル同士の判定が「離れている」から「重なっている」に変わる。
  - ゲームのカプセルは大きいので、実際に差が出る場面はほとんど無いが、「同じ値になる」とは言えない。
- **再利用できる既存関数**：CollisionMath（`PointAABBDistanceSquared`、`SegmentAABBDistanceSquared` など、同じ種類の関数がすでに並んでいる）
- **方法**：
  - まず、MeshCollider の3つの関数を、演算と比較の条件ごとそのまま CollisionMath へ移す。外から使う `SegmentTriangleDistanceSquared` だけをヘッダーで公開し、残りの2つは CollisionMath.cpp の中に置く。
  - `CapsuleOverlapsCapsule` は今の計算のまま残す。2つの計算を1つにするかは、境界条件を比べたうえで別に判断する。
  - 1つにする場合は、短い線分、点に退化した線分、平行、端点、半径の和ちょうどの場合で、重なりの真偽だけでなく、最も近い点・法線・距離も比べる。`CapsuleOverlapsCapsule` は半径の和ちょうどを「重なり」に含め、`CapsuleCapsulePenetration`（113行目）は含めない、という今の違いも保つ。
- **メリット**：幾何計算が CollisionMath に集まり、MeshCollider 以外からも使える。
- **既存機能への影響**：計算を変えずに移すだけなら、なし。

---

## 優先度：中

### 3. `InputAction::Init`（290行）の繰り返しをまとめる

- **対象**：`DirectXFrameworkVer2/Source/System/Input/InputAction.cpp:12`〜302 `InputAction::Init`
- **問題点**：
  - 実際に動く入力の割り当て25個（`Bind(Action::...)` の呼び出し。40行目の26個目はコメントの中）ごとに、`Binding` を作って `actionMap`・`actionType`・`bindingValue`・`deviceType` を設定する5〜6行が繰り返されている。
  - 18〜40行目にコメントアウトされた割り当て（ジャンプと移動）、59行目にコメントアウトされたスティックの割り当てが残っている。
- **再利用できる既存関数**：なし
- **方法**：
  - `Binding` を組み立てる関数を、`Init` の中のラムダか、private の静的メンバ関数として作る。`InputAction::Binding` は private の型（`InputAction.h:10`）なので、無名名前空間の関数からは型の名前を書けない。
  - UI のクリック（242行目）は、既存の `playerMouseClick` をコピーしてマップだけを変えているので、その形を保つ。
  - 割り当ての値、軸の並び、マップ、デバイス、登録の順番、割り当てごとの理由のコメント（例：ゲームパッドのダッシュを左スティック押し込みの `StartDash` にした理由）を保つ。`Init` の冒頭で行っている入力システムの設定と、登録一覧の消去もそのまま残す。
  - コメントアウトされた割り当ては、候補10として消す（この候補ではなく、どちらか一方でだけ扱う）。
- **登録の順番を保つ理由**：`Bind`（303行目）は末尾に追加する。`GetAxis`（367行目）は絶対値が同じなら先の値を残し、`GetVector2`（395行目）は最初に当てはまった割り当てで返す。順番を変えると、入力の結果が変わり得る。
- **メリット**：60行ほどに縮み、割り当ての一覧として読めるようになる。設定のし忘れが起きにくくなる。
- **既存機能への影響**：割り当ての内容と順番を変えなければ、なし。

### 4. モデルのマテリアルの色の読み取りをまとめる

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp:187`〜233（色の初期値、色の読み取り、拡散テクスチャの読み込み）
  - `DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp:34` `AssimpParse::GetMaterialData`（色の読み取りは57〜87行目、光沢は90〜96行目、テクスチャは100〜230行目）
- **問題点**：マテリアルの色（環境光・拡散・鏡面・発光）と光沢を読み取る処理が2か所にある。
- **2か所の違い（第2版で確認）**：
  - 読み取る4つのキーと、読み取れたときに RGBA をそのまま使う点は同じ。読み取れなかったときの拡散 `(1,1,1,1)` と光沢 `0` も同じ。
  - 読み取れなかったときの環境光・鏡面・発光の初期値が違う。SkeletalMesh は `(0,0,0,1)`、AssimpParse は `(0,0,0,0)`。StaticMesh は読み取ったアルファもマテリアルに写すので、初期値をそろえると保持するデータが変わる。
  - テクスチャは、探す場所以外にも違いが多い。SkeletalMesh は拡散テクスチャの0番だけを調べ、指定が無ければ読み込まず、読み込めたら有効にする。AssimpParse は指定が無くてもエラー画像を試し、複数の参照を順に調べて最後に成功した画像を残す。絶対パスはそのまま使い、相対パスは親フォルダまで遡って探す。
- **再利用できる既存関数**：なし
- **方法**：
  - 「読み取れたときだけ色を設定する」処理だけを共通にする。読み取れなかったときの初期値（RGBA と光沢）は、それぞれの経路に残す。
  - テクスチャの件数、探し方、失敗したときの代わりの画像、有効にする条件は、今回の共通化から外す。
  - 色のキーがあるモデルと無いモデルで、描画の結果に加えて、取り込んだマテリアルのデータも変更の前後で比べる。
- **メリット**：マテリアルの項目を増やすときに、色の読み取りは1か所を直せば済む。
- **既存機能への影響**：初期値を各経路に残せば、なし。

### 5. Renderer の D3D オブジェクトを `ComPtr` で管理する

- **対象**：`DirectXFrameworkVer2/Source/System/Render/Renderer.h:58`〜93 の static メンバ（`sDevice`、`sDeviceContext`、`sDepthStates[]`、`sBlendState[]`、`sRasterizerSolid`、`sRasterizerSolidNoCull` など）
- **問題点**：プロジェクト全体では `ComPtr` を92か所で使っている一方、Renderer は生ポインタと `SAFE_RELEASE` で管理している（`SAFE_RELEASE` は、マクロの定義1件と呼び出し26件。そのうち Renderer.cpp の呼び出しが24件）。解放のし忘れが起きやすい。
- **今の解放順（第1版の説明は誤り）**：`UninitDevice`（`Renderer.cpp:665`）は、深度ステート → ブレンドステート → コンテキスト → **デバイス** → ラスタライザーの順に解放している。第1版の「今と同じ順で、デバイスを最後に」は両立しない。
- **再利用できる既存関数**：`Microsoft::WRL::ComPtr`（ほかのクラスで使っているもの）
- **方法**：
  - static の持ち主のメンバを `ComPtr` にする。`GetDevice()`・`GetDeviceContext()` などの公開の取得関数は、今と同じく生ポインタを返し、コンテキストのスレッド確認（`Renderer.h:207`）も保つ。
  - 内部で D3D の関数に渡すときは `.Get()` を使い、出力先には新しく取得するのか上書きするのかで使い分ける。
  - `InitDevice`（175行目）には途中で戻る箇所が多い（215行目など）。メンバを `ComPtr` にしただけでは、初期化の途中で失敗して戻ったときに、それまでに取得した参照は残る。途中で取得した参照をどう扱うかを決める。
  - 持ち方を移すだけの段階では、今の解放順をそのまま保つ。順番や失敗からの復旧を変える場合は、その変更を明記して別に確かめる。
  - 使われていない `sBlendStateATC`・`sRasterizerWireframe` は、候補1で先に消しておく。
- **メリット**：解放のし忘れがなくなり、書き方がプロジェクト全体でそろう。
- **既存機能への影響**：解放順を保てば、なし。ただし影響範囲が Renderer 全体と、`GetDevice()`・`GetDeviceContext()` を使う箇所に及ぶ。

### 6. NavigationSystem.cpp（2403行）を分割する

- **対象**：`DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp`
- **問題点**：NavMeshのリファクタリングで `Build` は工程ごとの関数に分けたが、1つのファイルに次の内容がまだ同居している。
  - 生成：`CollectGeometry`（1092行目）、`Build`（1172行目）と、無名名前空間の工程関数
  - 経路探索・位置検索：`FindNearestPoint`（1539行目）〜`FindPathWithPolicy`（2043行目）
  - 保存・読み込み：`SaveNavMesh`（2125行目）、`LoadNavMesh`（2255行目）
  - デバッグ用の形状：`CollectNavMeshDebugGeometry`（1343行目）
  - 冒頭の無名名前空間には、生成の工程関数のほかに、保存形式（25行目付近の `NavMeshFileHeader` など）、保存対象の判定（`IsSavableTile`）、Query の作成（`CreateNavMeshQuery`）も混ざっている。前半をまとめて「生成用」に移すと、境目があいまいになる。
- **再利用できる既存関数**：なし
- **方法**：
  - 生成用と、保存・読み込み用の .cpp に分ける。ファイル形式の構造体と保存対象の判定は、保存・読み込み側に閉じ込める。
  - 両方から使うもの（`NavObjectPtr`、`MaxObstacleIDLength`、`IsValidObstacleIDLength`、`CreateNavMeshQuery` など）だけを、内部用のヘッダーに移す。実際に共有するものだけに絞る。
  - `ReplaceNavMesh`（1320行目）は、生成と読み込みの両方の差し替えの境目として残す。所有権の受け渡し、ログ、今の保存形式と旧版（v1）の読み込みを保つ。
  - 新しいファイルを `.vcxproj` と `.filters` に追加し、ファイルを移すだけの変更として確かめる。
  - NavMeshの提案書の候補17・18（保存失敗時の仕様、読み込みの検証）は、この分割と同時に行わない。同時に行うと、既存のアセットや失敗時の違いの原因を追いにくくなるため、分割を確かめた後に別に扱う。
- **メリット**：ファイルごとに役割が1つになり、探しやすくなる。
- **既存機能への影響**：ファイルを移すだけなら、なし。

### 9. 関数内の static に持っている GPU リソースの寿命を整理する

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp:37` の `static Shader shader;`（38行目の `hasTried` で、失敗しても1回だけ試す）
  - `DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:167` の `static Shader volumeShader;`（成功するまで、必要になるたびに試し直す）
  - `DirectXFrameworkVer2/Source/System/Debug/LineRenderer.h:17`〜21 の static のバッファとシェーダー
- **問題点**：
  - 関数内の static はプログラムの終了時に破棄されるので、Renderer の `UninitDevice` でデバイスを解放した後に破棄される。デバイスを作り直しても作り直されない。どこで持っているかも外から分かりにくい。
  - `Shader::ClearCache()`（`Shader.cpp:98`）はキャッシュ側の参照を消すが、作成済みの `Shader` が持っている参照は残る。
  - 第1版で「Init / Uninit を持つクラスの例」として挙げた `LineRenderer` は、`Init`（`LineRenderer.cpp:12`）しか持っておらず、`Uninit` は無い（第1版の誤り）。`LineRenderer` 自身も寿命の整理の対象になる。
- **再利用できる既存関数**：なし
- **方法**：
  - デバイス単位で共有する形は保ったまま、`UninitDevice` から明示的に解放し、「作成済み」「試行済み」の状態も戻す。
  - シェーダーごとの試し直しの方針（カーテンは1回だけ、デバッグ図形は成功するまで）は保つ。単純に共通化すると、失敗したときの動きが変わる。
  - デバイスの作り直しまで保証するなら、シェーダー以外の資源（カーテンの `EnsureResources`（`CurtainRenderer.cpp:127`）が、同じモデルのキーなら再読み込みを省く経路など）も別に対象に含める。
  - 候補5で Renderer の終了処理を整理してから行う。
- **メリット**：GPU リソースの寿命が Renderer の初期化・終了とそろい、隠れた状態が無くなる。
- **既存機能への影響**：試し直しの方針を保てば、なし。

---

## 優先度：低

### 7. ログ出力をまとめる

- **対象**：プロジェクト全体。`std::cout` 51か所、`std::cerr` 96か所、`OutputDebugString` 7か所。`NavigationSystem.cpp` の `std::cout` 21か所には、焼くときのログのほか、デバッグ用の形状を取り出すときの三角形の数のログ（1520行目）も含まれる。
- **問題点**：ログの出し方がばらばらで、重要度（情報・警告・エラー）や出す場所を切り替えられない。
- **注意**：標準出力、標準エラー、デバッガへの出力は、それぞれ別の出力先。デバッガへの出力には、ワイド文字列を使うもの（`Shader.cpp:70`、`TextRenderer.cpp:208`）もある。
- **方法**：
  - 出力の多い NavMesh などから始める。ログを移す段階では、出力先と文字の扱いを保つ。
  - 改行や `std::endl` によるフラッシュ、重要度による非表示、出力先の変更を行う場合は、どの出力が変わるかを明記する。
- **既存機能への影響**：出力先と形を保てば、なし。

### 8. デバッグ描画の GPU バッファを使い回す

- **対象**：`DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:160` `DebugDraw::DrawVolumes`
- **問題点**：表示しているビューごとの描画で、コーン1つごとに（206行目のループ）頂点バッファとインデックスバッファを4つ作っている（289〜296行目）。角柱（`DrawPrisms`、327行目）は全部を1回にまとめているが、それでも毎回2つ作っている（379・380行目）。
- **注意（第2版で確認）**：
  - 今はコーンごとに「半透明の面 → 不透明の線」の順に描き、最後に角柱を描いている。各コーンの面と線をそれぞれまとめて1回で描くと、前のコーンの線に後のコーンの面が重なる場合に、重ね方の順番が変わる。
  - 第1版で例に挙げた `LineRenderer` の方式は、2頂点の固定のバッファを更新する例で、そのまま使えない。`VertexBuffer::Update`（`VertexBuffer.h:62`）には容量が足りないときの扱いが無く、`IndexBuffer` には更新の入口が無い。
- **方法**：
  - まず、バッファの使い回しだけを行う。容量を超えたときに作り直す方法と、インデックスの更新方法を決める。
  - ビューごとの表示の条件、面・線・角柱の描画順、ブレンドと深度の状態は保つ。
  - 描画の呼び出しを1回にまとめるのは、別の段階として、図形が重なる場合の表示を比べてから行う。
- **既存機能への影響**：描画順を保てば、なし。デバッグ表示だけの話なので、実測で負荷が分かった場合に行う。

### 10. コメントアウトされたコードを消す

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Input/InputAction.cpp:18`〜40（ジャンプと移動）、59行目
  - `DirectXFrameworkVer2/Source/System/Meta/Application.cpp:62`〜71（3つ目のウィンドウの設定と登録）
  - `DirectXFrameworkVer2/Source/Component/Common/Transform.h:105`〜109 のブロックと、その直前104行目のコメント「孫以下にある同じ型のコンポーネントも追加する」
  - `DirectXFrameworkVer2/Source/System/Sound/SoundVisualizer.cpp:53`〜56（`OnSoundEmitted` の中の、コメントアウトされた有効チェック）
- **問題点**：使われていないコードが残っていると、読むときに「生きているコードか」を毎回確かめる必要がある。Transform.h の104行目のコメントは、コメントアウトされたコードの説明のまま残っていて、今の動き（直接の子だけを調べる）と合っていない。
- **方法**：
  - コメントアウトされたブロックと、そのブロックにだけ対応する説明のコメントを消す。
  - Transform.h は、「直接の子だけを調べる」という今の仕様をコメントに残す。
  - SoundVisualizer は、ほかの場所にある有効な描画のチェックは残す。
  - Debugger.cpp のコメント（831〜835行目）は、候補1で関数ごと消す。InputAction のコメントは、候補3と候補10のどちらか一方でだけ扱う。
- **対象外**：`XAudio2Backend.cpp:300`・313・323 の引数の後ろのコメント（`/*, XAUDIO2_DEFAULT_CHANNELS, ...*/ // 本当６個の引数を持っている`）は、本来の引数を残したメモの可能性があるので、作者に確かめるまで残す。
- **既存機能への影響**：なし。

### 12. レイ・線分と AABB の区間計算の重複（第2版で追加）

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp:142` `BoxCollider::UpdateRayAABBIntersectionInterval`
  - `DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp:851` `MeshCollider::IntersectsBounds` の中（859〜875行目）
  - `DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp:197` `SegmentAABBDistanceSquared` の中（208行目から）
- **問題点**：各軸の「板（スラブ）」で交差する区間を狭めていく計算が3か所にある。
- **注意**：割り算か逆数の掛け算か、区間の上限、交差した点を出すかどうかが、それぞれ違う。
- **方法**：演算と出力の条件をそのまま保てる部分だけを、共通の関数にする。保てない部分は残す。
- **既存機能への影響**：演算を保てば、なし。

### 13. AssimpParse の解析結果を static に溜める作り（第2版で追加）

- **対象**：`DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.h:49`〜54 の static 関数と、`StaticMesh.cpp:42` の mutex
- **問題点**：AssimpParse は解析の結果を static に溜め、`StaticMesh::Load` は「解析 → 結果のコピー」までを mutex で順番に処理している。
- **方法**：解析の結果を呼び出しごとに返す形にすれば、共有の状態と、ロックする範囲を見直せる。GPU 資源を作る側に必要なスレッドの条件は、別に保つ。
- **既存機能への影響**：設計の変更なので、読み込みのテスト（SceneLoader など）で確かめながら行う。

---

## 保留

### 11. シーン内の特定コンポーネントの列挙

- **対象**：`GetRawCurrentSceneGameObjects()` を呼んでいる箇所。.cpp の8ファイル（GameClearManager、LightSwitch、NavMeshSurface、ItemPickupMarker、GameObjectReference、PrefabUtility、Debugger、PhysicsQuery）と、ヘッダーの `DirectXFrameworkVer2/Source/Component/Common/ParentSelectCombo.h:32`（第1版で漏れていた）。`Scene.cpp` は定義側。
- **問題点**：
  - 「全オブジェクトを回して `GetComponent<T>`」という同じ形のループが多い。
  - `Scene::GetRawCurrentSceneGameObjects`（`DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp:359`）は、呼ぶたびに全オブジェクトのポインタを新しい vector に作る。
- **保留にする理由**：
  - シーン内部の vector を直接回す形にすると、走査中にオブジェクトが追加・削除されたとき（`Scene.cpp:44` の `AddPendingObjToSceneObj`、61行目の `Destroy`）に反復子が無効になる。
  - ループごとに条件（有効なものだけか、無効なものも含めるか）が違う。
  - PhysicsQuery（`PhysicsQuery.cpp:24`）は、所有の階層とレイヤーで絞り込み、1つのオブジェクトの複数の Collider を扱い、visitor の結果で途中で打ち切る。「1つのオブジェクトから `GetComponent<T>` で最初の1つを取る」共通の処理に置き換えると、問い合わせの結果が変わるので、共通化の対象から外す。
- **見直す時期**：実測でポインタの一覧を作る処理が重いと分かったとき。その場合も、PhysicsQuery は今の絞り込み、全 Collider の列挙、打ち切り、走査中の変更の条件を保てる方法を、その問い合わせに絞って考える。

---

## 別に扱う

### 14. 描画の初期化に失敗したときの扱い（第2版で追加）

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Meta/Application.cpp:33`：`Renderer::InitDevice()` の `HRESULT` を受け取るが、確かめずに44行目のウィンドウ作成へ進む
  - `DirectXFrameworkVer2/Source/System/Render/Renderer.cpp:239`：`sRasterizerWireframe` の作成の戻り値を確かめていない（241行目はその前の `hr` を見ている）。SwapChain の前の DXGI のインターフェース取得（392行目の `QueryInterface` など）も、戻り値を確かめずに、取得したものを次の呼び出しで使っている
- **問題点**：初期化に失敗しても、気付かずに先へ進んでしまう。
- **方法**：どこで処理を中止するかと、途中まで初期化したものの後始末を決める。
- **別に扱う理由**：失敗したときの動作が変わるので、リファクタリング（動作を変えない整理）ではない。候補5の持ち方の変更とも分けて行う。

---

## 補足

### リファクタリングではないが、気付いたこと

- TODO コメントが11件ある。そのうち次の2件は処理の重さに関するもので、性能改善の候補になる。
  - `DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp:105`：UUIDからゲームオブジェクトを取得する処理が重い
  - `DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp:120`：「ここ重い」

### 動作の確認方法と、既知の失敗

変更の前後で、関係するテストを流して結果を比べる。2026-11-26 に、移動・当たり判定・MeshCollider・AlphaScene に関わる次の33本を、`081fd054` 相当のコード（MeshCollider の修正前）と `173560d3`（修正後）で流して比べた。

AreaAwarenessGrid, BottleThrow, CrouchTutorial, Curtain, DamageVignette, DebugScene, DiscoverySound, DoorBarricade, DoorPush, EnemyAttack, EnemyCooking, EnemyDebugControl, EnemyHeadVision, EnemySearch, EnemyUnseenPatrol, EntranceExitClear, FrameCostProfile, GameBGM, GameClear, ItemPickupPrompt, LighterFlame, MoveTutorial, NPCTestScene, NavMeshObstacle, Particle, PatrolRoute, PlayerBody, PlayerLean, PlayerMarkerPosture, SceneLoader, VentCoverBehaviour, WakeUpCutscene, WindowGlass

次の5本は、どちらのコードでも同じメッセージで失敗する既知の失敗。

| テスト | 失敗メッセージ |
|---|---|
| `tests/RunNavMeshObstacleTests.ps1` | Reloading the shipped Alpha scene must restore the detour（最後の確認だけ） |
| `tests/RunBottleThrowTests.ps1` | Spawn room must have a floor and a ceiling |
| `tests/RunDebugSceneTests.ps1` | Player feet must align with the stage floor |
| `tests/RunDoorPushTests.ps1` | Door 73a50a25-10c5c04-5dc8f98a-a7044c99 must not hit HouseBody at -180 degrees |
| `tests/RunGameBGMTests.ps1` | Game BGM must play at half volume |

- 33本を続けて流すと、まれに `LNK1104`（出力先の exe を一時的に開けない）で1本実行できないことがある。その1本を流し直せば実行できる。
- EnemyAttack・FrameCostProfile・PlayerBody は PASS の行を出さないので、終了コードで判定する。
