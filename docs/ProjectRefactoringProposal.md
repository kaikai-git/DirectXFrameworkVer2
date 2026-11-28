# プロジェクト全体のリファクタリング案

DirectXFrameworkVer2 全体（cpp 174本・h 215本、約5.8万行）を調べ、リファクタリングした方がよい箇所をまとめた提案書です。
この文書は提案だけで、ここに書いたリファクタリングはまだ行っていません。

- 基準のコミット：`3d75a212`（NavMeshの太さを変える）
- 行番号はすべてこのコミット時点のもの
- パスはリポジトリのルートからの相対パス

## 改訂履歴

- 第1版：Claude が調査して作成（基準は `e18d60eb` に未コミットのNavMeshリファクタリングを加えた作業ツリー）
- 第2版：Codex のレビュー（[ProjectRefactoringReview.md](ProjectRefactoringReview.md)）を反映（基準 `173560d3`）。主な変更は次のとおり
  - レビューで見つかった MeshCollider の押し出し深さの不具合を修正した（`173560d3`）。「修正済み」の節に移した
  - 候補2を「計算を変えずに移すだけ」に変えた。2つの実装は境界で結果が実際に変わるため（反例を記載）
  - 候補3・4・5・6・8・9・10・11の方法を、レビューの指摘に合わせて直した
  - 候補1に、Codex が見つけた未使用のものを加えた
  - Codex が挙げた候補を12〜14として加えた
  - 第1版の事実の誤り（解放順の説明、`LineRenderer` の `Uninit`、行番号の範囲など）を直した
- 第3版：Codex の2回目の確認（[ProjectRefactoringReview2.md](ProjectRefactoringReview2.md)）を反映。主な変更は次のとおり
  - 基準を `3d75a212` に移した。`173560d3` の後に入った太線のデバッグ描画（`cd9b299b`・`3d75a212`）で行がずれたのは Shader.cpp だけ（候補7の70行目→81行目、候補9の98行目→119行目）。件数は `ComPtr` が92→96か所、`OutputDebugString` が7→8か所になった
  - 修正済みの押し出し深さの説明を、ローカル距離と拡大率まで含めて正確にした
  - 候補1の削除範囲に、ワイヤーフレーム専用の設定と不要な `hr` の判定を加え、242行目のコメントの修正を加えた
  - 候補2の「`s` を求めない」の言い方を直し、差が出る頻度の推測を外した。将来1つにする場合の条件に、`CapsuleOverlapsCapsule` の出力の決まりを加えた
  - 候補3・4・6・7・13の事実を細かく直した。候補5・8・9に、失敗したときとデバイスを作り直したときの決まりを加えた
  - 候補14に、ウィンドウ作成の戻り値の無視と、途中まで初期化したときの後始末の設計を加えた
  - 候補12・13の着手順での位置と、`5 → 9 → 8` の順にする理由を書いた
  - デバッグ線の描画を調べて見つけた候補を15〜17として加え、候補8の対象に NavMeshAgent の経路線を加えた。別にまとめていた「デバッグ線の描画のリファクタリング案」はこの版に統合した
  - 補足のテストの記述を直した（3本とも終了コードで判定する。PASS の行は2本が出す）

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
- **内容**：一番近い三角形を「距離の2乗」で選んでいたのに、押し出し深さを求めるときに、その2乗の値を距離として半径から引いていた。距離はメッシュのローカル座標で求めているので、誤りが出る境目は**ローカル距離の1**。ローカル距離が0より大きく1より短いと深さを多く、1より長いと少なく見積もり、深さが負になれば0に丸めていた。この深さは、最初からめり込んでいたときの押し戻し（`KinematicMover::ResolveInitialPenetration` → `Physics::ComputePenetration`、`Physics.cpp:266`）に使われる。
- **修正**：三角形の選択は今も2乗の距離で行い、深さを求めるときだけ平方根で距離へ戻す（610行目）。そのローカル距離に、拡大率の一番小さい軸の倍率を掛けてワールドの距離にしてから、半径との差を取る（613行目）。2乗の値を持つ変数の名前を `distanceSquared`・`nearestDistanceSquared` にした。
- **確認**：
  - 回帰テスト `tests/MeshColliderDepthTests.cpp`（`tests/RunMeshColliderDepthTests.ps1`）を追加した。一辺2の立方体の真上にカプセルを置き、次の3つで、深さが「半径 − 距離」になることを確かめる。テストは `IntersectsCapsule` を直接呼ぶ。
    - 上面まで0.5・半径1（期待する深さ0.5）
    - 上面まで2・半径3（期待する深さ1）
    - XYZを同じ2倍に拡大した立方体で、ワールドの距離1・半径1.5（期待する深さ0.5）
  - さらに、「深さ + 許容値 `0.0001`」だけ押し出すと離れ、深さの99%だけ押し出すと重なったままであることを確かめる。
  - 実行記録：修正前のコードでは0.5を期待して0.75が返り、失敗することを確認した。移動・当たり判定・MeshCollider・AlphaScene に関わる既存テスト33本を修正の前後で流し、結果がすべて同じであることを確認した（「補足」の既知の失敗を参照）。

---

## レビューしてほしい観点

1. 第3版で反映した2回目の指摘に、漏れや誤りがないか
2. 新しく加えた候補15〜17と、候補8に加えた対象に、事実の誤りがないか（行番号、線の本数、「結果が変わらない理由」）
3. 候補15を候補9より前に置く順番が妥当か（「着手の順番」を参照）
4. 無理な共通化になっている案や、逆に見送るべきでない案はないか

## 優先度の一覧

| 優先度 | 候補 |
|---|---|
| 高 | 1. 使われていない・中身のないコードを消す<br>2. 線分・三角形の距離計算を CollisionMath へ移す（計算は変えない） |
| 中 | 3. `InputAction::Init`（290行）の繰り返しをまとめる<br>4. モデルのマテリアルの色の読み取りをまとめる<br>5. Renderer の D3D オブジェクトを `ComPtr` で管理する<br>6. NavigationSystem.cpp（2403行）を分割する<br>9. 関数内の static に持っている GPU リソースの寿命を整理する<br>15. DebugDraw の線を1回の描画にまとめ、`LineRenderer` を無くす<br>16. ジオメトリシェーダーの後始末を、呼び出し側の `Unbind` 任せにしない |
| 低 | 7. ログ出力をまとめる<br>8. デバッグ描画の GPU バッファを使い回す<br>10. コメントアウトされたコードを消す<br>12. レイ・線分と AABB の区間計算の重複<br>13. AssimpParse の解析結果を static に溜める作り<br>17. 描画を読み戻すテストの重複をまとめる |
| 保留 | 11. シーン内の特定コンポーネントの列挙 |
| 別に扱う | 14. 描画の初期化に失敗したときの扱い |

優先度の基準：
- 高：不具合の原因になり得るか、効果が大きく、結果が変わらず、安全に行える
- 中：効果はあるが、変更量が多いか、少し注意が要る
- 低：効果が小さい、または好みの範囲

第1版から、候補9を「低」から「中」に上げた。Renderer の終了処理（候補5）と寿命をそろえる必要があり、候補5と組で行うため。

## 着手の順番

**1・10 → 2 →（12）→ 3 → 4 →（13）→ 6 → 17 → 15 → 5 → 9 → 8 → 7**

- 1と10は、どちらも使われていないコードを消すだけなので、最初にまとめて行う。同じ箇所（Debugger のコメント、InputAction のコメント）は、どちらか一方でだけ扱う。
- 2は当たり判定の中心にある計算なので、テストで確かめながら単独で行う。まずは計算を変えずに移すだけにし、2つの計算を1つにするかは別に判断する。
- 12は、2で距離計算を CollisionMath へ移した後に行う任意の作業。13は、4で色の読み取りを整理した後に行う任意の作業。どちらも行わなくても、ほかの候補の順番は変わらない。
- 3と4は、登録の順番とマテリアルの初期値を保つ小さな変更として、別々に行う。
- 6はファイルの分割だけを単独で行う。NavMeshの提案書の候補17・18（保存失敗時の扱い、タイルの検証）は、分割を確かめた後に別に扱う。
- 17は、15の前にデバッグ線を読み戻すテストを足すため、その共通の処理を先に用意する。
- 15を9より前に置く。15は `LineRenderer` の static のバッファとシェーダーを `DebugDraw` の static へ移すだけで、共有する GPU 資源の数は増えない。9の後にすると、9で `LineRenderer` の寿命を整理した後に `LineRenderer` ごと消すことになり、作業が無駄になる。
- `5 → 9 → 8` の順は、Renderer の持ち方と終了処理（5）を整理し、共有する GPU 資源に終了処理を設けて（9）から、使い回すバッファを増やす（8）ため。8は、15で作る容量付きの動的頂点バッファを使う。
- 8は、実測で作成の負荷が分かった場合に行う。7は、出力先の決まりを定めてから範囲を絞って行う。
- 16は他の候補と独立しているので、いつ行ってもよい。
- 11は保留のまま。14は動作が変わるので、リファクタリングとは別に扱う。候補1で消す `sRasterizerWireframe` は、14の対象から外す。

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
    - `Renderer.h:93`（宣言）と `Renderer.cpp:165`（定義）の `sRasterizerWireframe`（239行目で作り、`UninitDevice`（695行目）で解放するだけで、どこでも描画に渡していない。作るときの戻り値も確かめていない）
- **問題点**：
  - `HitCheckAABB` はどこからも呼ばれていない（ソースとテストを検索して確認）。しかも計算が誤っている。最小・最大の座標を「中心 ± 大きさ」で求めているが、正しくは「中心 ± 大きさの半分」。ローカル座標の中心をそのまま使い、Transform も反映していない。当たると `std::cout << "Hit"` を出すだけの作りかけ。
  - `DebugDrawRay` は、Debugger の `BeginFrame` から（デバッガが有効なときに）毎フレーム呼ばれるが、本体は初期化チェックの後のブロックが丸ごとコメントアウトされていて、何もしていない。コメントの中身は、もう存在しない `Physics2D::s_DebugLines` を参照している。レイの描画は、別の経路（`Physics::DrawRay` から `DebugDraw::AddLine`）で行われている。
  - `Physics.h` の2行は古いコメント。`m_debugRays` は static なので、今の命名規約なら `s` 接頭辞になる。
- **再利用できる既存関数**：なし（消すだけ）
- **方法**：
  - すべて削除する。`DebugDrawRay` は宣言・定義・呼び出しの3か所を消す。
  - `sRasterizerWireframe` は、宣言・定義・作成・解放の4か所に加え、作成の直前にあるワイヤーフレーム専用の記述子の設定（`Renderer.cpp:236`〜238）と、作成の結果ではなく1つ前の作成の結果を見ている `if (FAILED(hr))`（241行目）も消す。つまり `Renderer.cpp:236`〜241 を消す。
  - 242行目の `sDeviceContext->RSSetState(sRasterizerSolid);` は残す。同じ行のコメント「デフォルトはワイヤーフレーム表示」は実際の設定（通常の塗りつぶし）と合っていないので、実際の設定に合わせて直す。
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
  - どちらも、分母 `a * e - b * b` が `MathUtility::ZeroEpsilon`（1e-6）以下なら、最初の `s` の計算を省略する（`s = 0` のまま）。その後の端点の補正で `s` を求め直す場合がある。そのため、平行でなくても線分が短いと、最も近い点が変わる。
  - 反例：線分 `(-1/64, 0, 0) → (1/64, 0, 0)` と `(0, 0, 0) → (0, 1/32, 0)`。長さの2乗はどちらも 1/1024 で、点には退化していない。分母は 1/1048576（1e-6 以下）、`t` の分子は 0。CollisionMath は `s = 0` のままで距離の2乗が 1/4096 になるが、MeshCollider は等号の分岐で `s = 1/2` に求め直して距離が 0 になる。半径の和を 1/128 にすると、カプセル同士の判定が「離れている」から「重なっている」に変わる。
  - 「同じ値になる」とは言えない。ゲーム中に差が出る頻度は、実測で確かめるまでは書かない。
- **再利用できる既存関数**：CollisionMath（`PointAABBDistanceSquared`、`SegmentAABBDistanceSquared` など、同じ種類の関数がすでに並んでいる）
- **方法**：
  - まず、MeshCollider の3つの関数を、演算と比較の条件ごとそのまま CollisionMath へ移す。外から使う `SegmentTriangleDistanceSquared` だけをヘッダーで公開し、残りの2つは CollisionMath.cpp の中に置く。
  - `SegmentTriangleDistanceSquared` は候補の距離を `<` で比べて更新する（173〜181行目）。距離が同じなら先に調べた候補の点を残す、という順番も保つ。
  - `CapsuleOverlapsCapsule` は今の計算のまま残す。2つの計算を1つにするかは、境界条件を比べたうえで別に判断する。
  - 1つにする場合は、次の条件で比べる。
    - 短い線分、点に退化した線分、平行、端点、半径の和ちょうどの場合で、重なりの真偽だけでなく、最も近い点・法線・距離も比べる。
    - `CapsuleOverlapsCapsule` は半径の和ちょうどを「重なり」に含め、`CapsuleCapsulePenetration`（113行目）は含めない、という今の違いを保つ。
    - `CapsuleOverlapsCapsule` の出力の決まりを保つ。重なっていなくても `outNormal` に最も近い点の差を入れ（322行目）、`outSegmentDistance` が渡されていれば距離を書く（323行目）。重なっているときだけ、長さがあれば法線を正規化し（328行目）、`outPosition` を設定する（331行目）。
- **メリット**：幾何計算が CollisionMath に集まり、MeshCollider 以外からも使える。
- **既存機能への影響**：計算を変えずに移すだけなら、なし。

---

## 優先度：中

### 3. `InputAction::Init`（290行）の繰り返しをまとめる

- **対象**：`DirectXFrameworkVer2/Source/System/Input/InputAction.cpp:12`〜302 `InputAction::Init`
- **問題点**：
  - 実際に動く入力の割り当ては25個（`Bind(Action::...)` の呼び出し。40行目の26個目はコメントの中）。多くの割り当てで、`Binding` を作って `actionMap`・`actionType`・`bindingValue`・`deviceType` の4項目を設定する数行が繰り返されている。UI のクリック（242〜244行目）だけは、登録済みの `playerMouseClick` をコピーしてマップだけを変えている。
  - 18〜40行目にコメントアウトされた割り当て（ジャンプと移動）、59行目にコメントアウトされたスティックの割り当てが残っている。
- **再利用できる既存関数**：なし
- **方法**：
  - `Binding` を組み立てる関数を、`Init` の中のラムダか、private の静的メンバ関数として作る。`InputAction::Binding` は private の型（`InputAction.h:10`）なので、無名名前空間の関数からは型の名前を書けない。
  - UI のクリックは、既存の `playerMouseClick` をコピーしてマップだけを変える形を保つ。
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
- **2か所の違い**：
  - 読み取る4つのキーと、読み取れたときに RGBA をそのまま使う点は同じ。読み取れなかったときの拡散 `(1,1,1,1)` と光沢 `0` も同じ。
  - 読み取れなかったときの環境光・鏡面・発光の初期値が違う。SkeletalMesh は `(0,0,0,1)`、AssimpParse は `(0,0,0,0)`。StaticMesh は読み取ったアルファもマテリアルに写すので、初期値をそろえると保持するデータが変わる。
  - テクスチャは、探し方以外にも違いが多い。次の違いがあるので、テクスチャは今回の共通化から外す。
    - 調べる参照：SkeletalMesh は拡散テクスチャの0番だけを調べ、指定が無ければ読み込まない。AssimpParse は複数の参照を順に調べ、最後に成功した画像を残す。
    - パスの扱い：AssimpParse は、絶対パスが今の環境に存在すればそのまま使い（`AssimpParse.cpp:129`〜137、164〜168行目）、存在しなければファイル名に戻して、相対パスと同じく親フォルダまで遡って探す。SkeletalMesh はファイル名だけをテクスチャのフォルダで探す。
    - 読み込みに失敗したとき：AssimpParse は固定のパスのエラー画像（`assets/Image/error.png`、213行目）、SkeletalMesh は `AssetRegistry` のエラー画像（`SkeletalMesh.cpp:226`）を使う。
    - 有効にする条件：StaticMesh は `textureName` が空でないか（`StaticMesh.cpp:148`）、SkeletalMesh は読み込みに成功したか（`SkeletalMesh.cpp:228`〜232）でテクスチャを有効にする。
- **再利用できる既存関数**：なし
- **方法**：
  - 「読み取れたときだけ色を設定する」処理だけを共通にする。4つの色のキーと、読み取れたときの RGBA の使い方を1か所にまとめ、読み取れなかったときの初期値（RGBA と光沢）は、それぞれの経路に残す。
  - テクスチャの件数、探し方、失敗したときの代わりの画像、有効にする条件は、今回の共通化から外す。
  - 色のキーがあるモデルと無いモデルで、描画の結果に加えて、取り込んだマテリアルのデータも変更の前後で比べる。
- **メリット**：マテリアルの項目を増やすときに、色の読み取りは1か所を直せば済む。
- **既存機能への影響**：初期値を各経路に残せば、なし。

### 5. Renderer の D3D オブジェクトを `ComPtr` で管理する

- **対象**：`DirectXFrameworkVer2/Source/System/Render/Renderer.h:58`〜93 の static メンバ（`sDevice`、`sDeviceContext`、`sDepthStates[]`、`sBlendState[]`、`sRasterizerSolid`、`sRasterizerSolidNoCull` など）
- **問題点**：プロジェクト全体では `ComPtr` を96か所で使っている一方、Renderer は生ポインタと `SAFE_RELEASE` で管理している（`SAFE_RELEASE` は、マクロの定義1件と呼び出し26件。そのうち Renderer.cpp の呼び出しが24件）。解放のし忘れが起きやすい。
- **今の解放順（第1版の説明は誤り）**：`UninitDevice`（`Renderer.cpp:665`）は、深度ステート → ブレンドステート → コンテキスト → **デバイス** → ラスタライザーの順に解放している。第1版の「今と同じ順で、デバイスを最後に」は両立しない。
- **再利用できる既存関数**：`Microsoft::WRL::ComPtr`（ほかのクラスで使っているもの）
- **方法**：
  - static の持ち主のメンバを `ComPtr` にする。`GetDevice()`・`GetDeviceContext()` などの公開の取得関数は、今と同じく生ポインタを返し、コンテキストのスレッド確認（`Renderer.h:207`）も保つ。
  - 内部で D3D の関数に渡すときは `.Get()` を使い、出力先には新しく取得するのか上書きするのかで使い分ける。`3d75a212` までに増えた `CreateGeometryShader`（`Renderer.cpp:861`）も、`CreateVertexShader` などと同じく `sDevice` を使うので対象に含める。
  - `InitDevice`（175行目）には途中で戻る箇所が多い。デバイスを作った直後（215行目）だけでなく、ラスタライザー（228・234行目）、ブレンドステート、深度ステート、サンプラー（328行目）などを作る途中でも戻る。メンバを `ComPtr` にしただけでは、初期化の途中で失敗して戻ったときに、それまでに取得した参照は残る。途中で取得した参照をいつ解放するかを決める。
  - 持ち方を移すだけの段階では、今の解放順をそのまま保つ。順番や失敗からの復旧を変える場合は、その変更を明記して別に確かめる。
  - 使われていない `sBlendStateATC`・`sRasterizerWireframe` は、候補1で先に消しておく。
- **メリット**：解放のし忘れがなくなり、書き方がプロジェクト全体でそろう。
- **既存機能への影響**：次の条件をすべて保てば、なし。
  - 今の解放順
  - 高性能なアダプターでデバイスを作れなければ、既定のアダプターで作り直す流れ（181〜213行目）
  - 初期化に失敗したときに、それまでに取得した参照を解放する時点（今は `UninitDevice` まで残る）
  - 公開の取得関数が生ポインタを返すことと、コンテキストのスレッド確認

  影響範囲は Renderer 全体と、`GetDevice()`・`GetDeviceContext()` を使う箇所に及ぶ。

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
  - 経路探索・位置検索、デバッグ用の形状、状態の管理（`ReplaceNavMesh` など）は、分割した後も今の `NavigationSystem.cpp` に残る。
  - 両方から使うもの（`NavObjectPtr`、`IsValidObstacleIDLength`、`CreateNavMeshQuery` など）だけを、内部用のヘッダーに移す。`MaxObstacleIDLength`（28行目）を直接使っているのは `IsValidObstacleIDLength`（82行目）だけで、生成（1199行目）と読み込み（2353行目）はこの関数を通して使う。共有するのは検証関数だけで足りる。
  - 内部用のヘッダーには、共有する宣言と型だけを置く。関数の本体を置く場合は、`inline` にするなど、複数の .cpp から読み込んでも定義がぶつからない形にする。
  - `ReplaceNavMesh`（1320行目）は、生成と読み込みの両方の差し替えの境目として残す。所有権の受け渡し、ログ、今の保存形式と旧版（v1）の読み込みを保つ。
  - 新しいファイルを `.vcxproj` と `.filters` に追加し、ファイルを移すだけの変更として確かめる。
  - NavMeshの提案書の候補17・18（保存失敗時の仕様、読み込みの検証）は、この分割と同時に行わない。同時に行うと、既存のアセットや失敗時の違いの原因を追いにくくなるため、分割を確かめた後に別に扱う。
- **メリット**：ファイルごとに役割が1つになり、探しやすくなる。
- **既存機能への影響**：ファイルを移すだけなら、なし。

### 9. 関数内の static に持っている GPU リソースの寿命を整理する

- **対象**：
  - `DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp:37` の `static Shader shader;`（38行目の `hasTried` で、失敗しても1回だけ試す）
  - `DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:167` の `static Shader volumeShader;`（成功するまで、必要になるたびに試し直す）
  - `DirectXFrameworkVer2/Source/System/Debug/LineRenderer.h:17`〜21 の static のバッファとシェーダー。候補15を先に行うと `LineRenderer` は無くなり、この対象は「`DebugDraw` の線用のバッファとシェーダー」に置き換わる。
- **問題点**：
  - 関数内の static はプログラムの終了時に破棄されるので、Renderer の `UninitDevice`（`Renderer.cpp:665`）が自分の持つデバイスの参照を手放した後に破棄される。static が持つ参照が残っている間は、デバイスの実体（COM オブジェクト）も破棄されない。デバイスを作り直しても、static の資源は古いデバイスのまま作り直されない。どこで持っているかも外から分かりにくい。
  - `Shader::ClearCache()`（`Shader.cpp:119`）はキャッシュ側の参照を消すが、作成済みの `Shader` が持っている参照は残る。
  - 第1版で「Init / Uninit を持つクラスの例」として挙げた `LineRenderer` は、`Init`（`LineRenderer.cpp:12`）しか持っておらず、`Uninit` は無い（第1版の誤り）。`LineRenderer` 自身も寿命の整理の対象になる。
- **再利用できる既存関数**：なし
- **方法**：
  - 今の static はプロセスの中で1つを共有している。改修後は「同じデバイスを使う間」で1つを共有する形にし、`UninitDevice` から明示的に解放して、「作成済み」「試行済み」の状態も戻す。
  - シェーダーごとの試し直しの方針（カーテンは1回だけ、デバッグ図形は成功するまで、`LineRenderer` は失敗したら次の描画で試し直す（`LineRenderer.cpp:40`〜44））は保つ。単純に共通化すると、失敗したときの動きが変わる。
  - デバイスの作り直しまで保証するなら、シェーダー以外の資源（カーテンの `EnsureResources`（`CurtainRenderer.cpp:127`）が、同じモデルのキーなら再読み込みを省く経路など）も別に対象に含める。
  - 候補5で Renderer の終了処理を整理してから行う。
- **メリット**：GPU リソースの寿命が Renderer の初期化・終了とそろい、隠れた状態が無くなる。
- **既存機能への影響**：
  - 同じデバイスを使う通常の描画と、試し直しの方針は変わらない。
  - 変わるのは、デバイスを作り直したとき。今は古いデバイスで作った資源を使い続ける（または、試行済みのため作り直さない）が、改修後は「作成済み」「試行済み」が戻るので、新しいデバイスで作り直しを試すようになる。この違いは不具合の修正にあたるので、作り直しを確かめるテストと合わせて行う。

### 15. DebugDraw の線を1回の描画にまとめ、`LineRenderer` を無くす（第3版で追加）

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:108`〜128 `DebugDraw::DrawLine`
  - `DirectXFrameworkVer2/Source/System/Debug/LineRenderer.h`、`LineRenderer.cpp` の全体
- **問題点**：
  - `DebugDraw::DrawLine` は、表示する線を1本ずつ `LineRenderer::DrawLine` に渡している。`LineRenderer::DrawLine`（`LineRenderer.cpp:33`）は1本ごとに、次のすべてを行う。
    - ワールド行列を GPU へ送る（67行目 → `Renderer::SetWorldMatrix` の `UpdateSubresource`）。毎回、単位行列を `s * r * t` で組み立て直している
    - 2頂点のバッファを `Map` / `Unmap` で書き換える（56行目）
    - トポロジー、シェーダー、頂点・インデックスバッファを設定する（74〜78行目）
    - `DrawIndexed` を呼ぶ（80行目）
  - 図形は多くの線でできているので、描画の回数がすぐに増える。
    - Box（`AddBox`）：12本
    - 球（`AddSphere`、既定の32分割）：96本
    - カプセル（`AddCapsule`、既定の16分割。`CapsuleCollider.cpp:184` はこの既定値で呼ぶ）：縦の線144本と輪128本で272本
    - MeshCollider の「Draw Mesh Edges」：三角形1つにつき3本（`MeshCollider.cpp:310`〜319）
  - カプセルのコライダーを1つ表示するだけで、ビューごとに272回の描画と272回のバッファの書き換えが起きる。Debug Pass（`RenderPipeline.cpp:241` `ExecuteDrawDebugPass`）はビューごとに行い、Debug ビルドでは GameView と SceneView の2つがあるので、その2倍になる。
  - `LineRenderer.h:6` はヘッダーで `using namespace DirectX::SimpleMath;` をしていて、読み込んだファイルすべてに名前空間が広がる。
- **再利用できる既存関数**：`VertexBuffer<Vertex3D>`（動的な頂点バッファを作る `Create` と、書き換える `Update`）、`Shader`
- **方法**：
  1. 変更の前に、DebugDraw の線を読み戻すテストを足す（「動作の確認方法」を参照）。
  2. `DebugDraw::DrawLine` で、表示する線を1本につき2頂点ずつ1つの配列へ詰める。順番は今と同じく `sDebugLines` → `sTimedDebugLines` とし、カテゴリの絞り込み（`DebugDrawSettings::IsCategoryVisible`）も今と同じ条件で行う。色は今と同じくアルファを1にする。
  3. ワールド行列は単位行列を1回だけ設定する。トポロジーを `LINELIST` にし、インデックスバッファは使わず `Draw(頂点数, 0)` で1回だけ描く。表示する線が1本も無いときは描かない。
  4. 頂点バッファは使い回す。今の `VertexBuffer::Update`（`VertexBuffer.h:62`）は作ったときの大きさを覚えておらず、大きい配列を渡すと確保した範囲の外へ書き込む。容量を覚え、足りないときは大きく作り直す（例：倍にする）。容量と、実際に描く頂点の数は分けて持つ。
  5. `Update` は `Map` に失敗すると知らせずに戻る（75行目）。そのまま描くと前のフレームの線を描いてしまうので、書き換えの成否を返すようにし、失敗したフレームは線を描かない。
  6. シェーダーとバッファは `DebugDraw` の private な static メンバに置く。寿命は今の `LineRenderer` の static と同じで、悪くはならない。寿命の整理は候補9で扱う。
  7. 作成に失敗したら次の描画で作り直しを試す、という `LineRenderer::DrawLine`（40〜44行目）の方針を保つ。
  8. `LineRenderer` を削除し、`.vcxproj` と `.filters` からも外す。`Debugger.cpp:833` に `LineRenderer::DrawLine` という文字が残るが、コメントアウトされたコードの中で、候補1で関数ごと消える。
- **結果が変わらない理由**：
  - D3D11 は1回の描画の中でも、プリミティブを渡した順に合成する。線が重なった場合も、今と同じく後に登録した線の色が上になる。
  - 頂点の位置と色、単位行列のワールド行列、ブレンドと深度の状態（Debug Pass の `AlphaBlend` と書き込みなしの深度。DebugDraw は線を描くときに変えない）は今と同じ。
  - 変わるのは、描き終えた後に設定されている頂点・インデックスバッファだけ。後に続く描画が自分でバッファを設定し直していることを確かめる。
- **メリット**：
  - 線を何本表示しても、描画は1回、バッファの書き換えも1回で済む。コライダーや巡回経路を多く表示しても重くなりにくい。
  - 線を描く場所が1か所になるので、DebugDraw の線を太くする場合（「補足」を参照）も、ここで `ThickLineShader` に替えるだけで済む。
  - 容量付きの動的頂点バッファは、候補8でもそのまま使える。
- **既存機能への影響**：なし。デバッグ表示だけの変更で、Release ビルドでは `AddLine` が線を溜めない（`DebugDraw.cpp:411`）ので通らない。

### 16. ジオメトリシェーダーの後始末を、呼び出し側の `Unbind` 任せにしない（第3版で追加）

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Debug/ThickLineShader.h:14`〜15（使い方の約束）と37〜38行目（`Unbind`）
  - `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAreaAwareness.cpp:431`、`DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp:140`（手書きの `Unbind`）
  - `DirectXFrameworkVer2/Source/System/Render/OutlineRenderer.cpp:67`〜68、77〜78、92〜93（シェーダーの保存・設定・復元）
- **問題点**：
  - `ThickLineShader` は線を受け取るジオメトリシェーダーを設定する。使う側が描画の最後に `Unbind` を書く約束になっていて、今は2か所で手書きしている。後から途中で戻る処理を足すと、外し忘れが起きやすい。
  - `Shader::SetGPU` は毎回ジオメトリシェーダーを設定し直すので、Shader クラスを通す描画は影響を受けない。一方、`OutlineRenderer::Draw` は頂点・ピクセルシェーダーを直接設定し、ジオメトリシェーダーには触れない。外し忘れたまま輪郭を描くと、輪郭の三角形が線用のジオメトリシェーダーへ渡され、何も描かれなくなる。
  - 同じくシェーダーを直接設定する `ShadowRenderer` は、前の Pass に残ったステージを自分で外している（`ShadowRenderer.cpp:186`〜190）。
- **再利用できる既存関数**：なし
- **方法**：
  - `OutlineRenderer::Draw` で、頂点・ピクセルシェーダーと同じく、ジオメトリシェーダーも描画前に取得してから外し、描き終えたら元に戻す。`ShadowRenderer` と同じく、前の描画に残った状態に左右されないようにする。
  - `ThickLineShader` を使う範囲をスコープで表すクラス（抜けるときに `Unbind` を呼ぶ）を作り、2か所の手書きの `Unbind` を置き換える。`EnemyAreaAwareness::DrawDebug` のように太さを変えて何度も `SetGPU` を呼ぶ場合も、関数の先頭で1つ作れば済む形にする。
- **メリット**：外し忘れが起きても輪郭が消えず、太線を使う側も後始末を書き忘れなくなる。
- **既存機能への影響**：なし。ジオメトリシェーダーが残っていない今の状態では、どちらも同じ結果になる。

---

## 優先度：低

### 7. ログ出力をまとめる

- **対象**：プロジェクト全体。`std::cout` 51か所、`std::cerr` 96か所、`OutputDebugString` 8か所。`NavigationSystem.cpp` の `std::cout` 21か所には、焼くときのログのほか、デバッグ用の形状を取り出すときの三角形の数のログ（1520行目）も含まれる。
- **問題点**：ログの出し方がばらばらで、重要度（情報・警告・エラー）や出す場所を切り替えられない。
- **注意**：
  - 標準出力、標準エラー、デバッガへの出力は、それぞれ別の出力先。
  - デバッガへの出力には、狭い文字列を渡すもの（`OutputDebugStringA`。`Shader.cpp:81`・90・104、`KinematicMover.cpp:280`）と、ワイド文字列を渡すもの（`OutputDebugStringW`。`TextRenderer.cpp:208` など4か所）がある。
  - ストリームの設定には、後の出力にも残るものがある（`NavigationSystem.cpp:1275` の `std::boolalpha`、`Texture.cpp:92` の `std::hex` など）。
- **方法**：
  - 出力の多い NavMesh などから始める。ログを移す段階では、出力先と文字の扱いを保つ。
  - 改行や `std::endl` によるフラッシュ、重要度による非表示、出力先の変更を行う場合は、どの出力が変わるかを明記する。
  - 下流の出力も同じにするなら、`std::boolalpha`・`std::hex` のように後続の出力に残るストリームの設定も確かめる。
- **既存機能への影響**：出力先と形を保てば、なし。

### 8. デバッグ描画の GPU バッファを使い回す

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp:160` `DebugDraw::DrawVolumes`
  - 第3版で追加：`DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp:245` `CreatePathDebugMesh`、`NavMeshAgent.h:37`〜40
- **問題点**：
  - DrawVolumes：表示しているビューごとの描画で、コーン1つごとに（206行目のループ）頂点バッファとインデックスバッファを4つ作っている（289〜296行目）。角柱（`DrawPrisms`、327行目）は全部を1回にまとめているが、それでも毎回2つ作っている（379・380行目）。
  - NavMeshAgent：目的地を決めるたびに、経路線の頂点バッファとインデックスバッファを作り直している（288〜289行目）。`StartPath` のコメントにも、敵が行き先を選び直すほど負荷になると書かれている。頂点とインデックスの配列（`mPathDebugVertices`・`mPathDebugLineIndices`）をメンバに持ち続けているが、描画で使うのはインデックスの数だけ。
- **注意**：
  - 今はコーンごとに「半透明の面 → 不透明の線」の順に描き、最後に角柱を描いている。各コーンの面と線をそれぞれまとめて1回で描くと、前のコーンの線に後のコーンの面が重なる場合に、重ね方の順番が変わる。
  - 第1版で例に挙げた `LineRenderer` の方式は、2頂点の固定のバッファを更新する例で、そのまま使えない。`VertexBuffer::Update`（`VertexBuffer.h:62`）には容量が足りないときの扱いが無く、`IndexBuffer` には更新の入口が無い。
  - `VertexBuffer::Update` は `Map` に失敗すると知らせずに戻る（75行目）。その状態で使い回しのバッファを描くと、前の図形や別のビューのデータを描く可能性がある。
- **再利用できる既存関数**：候補15で作る容量付きの動的頂点バッファ
- **方法**：
  - まず、バッファの使い回しだけを行う。容量を超えたときに作り直す方法と、インデックスの更新方法を決める。容量と、実際に描く件数は分けて持つ。
  - 頂点・インデックスの更新の成否を確かめる。更新に失敗した図形は描かず、その場合も、ブレンド・深度・トポロジーなど DrawVolumes が保存した描画状態は今と同じく元に戻す。
  - ビューごとの表示の条件、面・線・角柱の描画順、ブレンドと深度の状態は保つ。
  - 描画の呼び出しを1回にまとめるのは、別の段階として、図形が重なる場合の表示を比べてから行う。
  - NavMeshAgent の経路は折れ線なので、頂点を2つずつ詰めた `LINELIST` を `Draw` で描けば、インデックスバッファは要らない。配列はメンバに持たず、描く頂点の数だけを覚える。`ThickLineShader` のジオメトリシェーダーは線を1本ずつ受け取るので、描き方を変えても太線の見た目は変わらない。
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
- **方法**：演算と出力の条件をそのまま保てる部分だけを、共通の関数にする。保てない部分は残す。候補2で距離計算を CollisionMath へ移した後に、任意の作業として行う。
- **既存機能への影響**：演算を保てば、なし。

### 13. AssimpParse の解析結果を static に溜める作り（第2版で追加）

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.h:49`〜55 の static 関数（55行目の `GetMaterials` を含む）と、結果を溜める59〜63行目の static メンバ
  - `StaticMesh.cpp:41`〜52 の mutex で守っている範囲
- **問題点**：AssimpParse は解析の結果を static に溜め、`StaticMesh::Load` は「解析 → 結果のコピー」までを mutex で順番に処理している。ロックしている間には、解析と結果のコピーに加えて、テクスチャの読み込みと、`ID3D11Device` でのテクスチャの作成（`Texture.cpp:85`〜87）も行われる。
- **方法**：
  - まず、解析の結果を呼び出しごとに返す形にだけ変え、ロックの位置は今のまま保つ。
  - ロックする範囲を縮める場合は、別の段階として行う。そのときは、同時に読み込んでも結果が混ざらないことと、GPU 資源を作る側に必要なスレッドの条件を確かめる。
  - 候補4で色の読み取りを整理した後に、任意の作業として行う。
- **既存機能への影響**：設計の変更なので、通常のシーンの読み込み（SceneLoader など）に加えて、別々のモデルを同時に読み込む場合も確かめながら行う。

### 17. 描画を読み戻すテストの重複をまとめる（第3版で追加）

- **対象**：
  - `tests/ThickLineShaderTests.cpp`：`Image`（24〜73行目）、`ReadBack`（76〜89行目）、Debug Pass と同じ状態にして画面を消す処理（172〜193行目）、`RequireWidth`（228〜234行目）
  - `tests/NavMeshAgentPathDebugTests.cpp`：`Image`（35行目〜）、`ReadBack`（60行目〜）、`DrawPath` の中の同じ処理（121行目〜）、`RequireWidth`（158行目〜）
- **問題点**：2つのテストに、同じ判定（赤成分が128を超えたら塗られた画素とみなす）、同じ読み戻し、同じ Debug Pass の準備が書かれている。候補15で DebugDraw のテストを足すと3つ目になる。
- **再利用できる既存関数**：`tests/RenderTestSupport.h` の `GetBoundTarget`・`ForEachReadbackRow`
- **方法**：画像の構造体、読み戻し、太さの判定、Debug Pass の準備を `tests/RenderTestSupport.h`（またはデバッグ線のテスト用の新しいヘッダー）へ移す。判定のしきい値と許容誤差（前後1画素）は今のまま保つ。
- **既存機能への影響**：なし（テストだけの変更）。

---

## 保留

### 11. シーン内の特定コンポーネントの列挙

- **対象**：`GetRawCurrentSceneGameObjects()` を呼んでいる箇所。.cpp の8ファイル（GameClearManager、LightSwitch、NavMeshSurface、ItemPickupMarker、GameObjectReference、PrefabUtility、Debugger、PhysicsQuery）と、ヘッダーの `DirectXFrameworkVer2/Source/Component/Common/ParentSelectCombo.h:32`。`Scene.cpp` は定義側。
- **問題点**：
  - 「全オブジェクトを回して `GetComponent<T>`」という同じ形のループが多い。
  - `Scene::GetRawCurrentSceneGameObjects`（`DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp:359`）は、呼ぶたびに全オブジェクトのポインタを新しい vector に作る。
- **保留にする理由**：
  - シーン内部の vector を直接回す形にすると、走査中にオブジェクトが追加・削除されたとき（`Scene.cpp:44` の `AddPendingObjToSceneObj`、61行目の `Destroy`）に反復子が無効になる。
  - ループごとに条件（有効なものだけか、無効なものも含めるか）が違う。
  - PhysicsQuery（`PhysicsQuery.cpp:24`）は、所有の階層とレイヤーで絞り込み、1つのオブジェクトの複数の Collider を扱い、visitor の結果で途中で打ち切る。「1つのオブジェクトから `GetComponent<T>` で最初の1つを取る」共通の処理に置き換えると、問い合わせの結果が変わるので、共通化の対象から外す。
- **見直す時期**：実測でポインタの一覧を作る処理が重いと分かったとき。その場合も、PhysicsQuery は今の絞り込み、全 Collider の列挙、打ち切り、走査中の変更の条件を保てる方法を、その問い合わせに絞って考える。

### 検討したが見送ったもの（第3版で追加）

- **Component が持つデバッグ線のバッファをまとめるクラス**（`NavMeshSurface`・`NavMeshAgent`・`EnemyAreaAwareness`）：「頂点とインデックスを作る → バッファを作る → 単位行列で `LINELIST` を描く」という形は似ているが、必要なことがそれぞれ違う。共通にできるのは数行で、まとめるとかえって条件分岐が増えるので見送る。
  - `EnemyAreaAwareness` は1つのバッファの範囲ごとに太さを変えて描き分け、ヒートマップの色を塗り直すために頂点の配列を持ち続ける。
  - `NavMeshSurface` は1つの頂点バッファに、線用と面用の2つのインデックスバッファを組み合わせる。
  - `NavMeshAgent` は経路を引き直すたびに作り直す（候補8で使い回す）。
- **`ThickLineShader` の定数バッファを全体で1つにする**：今は使う Component ごとに16バイトの定数バッファを1つ持つ。小さく、共有すると static の寿命の問題（候補9）を増やすので見送る。
- **シェーダーのファイル名の組をまとめる**：`VertexShader.hlsl` と `DebugLinePixelShader.hlsl` の組は、入力の形が `Model` のものだけで4か所（`LineRenderer.cpp`、`DebugDraw.cpp:171`、`NavMeshSurface.cpp:145`、`ThickLineShader.cpp`）に書かれているが、`Shader` のキャッシュで実体は1つになる。ファイル名を変える予定も無いので見送る。`TrajectoryRibbonRenderer.cpp:137` も同じファイルを使うが、入力の形が `Sprite` で別物。

---

## 別に扱う

### 14. 描画の初期化に失敗したときの扱い（第2版で追加）

- **対象**：
  - `DirectXFrameworkVer2/Source/System/Meta/Application.cpp:33`：`Renderer::InitDevice()` の `HRESULT` を受け取るが、確かめずに44行目のウィンドウ作成へ進む
  - `Application.cpp:44`・58：GameView・SceneView の `MakeWindow` の戻り値も確かめず、`InitApp` は成功を返す。`Run`（93行目）は `InitApp` が失敗するとメインループを飛ばすが、終了処理（`UninitApp`、176行目からのウィンドウの終了処理を含む）は行う
  - `DirectXFrameworkVer2/Source/System/Render/Renderer.cpp:392`：SwapChain の前の DXGI のインターフェース取得（`QueryInterface` など）が、戻り値を確かめずに、取得したものを次の呼び出しで使っている
  - `DirectXFrameworkVer2/Source/System/Render/Renderer.h:78`〜80：`mWorldBuffer`・`mViewBuffer`・`mProjectionBuffer` に初期値が無い。`main.cpp:16` のローカル変数 `Application app;` が持つ Renderer では、これらが不定の値になる。`InitWindow` がこれらを作る前（`Renderer.cpp:428`〜434）に失敗すると、`UninitWindow`（645行目）が不定の値を解放しようとする
  - `sRasterizerWireframe` の作成の戻り値の確認漏れ（239〜241行目）は、候補1で作成ごと消すので、この候補の対象から外す
- **問題点**：初期化に失敗しても、気付かずに先へ進んでしまう。失敗に気付くようにしても、途中まで初期化したものを安全に後始末できない。
- **方法**：
  - まず、作っていない資源を安全に解放できるようにする。`Renderer.h:78`〜80 の3つに `nullptr` の初期値を付ける。
  - そのうえで、失敗を呼び出し元へ伝えることと、段階ごとの後始末を組で設計する。どこで処理を中止するかと、途中まで初期化したものの後始末を決める。
  - `MakeWindow` の途中で失敗した場合の後始末の責任をはっきりさせる。`MakeWindow` はウィンドウを表示した（`WindowManager.cpp:168`）後で描画の初期化（177行目）を行い、成功してから一覧（`sWindows`、183〜185行目）に加える。一覧に加える前に失敗したウィンドウは、一覧を使う後始末（`UninitWindow`、`WindowManager.cpp:334`）からは解放されない。作成・表示した HWND と、先に成功したウィンドウの両方を解放する責任を明記する。
- **別に扱う理由**：失敗したときの動作が変わるので、リファクタリング（動作を変えない整理）ではない。候補5の持ち方の変更とも分けて、独立して行う。

---

## 補足

### リファクタリングではないが、気付いたこと

- TODO コメントが11件ある。そのうち次の2件は処理の重さに関するもので、性能改善の候補になる。
  - `DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp:105`：UUIDからゲームオブジェクトを取得する処理が重い
  - `DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp:120`：「ここ重い」
- `VertexBuffer::Update`（`VertexBuffer.h:62`）は容量を確かめないので、作ったときより多い頂点を渡すと確保した範囲の外へ書き込む。今の呼び出し（`LineRenderer` の2頂点、`EnemyAreaAwareness` のヒートマップの塗り直し）は作成時と同じ数で呼んでいるので起きていない。候補15・8で容量を持たせる。
- 見た目が変わるので候補にしなかったが、デバッグ表示の改善として次の2つができる。
  - DebugDraw と NavMeshSurface の線も太くする。DebugDraw は候補15の後なら `DebugDraw::DrawLine` で `ThickLineShader` を使うだけで済む。NavMeshSurface は、線の2種類（入力形状・NavMeshの輪郭）を `NavMeshAgent` と同じ形で替えられる。面の塗りつぶし（三角形）は線を受け取るジオメトリシェーダーに渡せないので、今の通常のシェーダーで描く。
  - グリッドの十字の大きさを画面上で一定にする。今は腕の長さがワールドの長さ（ノード間隔の0.15倍）なので、遠くの十字ほど小さく見える。`ThickLineGeometryShader.hlsl` の定数バッファの空き（`padding`）にマーカーの長さ（ピクセル）を入れ、十字を描くときだけ、腕の中点を中心に画面上で決まった長さにする。

### 動作の確認方法と、既知の失敗

変更の前後で、関係するテストを流して結果を比べる。

- 移動・当たり判定・MeshCollider・AlphaScene に関わる次の33本は、候補1〜6・9・10・12〜14で比べる。
  - AreaAwarenessGrid, BottleThrow, CrouchTutorial, Curtain, DamageVignette, DebugScene, DiscoverySound, DoorBarricade, DoorPush, EnemyAttack, EnemyCooking, EnemyDebugControl, EnemyHeadVision, EnemySearch, EnemyUnseenPatrol, EntranceExitClear, FrameCostProfile, GameBGM, GameClear, ItemPickupPrompt, LighterFlame, MoveTutorial, NPCTestScene, NavMeshObstacle, Particle, PatrolRoute, PlayerBody, PlayerLean, PlayerMarkerPosture, SceneLoader, VentCoverBehaviour, WakeUpCutscene, WindowGlass
- デバッグ描画の候補（8・15・16・17）は、`ThickLineShaderTests` と `NavMeshAgentPathDebugTests` に加え、Debug Pass を通る `SceneLoaderTests` を流す。
  - 候補15の前に、DebugDraw の線を読み戻すテストを足す。確かめる内容は、色の違う線を重ねたときに後に登録した線の色が上になること、寿命付きの線（`AddLine` の `duration`）が描かれ寿命が切れたら描かれないこと、非表示のカテゴリの線が描かれないこと、線が1本も無いときに何も描かれずエラーにもならないこと、容量を超える本数でもすべて描かれること。
  - 候補16は、`ThickLineShader` を設定したまま `Unbind` を呼ばずに輪郭を描き、輪郭が描かれることを確かめる。`tests/OutlineSmokeTest.cpp` は専用の `.vcxproj` を持つが、ほかのテストと同じ実行用のスクリプト（`tests/Run*.ps1`）が無いので、`ThickLineShaderTests` に項目を足すか、スクリプトを用意する。
  - ゲーム画面での見た目は、最後に SceneView でコライダーと巡回経路を表示して確かめる。
- 共通の実行スクリプト（`tests/TestCommon.ps1`）は、どのテストも終了コードで成否を判定する。`EnemyAttackTests` と `PlayerBodyTests` は成功時に「〜Tests PASS」を出し、`FrameCostProfileTests` は PASS の行を出さないが、3本とも終了コードで判定すればよい。

以下は実行記録（2026-11-26）。33本を、`081fd054` 相当のコード（MeshCollider の修正前）と `173560d3`（修正後）で流して比べた。次の5本は、どちらのコードでも同じメッセージで失敗した。

| テスト | 失敗メッセージ |
|---|---|
| `tests/RunNavMeshObstacleTests.ps1` | Reloading the shipped Alpha scene must restore the detour（最後の確認だけ） |
| `tests/RunBottleThrowTests.ps1` | Spawn room must have a floor and a ceiling |
| `tests/RunDebugSceneTests.ps1` | Player feet must align with the stage floor |
| `tests/RunDoorPushTests.ps1` | Door 73a50a25-10c5c04-5dc8f98a-a7044c99 must not hit HouseBody at -180 degrees |
| `tests/RunGameBGMTests.ps1` | Game BGM must play at half volume |

- 33本を続けて流すと、まれに `LNK1104`（出力先の exe を一時的に開けない）で1本実行できないことがあった。その1本を流し直せば実行できた。
- 33本には含まないが、`tests/RunTelevisionTests.ps1` も変更と関係なく失敗する。読み込む `Json/Prefabs/CRT_Television_v03.prefab.json` がコミット `bdee4ac9` で無くなっているため。
- 実行記録（2026-11-26）：`3d75a212` と同じコード（違いはコメントだけ）で、33本のうち NavMesh に関わる11本（PatrolRoute、NavMeshObstacle、EnemySearch、EnemyUnseenPatrol、NPCTestScene、EnemyCooking、DiscoverySound、AreaAwarenessGrid、SceneLoader、BottleThrow、DebugScene）と、ComponentSerialization・ThickLineShader・NavMeshAgentPathDebug を流した。失敗したのは、上の表と同じメッセージの3本（NavMeshObstacle・BottleThrow・DebugScene）だけだった。33本すべてを `3d75a212` で流し直してはいない。
