# NavMesh リファクタリング案のレビュー

対象は [NavMeshRefactoringProposal.md](NavMeshRefactoringProposal.md)、基準コミットは `e18d60eb`。リポジトリ内の行番号はこのコミットに対応する。Windows SDK `10.0.26100.0` の `um/DirectXCollision.inl` と、同梱の Recast・Detour 実装を含む静的レビューで、テストは未実行。

候補1・2の優先度「高」は妥当。まず候補2で差し替えと所有権を整理し、その後に候補1でビルド工程を分割する。候補3は現行の計算と前提を保って抽出できる。候補4は入力の表現と非有限値の扱いが呼び出し元によって異なるため、4か所への一括適用は避ける。

## 候補1〜15

### 1. Build の工程分割

**同意。** 距離場 → 家具の印付け → 領域分けの順序は正しい。Recast は距離場の境界判定に隣接 span の `area` を使うため、家具の印付けを先にすると距離場が変わり得る。工程表には入力頂点からの境界・グリッド計算と、家具のポリゴン添字から `dtPolyRef` への変換も含める。有効な基準点がないときに床を残して続行する分岐を維持し、private 定数が必要な工程だけをメンバ関数にする。 [NavigationSystem.cpp:639](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L639) · [NavigationSystem.cpp:789](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L789) · [NavigationSystem.cpp:807](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L807) · [NavigationSystem.cpp:1070](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1070) · [RecastRegion.cpp:57](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp#L57)

### 2. Query の生成と差し替え

**修正が必要。** `MaxQueryNodes` は private なので、無名名前空間のヘルパーを使うならノード数を引数で渡す。Build 側の確保失敗・初期化失敗のログを維持する。新しいメッシュ、Query、家具とポリゴンの対応を準備してから `Clear()` を一度だけ呼び、世代番号と経路リビジョンを進めて遮断状態を消去する。バッファの RAII 化は妥当。Detour の `init` は `addTile` に委譲し、登録成功時に `DT_TILE_FREE_DATA` 付きのデータを所有するため、その直後に `release()` する。 [NavigationSystem.h:32](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h#L32) · [NavigationSystem.cpp:354](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L354) · [NavigationSystem.cpp:1050](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1050) · [NavigationSystem.cpp:2219](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2219) · [DetourNavMesh.cpp:209](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L209) · [DetourNavMesh.cpp:271](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L271) · [DetourNavMesh.cpp:1015](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L1015)

### 3. 凸包・拡張・内外判定の抽出

**修正が必要。** 現行の式と分岐を移すだけなら結果を維持できる。凸包の外積 `> 0` と、内外判定で外側を弾く `< 0` をそれぞれ保つ。現行の内外判定は辺上の点を含むが、Detour の交差数判定は、例えば軸に平行な四角形の右辺上の点を除外する。`Cross2D` を使うのは凸包と内外判定の2か所。拡張は法線と Dot を使うので、`CornerEpsilon` と片側の法線に切り替える分岐をそのまま移す。凸包は8点固定の契約を維持し、任意点数に広げるなら空入力と1点入力の扱いを定義する。 [NavMeshObstacle.cpp:26](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L26) · [NavMeshObstacle.cpp:223](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L223) · [NavigationSystem.cpp:267](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L267) · [DetourCommon.cpp:238](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourCommon.cpp#L238)

### 4. 箱の8頂点の共通化

**修正が必要。** NavMeshObstacle では、同じ中心と半寸法から8点を作って個別に変換すれば、通常の有限入力で頂点順が変わっても凸包と高さの極値は同じ。`AddBox` は頂点順に対応する辺表を持つため、SDK 順に切り替えるなら表も合わせる。Debugger は min/max を直接使っており、中心・半寸法を経由すると丸めでカメラの注視位置と距離が変わり得る。非有限値があると NavMeshObstacle は空の範囲を返し、MeshRenderer はカリングを見送って描画する。`AddBox` と Debugger に8点を一括棄却する処理はない。同じ表現から頂点を変換する部分に共通化を絞り、有限性に応じた処理は各呼び出し元に残す。 `DirectXCollision.inl:1258` · [NavMeshObstacle.cpp:184](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L184) · [DebugDraw.cpp:683](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L683) · [DebugDraw.cpp:707](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L707) · [Debugger.cpp:360](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L360) · [Debugger.cpp:415](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L415) · [MeshRenderer.cpp:161](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L161)

### 5. CollectBuildSource の分割

**同意。** 家具の範囲収集、子孫の列挙、ベイク元の選択は分離できる。家具のルートは `footprint` が空でも除外集合に入り、子孫は有効状態で絞らずにたどる。処理順と、開閉可能なドアを除外する際のバリケード条件を維持する。`StaticMesh` が null の場合は後段の `CollectGeometry` が読み飛ばす。 [NavMeshSurface.cpp:255](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L255) · [NavMeshSurface.cpp:273](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L273) · [NavMeshSurface.cpp:289](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L289) · [NavigationSystem.cpp:514](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L514)

### 6. Vector3 の有限値チェック

**同意。** 4か所は同じ3成分の有限性を調べている。判定式だけを共有し、異常値がある場合の範囲全体の棄却、カリングを省いた描画、該当頂点の除外は各呼び出し元に残す。 [LightManager.cpp:49](../DirectXFrameworkVer2/Source/System/Render/Light/LightManager.cpp#L49) · [NavMeshObstacle.cpp:192](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L192) · [MeshRenderer.cpp:170](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L170) · [StaticMesh.cpp:84](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L84)

### 7. Detour 座標から Vector3 への変換

**反対。** `Vector3(const float*)` が3成分を読み込める。`CollectBlockedObstacleEdges` でも使用済みなので、他の変換箇所を短くするなら配列の先頭や対象頂点を指すポインタを既存コンストラクタに直接渡せば足りる。 [SimpleMath.h:223](../DirectXFrameworkVer2/ThirdParty/directxtk/include/SimpleMath.h#L223) · [NavigationSystem.cpp:492](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L492) · [NavigationSystem.cpp:1931](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1931)

### 8. 保存対象タイルの判定

**同意。** タイルを数える側と書く側の4条件は同値。共通の述語なら追加確保なしで条件のずれを防げる。提案の `vector` 方式では、既存ファイルを切り詰めて開く前に収集する。タイルの順序と、保存用コピーだけから遮断フラグを外す処理は維持する。 [NavigationSystem.cpp:1973](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1973) · [NavigationSystem.cpp:1994](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1994) · [NavigationSystem.cpp:2015](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2015) · [NavigationSystem.cpp:2040](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2040)

### 9. 家具IDの検証

**修正が必要。** ロードはファイルから読んだ長さを文字列の確保前に検査する。共有する関数は `IsValidObstacleIDLength(std::size_t)` とし、読み込み順と set/map による重複チェックを維持する。上限定数は両処理で使用済みで、単位は128バイト。 [NavigationSystem.cpp:27](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L27) · [NavigationSystem.cpp:609](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L609) · [NavigationSystem.cpp:2179](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2179)

### 10. Recast のセル座標計算

**修正が必要。** セル中心と床上端は同じ式なので共有できる。ワールド座標からセル番号への変換では、基準点検索は `floor` の後に整数化し、家具判定は浮動小数の段階で上下限を別々にクランプする。後者は家具が範囲外にあるときに走査区間を空にする。まずセル中心と床上端の共通化に絞る。 [NavigationSystem.cpp:94](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L94) · [NavigationSystem.cpp:121](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L121) · [NavigationSystem.cpp:255](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L255) · [NavigationSystem.cpp:299](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L299)

### 11. シーン内のコンポーネント列挙

**修正が必要。** 現行 API は生ポインタの一覧を毎回新しく作る。内部 vector を直接走査する場合、コールバックによるシーン一覧の追加・削除で反復子が無効化される。`RefreshObstacleBlocks` は無効な家具も訪ねて遮断を解除するため、有効・破棄条件は各呼び出し元で維持する。導入するなら、走査中にシーン一覧を変更しない呼び出しに絞る。家具収集とベイク元選択の二段階は候補5の中で明示する。 [Scene.cpp:44](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L44) · [Scene.cpp:61](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L61) · [Scene.cpp:359](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L359) · [NavMeshSurface.cpp:331](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L331) · [NavMeshObstacle.cpp:141](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L141)

### 12. デバッグ頂点の生成

**同意。** XYZ から `Vertex3D` を作り、指定色を設定する部分は同じ。色を引数に取り、入力形状側の配列・インデックス検証と、それぞれの GPU バッファ更新は呼び出し側に残す。 [NavMeshSurface.cpp:404](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L404) · [NavMeshSurface.cpp:442](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L442) · [NavMeshSurface.cpp:493](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L493)

### 13. SetObstacleBlocked の分岐

**修正が必要。** ループ内で `blocked` を3回判定している。遮断・解除のループを分けると遷移処理が重複するため、遮断数が `0→1` または `1→0` になったかを返す小さな処理に留める。同じ家具の反復要求の無視、解除でゼロ件になった要素の削除、1回の呼び出しにつき最大1回の経路リビジョン更新を維持する。現行は Detour のフラグ書き込み成否を見ていないので、ヘルパーの戻り値は遮断数の遷移を表す。 [NavigationSystem.cpp:381](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L381) · [NavigationSystem.cpp:407](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L407) · [NavigationSystem.cpp:433](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L433)

### 14. 不要な記述の整理

**修正が必要。** コメントアウト済みログの削除と `std::count` への置き換えは妥当。`CollectGeometory failed` の修正と常に `true` のログの削除は、ログ出力が変わると明記する。`getDetailVertex` は `tile`・`poly`・`detail` に依存するので、三角形ループの外かつポリゴンループの内側に置く。`appendVertex` は `outVertices` だけを使うため、さらに外へ出せる。 [NavigationSystem.cpp:702](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L702) · [NavigationSystem.cpp:1219](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1219) · [NavigationSystem.cpp:1263](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1263) · [NavigationSystem.cpp:1777](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1777) · [NavMeshSurface.cpp:102](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L102) · [NavMeshSurface.cpp:136](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L136)

### 15. 角柱のデバッグ表示

**修正が必要。** `AddFilledPrism` の呼び出し元は家具表示の1か所。半透明の面は範囲を透かして確認するためにあり、削除すると表示仕様が変わる。登録をまとめる場合は塗りと枠を登録する `AddPrism` 相当の入口にし、塗りを先に描く順序、ビューごとの後処理、別用途の橙色の遮断輪郭を維持する。`AddCone` 自体は登録だけを行い、面と線は描画側で描く。 [NavMeshObstacle.cpp:255](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L255) · [DebugDraw.cpp:129](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L129) · [DebugDraw.cpp:226](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L226) · [DebugDraw.cpp:428](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L428)

## 使わない方がよい既存関数

| 既存関数 | 判定 | 理由と修正 |
| --- | --- | --- |
| `BoundingOrientedBox::Transform` | **修正が必要** | 不採用は妥当。行列版は線形部の3行を正規化してクォータニオンに変換し、各行の長さで半寸法を拡大する。せん断で非直交になった行は正規化しても非直交。「負のスケール」の説明は行列式が負になる鏡映に限定する。直交した2軸反転は回転として表せる。現行の8頂点の個別変換は、親の非一様スケールと子の回転が合成される場合にも使える。 `DirectXCollision.inl:1950` · [BoxCollider.cpp:198](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L198) · [Transform.cpp:124](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp#L124) |
| `rcOffsetPoly` | **修正が必要** | 不採用は妥当。2点に面取りする条件は `cornerMiterSqMag * 1.2² < 1 && cross < 0`。現行のXZ反時計回りの四角形では凸角で `cross < 0` となり、90度なら `0.72 < 1` なので、出力容量が足りれば4点から8点になって `TestWorldPadding` の期待を外れる。90度の面取りでは元の角から辺の中点までが余白の約1.061倍、各端点までは約1.118倍。通常のマイター式が一致するのは単位法線を使い、双方の退避処理に入らない場合で、短辺の正規化と退避条件にも差がある。 [RecastArea.cpp:515](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L515) · [RecastArea.cpp:565](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L565) · [RecastArea.cpp:594](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L594) · [NavMeshObstacle.cpp:228](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L228) · [NavMeshObstacleTests.cpp:86](../tests/NavMeshObstacleTests.cpp#L86) |
| `rcMarkConvexPolyArea` | **同意** | Recast は area を上書きし、現行は家具の組み合わせごとに area を割り当てる。例えば `bminY=0`、`ch=1`、家具の高さが `[1.2, 1.8]` の場合、現行は床上端 `2` の区間 `[1, 2]` が重なると判定する。Recast は整数化した範囲 `[1, 1]` と `span.y` を比較する。XZ も交差数判定と全辺の外積判定で境界上の扱いが異なる。 [RecastArea.cpp:53](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L53) · [RecastArea.cpp:457](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L457) · [RecastArea.cpp:494](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L494) · [NavigationSystem.cpp:267](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L267) · [NavigationSystem.cpp:299](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L299) |
| `BoundingBox::CreateFromPoints` | **同意** | 極値から中心と半寸法を作るため、元の極値を復元できない場合がある。例えば `float` の `minY=1`、`maxY=2^25` では中心と半寸法がともに `2^24` に丸まり、復元した `minY` は `0` になる。頂点から直接極値を集計する現行処理を維持する。 `DirectXCollision.inl:1916` · [NavMeshObstacle.cpp:198](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L198) |

## 文書の事実の誤り

- `Build` の807・817・826行、Recast の432・532行、テストの86行は一致する。候補2の `LoadNavMesh` の範囲は、末尾まで示すなら `return true` の2245行を含める。補足の「候補14は `NavigationSystem.cpp` 内で完結」は `NavMeshSurface.cpp` のログ修正も含むため誤り。 [NavigationSystem.cpp:2245](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2245) · [提案書:267](NavMeshRefactoringProposal.md#L267)
- `BoundingBox::GetCorners` は出力先の `XMFLOAT3*` を取る。MeshRenderer は `Vector3::Transform` と同じ変換を `XMVector3TransformCoord` の直接呼び出しで行う。 `DirectXCollision.inl:1258` · [MeshRenderer.cpp:169](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L169)
- 挙動の記述で直す箇所は、`rcOffsetPoly` の外積条件と面取り距離、OBB の鏡映条件、家具IDの長さの単位、`Cross2D` の利用箇所。候補13に着手する場合は、通行可否が変わる方向を逆に記述した415・425行の既存コメントも直す。 [提案書:253](NavMeshRefactoringProposal.md#L253) · [NavigationSystem.cpp:415](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L415) · [NavigationSystem.cpp:425](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L425)

## 見落としている候補

- **ロードとデバッグ描画の準備の分離。** `InitDebugVisuals` は実行に必要なロードも担い、初回の `StartRuntime` でロードに成功すると家具の再登録処理を続けて2回呼ぶ。また `CreateNavMeshDebugMesh` の失敗時は、輪郭が無効フラグで止まる一方、塗りつぶしは以前の三角形を描画し得る。 [NavMeshSurface.cpp:48](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L48) · [NavMeshSurface.cpp:65](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L65) · [NavMeshSurface.cpp:207](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L207) · [NavMeshSurface.cpp:384](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L384)
- **ベイク・実行中メッシュの更新・保存の失敗契約。** `NavMeshSurface::Build` は実行中のメッシュを差し替えた後に、デバッグ形状生成や保存で `false` を返し得る。`SaveNavMesh` は既存ファイルを切り詰めてから書き込む。工程の抽出と、失敗時に旧状態や旧ファイルを保持する仕様変更は個別に評価する。 [NavMeshSurface.cpp:123](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L123) · [NavMeshSurface.cpp:151](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L151) · [NavigationSystem.cpp:1973](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1973)
- **タイルの読み込み検証。** 補足にある `file.read` 後の成否チェックは必要。宣言されたバイト数を読み切っても、その範囲に Detour が読むヘッダーや各配列が収まるとは限らない。タイル読み込みの抽出時に検証の責務を明確にし、検証の追加は別の修正として扱う。 [NavigationSystem.cpp:2128](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2128) · [DetourNavMesh.cpp:917](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L917) · [DetourNavMesh.cpp:983](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L983)

## 着手の順番

**2 → 1 → 5 → 3 → 範囲を絞った4** の順で進める。差し替えと所有権を先に整理すると、Build の工程分割時に、どの失敗でも旧メッシュを使い続けられることを確認しやすい。候補3と4は個別に進めると、輪郭に差が出た際に計算式と頂点生成のどちらが原因かを切り分けられる。

既存の3テストに加え、候補2では失敗時に旧メッシュ・世代番号・経路リビジョンが維持されることを確認する。候補3・4では親の非一様スケールと子の回転、鏡映、辺上のセル中心を確認する。8・9・6・12・14は後続の小さな変更とし、10・13は重複を減らせる範囲に絞る。11・15はシーン全体の API や表示仕様を変える必要が出た時点で再評価する。 [NavMeshObstacleTests.cpp:76](../tests/NavMeshObstacleTests.cpp#L76) · [NavMeshObstacleTests.cpp:214](../tests/NavMeshObstacleTests.cpp#L214)
