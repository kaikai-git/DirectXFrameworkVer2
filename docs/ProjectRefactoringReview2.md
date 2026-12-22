# プロジェクト全体のリファクタリング案 第2版の確認結果

[第2版の提案書](ProjectRefactoringProposal.md)を[前回のレビュー](ProjectRefactoringReview.md)と基準コミット `173560d3` のソースに照合した。ソースの行番号はこのコミットのもの。作業ツリーで行がずれている場合は `git show 173560d3:<リポジトリ相対パス>` で確認できる。テストの内容と実行スクリプトは確認した。今回のレビューではテストを再実行していない。

## 修正済みの押し出し深さと回帰テスト

- [提案書43〜44行](ProjectRefactoringProposal.md#L43) の平方根による修正、2変数の改名と行番号、押し戻しへの呼び出し経路は合っている。旧式が過大・過小になる境目は**メッシュのローカル距離**の `1`。`0 < ローカル距離 < 1` では過大、`1 < ローカル距離` では過小になり、深さが負なら `0` に丸められると書く。三角形の選択は現在も二乗距離で行い、深さの計算時だけ平方根を取り、最小軸の倍率を掛ける。 [MeshCollider.cpp:546](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L546) · [MeshCollider.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L565) · [MeshCollider.cpp:606](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L606) · [KinematicMover.cpp:101](../DirectXFrameworkVer2/Source/System/Physics/KinematicMover.cpp#L101) · [Physics.cpp:266](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L266)
- [提案書46行](ProjectRefactoringProposal.md#L46) の3ケースは実装と一致する。非接触を確認する移動量は**深さ + 許容値 `0.0001`**。深さの99%で重なりが残る説明は正しい。2倍のケースはXYZを同じ倍率にした立方体を使い、ワールド距離 `1`、半径 `1.5`、期待深さ `0.5`。テストは `IntersectsCapsule` を直接呼ぶ。旧式で最初のケースが `0.75` になることは差分から確認できる。実際の失敗および33本の比較は実行記録として扱う。 [ParticleTestFloor.obj:3](../DirectXFrameworkVer2/assets/Model/ParticleTestFloor/ParticleTestFloor.obj#L3) · [MeshColliderDepthTests.cpp:20](../tests/MeshColliderDepthTests.cpp#L20) · [MeshColliderDepthTests.cpp:54](../tests/MeshColliderDepthTests.cpp#L54) · [MeshColliderDepthTests.cpp:62](../tests/MeshColliderDepthTests.cpp#L62) · [MeshColliderDepthTests.cpp:81](../tests/MeshColliderDepthTests.cpp#L81) · [RunMeshColliderDepthTests.ps1:5](../tests/RunMeshColliderDepthTests.ps1#L5)

## 候補ごとの確認結果

### 1. 未使用コードと空の処理の削除

[提案書94〜100行](ProjectRefactoringProposal.md#L94) の使用状況と行番号は合っている。`HitCheckAABB` は宣言・定義のみ、`DebugDrawRay` は呼ばれるが初期化フラグの読み取りだけ。追加された `bindingType` は宣言のみ、`sBlendStateATC` は宣言・定義のみ、`sRasterizerWireframe` は宣言・定義・生成・解放だけで描画に渡していない。106行の削除範囲には、ワイヤーフレーム専用の記述子設定と、直前の作成結果を参照している不要な `hr` 判定も含める。`RSSetState(sRasterizerSolid)` は残し、「デフォルトはワイヤーフレーム」という同じ行のコメントを実際の設定に合わせる。 [BoxCollider.h:59](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h#L59) · [BoxCollider.cpp:230](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L230) · [Debugger.cpp:141](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L141) · [Debugger.cpp:824](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L824) · [InputAction.h:14](../DirectXFrameworkVer2/Source/System/Input/InputAction.h#L14) · [Renderer.h:88](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L88) · [Renderer.cpp:160](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L160) · [Renderer.cpp:233](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L233) · [Renderer.cpp:695](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L695)

### 2. 線分・三角形の距離計算を移す

- [提案書123〜125行](ProjectRefactoringProposal.md#L123) の反例は正しい。両線分とも長さの二乗が `1/1024` で点には退化せず、分母 `1/1048576` は `1e-6` 以下。カプセル側は `s=0` で距離の二乗が `1/4096`、メッシュ側は等号の分岐で `s=1/2` に更新して距離が `0`。半径和 `1/128` で接触の真偽が変わる。「分母がしきい値以下なら `s` を求めない」は「最初の `s` の計算を省略する。端点補正で再計算する場合がある」と直す。ゲーム中に差が出る頻度は実測で確かめるまで記述から外す。 [MathUtility.h:21](../DirectXFrameworkVer2/Source/System/Physics/MathUtility.h#L21) · [CollisionMath.cpp:301](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L301) · [CollisionMath.cpp:313](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L313) · [MeshCollider.cpp:104](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L104) · [MeshCollider.cpp:131](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L131) · [MeshCollider.cpp:154](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L154)
- [提案書128〜132行](ProjectRefactoringProposal.md#L128) のメッシュ側だけを移す方針は妥当。式・比較条件に加え、距離が同値の場合に先の候補点を残す順序も保持する。将来の統合条件には、前回レビューの出力契約を追記する。`CapsuleOverlapsCapsule` は非接触でも `outNormal` に最近点の差を入れ、要求されれば距離を書き、成功時だけ法線を条件付きで正規化して `outPosition` を設定する。 [MeshCollider.cpp:173](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L173) · [MeshCollider.cpp:212](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L212) · [MeshCollider.cpp:586](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L586) · [CollisionMath.cpp:321](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L321)

### 3. InputAction::Init の繰り返し

[提案書142行](ProjectRefactoringProposal.md#L142) は「多くの割り当てで4項目を設定する」と直す。実行される `Bind` は25件で合っている。UI 用クリックの1件は、直後の方法にも記載があるように、登録済みの定義をコピーしてマップだけを変更する。`Init` 内のラムダまたは private メンバに置き、登録順を守る方針は前回の指摘を反映できている。 [InputAction.cpp:242](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L242) · [InputAction.cpp:303](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L303) · [InputAction.cpp:374](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L374) · [InputAction.cpp:401](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L401)

### 4. マテリアルの色の読み取り

[提案書163行](ProjectRefactoringProposal.md#L163) の絶対パスは、存在する場合にそのまま使う。存在しなければファイル名へ戻し、相対パスと同じ探索を行う。前回指摘した残りの差も、テクスチャを今回の対象から外す具体的な理由として記載する。指定画像の読み込み失敗時は AssimpParse が固定パスのエラー画像、SkeletalMesh が `AssetRegistry` のエラー画像を使う。StaticMesh は `textureName` の有無、SkeletalMesh はロード成功で有効フラグを設定する。4つの色キー、取得成功時の RGBA、欠落時の値と光沢、色だけを抽出する方法は合っている。 [AssimpParse.cpp:127](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L127) · [AssimpParse.cpp:209](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L209) · [AssimpParse.cpp:241](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L241) · [SkeletalMesh.cpp:187](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L187) · [SkeletalMesh.cpp:224](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L224) · [StaticMesh.cpp:148](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L148)

### 5. Renderer の静的所有メンバの ComPtr 化

[提案書176・179行](ProjectRefactoringProposal.md#L176) の現行の参照解放順と借用ゲッターの説明は正しい。185行の「解放順を保てば、なし」には、高性能アダプターから既定アダプターへのフォールバック、初期化失敗時に既取得の参照をいつ解放するか、公開ゲッターとスレッド確認を保つことも条件に加える。部分初期化の例には、デバイス作成の直後に加え、ラスタライザーやサンプラーなどを取得する途中の早期リターンも示す。 [Renderer.h:199](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L199) · [Renderer.h:207](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L207) · [Renderer.cpp:181](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L181) · [Renderer.cpp:233](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L233) · [Renderer.cpp:326](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L326) · [Renderer.cpp:665](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L665)

### 6. NavigationSystem.cpp の分割

[提案書198〜203行](ProjectRefactoringProposal.md#L198) は、既存の `NavigationSystem.cpp` に残る検索・デバッグ形状・状態管理を明記する。生成と入出力をそれぞれ抽出しても、これらは引き続き同じファイルに残る。199行の `MaxObstacleIDLength` を直接参照するのは `IsValidObstacleIDLength` だけなので、両経路で共有するのは検証関数で足りる。内部ヘッダーは共有する宣言・型に絞り、関数本体を置く場合は複数の翻訳単位から取り込んでも定義が衝突しない形にする。主な関数の開始行、2403行、保存・読み込みの仕様変更を分割と別にする方針は合っている。 [NavigationSystem.cpp:28](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L28) · [NavigationSystem.cpp:82](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L82) · [NavigationSystem.cpp:115](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L115) · [NavigationSystem.cpp:1199](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1199) · [NavigationSystem.cpp:1320](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1320) · [NavigationSystem.cpp:1343](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1343) · [NavigationSystem.cpp:1539](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1539) · [NavigationSystem.cpp:2403](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2403)

### 7. ログ出力の集約

[提案書233行](ProjectRefactoringProposal.md#L233) の `Shader.cpp:70` は `OutputDebugStringA` に狭い文字列を渡す例。ワイド文字列の例は `TextRenderer.cpp:208` の `OutputDebugStringW`。両者を区別して記載する。ログを移す段階で下流の出力も同じにするなら、`std::boolalpha` や `std::hex` など後続の出力に残るストリーム設定も確認対象とする。 [Shader.cpp:70](../DirectXFrameworkVer2/Source/System/Mesh/Shader.cpp#L70) · [TextRenderer.cpp:208](../DirectXFrameworkVer2/Source/System/Render/Text/TextRenderer.cpp#L208) · [NavigationSystem.cpp:1273](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1273) · [Texture.cpp:89](../DirectXFrameworkVer2/Source/System/Image/Texture.cpp#L89)

### 8. デバッグ描画用 GPU バッファの再利用

[提案書247〜250行](ProjectRefactoringProposal.md#L247) に、頂点・インデックスの更新成否、容量と実際の描画件数の区別、失敗時の扱いを追記する。既存の `VertexBuffer::Update` は `Map` 失敗時に通知せず戻る。その状態で再利用バッファを描くと、前の図形やビューのデータを使う可能性がある。更新に失敗した図形を描かないなどの方針を明記し、その場合も描画状態を復元する。バッファ数と描画順の説明、一括描画を別段階にする方針は正しい。 [VertexBuffer.h:62](../DirectXFrameworkVer2/Source/System/Mesh/VertexBuffer.h#L62) · [DebugDraw.cpp:298](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L298) · [DebugDraw.cpp:314](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L314) · [DebugDraw.cpp:379](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L379)

### 9. 静的な GPU リソースの寿命

[提案書213・218・223行](ProjectRefactoringProposal.md#L213) は、Renderer が `UninitDevice` で**自身のデバイス参照を手放す**ことと、COM オブジェクトの実体が破棄される時点を区別する。現行の static はプロセス内で共有され、改修後は同じデバイスの利用期間内で共有する。生成済み・試行済みの状態を戻すと、デバイスを作り直したときに新しいデバイスで生成を試すようになる。「影響なし」は同じデバイスを使う通常の描画と再試行方針に限定し、この再初期化時の違いを明記する。`LineRenderer` が失敗後に次の描画で再試行する挙動も維持する。 [Renderer.cpp:665](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L665) · [Renderer.cpp:688](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L688) · [CurtainRenderer.cpp:35](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp#L35) · [DebugDraw.cpp:167](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L167) · [LineRenderer.cpp:12](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.cpp#L12) · [LineRenderer.cpp:40](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.cpp#L40)

### 10. コメントアウト済みコードの削除

問題なし

### 11. シーン内のコンポーネント列挙

問題なし

### 12. レイ・線分と AABB の区間計算

問題なし

### 13. AssimpParse の解析結果を呼び出し単位にする

[提案書281行](ProjectRefactoringProposal.md#L281) の対象には `GetMaterials` の55行目と、結果を保持する static メンバの59〜63行目も含める。282行の共有状態とロックの説明は正しい。現在のロック中には、解析と結果のコピーに加えて、テクスチャの読み込みと `ID3D11Device` でのリソース生成も行われる。まず結果の返し方だけを変えてロックの位置を保ち、範囲を縮める場合は別段階で、同時ロード時に結果が混在しないことと GPU 作成側の条件を確認する。通常のシーン読み込みに加え、別モデルの同時ロードを確認対象にする。 [AssimpParse.h:49](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.h#L49) · [AssimpParse.h:55](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.h#L55) · [AssimpParse.cpp:253](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L253) · [StaticMesh.cpp:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L41) · [Texture.cpp:85](../DirectXFrameworkVer2/Source/System/Image/Texture.cpp#L85) · [ResourceManager.cpp:30](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L30)

### 14. 描画初期化の失敗時処理

- [提案書309〜312行](ProjectRefactoringProposal.md#L309) の `InitDevice` と DXGI の確認漏れは実在する。加えて、`InitApp` は GameView・SceneView の `MakeWindow` の戻り値も確認せず成功を返す。`Run` は `InitApp` が失敗するとメインループを飛ばすが、終了処理は行う。戻り値を途中で返すようにするなら、`MakeWindow` の途中で既に作成・表示した HWND と、先に成功したウィンドウの両方を解放する責任を明記する。公開済みの一覧だけに後始末を任せると、一覧追加前に失敗したウィンドウが漏れる。 [Application.cpp:33](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L33) · [Application.cpp:44](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L44) · [Application.cpp:58](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L58) · [Application.cpp:93](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L93) · [Application.cpp:176](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L176) · [WindowManager.cpp:168](../DirectXFrameworkVer2/Source/System/Window/WindowManager.cpp#L168) · [Renderer.cpp:391](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L391)
- 未生成の定数バッファを安全に解放できるようにしてから、部分初期化失敗にも終了処理を適用する。現行はローカルの `Application app;` が持つ Renderer の3ポインタに初期値がなく、生成前でも `UninitWindow` が参照し得る。未作成資源は null にし、失敗の伝播と段階別の後始末をセットで設計する。ワイヤーフレームについては候補1で生成処理を消した後、候補14の対応対象から外す。 [main.cpp:16](../DirectXFrameworkVer2/Source/System/Meta/main.cpp#L16) · [Renderer.h:78](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L78) · [Renderer.cpp:428](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L428) · [Renderer.cpp:645](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L645) · [WindowManager.cpp:334](../DirectXFrameworkVer2/Source/System/Window/WindowManager.cpp#L334)

## 補足のテスト記述

[提案書342行](ProjectRefactoringProposal.md#L342) にある3本のうち、`EnemyAttackTests` と `PlayerBodyTests` は成功時に `PASS` を出力する。`FrameCostProfileTests` の成功判定は終了コードによる。共通スクリプトはいずれも終了コードで成否を判定するので、「3本とも終了コードで判定する」とすればよい。33本分のスクリプトと5件のアサーションの文言はソースで確認できる。両基準での失敗や `LNK1104` の頻度と再試行の結果は、実行記録として扱う。 [EnemyAttackTests.cpp:64](../tests/EnemyAttackTests.cpp#L64) · [PlayerBodyTests.cpp:280](../tests/PlayerBodyTests.cpp#L280) · [FrameCostProfileTests.cpp:255](../tests/FrameCostProfileTests.cpp#L255) · [TestCommon.ps1:79](../tests/TestCommon.ps1#L79)

## 優先度と着手順

### 候補9を「中」に上げた判断

問題なし

### 着手順

[提案書64・77〜85行](ProjectRefactoringProposal.md#L77) では、候補12・13が「低」の表にあり、着手順に位置づけがない。12は候補2の移設後、13は候補4の色読み取りを整理した後の任意作業と明記すると、既存の順序を維持できる。`5 → 9 → 8` は、共有 GPU 資源に終了処理を設けてから再利用バッファを増やせる順序。候補14は、候補1で消す項目を除き、失敗時の動作変更として独立させる。

## 実装計画としての判断

**第2版は、指摘を反映してから実装計画として使う。** 前回の主要な指摘は反映され、候補2の計算を変えない移設や、候補12・13の範囲の絞り方も妥当。着手前に、候補1の削除範囲、候補5・8・9の失敗時と再初期化時の契約、候補13の並行化の境界を明記する。候補14は部分初期化の安全な解放まで設計したうえで、独立して実装する。
