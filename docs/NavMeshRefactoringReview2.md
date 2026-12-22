# NavMesh リファクタリング案 第2版の確認結果

対象は [第2版の提案書](NavMeshRefactoringProposal.md) と [前回のレビュー](NavMeshRefactoringReview.md)。ソースの行番号は基準コミット `e18d60eb` に対応する。`DirectXCollision.inl` はローカルの Windows SDK `10.0.26100.0` の `um` ディレクトリを参照した。ソースレビューのみで、テストは未実行。

## 候補ごとの確認結果

### 1. Build の工程分割

- [提案書105行](NavMeshRefactoringProposal.md#L105) が指す794〜797行は、基準点リストが空でない場合の警告。床を変更せず `-1` で戻る処理は164〜168行にあり、基準点が空でも見つからなくても `Build` は距離場の生成へ進む。守る動きとして、床を残すこと、ビルドを続けること、警告を出す条件を区別して記載する。 [NavigationSystem.cpp:164](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L164) · [NavigationSystem.cpp:789](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L789) · [NavigationSystem.cpp:807](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L807)
- [提案書93〜94行](NavMeshRefactoringProposal.md#L93) の順序の根拠は正しい。記述は「印を領域分けに反映させ、家具の境界に沿って分割できるようにする」「先に印を付けると、同じ `area` の隣接 span が減り、距離場が変わり得る」とする。距離場は同じ `area` の接続先が4方向そろわない span を境界とし、領域の拡張と結合は異なる `area` をまたがない。印を付けなくても、別の理由による分割が家具の境界と一致する場合はある。 [RecastRegion.cpp:57](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp#L57) · [RecastRegion.cpp:67](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp#L67) · [RecastRegion.cpp:428](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp#L428) · [RecastRegion.cpp:585](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp#L585)
- [提案書96〜104行](NavMeshRefactoringProposal.md#L96) の関数配置は、private 定数に加えて型の可視性も考慮する。`ToObstaclePolygons` が返す `ObstaclePolygons` はクラスの private 型で、`TakeObstaclePolygonIndices` が使う `ObstacleCoverage` は `.cpp` 内の型。private 型を使う処理をメンバにするか、`.cpp` 内の処理に必要な定数や出力を渡す。`CreateDetourNavMesh` へ `navDataSize` の計算を移すなら、成功時のサイズログも維持できるようにする。 [NavigationSystem.h:32](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h#L32) · [NavigationSystem.h:60](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h#L60) · [NavigationSystem.cpp:220](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L220) · [NavigationSystem.cpp:966](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L966) · [NavigationSystem.cpp:1075](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1075) · [NavigationSystem.cpp:1114](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1114)

### 2. Query の生成と差し替え

[提案書120・123行](NavMeshRefactoringProposal.md#L120) の「失敗時は空ポインタを返す」だけでは、Build が確保失敗と初期化失敗を区別して従来のログを出せない。共通ヘルパーから失敗種別も返し、Build は従来どおり個別のログを出し、Load は従来どおりログなしで失敗を返す。`ReplaceNavMesh` の宣言をヘッダーに置く場合は、無名名前空間内の `NavObjectPtr` がヘッダーから見えない点にも注意する。呼び出し側で RAII を保ち、差し替え時点に所有権を渡せる境界を決める。 [NavigationSystem.cpp:20](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L20) · [NavigationSystem.cpp:61](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L61) · [NavigationSystem.cpp:1050](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1050) · [NavigationSystem.cpp:2219](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2219)

### 3. 凸包・拡張・内外判定の抽出

問題なし

### 4. 箱の8頂点の共通化

[提案書71・170〜177行](NavMeshRefactoringProposal.md#L170) の「有限の入力なら」を「変換後の8頂点がすべて有限で、現行の有効性判定を通る場合」に直す。有限の入力でも変換時にオーバーフローし得る。NavMeshObstacle は凸包作成・高さ集計の前に変換結果の有限性を確認し、`std::minmax_element` では Y 成分を比較する。両呼び出し元の寸法ガードと、NavMeshObstacle の退化判定を維持する。`AddBox` の辺表は SDK の頂点順へ写し替え、元の各辺の向きと登録順も維持できる。有限値判定の共通化との実施順は後述。 `DirectXCollision.inl:12` · `DirectXCollision.inl:1258` · [NavMeshObstacle.cpp:170](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L170) · [NavMeshObstacle.cpp:191](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L191) · [NavMeshObstacle.cpp:213](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L213) · [DebugDraw.cpp:683](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L683) · [DebugDraw.cpp:707](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L707)

### 5. CollectBuildSource の分割

[提案書185・192行](NavMeshRefactoringProposal.md#L185) の「無効なメッシュ」は「`MeshRenderer` がない、または無効」に直す。`StaticMesh` が null の項目は「ここで弾かない」と明記する。現行はその項目も生成元の配列に追加し、後段の `CollectGeometry` が読み飛ばす。早めに除外すると、メッシュがすべて null の場合に `CollectBuildSource` の成否と、どの段階の失敗として扱うかが変わる。 [NavMeshSurface.cpp:102](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L102) · [NavMeshSurface.cpp:296](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L296) · [NavMeshSurface.cpp:319](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L319) · [NavMeshSurface.cpp:327](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L327) · [NavigationSystem.cpp:516](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L516)

### 6. Vector3 の有限値チェック

問題なし

### 7. Detour 座標から Vector3 への変換

問題なし

### 8. 保存対象タイルの判定

問題なし

### 9. 家具IDの長さの検証

[提案書234行](NavMeshRefactoringProposal.md#L234) の利点の説明に前回の指摘が残っている。Build と Load はすでに同じ `MaxObstacleIDLength` を参照している。利点は「空を拒否し、128バイトまで許すという有効範囲を一か所に定義できる」とする。文字列確保前のチェックと重複チェックの位置は提案どおり維持する。 [NavigationSystem.cpp:27](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L27) · [NavigationSystem.cpp:612](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L612) · [NavigationSystem.cpp:2181](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2181)

### 10. Recast のセル中心と床上端

[提案書244〜245行](NavMeshRefactoringProposal.md#L244) の「上限と下限を別々の値で丸める」を「`floor` 後の浮動小数を最小セル・最大セルそれぞれの範囲に `std::clamp` してから整数化する」と直す。基準点検索は `floor` から直接整数化する。奥行きをYと呼ぶ説明は `rcGetDirOffsetY` などグリッドの命名に限り、`rcCompactSpan::y` は床の高さに使うと明記する。抽出するセル中心と床上端の計算は、現行の `float` の型と演算順を維持する。 [NavigationSystem.cpp:94](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L94) · [NavigationSystem.cpp:121](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L121) · [NavigationSystem.cpp:256](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L256) · [NavigationSystem.cpp:267](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L267) · [NavigationSystem.cpp:299](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L299) · [Recast.h:345](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Include/Recast.h#L345) · [Recast.h:1263](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Include/Recast.h#L1263)

### 11. シーン内のコンポーネント列挙

問題なし

### 12. デバッグ頂点の生成

問題なし

### 13. SetObstacleBlocked の分岐と既存コメント

[提案書259行](NavMeshRefactoringProposal.md#L259) の `if (blocked)` はループ内に2回で、3つ目は `if (!blocked)`。「`blocked` による判定が3回」と直す。守る動きには、家具からの同じ状態の再指定を無視し、遮断数が `0→1` または `1→0` に変わったポリゴンだけフラグを更新し、該当ポリゴンが1枚でもある場合にリビジョンをちょうど1回進めると明記する。「最大1回」だけでは、遷移があるのに進めない実装も含んでしまう。 [NavigationSystem.cpp:390](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L390) · [NavigationSystem.cpp:411](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L411) · [NavigationSystem.cpp:438](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L438) · [NavigationSystem.cpp:448](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L448)

### 14. 不要な記述とログ

問題なし

### 15. 角柱のデバッグ表示

問題なし

### 16. 読み込みとデバッグ表示の準備

[提案書309〜315行](NavMeshRefactoringProposal.md#L309) の重複呼び出しと、古い塗りつぶしが残る説明は正しい。分割方法には現行の起動時の契約を追記する。Edit 起動時にも読み込み、Release でもデバッグ描画の早期終了より前に読み込む。現在は失敗した読み込みも同じインスタンスで再試行せず、Runtime 起動時の家具の再評価は、読み込みを省略した場合や失敗した場合にも行う。重複呼び出しを省くのは、その Runtime 起動処理の中ですでに読み込みと再評価が成功している場合に限る。古い塗りつぶしの修正は、この分割とは独立して扱える。 [NavMeshSurface.cpp:48](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L48) · [NavMeshSurface.cpp:57](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L57) · [NavMeshSurface.cpp:65](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L65) · [NavMeshSurface.cpp:207](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L207) · [NavMeshSurface.cpp:223](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L223) · [NavMeshSurface.cpp:392](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L392)

### 17. ベイク・差し替え・保存の失敗時の扱い

[提案書321〜323行](NavMeshRefactoringProposal.md#L321) の現状説明は正しい。一時ファイルへの書き出しと置換で保護できるのは旧ファイル。実行中の旧 NavMesh も維持するには、新しいメッシュ・Query・家具とポリゴンの対応を公開前に保持し、その候補を保存してから差し替える設計が要る。現行 `SaveNavMesh` の呼び出しを前へ移すだけだと、公開中の旧メッシュを保存する。提案では「保存ファイルの保護」と「実行中メッシュを差し替える条件」を分け、ファイルの置換は一時ファイルへの書き込みとクローズの成功後と明記する。 [NavMeshSurface.cpp:125](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L125) · [NavMeshSurface.cpp:134](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L134) · [NavMeshSurface.cpp:172](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L172) · [NavigationSystem.cpp:1098](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1098) · [NavigationSystem.cpp:1973](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1973) · [NavigationSystem.cpp:1984](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1984) · [NavigationSystem.cpp:2063](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2063)

### 18. タイル読み込みの検証

[提案書329行](NavMeshRefactoringProposal.md#L329) の「`addTile` が確かめるのは識別番号と版だけ」は誤り。ビルド設定に応じたポリゴン数の制約、同じ位置のタイルの有無、復元先インデックスや空きも調べる。問題の根拠は「ヘッダーを読む前に `dataSize` の下限を調べず、ヘッダーから計算した各ブロックの範囲を `dataSize` と照合しない」。読み出しに加えてリンク領域への書き込みもある。検証案は、ヘッダーを読む前のサイズ確認と、各ブロックのサイズ計算・合計の検証に分ける。既存の `file.read` 後の成否チェックは残す。 [NavigationSystem.cpp:2148](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2148) · [DetourNavMesh.cpp:917](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L917) · [DetourNavMesh.cpp:924](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L924) · [DetourNavMesh.cpp:949](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L949) · [DetourNavMesh.cpp:983](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L983) · [DetourNavMesh.cpp:1008](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L1008)

## 使わない方がよい既存関数

### BoundingOrientedBox::Transform

[提案書339行](NavMeshRefactoringProposal.md#L339) の「2つの軸を同時に反転」は、線形部が非退化で直交する場合の説明と明記する。また、親の非一様スケールと子の回転の合成でせん断が「生じ得る」とする。例えば軸を入れ替えるだけの回転なら行が直交したままの場合もある。SDK の実装では3行の正規化後にクォータニオンへ変換するため、せん断で行が非直交になる場合と、行列式が負の鏡映を区別する必要がある。 `DirectXCollision.inl:1950` · `DirectXCollision.inl:1961` · [Transform.cpp:124](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp#L124) · [BoxCollider.cpp:198](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L198)

### rcOffsetPoly

[提案書340行](NavMeshRefactoringProposal.md#L340) の面取り条件、直角で8頂点になる例、中点・端点の倍率は正しい。倍率の基準はエージェントの半径ではなく、実際に適用する余白 `padding`。現行では `max(agentRadius, 0) + mExtraPadding` で、回帰テストでは半径 `2.0` に追加分 `0.5` を足した `2.5`。置き換えを比較するときは、同じ余白を Recast の `offset` に渡した場合として説明する。マイター式の一致も数式上の一致と明記すると、浮動小数の演算順まで同じと誤読しにくい。 [NavMeshObstacle.cpp:218](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L218) · [NavMeshObstacle.cpp:234](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L234) · [RecastArea.cpp:584](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L584) · [RecastArea.cpp:594](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L594) · [RecastArea.cpp:603](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastArea.cpp#L603) · [NavMeshObstacleTests.cpp:84](../tests/NavMeshObstacleTests.cpp#L84)

### rcMarkConvexPolyArea

問題なし

### BoundingBox::CreateFromPoints

問題なし

## 行番号とパスの表記

- [提案書8行](NavMeshRefactoringProposal.md#L8) の相対パスの起点は、ソースと外部ライブラリ・テストで異なる。[提案書94行](NavMeshRefactoringProposal.md#L94) の `ThirdParty/...` は `DirectXFrameworkVer2/` 起点、[提案書142行](NavMeshRefactoringProposal.md#L142) の `Detour/Source/...` はさらに `ThirdParty/RecastNavigation/` 起点、`tests/...` はリポジトリルート起点。起点を明記するか、リポジトリルート相対に統一する。SDK の表には確認した版と行番号を添える。 [RecastRegion.cpp:67](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Recast/Source/RecastRegion.cpp#L67) · [DetourCommon.cpp:238](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourCommon.cpp#L238) · [NavMeshObstacleTests.cpp:86](../tests/NavMeshObstacleTests.cpp#L86)
- [提案書348行](NavMeshRefactoringProposal.md#L348) の「候補1・2は `NavigationSystem.cpp` の中で完結」は、private メンバを追加する方法と両立しない。メンバを追加する場合は `NavigationSystem.h` の宣言も変更対象に含める。 [NavigationSystem.h:30](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h#L30)

## 優先度と着手順

- 優先度の区分と主順序 `2 → 1 → 5 → 3 → 4` は妥当。[提案書34・38・172行](NavMeshRefactoringProposal.md#L34) では候補4が、後に行う候補6の有限値ヘルパーを使う。主順序を維持するなら候補4では現行の判定式を残し、候補6で共通化する。候補6を4より先に行う方法でも依存を解消できる。 [NavMeshObstacle.cpp:192](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp#L192)
- [提案書38行](NavMeshRefactoringProposal.md#L38) の候補13は、後続の実施項目と範囲を絞る項目に重複している。10・13を低優先の任意作業としてまとめるなど、扱いを一度だけ書く。[提案書55・198・212行](NavMeshRefactoringProposal.md#L55) では、新規変換関数を「不採用」としながら候補7を「低」の節に置いている。本文にも不採用の区分を設ける。
- [提案書36・44行](NavMeshRefactoringProposal.md#L36) の失敗時の確認は「差し替え前の準備中に失敗して `false` を返す場合」とする。現行では準備成功後に `Clear()` が世代・リビジョンを変更する。同梱 Detour には、タイルの初期化中に確保が失敗すると、デストラクタが未確保・未初期化のタイル配列に触れ得る経路もある。これを含む全工程・全種類の失敗に対する保証は、候補2の差し替え処理の抽出とは別の範囲になる。 [NavigationSystem.cpp:354](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L354) · [NavigationSystem.cpp:1098](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1098) · [DetourNavMesh.cpp:209](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L209) · [DetourNavMesh.cpp:232](../DirectXFrameworkVer2/ThirdParty/RecastNavigation/Detour/Source/DetourNavMesh.cpp#L232)

## 実装計画としての判断

**第2版は、上記の修正を反映してから実装計画として使う。** 着手前に、候補2の失敗種別とログ、候補4と6の実施順、候補5・13で保持する既存挙動を明記する。候補16〜18は別枠のままとし、特に起動時の再評価と、保存失敗時に保護する対象をそれぞれ決めてから実装する。候補14のログ変更は提案どおり明示して進められる。
