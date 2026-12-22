# プロジェクト全体のリファクタリング案のレビュー

対象は [ProjectRefactoringProposal.md](ProjectRefactoringProposal.md)。行番号は確認時点の作業ツリーに対応する。現在の `HEAD` は `081fd054`（NavMesh周りリファクタリング）で、親が `e18d60eb`。NavMesh の変更はすでにコミットに含まれ、確認開始時の未コミット差分は未追跡の提案書だけだった。確認はソースの読み取りに基づき、エンジンのテストは実行していない。

## 候補1〜11

### 1. 使われていないコードと空の処理の削除

**判定** 同意。

**理由** `HitCheckAABB` はソースとテストを検索しても宣言と定義だけ。中心に全寸法を加減しており、本来の半寸法を使う処理と異なる。ワールド変換は行わず、重なった場合は `Hit` を出力するだけ。`DebugDrawRay` は Debugger の `BeginFrame` から実際に呼ばれるが、実行内容は初期化フラグの確認だけで、線の登録も描画も行わない。呼び出しはデバッガが有効な描画経路に限る。現役の `Physics::DrawRay` は別の経路で `DebugDraw::AddLine` に登録している。宣言・定義・呼び出しと、`Physics.h` の古いコメントの削除に同意する。 [BoxCollider.h:59](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h#L59) · [BoxCollider.cpp:198](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L198) · [BoxCollider.cpp:230](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L230) · [Debugger.cpp:91](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L91) · [Debugger.cpp:141](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L141) · [Debugger.cpp:824](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L824) · [RenderPipeline.cpp:195](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L195) · [Physics.h:119](../DirectXFrameworkVer2/Source/System/Physics/Physics.h#L119) · [Physics.cpp:527](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L527)

### 2. 線分と三角形の距離計算の共通化

**判定** 修正が必要。

**理由** `CapsuleOverlapsCapsule` は分子を `e` で割った後に `t < 0` と `t > 1` を調べる。`MeshCollider` は分子に対して `<= 0` と `>= e` を調べ、等号でも `s` を計算し直す。両方とも退化判定と `a*e-b*b > ZeroEpsilon` の判定を持つため、境界で最近点と接触判定が変わり得る。書籍にある除算を遅らせる例が厳密不等号を使うという記述は正しい。書籍の一般ケースでは分母に `!= 0` を使っている。 [CollisionMath.cpp:301](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L301) · [MeshCollider.cpp:104](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L104) · [MeshCollider.cpp:131](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L131) · [MathUtility.h:21](../DirectXFrameworkVer2/Source/System/Physics/MathUtility.h#L21) · [Ericson『Real-Time Collision Detection』§5.1.9、pp. 150–151](https://www.r-5.org/files/books/computers/algo-list/realtime-3d/Christer_Ericson-Real-Time_Collision_Detection-EN.pdf)

線分を `(-1/64, 0, 0) → (1/64, 0, 0)` と `(0, 0, 0) → (0, 1/32, 0)` とすると、長さの二乗はともに `1/1024`、分母は `1/1048576 < 1e-6`、`t` の分子は `0`。カプセル側は `s=0` のままで距離の二乗が `1/4096`、メッシュ側は `s=1/2` に更新して距離が `0` になる。半径和を `1/128` とすると、メッシュ側の計算へ置き換えたカプセル判定は非接触から接触へ変わる。 [CollisionMath.cpp:313](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L313) · [CollisionMath.cpp:321](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L321) · [MeshCollider.cpp:137](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L137) · [MeshCollider.cpp:154](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L154)

**修正** まずメッシュ側の3関数を演算と比較条件ごと移し、外部から使う `SegmentTriangleDistanceSquared` だけを公開する。カプセル側を抽出するなら現行の境界条件を保持し、共通の計算に切り替える判断は別に行う。短い線分、退化、平行、端点、半径和ちょうどで、真偽だけでなく最近点・法線・距離も比較する。`CapsuleOverlapsCapsule` は半径和ちょうどを含み、非接触でも法線に使う差分と要求された距離を先に書く。`CapsuleCapsulePenetration` は半径和ちょうどを除く。 [MeshCollider.cpp:212](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L212) · [MeshCollider.cpp:223](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L223) · [MeshCollider.cpp:585](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L585) · [CollisionMath.cpp:113](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L113) · [CollisionMath.cpp:321](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L321) · [PenetrationMathTest.cpp:41](../tests/PenetrationMathTest.cpp#L41)

### 3. InputAction::Init の繰り返し

**判定** 修正が必要。

**理由** 実行される `Bind` は25件。26件目として検索に掛かる40行目はコメント内の移動バインド。UI クリックの1件は既存の `Binding` をコピーしてマップだけを変えている。型 `InputAction::Binding` は private のため、無名名前空間から直接名前を指定する `MakeBinding` はそのままでは書けない。順序の影響は実装で確認できる。`Bind` は末尾に追加し、`GetAxis` は絶対値が同じ場合に先の値を保持し、`GetVector2` は最初に適合するバインドを処理して返る。 [InputAction.cpp:35](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L35) · [InputAction.cpp:242](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L242) · [InputAction.h:8](../DirectXFrameworkVer2/Source/System/Input/InputAction.h#L8) · [InputAction.cpp:303](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L303) · [InputAction.cpp:374](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L374) · [InputAction.cpp:401](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L401)

**修正** `Init` 内のラムダか private 静的メンバで組み立てる。割り当て値、軸の並び、マップ、デバイス、登録順、既存の理由コメントを維持する。`Init` が行うシステムの設定と登録一覧の消去もそのままにする。 [InputAction.cpp:12](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L12) · [InputAction.cpp:53](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L53) · [InputAction.cpp:277](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L277)

### 4. マテリアルの色の読み取り

**判定** 修正が必要。

**理由** Ambient・Diffuse・Specular・Emissive の4キーは同じで、取得成功時は両経路とも RGBA を保持する。欠落時の Diffuse は両方 `(1,1,1,1)`、光沢は両方 `0`。欠落時の Ambient・Specular・Emissive は SkeletalMesh が `(0,0,0,1)`、AssimpParse が `(0,0,0,0)`。StaticMesh は読み取ったアルファもマテリアルに転記するので、欠落値を統一すると保持するデータが変わる。 [SkeletalMesh.cpp:184](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L184) · [AssimpParse.cpp:57](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L57) · [AssimpParse.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L80) · [StaticMesh.cpp:135](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L135)

テクスチャには検索先以外にも差がある。SkeletalMesh は拡散の0番だけを調べ、未指定ならロードせず、ロード成功時に有効化する。AssimpParse は未指定でもエラー画像を試し、複数の参照を巡回して最後に成功した画像を保持する。外部パスは有効な絶対パスを保持し、相対パスは親階層まで探す。失敗時の画像パス指定も異なり、StaticMesh の有効フラグはテクスチャ名で決まる。 [SkeletalMesh.cpp:204](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L204) · [AssimpParse.cpp:100](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L100) · [AssimpParse.cpp:127](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L127) · [AssimpParse.cpp:160](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L160) · [AssimpParse.cpp:209](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L209) · [StaticMesh.cpp:148](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L148)

**修正** 成功した場合だけ色を設定する読み取り処理を共有し、欠落時の RGBA と光沢の初期値は各経路で維持する。テクスチャの件数、探索、フォールバック、有効化の規則は今回の共通化から外す。色キーがある場合と欠落する場合を、描画結果に加えて取り込んだマテリアルデータでも確認する。 [SkeletalMesh.cpp:187](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L187) · [AssimpParse.cpp:232](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L232) · [Material.h:35](../DirectXFrameworkVer2/Source/System/Mesh/Model/Material.h#L35)

### 5. Renderer の D3D オブジェクトの ComPtr 化

**判定** 修正が必要。

**理由** 現行の `UninitDevice` はコンテキスト、デバイス、ラスタライザーの順に Renderer が持つ参照を解放する。「今と同じ順」と「デバイスを最後」は両立しない。また `InitDevice` の途中には複数の早期リターンがあり、静的メンバを `ComPtr` に置き換えただけでは、初期化失敗から戻るときにそこへ格納済みの参照は残る。`sBlendStateATC` は宣言と定義だけなので、移行対象に含める必要は薄い。 [Renderer.cpp:233](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L233) · [Renderer.cpp:326](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L326) · [Renderer.cpp:665](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L665) · [Renderer.cpp:688](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L688) · [Renderer.h:88](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L88) · [Renderer.cpp:160](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L160)

**修正** 静的な所有メンバを対象にし、公開ゲッターは現在と同じ生ポインタを返して、コンテキストのスレッド確認も保つ。内部の借用先には `.Get()` を渡し、D3D の出力先は新規取得と上書きで使い分ける。初期化途中に取得した参照の扱いを決め、所有権の移行だけをする段階では現行の明示的な解放順を保持する。順序や失敗からの復旧を変更するなら、その変更を明示して個別に確認する。 [Renderer.h:199](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L199) · [Renderer.h:207](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L207) · [Renderer.h:254](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L254) · [Renderer.cpp:185](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L185) · [Renderer.cpp:352](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L352)

### 6. NavigationSystem.cpp の分割

**判定** 修正が必要。

**理由** 2403行という数と主な関数の開始行は一致する。冒頭の無名名前空間には、生成工程のほかに保存形式、保存対象の判定、Query 生成などが置かれている。前半を一括で生成用へ移すと境界が曖昧になる。また、前回の NavMesh 提案の候補17・18は保存失敗時の仕様と読み込み検証の変更。ファイル分割と同時に行うと、既存アセットや失敗時の差の原因を追いにくい。 [NavigationSystem.cpp:25](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L25) · [NavigationSystem.cpp:95](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L95) · [NavigationSystem.cpp:115](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L115) · [NavigationSystem.cpp:1172](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1172) · [NavigationSystem.cpp:2125](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2125) · [NavMesh の候補17・18](NavMeshRefactoringProposal.md#L317)

**修正** 生成用と入出力用に分け、ファイル形式の構造体と保存タイル判定は入出力側に閉じる。内部ヘッダーを作る場合は実際に共有する宣言と型に絞る。`ReplaceNavMesh` は両経路の差し替え境界として残し、所有権移転、ログ、既存の保存形式と旧版読み込みを維持する。`.vcxproj` と `.filters` に追加し、ファイル移動だけの変更で検証した後に候補17・18を個別に扱う。 [NavigationSystem.cpp:1320](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1320) · [NavigationSystem.cpp:2264](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2264) · [NavigationSystem.cpp:2327](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2327) · [DirectXFrameworkVer2.vcxproj:253](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L253) · [DirectXFrameworkVer2.vcxproj.filters:466](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj.filters#L466)

### 7. ログ出力の集約

**判定** 修正が必要。

**理由** `Source` の `.cpp`・`.h` で文字列の出現を数えると、`std::cout` 51件、`std::cerr` 96件、`OutputDebugString` 7件は一致する。`NavigationSystem.cpp` の `std::cout` 21件には、デバッグ形状取得時に出す三角形数のログも含まれる。標準出力、標準エラー、デバッガ出力は別の出力先で、デバッガ出力にはワイド文字列もある。 [NavigationSystem.cpp:606](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L606) · [NavigationSystem.cpp:1269](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1269) · [NavigationSystem.cpp:1520](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1520) · [Shader.cpp:70](../DirectXFrameworkVer2/Source/System/Mesh/Shader.cpp#L70) · [TextRenderer.cpp:208](../DirectXFrameworkVer2/Source/System/Render/Text/TextRenderer.cpp#L208)

**修正** 出力箇所が集中する NavMesh などから始める。違う出力先や文字の扱いは、ログを移す段階で維持する。既存の改行や `std::endl` によるフラッシュ、重要度での非表示、出力先の変更を行う場合は、どの観測結果が変わるかを明記する。 [NavigationSystem.cpp:1269](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1269) · [NavMeshSurface.cpp:227](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L227)

### 8. デバッグ描画用 GPU バッファの再利用

**判定** 修正が必要。

**理由** バッファ作成は、表示対象の各ビューの描画パスでコーンごとに4個、角柱のバッチで2個。現行はコーンごとに半透明の面を描いてから不透明の線を描き、最後に角柱を描く。各コーンの面と線をそれぞれ一括描画すると、先のコーンの線に後の面が重なる場合の合成順が変わる。`LineRenderer` は固定2頂点の更新例で、`VertexBuffer::Update` に可変容量の管理はなく、`IndexBuffer` に更新用の入口はない。 [RenderPipeline.cpp:241](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L241) · [DebugDraw.cpp:289](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L289) · [DebugDraw.cpp:298](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L298) · [DebugDraw.cpp:379](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L379) · [LineRenderer.cpp:12](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.cpp#L12) · [LineRenderer.cpp:56](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.cpp#L56) · [VertexBuffer.h:62](../DirectXFrameworkVer2/Source/System/Mesh/VertexBuffer.h#L62) · [IndexBuffer.h:18](../DirectXFrameworkVer2/Source/System/Mesh/IndexBuffer.h#L18)

**修正** 先にバッファの再利用だけを行い、容量を超える場合の再確保とインデックスの更新方法を決める。ビュー別の表示条件、面・線・角柱の描画順、ブレンドと深度状態を維持する。描画呼び出しの一括化は別段階で、ビュー間と図形が重なる場合の表示を比較する。 [DebugDraw.cpp:130](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L130) · [DebugDraw.cpp:312](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L312) · [Renderer.cpp:981](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L981) · [Renderer.cpp:1249](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L1249)

### 9. 関数内 static の GPU リソースの寿命

**判定** 修正が必要。

**理由** 指定の2つの `Shader` は関数内 static。`Shader::ClearCache()` はキャッシュ側の参照を消すが、作成済みの `Shader` が持つ参照は残る。候補の例にある `LineRenderer` は `Init` を持つが、`Uninit` は存在しない。同クラスの静的シェーダーと GPU バッファも寿命の整理対象になる。カーテンは失敗しても1回だけ試し、デバッグ図形は成功するまで必要時に再試行するため、単純な共通化では失敗時の動きが変わる。 [CurtainRenderer.cpp:35](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp#L35) · [DebugDraw.cpp:167](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L167) · [Shader.cpp:37](../DirectXFrameworkVer2/Source/System/Mesh/Shader.cpp#L37) · [Shader.cpp:98](../DirectXFrameworkVer2/Source/System/Mesh/Shader.cpp#L98) · [LineRenderer.h:17](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.h#L17) · [LineRenderer.cpp:40](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.cpp#L40)

**修正** デバイス単位の共有を保ったまま、`UninitDevice` から明示的にリソースを解放し、生成済み・試行済みの状態もリセットする。各シェーダーの再試行方針を保つ。デバイス再生成を保証するなら、存続中のカーテンが同じモデルキーで再ロードを省略する経路など、シェーダー以外の資源も別途対象に含める。 [Renderer.cpp:665](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L665) · [CurtainRenderer.cpp:127](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp#L127)

### 10. コメントアウト済みコードの削除

**判定** 修正が必要。

**理由** 対象のブロックは実行されない。第三ウィンドウは `Application.cpp` の62〜71行で、提案の63〜70行では両端が残る。`Transform.h` は105行の再帰コードの直前に「孫以下も追加する」という説明があり、実装は直接の子だけを見る。`InputAction.cpp` の18〜40行にはジャンプと移動の両方が含まれる。XAudio2 の同じ対象外メモは323行にもある。 [Application.cpp:62](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L62) · [Transform.h:98](../DirectXFrameworkVer2/Source/Component/Common/Transform.h#L98) · [InputAction.cpp:18](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L18) · [InputAction.cpp:35](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L35) · [XAudio2Backend.cpp:323](../DirectXFrameworkVer2/Source/System/Sound/XAudio2Backend.cpp#L323)

**修正** コメントブロックとそのブロックにだけ対応する説明を削除し、直接の子だけを調べる既存の仕様を文書に残す。SoundVisualizer の対象は `OnSoundEmitted` 内の53〜56行で、現役の描画ガードは維持する。Debugger のコメントは候補1の関数削除に含め、入力側のコメントも候補3と候補10のどちらか一方で扱う。 [Transform.h:104](../DirectXFrameworkVer2/Source/Component/Common/Transform.h#L104) · [SoundVisualizer.cpp:28](../DirectXFrameworkVer2/Source/System/Sound/SoundVisualizer.cpp#L28) · [SoundVisualizer.cpp:51](../DirectXFrameworkVer2/Source/System/Sound/SoundVisualizer.cpp#L51) · [Debugger.cpp:831](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L831)

### 11. シーン内のコンポーネント列挙

**判定** 修正が必要。保留の判断は妥当。

**理由** `GetRawCurrentSceneGameObjects()` はポインタ一覧を毎回構築する。呼び出し元は9ファイルだが、`Scene.cpp` は定義側で、一覧から `ParentSelectCombo.h` が漏れている。実際の追加・削除を処理する `AddPendingObjToSceneObj` と `Destroy` は内部 vector の反復子を無効化し得る。物理の列挙は所有階層・レイヤーを絞り、同一オブジェクトの複数の Collider を扱い、visitor の結果で早期終了する。1オブジェクトから `GetComponent<T>` で最初の1個を取る共通処理に置き換えると、問い合わせの結果を維持できない。 [Scene.cpp:44](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L44) · [Scene.cpp:61](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L61) · [Scene.cpp:359](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L359) · [ParentSelectCombo.h:32](../DirectXFrameworkVer2/Source/Component/Common/ParentSelectCombo.h#L32) · [PhysicsQuery.cpp:24](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L24) · [PhysicsQuery.cpp:49](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L49) · [GameObject.h:174](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L174)

**修正** 呼び出し元の一覧を直し、PhysicsQuery は共有の `ForEachComponent` の直接適用先から外す。実測でポインタ一覧の生成が負荷と分かった場合は、物理のフィルター、全 Collider の列挙、打ち切り、走査中の変更条件を維持できる方法をその問い合わせに絞って検討する。 [PhysicsQuery.cpp:23](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L23) · [PhysicsQuery.cpp:59](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L59)

## 文書の事実の誤り

- [提案書6行](ProjectRefactoringProposal.md#L6) の基準説明を `081fd054` を含む現在の作業ツリーに合わせる。`Source` の `.cpp` 173本、`.h` 214本、空行込み57,494行と、`NavigationSystem.cpp` 2403行は一致した。 [NavigationSystem.cpp:2403](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2403)
- [提案書69〜70行](ProjectRefactoringProposal.md#L69) の `DebugDrawRay` の呼び出しはデバッガ有効時。`m_debugRays` はコメント内でも `static` 宣言なので、命名規約を説明する場合の接頭辞は `s`。 [Debugger.cpp:91](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L91) · [Physics.h:119](../DirectXFrameworkVer2/Source/System/Physics/Physics.h#L119)
- [提案書87・93行](ProjectRefactoringProposal.md#L87) が参照する `t` の計算行は315行、比較は316・317行。`CapsuleCapsulePenetration` は113行が定義で124行が内部の呼び出し。[提案書105〜106行](ProjectRefactoringProposal.md#L105) の入力登録は25件で、35〜40行のコメントは移動の割り当て。 [CollisionMath.cpp:113](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L113) · [CollisionMath.cpp:315](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L315) · [InputAction.cpp:35](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L35)
- [提案書118〜119行](ProjectRefactoringProposal.md#L118) の参照範囲は、SkeletalMesh は初期値の187行からテクスチャ処理末尾の233行まで、AssimpParse は色の57〜87行、光沢の90〜96行、テクスチャ取得の100〜230行。 [SkeletalMesh.cpp:187](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L187) · [SkeletalMesh.cpp:228](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L228) · [AssimpParse.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L80) · [AssimpParse.cpp:217](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L217)
- [提案書133〜135行](ProjectRefactoringProposal.md#L133) の `ComPtr<` 92件は `Source` の `.cpp`・`.h` の集計と一致する。`SAFE_RELEASE` の27件にはマクロ定義1件と呼び出し26件が含まれ、Renderer.cpp の呼び出しは24件。現行の解放順と `LineRenderer::Uninit` の記載は候補5・9のとおり訂正する。 [Renderer.h:22](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L22) · [Renderer.cpp:688](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L688) · [DebugDraw.cpp:319](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp#L319) · [LineRenderer.h:24](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.h#L24)
- [提案書223〜227行](ProjectRefactoringProposal.md#L223) の3つのアサーション文言は現行テストにある。現行・旧基準の両方でその箇所が失敗するかは、今回のソースレビューでは未確認。既知失敗として比較に使うなら、それぞれの基準の実行結果を併記する。 [NavMeshObstacleTests.cpp:193](../tests/NavMeshObstacleTests.cpp#L193) · [BottleThrowTests.cpp:744](../tests/BottleThrowTests.cpp#L744) · [DebugSceneTests.cpp:71](../tests/DebugSceneTests.cpp#L71)

## 見落としている候補

- **MeshCollider の押し出し深さの単位。** `SegmentTriangleDistanceSquared` の二乗距離を `nearestDistance` に保存し、押し出し深さではこれを距離として半径から引いている。等倍で中心線距離 `0.5`、半径 `1` なら現行の式は深さ `0.75`、距離を引くと `0.5`。物理のめり込み解消に渡る値なので、候補2の移設とは分けて、等倍・拡縮時の変換と深さを確かめる。 [MeshCollider.cpp:585](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L585) · [MeshCollider.cpp:604](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L604) · [Physics.cpp:265](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L265)
- **レイ・線分と AABB の区間計算。** BoxCollider、MeshCollider、CollisionMath に各軸のスラブ区間を狭める計算がある。除算と逆数の乗算、区間上限、通過点の出力が異なるため、演算や出力条件を保持できる処理だけを抽出する候補にできる。 [BoxCollider.cpp:142](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L142) · [MeshCollider.cpp:846](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L846) · [CollisionMath.cpp:208](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L208)
- **AssimpParse の解析結果の所有者。** 解析結果を static に蓄積し、`StaticMesh::Load` は解析から結果のコピーまでを mutex で直列化している。結果を呼び出しごとに返す構造にすれば、共有状態とロック範囲を見直せる。GPU 資源の生成側に必要なスレッド条件は別に維持する。 [AssimpParse.cpp:17](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L17) · [AssimpParse.cpp:253](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L253) · [StaticMesh.cpp:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L10) · [StaticMesh.cpp:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp#L41)
- **描画初期化の失敗時の扱い。** `Application::InitApp` は `InitDevice` の `HRESULT` を受け取っても検査せず、ウィンドウ作成に進む。SwapChain 前の DXGI インターフェース取得も戻り値を検査せず、取得先を次の呼び出しで使う。処理を中止する箇所と部分初期化の後始末を、候補5の所有型の変更とは別に定義する。 [Application.cpp:33](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L33) · [Application.cpp:44](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L44) · [Renderer.cpp:391](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L391)
- **小さな未使用箇所。** `Physics.h` の `s_DebugLines` コメントは候補1と一緒に整理できる。`InputAction::Binding::bindingType` はフィールドの宣言だけで、登録と取得は `bindingValue` を使う。`sBlendStateATC` は宣言・定義だけで、`sRasterizerWireframe` も生成・解放しかされず、生成時の戻り値を保存していない。未使用状態を整理するなら、所有型の移行から分けて確認できる。 [Physics.h:113](../DirectXFrameworkVer2/Source/System/Physics/Physics.h#L113) · [InputAction.h:14](../DirectXFrameworkVer2/Source/System/Input/InputAction.h#L14) · [InputAction.cpp:379](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L379) · [Renderer.cpp:160](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L160) · [Renderer.cpp:239](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L239) · [Renderer.cpp:695](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L695)

## 着手の順番

1. **候補1・10。** 確認できた未使用処理とコメントを先に整理する。重複する削除箇所は一度だけ扱う。
2. **候補2。** 判定に直結するので優先度は高い。先に現在の両計算を境界条件で確認し、計算を変えない移設を単独で行う。計算の一本化と押し出し深さの修正には、それぞれ別の検証を用意する。
3. **候補3・4。** 登録順とマテリアルの欠落値を維持する小さな変更として、別々に進める。
4. **候補6。** ファイル分割を単独で行う。保存の失敗時仕様と読み込み検証は分割を確認した後に扱う。
5. **候補5・9。** Renderer の所有権と終了処理を整理してから、共有するデバッグ資源の寿命を合わせる。起動失敗時の中止と復旧は独立した変更にする。
6. **候補8・7。** 8はデバッグ表示の実測で作成負荷を確認できた場合に、バッファの再利用から始める。7は出力先の契約を定めてから範囲を限定して行う。候補11は保留を維持する。
