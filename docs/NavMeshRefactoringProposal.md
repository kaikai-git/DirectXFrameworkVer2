# NavMesh周りのリファクタリング案

NavMeshObstacle・NavMeshSurface・NavigationSystem を中心に、リファクタリングが必要な箇所を調べた結果です。
この文書は提案だけで、コードはまだ変更していません。

- 基準のコミット：`e18d60eb`（コメント追加）
- 行番号はすべてこのコミット時点のもの
- パスは `DirectXFrameworkVer2/Source/` からの相対パス

## 改訂履歴

- 第1版：Claude が調査して作成
- 第2版：Codex のレビュー（[NavMeshRefactoringReview.md](NavMeshRefactoringReview.md)）を反映。主な変更は次のとおり
  - 候補2・3・4・9・10・13・14・15の方法を、レビューの指摘に合わせて直した
  - 候補7は新しい関数を作らず、既存のコンストラクタを直接使う形に変えた
  - 候補4は適用範囲を絞り、候補11は優先度を下げた
  - 見落としていた候補16〜18を追加した
  - 「使わない方がよい既存関数」の説明の不正確な点を直した
  - 着手の順番を決めた

レビューも含めてコードを読んでの確認だけで、テストはまだ実行していない。

## 前提と方針

- 処理結果と既存の仕様を変えないことを最優先にする。結果が変わる案は、「使わない方がよい既存関数」か、仕様変更として別に評価する候補（16〜18）に分けた。
- 無理な共通化はしない。条件が少しずつ違う処理は、まとめずにそのまま残す。
- コードを変えるときは、リポジトリ直下の `AGENTS.md` のコメント規約と命名規約に従う（新しいコメントは日本語、関数はDoxygen、名前はPascal / camel / m接頭辞など）。
- 動作の確認には `tests/RunNavMeshObstacleTests.ps1` を使う（`TestWorldPadding`、`TestOverlapAndFloors`、`TestAlphaKitchen`）。追加で確かめる内容は「着手の順番」に書いた。

---

## 着手の順番

**2 → 1 → 5 → 3 → 範囲を絞った4** の順に進める。

- 先に候補2で差し替えと所有権を整理しておくと、候補1で `Build` を分けるときに、どの工程で失敗しても古いNavMeshを使い続けられることを確かめやすい。
- 候補3と4は別々に行う。輪郭に差が出たとき、計算式と頂点の作り方のどちらが原因かを切り分けられるようにするため。
- 8・9・6・12・14・13 は、その後の小さな変更として行う。10・13は、重複を減らせる範囲に絞る。
- 11・15は、シーン全体のAPIや表示の仕様を変える必要が出たときに見直す。
- 16〜18は仕様変更や不具合の修正なので、リファクタリングとは別に扱う。

追加で確かめる内容：

- 候補2：差し替えの途中で失敗したとき、古いNavMesh・世代番号・経路リビジョンがそのまま残ること
- 候補3・4：親の不均一スケールと子の回転が重なった箱、鏡に映したように反転した箱、辺の上にマスの中心が来る場合

## 優先度の一覧

| 優先度 | 候補 |
|---|---|
| 高 | 1. `NavigationSystem::Build` を工程ごとに分ける<br>2. `Build` と `LoadNavMesh` の差し替え処理を共通にする |
| 中 | 3. 凸包・拡張・内外判定を2Dの図形関数として切り出す<br>4. 箱の8頂点の取得を共通の関数にする（範囲を絞る）<br>5. `NavMeshSurface::CollectBuildSource` を分ける |
| 低 | 6, 8, 9, 10, 12, 13, 14（小さな重複や不要な記述） |
| 保留 | 11. シーン内のコンポーネント列挙 / 15. 角柱のデバッグ表示 |
| 不採用 | 7. Detour座標を変換する新しい関数（既存のコンストラクタで足りる） |
| 別に扱う | 16〜18（仕様変更や不具合の修正） |

優先度の基準：
- 高：効果が大きく、結果が変わらず、安全に行える
- 中：効果はあるが、変更量が多いか、少し注意が要る
- 低：効果が小さい、または好みの範囲

---

## 結論：NavMeshObstacle::GetWorldVolume の4つの処理

対象：`Component/NavMesh/NavMeshObstacle.cpp:170` `GetWorldVolume`

| 処理 | 使える既存関数 | 判断 |
|---|---|---|
| 8頂点の取得（184〜190行目、ビット演算で符号を切り替え） | `DirectX::BoundingBox(center, extents).GetCorners(XMFLOAT3*)` | 置き換えられる。頂点の並び順だけが変わるが、有限の入力なら、凸包を作るときに並べ替えるので凸包も高さの範囲も同じ |
| ワールド座標変換（191行目） | `Vector3::Transform` | 今すでに既存関数を使っている。`BoundingOrientedBox::Transform` には変えない（理由は最後の表） |
| 凸包生成（26〜78行目 `BuildFootprint`、Andrewのモノトーンチェーン法） | なし。DirectXMath・DirectXCollisionに凸包の関数はない | 自作のまま、図形関数として別ファイルへ移す（候補3） |
| 凸多角形の拡張（223〜247行目、角の二等分線方向へ広げる） | Recast の `rcOffsetPoly` | 結果が変わるので使わない。自作のまま移す（候補3） |

---

## 優先度：高

### 1. NavigationSystem::Build を工程ごとに分ける

- **対象**：`System/NavMesh/NavigationSystem.cpp:585`〜1118 `NavigationSystem::Build`
- **問題点**：約530行の1つの関数に、次の工程がすべて入っている。
  - 入力の検証、家具IDの検証、`rcConfig` の作成、入力頂点からの範囲とグリッドの計算（639〜643行目）
  - ボクセル化、フィルタ、Compact Heightfield、壁から削る処理（`rcErodeWalkableArea`）
  - 基準点から届かない床の削除（`RemoveUnreachableSpans`、789行目）、距離場（807行目）、家具の印付け（`MarkObstacleAreas`、817行目）
  - 領域分け（826行目）、輪郭、ポリゴン化、Detail Mesh
  - 家具ごとのポリゴン番号の記録と、area・flagsを普通の床へ戻す処理（953〜973行目）
  - Detourデータの作成、`dtNavMesh` の初期化、Queryの作成
  - 家具のポリゴン番号から `dtPolyRef` への変換（1070〜1095行目）と、メンバへの差し替え

  家具の印付けには「距離場の後、領域分けの前」という順番の決まりがあるが、長い関数の途中に埋もれていて見えにくい。この順番には2つの理由がある。
  - 領域分けより前：Recastは area が違う床同士を同じ領域にしないので、ここで印を付けないと家具の境目でポリゴンが分かれない。
  - 距離場より後：距離場は、隣のマスと area が違う所を境界として扱う（`ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp:67`）。先に印を付けると、家具の境目も境界になり、距離場が変わってしまう。
- **再利用できる既存関数**：既存の `NavObjectPtr`（スコープを抜けたら解放）、`RemoveUnreachableSpans`、`MarkObstacleAreas`
- **方法**：次の単位に切り出す。`NavFlagWalk`・`NavAreaGround`・`MaxQueryNodes` などのprivate定数を使う工程だけをprivateな静的メンバ関数にし、使わない工程は無名名前空間の関数にする。
  - `CreateRecastConfig`：`NavigationBuildSetting` と入力頂点から `rcConfig` を作る（範囲とグリッドの計算を含む）
  - `BuildCompactHeightfield`：ボクセル化から距離場まで
  - `BuildPolyMeshes`：家具の印付けから Detail Mesh まで
  - `TakeObstaclePolygonIndices`：家具ごとのポリゴン番号の記録と、area・flagsを戻す処理
  - `CreateDetourNavMesh`：`dtNavMeshCreateParams` の作成から `dtNavMesh::init` まで
  - `ToObstaclePolygons`：家具のポリゴン番号を `dtPolyRef` に変換する

  `Build` 本体は、工程を順に呼んで失敗したら false を返すだけの30行ほどになる。順番の決まりとその理由は、そこにコメントで残す。
- **守る動き**：どの基準点も床に乗らなかったとき（`RemoveUnreachableSpans` が -1 を返すとき）に、床を消さずに続ける分岐（794〜797行目）をそのまま残す。
- **メリット**：工程の順番がひと目で分かる。家具に関係する処理（印付け、記録、参照への変換）がどこにあるかすぐ見つかる。
- **既存機能への影響**：中身と順番を変えずに移すだけなので、結果は変わらない。差分は大きいので、テストで確かめながら少しずつ進める。

### 2. Build と LoadNavMesh の「Queryを作って差し替える」処理を共通にする

- **対象**：
  - `System/NavMesh/NavigationSystem.cpp:1050`〜1101（`Build` の最後）
  - `System/NavMesh/NavigationSystem.cpp:2219`〜2245（`LoadNavMesh` の最後）
- **問題点**：
  - Queryの確保、`init(..., MaxQueryNodes)`、`Clear()`、メンバへの代入が2か所に重複している。
  - 書き方もそろっていない。`Build` は `NavObjectPtr<dtNavMeshQuery, dtFreeNavMeshQuery>` を使っているが、`LoadNavMesh` は生ポインタで、失敗時に `dtFreeNavMeshQuery` を手で呼んでいる。
  - Detourに渡す一時データ（`Build` の `navData`、`LoadNavMesh` の `tileData`）も、失敗時に手作業で `dtFree` している（1033・1044・2150・2160行目）。
- **再利用できる既存関数**：`NavObjectPtr`。`dtFree(void*)` もそのまま使える（`NavObjectPtr<unsigned char, dtFree>`）。
- **方法**：
  - 無名名前空間に `CreateNavMeshQuery(const dtNavMesh&, int maxNodes)` を作る。`MaxQueryNodes` はprivateなので、ノード数は引数で渡す。失敗したら空のポインタを返す。
  - 差し替えはprivateメンバ `ReplaceNavMesh` にまとめる。新しいメッシュ、Query、家具とポリゴンの対応をすべて用意してから、`Clear()` を1回だけ呼ぶ。`Clear()` が世代番号と経路リビジョンを進め、遮断の状態を消すので、この順番を守る。
  - `navData` と `tileData` は `NavObjectPtr` で持つ。`DT_TILE_FREE_DATA` を付けた `init` / `addTile` が成功した時点で、データの持ち主がDetourに移るので、その直後に `release()` する（`dtNavMesh::init` は内部で `addTile` を呼ぶ）。
- **守る動き**：`Build` 側の、Queryの確保や初期化に失敗したときのログ（1054・1065行目）を残す。
- **メリット**：「全部成功してから差し替える」という決まりが1か所にまとまる。手作業の解放が4か所なくなる。
- **既存機能への影響**：なし。

---

## 優先度：中

### 3. 凸包・拡張・内外判定を、2Dの図形関数として切り出す

- **対象**：
  - `Component/NavMesh/NavMeshObstacle.cpp:26`〜78 `BuildFootprint`（凸包）
  - `Component/NavMesh/NavMeshObstacle.cpp:223`〜247（凸多角形の拡張）と、19行目の `CornerEpsilon`
  - `System/NavMesh/NavigationSystem.cpp:267`〜282（`MarkObstacleAreas` の中の、マスの中心が凸多角形の内側かの判定）
  - 2Dの外積の式（`NavMeshObstacle.cpp:51` と `NavigationSystem.cpp:277`）
- **問題点**：どれもコンポーネントやRecastとは関係のない図形計算なのに、NavMeshObstacle の無名名前空間、`GetWorldVolume` の中、`MarkObstacleAreas` の中に埋まっている。「反時計回りの凸多角形」という同じ前提を、別々のファイルで別々に守っている。図形計算だけを単体でテストできず、今のテストはコンポーネントを作って `GetWorldVolume` 経由で確かめている。
- **再利用できる既存関数**：
  - 凸包：ない。`BoundingOrientedBox::CreateFromPoints` は凸包ではなく、点の集まりに箱を当てはめる関数。
  - 拡張：`rcOffsetPoly` があるが、結果が変わる（最後の表を参照）。
  - 内外判定：Detour の `dtPointInPolygon`（`Detour/Source/DetourCommon.cpp:238`）があるが、交差数で判定する方式で、境界上の点の扱いが違う。今の判定は辺の上の点を内側に含めるが、交差数の方式では、たとえば軸に平行な四角形の右の辺の上の点が外側になる。float[3]配列への変換も要る。
  - 外積：SimpleMath の `Vector2::Cross`（`XMVector2Cross`）で同じ値が出るが、`edge.Cross(offset).x` と書くことになり、今の式より意図が読みにくい。
- **方法**：
  - `System/Physics/PolygonMath.h/.cpp`（namespace `PolygonMath`）を新しく作り、次の3つを、式と分岐を変えずに移す。
    - `BuildConvexHull(points)` ← `BuildFootprint`。今と同じく8点を受け取る形にする。点の数を自由にするなら、0点・1点のときの扱いを決める必要がある
    - `OffsetConvexPolygon(polygon, distance)` ← 拡張のループ。法線とDotを使う計算なので、`CornerEpsilon` と、片側の法線に切り替える分岐をそのまま移す
    - `IsPointInConvexPolygon(point, polygon)` ← `MarkObstacleAreas` の内外判定
  - 2Dの外積は数行なので、`MathUtility::Cross2D(a, b)` として `System/Physics/MathUtility.h` に置く。使うのは凸包と内外判定の2か所。
  - 凸包の「外積が `> 0` なら残す」と、内外判定の「外積が `< 0` なら外側」は、それぞれそのまま保つ（`>= 0` などに変えると、一直線上の点や辺の上の点の扱いが変わる）。
  - `MathUtility.h` は「数行の計算をinlineで置く場所」と書かれているので、数十行ある凸包は入れずに別ファイルにする。`CollisionMath` は3Dの衝突判定で、`Physics.h` に依存するので、ここにも入れない。
- **メリット**：
  - `GetWorldVolume` が「8頂点を作る → 凸包 → 拡張」の流れだけを書いた20行ほどになる。
  - 凸包と拡張を単体でテストできる。
  - `MarkObstacleAreas` も同じ判定関数を使い、反時計回りの前提を1か所で説明できる。
- **既存機能への影響**：式と分岐を移すだけなので、結果は変わらない。新しいファイルを `DirectXFrameworkVer2.vcxproj` と `.filters` に追加する必要がある。

### 4. 箱の8頂点の取得を共通の関数にする（範囲を絞る）

- **対象**：「ローカルの箱の8頂点 → ワールド行列で変換」をしている所は4か所あるが、共通にするのは上の2つだけにする。
  - `Component/NavMesh/NavMeshObstacle.cpp:184`〜209（ビット演算 `(i & 1) ? + : -` で作る）
  - `System/Debug/DebugDraw.cpp:676` `AddBox`（手書きの配列で作る）
  - `System/Debug/Debugger.cpp:360`〜367 `AccumulateFocusBounds`（ビット演算で min / max から作る）… 対象外
  - `Component/Common/MeshRenderer.cpp:161`〜171（影のカリング。`BoundingBox::GetCorners` で作り、`XMVector3TransformCoord` を直接呼んで変換）… 対象外
- **問題点**：同じ処理が4か所にあり、頂点の作り方が3通りある。
- **4か所すべてには適用しない理由**：
  - Debugger は min / max を直接使っている。中心と半分の大きさを経由すると丸めが入り、カメラが注目する位置と距離が変わり得る。
  - NaN・無限大が出たときの扱いが呼び出し元ごとに違う。NavMeshObstacle は空の範囲を返し、MeshRenderer はカリングをせずに描画する。`AddBox` と Debugger には、8点をまとめて捨てる処理がない。
- **再利用できる既存関数**：`DirectX::BoundingBox(center, extents).GetCorners(XMFLOAT3*)` と `Vector3::Transform`
- **方法**：
  - 同じ表現（中心と半分の大きさ）から8頂点を作って変換する部分だけを、`MathUtility` の関数にする（例：`TransformBoxCorners(center, extents, world, std::array<Vector3, 8>& outCorners)`）。
  - 有限かどうかの判定と、そのときの扱いは、各呼び出し元に残す（判定式は候補6の関数を使う）。
  - NavMeshObstacle では、得た8点からXZを取り出して凸包へ渡す。高さの範囲は `std::minmax_element` で求めると、今の `if (i == 0)` の分岐も消える。
- **メリット**：ビット演算を読み解く必要がなくなる。
- **既存機能への影響**：
  - NavMeshObstacle：頂点の並び順だけが変わる。有限の入力なら、凸包も高さの範囲も同じ。
  - `AddBox`：辺の表（`EdgeIndices`、707行目）が頂点の順番に依存しているので、`GetCorners` の順番に切り替えるなら表も合わせて書き直す。見た目は同じ。

### 5. NavMeshSurface::CollectBuildSource を3つに分ける

- **対象**：`Component/NavMesh/NavMeshSurface.cpp:243`〜329
- **問題点**：1つの関数に3つの役割がある。
  - 家具の範囲（`GetWorldVolume`）を集める
  - 家具とその子孫の集合を作る（深さ優先探索）
  - 焼くメッシュを選ぶ（無効なメッシュ、`IncludeInNavMeshBake == false`、開閉できるドアの除外）
- **再利用できる既存関数**：なし（このクラス固有の処理）
- **方法**：`CollectObstacleVolumes(gameObjects, outObstacles)`（家具のGameObjectを返す）、`CollectObstacleHierarchy(roots)`（子孫を含む集合）、`ShouldBakeMesh(gameObject)`（ドアの判定を含む）に分ける。
- **守る動き**：
  - 家具のGameObjectは、輪郭が空（`footprint` が空）でも除外の集合に入れる（今は265行目で、輪郭を確かめる前に追加している）。
  - 子孫は、有効かどうかで絞らずにすべてたどる。
  - 処理の順番と、開閉できるドアを除外するときのバリケードの条件を変えない。
  - `StaticMesh` が null のときは、後の `CollectGeometry` が読み飛ばす（`NavigationSystem.cpp:516`）ので、ここで弾かなくてよい。
- **メリット**：「どのメッシュが焼かれるか」の条件が1つの関数にまとまり、除外条件を足しやすくなる。
- **既存機能への影響**：なし。

---

## 優先度：低

### 6. Vector3 の有限値チェック

- **対象**：
  - `Component/NavMesh/NavMeshObstacle.cpp:192`
  - `Component/Common/MeshRenderer.cpp:170`
  - `System/Mesh/Model/StaticMesh.cpp:84`
  - `System/Render/Light/LightManager.cpp:49`（無名名前空間の `IsFiniteVector`）
- **問題点**：`isfinite(x) && isfinite(y) && isfinite(z)` が4か所にある。関数になっているのは LightManager だけ。
- **再利用できる既存関数**：LightManager の `IsFiniteVector`。DirectXMath の `XMVector3IsNaN`・`XMVector3IsInfinite` でも書けるが、今の式の方が読みやすい。
- **方法**：判定式だけを `MathUtility::IsFinite(const Vector3&)` として共通にする（スカラー用の `MathUtility::FiniteOr` の隣）。異常な値があったときの扱い（範囲全体を捨てる、カリングをせずに描画する、その頂点だけを除く）は、各呼び出し元に残す。
- **既存機能への影響**：なし。

### 7. Detour の float[3] から Vector3 への変換（不採用）

- **対象**：`System/NavMesh/NavigationSystem.cpp` の1230〜1248、1386、1417〜1418、1629〜1630、1691、1838、1931行目など
- **問題点**：`Vector3(a[0], a[1], a[2])` を手で書いている。
- **判断**：第1版では `FromDetourPosition` を新しく作る案だったが、やめる。SimpleMath の `Vector3(const float*)` コンストラクタ（`ThirdParty/directxtk/include/SimpleMath.h:223`）で3成分を読み込めるので、新しい関数はいらない。`CollectBlockedObstacleEdges`（492行目）でもすでに使っている。
- **方法（任意）**：手書きの箇所を短くしたいときは、配列の先頭や対象の頂点を指すポインタを、そのコンストラクタに直接渡す。

### 8. SaveNavMesh の「保存するタイルか」の判定が2回ある

- **対象**：`System/NavMesh/NavigationSystem.cpp:1994`〜2005（タイルを数える）と 2015〜2025（書き込む）
- **問題点**：同じ4つの条件（`tile`、`header`、`data`、`dataSize > 0`）を2回書いている。片方だけ直すと、ヘッダーに書いたタイル数と実際に書いたタイル数がずれて、ファイルが読めなくなる。
- **再利用できる既存関数**：なし
- **方法**：無名名前空間に `IsSavableTile(const dtMeshTile*)` を作り、両方のループから使う。新しくメモリを確保せずに、条件のずれを防げる。タイルの順番と、保存用のコピーからだけ遮断フラグを外す処理は変えない。
  - 保存するタイルを vector に集める方法でもよいが、その場合は、ファイルを開いて中身を空にする（1973行目）より前に集める。
- **メリット**：数と中身が必ず一致する。
- **既存機能への影響**：なし。優先度は低いが、ずれるとファイルが壊れるので直す価値はある。

### 9. 家具IDの長さの検証が2か所にある

- **対象**：`System/NavMesh/NavigationSystem.cpp:609`〜618（`Build`）と 2179〜2184（`LoadNavMesh`）
- **問題点**：「空でない・`MaxObstacleIDLength`（27行目、128バイト）以内」の決まりが2か所に書かれている。
- **方法**：無名名前空間に `IsValidObstacleIDLength(std::size_t length)` を作る。`LoadNavMesh` は、ファイルから読んだ長さを、文字列を確保する前に確かめているので、文字列ではなく長さを受け取る形にする。読み込みの順番と、set / map による重複のチェックはそのまま。
- **メリット**：片方だけ上限を変えて、保存したファイルが読めなくなる事故を防げる。
- **既存機能への影響**：なし。

### 10. Recast のマスの中心と床の高さ

- **対象**：
  - `System/NavMesh/NavigationSystem.cpp:121`〜123（`FindNearestWalkableSpan`）
  - `System/NavMesh/NavigationSystem.cpp:267`・299（`MarkObstacleAreas`）
- **問題点**：「マスの中心（`bmin + (x + 0.5) * cs`）」と「床の上端の高さ（`bmin[1] + span.y * ch`）」の式が、2つの関数に重複している。
- **方法**：無名名前空間に `GetCellCenter(chf, x, z)` と `GetSpanTopY(chf, span)` を作る。
- **共通にしないもの**：ワールド座標からマス番号への変換（94〜95行目と256〜259行目）。基準点の検索は `floor` の後で整数にするが、家具の判定は浮動小数のまま上限と下限を別々の値で丸める。後者は、家具が範囲の外にあるときにループが1回も回らないようにするための工夫なので、まとめると動きが変わる。
- **メリット**：Recastの座標の約束事（XZ平面の奥行きをYと呼ぶ、床の高さはボクセルの上端に丸められる）を1か所で説明できる。
- **既存機能への影響**：なし。

### 12. NavMeshSurface のデバッグ頂点作成の重複

- **対象**：`Component/NavMesh/NavMeshSurface.cpp:404`〜421（`CreateNavMeshDebugMesh`）と 455〜477（`CreateInputGeometryDebugMesh`）
- **問題点**：float配列を色付きの `Vertex3D` 配列に変えるループが2つある。
- **方法**：無名名前空間に `ToDebugVertices(const std::vector<float>&, const Color&)` を作る。入力形状の側にある配列とインデックスの検証、それぞれのGPUバッファの作成は、呼び出し元に残す。
- **既存機能への影響**：なし。

### 13. SetObstacleBlocked の分岐と、既存コメントの誤り

- **対象**：`System/NavMesh/NavigationSystem.cpp:381`〜458
- **問題点**：
  - ループの中で `if (blocked)` が3回出てくる。
  - **既存のコメントが逆になっている。** 415行目（塞ぐ側）に「通行不可から通行可能になった時」、425行目（外す側）に「通行可能から通行不可になった時」と書かれているが、実際は逆。「皇族処理」も「後続処理」の誤変換。
- **方法**：
  - 塞ぐ場合と外す場合でループを分けると、フラグを切り替える処理が重複する。そのため、「遮断数が 0→1 または 1→0 になったか」を返す小さな関数にとどめる。今のコードはDetourへのフラグの書き込みが成功したかを見ていないので、この関数の戻り値は遮断数の変化だけを表す。
  - 作者は三項演算子をif文に書き直しているので、三項演算子に戻すのではなく、分岐の回数を減らす方向にする。
  - 415・425行目のコメントを正しい向きに直す。コメントだけの修正なので、ほかの作業を待たずに先に直してもよい。
- **守る動き**：同じ家具を2回塞ぐ・2回外す呼び出しを無視すること、外して0件になった項目を消すこと、1回の呼び出しで経路リビジョンを最大1回だけ進めること。
- **既存機能への影響**：なし。

### 14. 不要な記述

- **削除・置き換えてよいもの（動作もログも変わらない）**：
  - `System/NavMesh/NavigationSystem.cpp:1777`〜1809：コメントアウトされたログ（33行）を削除する。
  - `System/NavMesh/NavigationSystem.cpp:702`〜710：歩ける三角形の数え上げを `std::count` に置き換える。
  - `System/NavMesh/NavigationSystem.cpp:1219` `getDetailVertex`：`tile`・`poly`・`detail` を使うので、三角形のループの外、ポリゴンのループの内側へ移す。
  - `System/NavMesh/NavigationSystem.cpp:1263` `appendVertex`：`outVertices` しか使わないので、さらに外（関数の先頭近く）へ移せる。
- **ログの出力が変わるもの（変わることを明記して行う）**：
  - `Component/NavMesh/NavMeshSurface.cpp:105` と 118：違う失敗に同じメッセージ「CollectGeometory failed」（綴りも誤り）を出している。105行目は `CollectBuildSource` の失敗なので、メッセージを分ける。
  - `Component/NavMesh/NavMeshSurface.cpp:136`〜139：この時点で必ず true になる `result` をログに出している。削除する。

---

## 保留

### 11. シーン内の特定コンポーネントの列挙

- **対象**：
  - `Component/NavMesh/NavMeshSurface.cpp:331` `RefreshObstacleBlocks`、347 `CollectSeedPositions`、255 `CollectBuildSource`
  - `Component/GameFlow/GameClearManager.cpp:254`
- **問題点**：「`GetCurrentScene` → nullチェック → 全オブジェクト → `GetComponent<T>`」の定型文が繰り返されている。また `Scene::GetRawCurrentSceneGameObjects`（`Scene/Base/Scene.cpp:359`）は、呼ぶたびに全オブジェクトの vector を新しく作る。
- **保留にする理由**：
  - シーン内部の vector を直接回す形にすると、コールバックの中でオブジェクトを追加・削除したときに反復子が無効になる（`Scene.cpp:44`・61）。
  - 条件が呼び出し元ごとに違う。たとえば `RefreshObstacleBlocks` は、無効になった家具も訪ねて遮断を外す必要があるので、有効なものだけに絞ってはいけない。
- **見直す時期**：シーン全体のAPIを変える必要が出たとき。導入するなら、走査中にシーンの一覧を変えない呼び出しだけに使う。`CollectBuildSource` の中の2段階（家具の収集と、焼くメッシュの選択）は、候補5ではっきりさせる。

### 15. 角柱のデバッグ表示

- **対象**：`System/Debug/DebugDraw.cpp:454` `AddFilledPrism` と、`Component/NavMesh/NavMeshObstacle.cpp:255`〜275 `DrawDebug`
- **問題点**：`AddFilledPrism` を使っているのは NavMeshObstacle だけ。コーンは `AddCone` で登録するだけで、塗りと枠線の両方を描画側（`DrawVolumes`）が描くのに対し、角柱は描画側が塗りだけを描き、枠線は呼び出し側が `AddLine` で描いている。
- **保留にする理由**：半透明の塗りは、家具や床を透かして範囲を確かめるためのもの。塗りをやめると表示の仕様が変わるので、作者が決める。
- **まとめる場合の方法**：塗りと枠線を一緒に登録する `AddPrism` のような入口にする。そのとき、塗りを先に描く順番、ビューごとの後処理（重ね塗りの防止）、別の用途であるオレンジの遮断輪郭は、そのまま保つ。

---

## 別に扱う候補（仕様変更や不具合の修正）

Codex のレビューで見つかった候補。リファクタリング（動作を変えない整理）ではないので、それぞれ別に評価する。

### 16. NavMeshの読み込みと、デバッグ表示の準備を分ける

- **対象**：`Component/NavMesh/NavMeshSurface.cpp:48` `StartRuntime`、65 `InitDebugVisuals`、207〜232 `DrawDebug`、378 `CreateNavMeshDebugMesh`
- **問題点**：
  - `InitDebugVisuals` は名前に反して、ゲームの実行に必要なNavMeshの読み込みも担っている。
  - そのため、最初の `StartRuntime` で読み込みに成功すると、`RefreshObstacleBlocks` が続けて2回呼ばれる（`InitDebugVisuals` の中と、`StartRuntime` の中）。同じ状態を2回反映するだけなので害はないが、無駄。
  - `CreateNavMeshDebugMesh` が失敗すると、輪郭線は `mHasNavMeshDebugMesh` が false になって止まるが、塗りつぶしの描画条件（223行目）はこのフラグを見ていないので、前回の三角形がそのまま描かれ得る。
- **方法**：読み込み（`LoadNavMesh` と `RefreshObstacleBlocks`）と、デバッグ表示の準備を別の関数に分ける。塗りつぶしの描画条件にも `mHasNavMeshDebugMesh` を加えるか、失敗時に三角形のインデックスを消す。
- **影響**：塗りつぶしの修正は表示の不具合の修正になる。

### 17. ベイク・差し替え・保存の失敗時の扱い

- **対象**：`Component/NavMesh/NavMeshSurface.cpp:123`〜175 `Build`、`System/NavMesh/NavigationSystem.cpp:1973` `SaveNavMesh`
- **問題点**：
  - `NavMeshSurface::Build` は、実行中のNavMeshを新しいものに差し替えた後で、デバッグ表示の作成や保存に失敗して false を返すことがある。呼び出し側は「失敗」と受け取るが、実行中のNavMeshはすでに新しくなっている。
  - `SaveNavMesh` はファイルを開いた時点で中身を空にしてから書き込む。書き込みの途中で失敗すると、壊れたファイルが残る。
- **方法の例**：一時ファイルに書き込んでから置き換える。失敗したときに古いNavMeshや古いファイルを残す。
- **影響**：失敗時の仕様が変わる。候補1・2の工程の切り出しとは混ぜず、別に評価する。

### 18. タイル読み込みの検証

- **対象**：`System/NavMesh/NavigationSystem.cpp:2124`〜2165 `LoadNavMesh` のタイル読み込み
- **問題点**：`file.read` の後で成否を確かめる処理（2148行目）は必要で、残すべき。ただし、宣言されたバイト数を読み切れても、その範囲にDetourが読むヘッダーや各配列が収まっているとは限らない。Detour の `addTile` が確かめるのは識別番号と版だけ（`ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp:919`〜922）で、配列の大きさはヘッダーの値をそのまま信じて計算する（983〜992行目）。壊れたファイルを読むと、範囲外のメモリを読む恐れがある。
- **方法**：タイル読み込みを関数に切り出すときに、検証の責任をどこが持つかをはっきりさせる。ヘッダーの値とデータの大きさを照らし合わせる検証を追加するのは、別の修正として扱う。
- **影響**：検証を追加すると、今は読めてしまう壊れたファイルが読み込み失敗になる。

---

## 使わない方がよい既存関数

| 既存関数 | 使えそうな箇所 | 使わない理由 |
|---|---|---|
| `BoundingOrientedBox::Transform`（`BoxCollider::GetWorldBox` が使っている） | 8頂点の変換 | 行列の線形部分の3行をそれぞれ正規化してクォータニオンに変換し、各行の長さで半分の大きさを拡大する（Windows SDK `DirectXCollision.inl`）。せん断がある（親が不均一スケールで子が回転している）と、行は正規化しても互いに直交しないので、正しい回転にならない。負のスケールで問題になるのは、行列式が負になる鏡映の場合だけ（2つの軸を同時に反転するのは回転として表せる）。今の「8頂点を1つずつ変換」なら、どちらも正確に扱える |
| `rcOffsetPoly`（`Recast/Source/RecastArea.cpp:532`） | 凸多角形の拡張 | `cornerMiterSqMag × 1.2² < 1` かつ `cross < 0`（凸の角）のとき、角を面取りして2頂点にする（594行目）。今の反時計回りの四角形では凸の角で `cross < 0` になり、90度の角は `0.5 × 1.44 = 0.72 < 1` なので面取りされる。出力の容量が足りれば4頂点が8頂点になり、4頂点を確かめている `TestWorldPadding`（`tests/NavMeshObstacleTests.cpp:86`）が失敗する。面取りしない角の移動量は今の式と同じになるが、それは単位法線を使い、どちらも例外の処理（短い辺の正規化、片側の法線への切り替え）に入らない場合に限る。<br>参考：90度の角の余白は、今の方法では角の頂点まで半径の約1.41倍。面取りすると、元の角から面取りした辺の中点までが約1.06倍、両端までが約1.12倍になり、円い敵の形に近づく。仕様を変えてよいなら検討する価値はある |
| `rcMarkConvexPolyArea`（`Recast/Source/RecastArea.cpp:432`） | `MarkObstacleAreas` | 床の area を上書きするだけなので、家具の重なり（組み合わせごとの area）を表せない。高さの判定も違う。たとえば `bmin.y = 0`、`ch = 1`、家具の高さが `[1.2, 1.8]` のとき、今の判定は床の上端が `2` のマス（区間 `[1, 2]`）を重なりありとみなすが、Recast は整数にした範囲 `[1, 1]` と `span.y` を比べる。XZ方向の内外判定も、交差数の方式とすべての辺の外積を見る方式で、境界上の扱いが違う |
| `BoundingBox::CreateFromPoints` | 高さの範囲（minY / maxY） | 最小値と最大値から中心と半分の大きさを作るので、元の値に戻せない場合がある。たとえば float で `minY = 1`、`maxY = 2^25` のとき、中心も半分の大きさも `2^24` に丸まり、戻した minY は `0` になる。頂点から直接最小値・最大値を求める今の処理のままにする |

---

## 補足

- 候補1・2・8・9・13 は `NavigationSystem.cpp` の中で完結する。候補14は `NavigationSystem.cpp` と `NavMeshSurface.cpp` の両方にまたがる。
- 候補3と4は、どちらも `GetWorldVolume` を短くする変更だが、原因を切り分けられるよう別々に行う（「着手の順番」を参照）。
