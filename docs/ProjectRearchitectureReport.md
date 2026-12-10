# DirectXFrameworkVer2 リアーキテクチャ調査報告書

対象は現行の `dev`、コミット `8477e030` の実装です。ゲーム、エディター、描画の観測可能な挙動と制作データの意味を移植の基準にします。新しい実装のクラス構成は、この基準と必要な所有権から決めます。

**結論**。コンポーネント指向とゲームの動作・見た目を維持し、新しいゲーム実行基盤をプレイヤーとエディターから共有します。制作データの正本、実行世界の所有権、描画・音声への出力境界を定義し、現行の機能と制作データの意味を実シーンで検証しながら移植します。受け入れ条件と着手順は[リライトとリアーキテクチャリング実施案](ProjectRearchitecturePlan.md)にまとめています。

本文の **確認事実** はソースにある処理・型・順序です。**影響評価** はその構造から導いた条件付きの結果を含み、再現結果は「実行記録」として区別します。**設計案** は移植で採る構成の提案です。調査範囲は自作コードの全領域、シーン・Prefab、実行設定、シェーダーの呼び出し関係、ビルドと既存テストです。外部ライブラリは利用境界を対象とします。型ごとの実装単位と依存は[クラスと依存関係の索引](ProjectArchitectureClassInventory.md)に記載します。

## 1. 現行アーキテクチャと依存関係

Visual Studio のアプリプロジェクト1件が、自作 C++ の実装181ファイルに加え、外部ライブラリをリンクまたはソースから組み込みます。基盤は Win32、Direct3D 11、Direct2D・DirectWrite、XAudio2 です。モデルは Assimp、ナビゲーションは Recast・Detour、編集画面は ImGui・ImGuizmo を使います。シーンと Prefab は JSON、描画は HLSL とビルド済み CSO を利用します。`_DEBUG` で SceneView とエディターを用意し、同じアプリの Release は GameView からゲームを開始します。 [ソリューション](../DirectXFrameworkVer2.sln#L6) · [ビルド、シェーダー、リンク設定](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L73) · [Application::InitApp](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L28) · [Game::Game](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L16)

図の矢印は、呼び出し元や型の利用元から利用先を指します。双方向は両側にソース上の依存がある組です。図は寿命・編集・描画に影響する主要経路を抜き出しています。

```mermaid
flowchart LR
    App["Application / Game"]
    Scene["SceneManager / Scene / SceneBuilder"]
    Object["GameObject / Component"]
    Editor["Debugger / Inspector / Prefab"]
    Gameplay["プレイヤー / 敵 / UI / 仕掛け"]
    Render["RenderPipeline / Renderer"]
    Service["物理 / NavMesh / 入力 / 音声"]
    Asset["AssetRegistry / ResourceManager"]
    App --> Scene
    App --> Render
    App --> Service
    Scene --> Object
    Object --> Scene
    Scene --> Editor
    Editor --> Scene
    Scene --> Service
    Service --> Scene
    Object --> Editor
    Object --> Render
    Render --> Scene
    Render --> Editor
    Render --> Gameplay
    Gameplay --> Render
    Gameplay --> Service
    Gameplay --> Object
    Gameplay --> Asset
    Render --> Asset
    Asset --> Render
```

**循環依存の確認**。`Source` の404ファイルの直接 `#include` を、`System` と `Component` は直下のサブフォルダー、その他はトップフォルダーで分類しました。32グループのうち29グループが互いに到達可能な一つの循環を形成します。解決できた直接インクルードの循環は、ファイル単位・ヘッダー単位ではともに0件です。問題は、別々の翻訳単位が相手の機能を使うことで生まれる、領域間の循環です。`SceneManager::GetInstance()` の直接表記は38ファイルで78箇所です。集計条件と各グループの依存先は[依存関係の索引](ProjectArchitectureClassInventory.md)を参照してください。

| 循環・逆方向の依存 | 確認事実 | 影響評価 |
|---|---|---|
| シーン ↔ エディター | `Scene::Destroy` は `Debugger::ClearSelectionIfMatches` を呼び、`Debugger::BeginFrame` は現在のシーンを列挙・保存する。 [Scene::Destroy](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L62) · [Debugger::BeginFrame](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L90) | シーンの解放順変更が選択ポインターの有効性に波及する。エディター無しの実行でも依存が結合される。 |
| シーン ↔ 音声・ナビゲーション | `SceneManager::ExitPlayMode` は音声を停止・消去し、`ResetCurrentScene` は NavMesh を消去する。`SoundEventSystem::Update` は `SceneManager` からプレイヤーを探し、`NavMeshSurface::CollectBuildSource` も現在のシーンを列挙する。 [SceneManager](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L40) · [SoundEventSystem::Update](../DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp#L118) · [NavMeshSurface::CollectBuildSource](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L299) | 同一プロセスで編集用シーン、実行世界、ロード中の候補を持つと、照会先やクリア対象を個別に指定しにくい。 |
| 描画 ↔ ゲーム固有処理 | `RenderPipeline::ApplyEnemyViewOverride` が `EnemyVision` を検索し、`ExecuteScenePass` は `WindowGlassRenderer::DrawAll` を呼ぶ。`EnemyVision::DrawDebug` や `WindowGlassRenderer` は描画基盤を参照する。 [RenderPipeline](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L151) · [EnemyVision::DrawDebug](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L269) · [WindowGlassRenderer](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.cpp#L38) | ゲーム固有の機能追加が描画基盤の変更になり、描画経路の差し替えが敵の視点やガラスにも波及する。 |
| 基盤 → Inspector・物理デバッグ | `Component` は `PropertyRegistry` を所有し、そのヘッダーが ImGui を取り込む。`KinematicMover::DrawMoveDebug` は `Debugger` のフラグを参照する。 [Component](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L22) · [PropertyRegistry](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L1) · [KinematicMover::DrawMoveDebug](../DirectXFrameworkVer2/Source/System/Physics/KinematicMover.cpp#L231) | シーンデータや当たり判定の小さいテストにも編集画面への依存が広がる。物理のデバッグ出力と、編集 UI の有効化は別の状態として扱える。 |

登録処理を集約した `ComponentFactory::RegisterComponents` 自体は組み立ての境界として有用です。現行版でも起動時に明示的に登録し、保存とエディターの追加操作が登録表を共有します。再設計では登録の場所をアプリ側に置き、保存上の型識別子と実装クラス名を独立させます。 [Application::InitApp](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L28) · [ComponentFactory::RegisterComponents](../DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp#L83) · [ComponentSerializationTests](../tests/ComponentSerializationTests.cpp#L33)

## 2. 初期化・更新・終了順序

| フェーズ | 確認した順序 | 影響評価と維持条件 |
|---|---|---|
| アプリ起動 | `Application::InitApp` が型登録、共有デバイス、GameView、Debug の SceneView と ImGui の順に処理する。デバイスの `HRESULT` と `MakeWindow` の戻り値を成否判定に使わず、最後に `true` を返す。 [Application::InitApp](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L28) | 初期化の失敗が上位に伝わらない。刷新では、失敗した段階を特定でき、作成済みの資源が逆順で解放されるようにする。 |
| ゲーム開始 | `Game::Game` がアセット一覧・音声定義・ウィンドウ参照を用意し、初回シーンを即時適用してから `DebugInput::Create` と `InputSystem::Init` を呼ぶ。Debug は AlphaScene を Edit で開き、Release はタイトルを実行する。音声バックエンドは `SoundManager` の初回生成時に初期化される。 [Game::Game](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L16) · [SoundManager](../DirectXFrameworkVer2/Source/System/Sound/SoundManager.cpp#L6) | 初回のシーン初期化に入力の読み出しを追加すると、入力が未設定の経路に入る可能性がある。起動モードの違いは維持条件。 |
| 毎フレーム | `Application::MainLoop` が `Update → Draw → EndFrame` を呼ぶ。更新はフォーカスと入力を反映し、経過時間を最大0.1秒に制限する。Edit・Play・Pause で更新を分け、Play のシーン更新後に音声イベントのフレーム処理を呼ぶ。`EndFrame` でモードとシーンの要求を適用する。 [Application::MainLoop](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L108) · [Game::Update と EndFrame](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L100) | 現行のフレーム上限判定と実際に渡す時間は別の処理。固定ステップへ移す場合は、旧版の実測時間を比較用に記録し、移動・入力間隔・アニメーションイベントの結果を描画頻度別に照合する。 |
| 描画 | フレーム共有のライト・影を先に生成し、各ウィンドウで不透明、ガラス、半透明、ポスト処理、ワールド UI、デバッグ、画面 UI、Present の順で進める。対象ビューでは不透明の前に `Debugger::BeginFrame` を呼ぶ。 [RenderPipeline::Render](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L24) · [ExecuteWindowPipeline](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L106) · [ExecuteScenePass](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L185) | ガラスは描画済みの背景を読む。ワールド UI はポスト処理後なので色が保たれる。ギズモによる変換が影と本体の間に適用される条件では、描画対象の状態が同じフレーム内で食い違い得る。 |
| 終了 | `Game` のデストラクターがカーソル・デバッグ入力・入力を解放する。その後 `Application::UninitApp` がシーン・ロード、ImGui、アセットキャッシュ、各ウィンドウ、共有 GPU デバイスを順に解放する。`SoundManager` のバックエンド終了はデストラクターにある。 [Game::~Game](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L163) · [Application::UninitApp](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L165) · [SceneManager::Uninit](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L27) · [SoundManager::~SoundManager](../DirectXFrameworkVer2/Source/System/Sound/SoundManager.cpp#L11) | 終了処理は借用参照を扱うクラスの順序に依存する。シーンの終了コールバックが必要とするサービスの寿命を、起動構成で明示する必要がある。 |

## 3. オブジェクトとコンポーネントのライフサイクル

| 時点 | 確認事実 | 問題が生じる条件・影響範囲 |
|---|---|---|
| 生成と配置 | `Scene::Instantiate` は `unique_ptr<GameObject>` を保留リストに入れる。`Attach`、`StartEditor`、`StartRuntime`、`UpdateEditorPaused`、`SerializeScene` から配置される。`GameObject::Instantiate` はグローバルな現在シーンを選ぶ。 [Scene::Instantiate](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L39) · [GameObject::Instantiate](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L28) | 追加要求の可視化時点が呼び出し経路で異なる。別世界への生成を、呼び出し元の所属だけから決められない。 |
| 型の生成と開始 | `GameObject::AddComponent` は `updateOrder` 順に挿入し、同じ順序値では追加順を維持する。開始済みオブジェクトへの追加は `StartAddedComponent` から即時開始する。JSON 経由では Factory の生成後に `LoadComponent` と `SetEnabled` を呼ぶ。 [GameObject::AddComponent](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L105) · [StartAddedComponent](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L15) · [LoadGameObject](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L613) | 開始済みの対象に Factory 経由で構成を追加する場合、開始処理が保存値を読む前に発火できる。通常の新規シーンロードでは、オブジェクトを開始してから JSON を読む順にはなっていない。 |
| 参照解決と有効状態 | `Scene::StartRuntime` は未開始の親子関係を先に解決し、その後に全オブジェクトを開始する。`GameObject::StartRuntime` と `StartEditor` はオブジェクト単位で一度だけ開始し、非アクティブなオブジェクトは親だけを解決して開始を保留する。コンポーネントの有効フラグは更新時に判定され、既存コンポーネントへの開始呼び出し自体は有効フラグで絞らない。 [Scene::StartRuntime](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L135) · [GameObject::StartRuntime](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L144) · [GameObject::UpdateRuntime](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L233) | 親の開始で子やカメラを検索する機能と、無効状態でも初期化に依存する機能がある。開始と有効化を同義にすると移植で挙動が変わる。 |
| 更新と追加・削除 | `UpdateRuntime` は各オブジェクトの時間倍率に応じて刻みを分割し、倍率0でも1回呼ぶ。開始ループは生ポインターのコピーを作り、更新ループはコンポーネントの `vector` を直接走査する。`RemoveComponent` はその場で `erase` する。 [GameObject::SnapshotComponents](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L167) · [UpdateRuntime](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L233) · [RemoveComponent](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) | コールバック中に同じ一覧を追加・削除できる経路を増やすと、走査の無効化または破棄済み要素の走査が起き得る。通常プレイでの再現は未確認。新設計で構造変更の反映点を設ける理由になる。 |
| 破棄 | `GameObject::Destroy` は子孫を再帰的に破棄予定にし、親子の参照を外す。実体は `Scene::Destroy` が選択解除後に削除する。個別コンポーネント削除は即時で、`Transform` と `RectTransform` は削除できない。 [GameObject::Destroy](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L392) · [Scene::Destroy](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L62) · [RemoveComponent](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) | 「対象を照会できなくなる時点」と「C++ オブジェクトの寿命が終わる時点」を区別する必要がある。Inspector、カメラ、衝突、購読の借用参照に影響する。 |

## 4. 編集・実行・非同期ロードのデータ管理

```mermaid
sequenceDiagram
    participant E as 編集操作
    participant M as SceneManager
    participant S as 現在のScene
    participant B as SceneBuilder
    E->>M: Play / Pause / Resume / Stop を要求
    Note over M,S: 描画終了後に要求を適用
    M->>S: Playで編集中の状態をJSONへ記録
    M->>S: 同じSceneをStartRuntime
    opt ロード画面付きの遷移
        M->>M: ロード画面を配置して開始
        M->>B: 次のSceneを渡して生成
        B-->>M: 完成後にSceneを移動
        Note over M,B: Pause中は完成しても切り替えを待つ
        M->>S: 新しいSceneをAttachし開始
    end
    Note over M,S: Pauseは実行Sceneを保持し編集更新を呼ぶ
    M->>B: Stopで中断要求、join
    M->>S: 実行Sceneを破棄
    M->>S: Play前のJSONから編集Sceneを再作成
```

- **Edit・Play・Stop の確認事実。** `EnterPlayMode` は編集済みシーンを JSON にして、その同じインスタンスを開始する。`ExitPlayMode` は Play 開始時のシーン型を生成し、ロードの中止、シェーダーキャッシュの消去、選択解除、旧シーンと音声の終了を経て JSON から編集状態を再構成する。Stop は Pause/Resume とシーン変更より優先される。**影響評価。** 編集状態の保持範囲がシーンのシリアライザーに依存し、実行側の変更を隔離する単位がシーンの再構築になる。選択解除や HLSL の再読込は、従来操作として確認して引き継ぐ。 [ApplyPendingChanges](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L133) · [EnterPlayMode と ExitPlayMode](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L211)
- **Pause の確認事実。** `UpdateEditorPaused` は保留を配置して未開始のオブジェクトを開始し、`UpdateEditor` を呼び、破棄を適用する。実行側の更新を止め、ゲーム入力は無効、編集入力は受け付ける。既存テストは Pause 中の追加が開始され、実行更新は進まず、Resume で再開始しないことを確認する。通常 Runtime と違い、`UpdateEditorPaused` は全未開始オブジェクトの親解決を前段に集めていない。**影響評価。** Pause 中の生成で、親の開始が子の参照解決に依存する場合は通常開始と順序が異なる。親子の実データと、Pause 中の変更が Stop で消えることを移植テストに入れる。 [Scene::UpdateEditorPaused](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L200) · [EditorStateTests](../tests/EditorStateTests.cpp#L99)
- **シーン切り替えの確認事実。** `SceneManager::BeginSceneLoad` は目的シーンを作って `SceneBuilder` へ渡し、ロード画面を起動する。ワーカーは JSON の読み込み、ゲームオブジェクトとコンポーネントの生成まで行う。中断確認はオブジェクト単位。`TakeBuiltScene` は join 後に所有権を移すか例外を再送出する。ライトと聴覚はワーカーフラグで共有一覧への登録を延期する。**影響評価。** 新規コンポーネントのコンストラクターやロード処理にグローバル登録を追加すると、このスレッド境界を個別に守る必要がある。 [BeginSceneLoad と ActivateBuiltScene](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L284) · [SceneBuilder::Cancel と TakeBuiltScene](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L47) · [SceneBuilder::Build](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L125) · [LightComponent](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp#L37) · [EnemyHearing](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.cpp#L10)
- **ガラスの確認事実。** `WindowGlassRenderer` のコンストラクターは静的な `sInstances` へ追加し、描画側は `DrawAll` で同じ一覧を所属シーンの条件なしに走査する。AlphaScene の JSON に該当型があり、ワーカーでの生成経路に入る。**影響評価。** 生成と描画の区間が重なれば、同期のない `vector` の読み書きが同時に起こり得る。編集・実行・読み込み候補が共存する場合の混入も、一覧に所属世界を持たないことから生じ得る。発生頻度やクラッシュは未計測。 [WindowGlassRenderer](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.cpp#L19) · [RenderPipeline::ExecuteScenePass](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L207) · [AlphaScene のガラス定義](../DirectXFrameworkVer2/Json/AlphaScene.json#L7399)

## 5. メモリとデータの所有権

| 対象 | 確認した所有・参照 | 影響評価と移植上の扱い |
|---|---|---|
| シーンとオブジェクト | `SceneManager`・`SceneBuilder` がそれぞれ排他的に `Scene` を所有し、`Scene` が保留・配置済みのオブジェクトを、`GameObject` がコンポーネントを `unique_ptr` で所有する。 [SceneManager](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.h#L29) · [SceneBuilder](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.h#L70) · [Scene](../DirectXFrameworkVer2/Source/Scene/Base/Scene.h#L15) · [GameObject](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L86) | 排他的な所有は明確。課題は参照の生存期間と、世界をまたぐ検索経路。新実装でも単一の所有者を置く。 |
| オブジェクト間参照 | `Transform/RectTransform` は親子を生ポインターで持ち親 UUID も保存する。`Component` の所有者と変換参照、`WindowManager` のカメラ、`Debugger` の選択は非所有参照。`GameObjectReference::Get` は UUID を現在シーンで解決する。 [Transform](../DirectXFrameworkVer2/Source/Component/Common/Transform.h#L25) · [RectTransform](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.h#L38) · [Component](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L24) · [WindowManager](../DirectXFrameworkVer2/Source/System/Window/WindowManager.h#L38) · [GameObjectReference::Get](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21) · [Debugger](../DirectXFrameworkVer2/Source/System/Debug/Debugger.h#L82) | 場所によって「現在のシーン」が変わると、同じ UUID を別世界の対象として解決し得る。短時間の借用は継続し、保存・フレームをまたぐ参照は世界と識別子を明示する。 |
| アセット・キャッシュ | `ResourceManager` は `shared_ptr` でテクスチャ・静的メッシュ・スケルタルメッシュ・クリップを共有する。ロックはキャッシュの検索・登録を守り、インポートはロック外。`AnimationClip` の `events` は変更可能なイベント表を指し、`AnimationEventEditor` は編集時に同じ表を変更する。パーティクルの設定も可変な `shared_ptr` を返す。 [ResourceManager](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L26) · [AnimationClip](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L36) · [AnimationEventEditor](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L88) · [ParticleEffectLibrary](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.cpp#L13) | キャッシュの同期と共有アセットの内容の同期は別。インスタンス間の編集の波及とワーカーへの公開時期を定義する。ロード競合時にはロック外で同一アセットを重ねて生成し得るため、頻度は計測して扱う。 |
| GPU・出力先 | `Renderer` はデバイスと即時コンテキスト、ステート・影などを静的に持ち、ウィンドウごとに描画面とポスト処理を持つ。`GetDeviceContext` はスレッドを検査する。メッシュコンポーネントは共有 CPU アセットからインスタンスごとの GPU バッファを準備する。 [Renderer](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L52) · [GetDeviceContext](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L199) · [MeshRenderer::SetModel](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L209) · [SkeletalMeshRenderer::SetModel](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) | デバイス、ウィンドウ、モデル、動的頂点の寿命が異なる。デバイスが所有する共有リソースと、各描画先や個体が所有するリソースを明文化する。 |
| 音声・ナビ・画面効果 | `SoundEventSystem` は発生元・聴覚購読者の非所有ポインターを扱う。NavMesh 本体・照会・障害物状態は `NavigationSystem` にある。画面のダメージ・ぼかしは `ScreenEffectState` の静的状態にある。 [SoundEventSystem](../DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp#L66) · [NavigationSystem::Clear](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L938) · [ScreenEffectState](../DirectXFrameworkVer2/Source/System/Render/PostProcess/ScreenEffectState.h#L30) | Stop や画面切り替え時の明示的な掃除に頼る。イベントと通行状態は実行世界、ダメージやぼかしの結果は対応するビューへ持たせる。 |

## 6. シリアライズとデシリアライズ

| データ | 確認事実 | 問題と移行条件 |
|---|---|---|
| シーン | `Scene::SerializeScene` は保留の配置と破棄を適用してから `Objects` を作る。`GameObject::SaveGameObject` は `Name/Active/Layer/Tag/Uuid/Space/Components` と各コンポーネントの `Type/Enable` を保存する。`SaveSceneObj` は対象ファイルへ直接書く。 [Scene::SaveSceneObj と SerializeScene](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L371) · [SaveGameObject](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L583) | 保存が構造変更を進める。直接書き込みでは、中断時の復元に備えた置換単位がない。刷新案では編集操作の確定と読み取り専用の保存を分け、データ検証後に出力を置換する。 |
| シーン読み込みとプロパティ | `Scene::LoadGameObjectFromJson` が空間を決め、`GameObject::LoadGameObject` が Factory で生成して設定を読む。`Space` がない旧データはレイヤーから UI を補い、`Enable` がない場合は生成時の既定値を採る。未登録型の戻り値が空なら追加しない。`PropertyRegistry` に Inspector、保存、読み込みのコールバックがある。 [LoadGameObjectFromJson](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L436) · [LoadGameObject](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L613) · [PropertyRegistry](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L168) | 旧既定値を含めた意味を変換に持たせる。未知の型・キーや参照の問題は、対象ファイル、オブジェクト、プロパティが分かる診断にする。 |
| Prefab | `PrefabUtility` は階層と Local ID を扱い、`ReplaceStringsInJson` で一致する文字列を置換する。`ClearExternalReferences` はシーンに存在する階層外参照を消す。`UpdateInstanceFromJson` は移植可能な UUID、ルートの状態や外部親に配慮しながら階層を再構成する。 [ClearExternalReferences](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L108) · [ReplaceStringsInJson](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L182) · [UpdateInstanceFromJson](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L497) · [PrefabTests](../tests/PrefabTests.cpp#L464) | UUID と偶然一致した通常の文字列まで影響する余地がある。参照フィールドに型を持たせる。インスタンスの更新、維持されるルート状態、外部親、解除・削除の意味をテストで引き継ぐ。 |
| シーン外のデータ | 音声定義、ライト・ポスト処理、パーティクル、ロードヒント、アニメーションの `.events.json` はシーンとは別のデータ。NavMesh はタイルと障害物データをバイナリ保存し、現行ローダーにはバージョン判定がある。 [SoundDataBase](../DirectXFrameworkVer2/Source/System/Sound/SoundDataBase.cpp#L157) · [PostProcess](../DirectXFrameworkVer2/Source/System/Render/PostProcess/PostProcess.cpp#L77) · [ParticleEffectLibrary](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.cpp#L151) · [AnimationEventTable](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L29) · [NavigationSystem::LoadNavMesh](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2255) | シーンの Play 前スナップショットの寿命と、制作ツールで保存する共有アセットの寿命が異なる。移行時は別々に比較し、焼き直し可能なデータは元設定も保持する。 |


## 7. 責務が集中しているクラス

責務の集中は、ファイルの行数よりも、一つの変更に必要な判断と所有者の数で評価します。

| クラスと該当関数 | 確認事実・依存 | 影響範囲と責務の置き場所 |
|---|---|---|
| `SceneManager::ApplyPendingChanges / ExitPlayMode / BeginSceneLoad` | モードと遷移の優先順位、シーン・ローダーの所有、音声、入力、選択、NavMesh、シェーダーの後処理をまとめて扱う。 [SceneManager](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L133) | Play、Pause、Stop、ロード中の切り替え、終了が同じ状態に依存する。実行セッションは遷移を決め、世界とそのサービスは自身の寿命を管理する。 |
| `Scene::StartRuntime / DrawShadow / SerializeScene / BindCameraWindow` と `GameObject::AddComponent / UpdateRuntime / SaveGameObject` | 世界の構造、コンポーネント更新、描画への振り分け、保存、ウィンドウとカメラ設定を兼ねる。 [Scene](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L135) · [GameObject](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L105) | 保存・表示・更新の境界が相互に影響する。世界の実体、保存する文書、ウィンドウごとのビューを別の所有単位にする。 |
| `Component::DebugComponent / SaveComponent / LoadComponent` と `PropertyRegistry::DrawDebug / Save / Load` | 基底型が実行・編集・描画の仮想関数と ImGui・JSON に通じるプロパティを持つ。 [Component](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L131) · [PropertyRegistry](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L168) | プロパティの定義の共有は有用。値・参照・既定値の記述を共有し、描画する Inspector とシリアライザーを各利用側に置く。 |
| `Renderer::InitDevice / InitWindow / BeginScenePass / ResizeWindow`、`RenderPipeline::ExecuteScenePass` | デバイス、共有ステート、出力面、定数バッファ、HLSL、ポスト処理、ゲーム特有の描画、ImGui 呼び出しが同じ経路にある。 [Renderer](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L175) · [RenderPipeline](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L185) | リサイズ・パス追加・エディター操作が相互に影響し得る。デバイスと描画先に資源を所属させ、パスは入力と出力を明示した関数にする。 |
| `SkeletalMeshRenderer::UpdateRuntime / UpdateSkin / DrawShadow / TryGetNodeWorldMatrix` と `SkeletalMesh::Load / LoadAnimation / BuildBoneMatrices` | モデルとクリップの読み込み、再生、イベント・音、IK・視線、CPU スキニング、編集、描画が結合する。骨姿勢は描画または影で更新され、問い合わせは以前の姿勢を読む。 [SkeletalMeshRenderer](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [骨の照会](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMesh](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L147) | 描画の有無や順序で骨の取得結果が変わる。姿勢の計算とスキニングの更新を別工程に置き、骨の消費側にどの更新時点の値を渡すか決める。現行の命中時刻は `StateAttack` の経過秒と `HitTiming` にも依存するため、再生イベントへの変更は別の仕様変更として扱う。 [StateAttack::UpdateState](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L34) |
| `NavigationSystem::Build / FindPath / SetObstacleBlocked / LoadNavMesh`、`NavMeshSurface::Build` | ベイクの幾何収集、Recast、Detour データの差し替え、ゲーム中の通行状態、可視化、ファイル処理が近接する。 [NavigationSystem](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1172) · [NavMeshSurface](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L157) | 編集中のベイクと実行中の照会は寿命が異なる。ベイク結果を確定したデータとして渡し、通行の変更とクエリーを世界ごとに持つ。 |
| `Debugger::BeginFrame / ShowInspector / DrawTransformGizmo` | ImGui の寿命、ショートカット、シーン一覧、選択、変更操作、保存、パフォーマンス計測を扱う。 [Debugger](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L90) · [ShowInspector](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L501) | UI 描画の実行時点に編集の副作用が結び付く。UI は選択と編集要求を持ち、世界の編集は合意したフレーム境界で反映する。 |
| `PlayerMover::UpdateRuntime / UpdateSquat / UpdateLean`、`PlayerDetector::OnInteract`、`WakeUpCutscene::Begin / ReturnControl`、`GameClearManager::BeginClear` | 移動・接触・足音、対象選択と長押し、起床・終了演出が、それぞれ入力・身体・カメラ・HUD の状態を書き換える。 [PlayerMover](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp#L80) · [PlayerDetector](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.cpp#L106) · [WakeUpCutscene](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.cpp#L295) · [GameClearManager](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L196) | 死亡、クリア、演出終了、長押し中断が重なったときの優先順位を追いにくい。プレイ進行が入力権限を決め、移動とインタラクションはその入力を処理し、表現側は結果を表示する。 |
| `EnemyAIController::UpdateRuntime / UpdatePerception / UpdateSuspicion` と `EnemyStateMachine::TryInterrupt` | 知覚、疑念、状態遷移を順に処理し、`EnemyAIContext` が移動・視聴覚・攻撃・巡回などの具象型の参照をまとめる。 [EnemyAIController](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp#L158) · [EnemyAIContext](../DirectXFrameworkVer2/Source/AI/EnemyAIContext.h#L18) · [EnemyStateMachine](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L62) | AI の状態遷移だけを調べる場合も多数の実行オブジェクトを準備しがちになる。知覚結果とAIの行動指示を値として渡すと、既存の優先順位を小さいテストで比較できる。 |

## 8. 重複と実行順序への依存

| 分類 | 確認事実・該当箇所 | 影響評価と扱い |
|---|---|---|
| 線分・カプセルの計算 | `MeshCollider::IntersectsCapsule` が使う内部 `SegmentSegmentDistanceSquared` と、`CollisionMath::CapsuleOverlapsCapsule` に線分同士の最近接計算がある。端点の等号分岐に差がある。 [MeshCollider](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L92) · [CollisionMath](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L285) · [短い線分の反例](ProjectRefactoringProposal.md#L131) | 重なりの真偽、最近接点、法線が変わり得る。まず個々の計算を同じ意味のまま移し、共通化する場合は端点、退化、短い線分、接触閾値の比較を通す。 |
| AABB との交差区間 | `BoxCollider::UpdateRayAABBIntersectionInterval`、`MeshCollider::IntersectsBounds`、`CollisionMath::SegmentAABBDistanceSquared` が各軸の交差区間を絞る。 [BoxCollider](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L142) · [MeshCollider](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L851) · [CollisionMath](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L197) | レイと有限線分では比較区間と出力が異なる。区間を狭める処理だけを共通化できるか検証する。 |
| 静的・ボーン付きモデル | `AssimpParse::GetMaterialData` と `SkeletalMesh::Load` が ambient/diffuse/specular/emissive をそれぞれ読む。`MeshRenderer::SetModel` と `SkeletalMeshRenderer::SetModel` がキャッシュからバッファ・マテリアルを組み立てる。 [AssimpParse](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L34) · [SkeletalMesh](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L194) · [MeshRenderer](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L245) · [SkeletalMeshRenderer](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L169) | 素材値の読み方と GPU 資源の準備で変更が重なる。座標・骨・テクスチャ不足時の既定値を保持した上で、共有可能な色の読み取りと静的バッファの所有だけをまとめる。 |
| 親子・参照・アセットキー | `Transform` と `RectTransform` は親 UUID・親子ポインター・親解決を別々に持つ。Prefab にはローカル ID とシーン UUID の対応がある。`AssetRegistry` はファイル名の stem で登録する。 [Transform::ResolveParent](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp#L483) · [RectTransform::ResolveParent](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp#L108) · [PrefabUtility](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L75) · [AssetRegistry](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18) | 親子・参照の正本が曖昧になりやすい。親の識別子と逆引きを世界に置ける。3D のワールド行列と UI の画面基準レイアウトは用途別の計算を維持する。アセット同名は移行時に解決先まで比較する。 |
| 更新順序 | `SkeletalMeshRenderer` の既定更新順は0、`EnemyMover` は20、`EnemyVision` は30、`EnemyAIController` は40、`EnemyAnimator` は50。`GameObject::AddComponent` は順序値で挿入する。`UpdateSkin` は移動・AI 後に姿勢を計算するため描画まで遅延する。 [コンポーネントの挿入](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L144) · [SkeletalMeshRenderer](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L64) · [EnemyMover](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.h#L98) · [EnemyVision](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.h#L46) · [EnemyAIController](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h#L26) · [EnemyAnimator](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L89) | 同じフレームで使う情報と前回の情報が暗黙に混ざる。移行の初期は旧順序を記録し、同フレームへ寄せる変更は比較結果と影響を別に確認する。 |
| 入力・遷移の順序 | `AlphaScene` の生成が `InputAction::ChangeActionMap` を呼び、`BeginSceneLoad` は遷移先を先に生成する。タイトルは開始時に UI マップを選ぶ。 [AlphaScene](../DirectXFrameworkVer2/Source/Scene/AlphaScene.cpp#L3) · [BeginSceneLoad](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L284) · [TitleMenuController::StartRuntime](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.cpp#L34) | 読み込み候補の生成が入力ルーティングに及ぶ。実際に有効化する時点で操作の所有者を切り替える。 |
| 通知と再生の順序 | `SoundEventSystem::Emit` は該当イベントを聴覚へその場で通知し、`Update` で距離減衰と再生を処理する。AI の割り込みは発見、接触、物音の順で、割り込み遷移したフレームは遷移先を再更新しない。 [SoundEventSystem::Emit と Update](../DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp#L66) · [EnemyStateMachine](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L44) | 通知をすべてフレーム末尾へ移すと反応時刻が変わり得る。世界ごとのイベントに移す段階では、発生・知覚・再生の観測順を比較する。 |

## 9. 維持する機能と動作仕様

コンポーネント指向を維持します。ゲームオブジェクトを型付きコンポーネントの組み合わせで構成でき、Inspector で追加・削除・設定し、Scene と Prefab で構成や参照を保存・復元できることが移植の受け入れ条件です。ゲーム自体の動作と見た目は、以下の仕様と現行版の基準記録で比較します。

シーン6件・Prefab36件の JSON を読み、`Type` に現れる75種類がすべて登録表にあることを照合済みです。登録は77種類で、現在の同梱シーン・Prefabに現れない登録型も Inspector から追加する機能の確認に含めます。AlphaScene は310オブジェクト、NPCTestScene は248オブジェクトです。移植では JSON の構文に加えて、変換前後で参照の向き、既定値、アセットの解決先を確認します。 [登録表](../DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp#L83) · [シーンとPrefab](../DirectXFrameworkVer2/Json)

| 領域 | 移植の受け入れ条件 | 現行の確認入口 |
|---|---|---|
| 起動・画面・入力 | Debug の SceneView と GameView、Release のタイトル開始、キーボード・マウス・ゲームパッド、フォーカスとカーソル、デバイス別の操作ガイドを再現する。 | [Game](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L16) · [InputSystem](../DirectXFrameworkVer2/Source/System/Input/InputSystem.cpp#L9) · [ControlGuide](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.cpp#L47) |
| モード・シーン | Edit の未保存値、Play/Pause/Resume/Stop、実行中の遷移後も元の編集状態へ戻ること、ロード画面と中断・終了、Pause 中の追加の開始と入力制御。シーンは Title、Alpha、Debug、NPC、Particle、Loading を対象にする。 | [EditorStateTests](../tests/EditorStateTests.cpp#L59) · [SceneLoaderTests](../tests/SceneLoaderTests.cpp#L556) |
| エディター | Hierarchy、Inspector、選択とギズモ、生成、コンポーネントの追加・削除、保存、Prefab の作成・配置・解除・更新・削除、SceneView カメラと敵視点、ナビのベイク、音・アニメーションイベント・粒子・描画設定の編集。デバッグカテゴリ、更新速度、計測表示を含める。 | [Debugger](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L90) · [PrefabEditorPanel](../DirectXFrameworkVer2/Source/System/Debug/PrefabEditorPanel.cpp#L11) · [PrefabTests](../tests/PrefabTests.cpp#L95) · [AnimationEventEditor](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L88) · [ParticleEffectEditor](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectEditor.cpp#L26) |
| プレイヤー・進行 | 移動、走り、しゃがみ、天井判定、リーン、体と影、カメラ、体力・回復、拾う・持つ・使う、長押しと中断、起床チュートリアル、死亡・再試行、玄関からのクリアとタイトルへの復帰。 | [PlayerLeanTests](../tests/PlayerLeanTests.cpp) · [PlayerBodyTests](../tests/PlayerBodyTests.cpp) · [WakeUpCutsceneTests](../tests/WakeUpCutsceneTests.cpp) · [EntranceExitClearTests](../tests/EntranceExitClearTests.cpp) |
| 仕掛け・環境 | 扉の押し／開閉／施錠／板外し、ロッカー、通気口、机の破壊、瓶の予測と着弾、ライター、部屋の照明・スイッチ、時計、テレビ、カーテン、ガラス、屋根の表示制御。連動する音・粒子・進捗表示も照合する。 | [DoorBarricadeTests](../tests/DoorBarricadeTests.cpp) · [BottleThrowTests](../tests/BottleThrowTests.cpp) · [LightSwitchTests](../tests/LightSwitchTests.cpp) · [TelevisionTests](../tests/TelevisionTests.cpp) · [CurtainTests](../tests/CurtainTests.cpp) |
| 敵・ナビ | 調理、巡回、見失いと捜索、視覚・聴覚・接触、疑念、未確認エリア、覗き込み、攻撃、発見音、障害物のある経路と経路の再計算。視線や鉈にはアニメーション・IK が関わる。 | [EnemyCookingTests](../tests/EnemyCookingTests.cpp) · [EnemySearchTests](../tests/EnemySearchTests.cpp) · [EnemyPeekTests](../tests/EnemyPeekTests.cpp) · [NavMeshObstacleTests](../tests/NavMeshObstacleTests.cpp) |
| 音声 | ループ音の重複防止、BGM とフェード、距離減衰、敵に聞こえる物音、発生元の自分除外、Pause/Stop とシーン切り替え後の残留防止。 | [BGMFaderTests](../tests/BGMFaderTests.cpp) · [GameBGMTests](../tests/GameBGMTests.cpp) · [DiscoverySoundTests](../tests/DiscoverySoundTests.cpp) · [EditorStateTests](../tests/EditorStateTests.cpp#L131) |
| 描画・アニメーション・UI | 複数ライトとスポット／ポイント影、色・ガラスと炎の合成順、輪郭・半透明・粒子、ポスト処理、ワールド UI と画面 UI、文字送り、ゲームと編集ビューの表示フィルター。元モデルの素材・座標、骨姿勢・クロスフェード・イベント・IKを比較する。 | [ShadowRenderingTests](../tests/ShadowRenderingTests.cpp) · [WindowGlassTests](../tests/WindowGlassTests.cpp) · [ParticleTests](../tests/ParticleTests.cpp) · [SkeletalMeshTests](../tests/SkeletalMeshTests.cpp) · [UITextTypewriterTests](../tests/UITextTypewriterTests.cpp) |

## 10. 新しいアーキテクチャの設計案

**制作データ、実行世界、画面・音声への出力を別の所有単位にします。** 配布用プレイヤーとエディターは、同じゲーム実行ライブラリを別々の入口から組み立てます。ゲーム・エディター・描画の維持条件は第9章を基準とし、保存形式、型構成、更新の実装はこの境界から設計します。

### 責務と依存の境界

```mermaid
flowchart TB
    Player["配布用プレイヤー"]
    Editor["エディター"]
    Tests["ゲーム実行のテスト"]
    Migration["移行とベイクのツール"]
    Runtime["実行世界 / ゲームルール / 物理 / AI"]
    Content["制作データ型 / アセット識別子"]
    Render["描画 / Direct3D 11"]
    Platform["Win32 / 入力 / 音声出力"]
    Player --> Runtime
    Player --> Content
    Player --> Render
    Player --> Platform
    Editor --> Content
    Editor --> Runtime
    Editor --> Render
    Editor --> Platform
    Tests --> Runtime
    Tests --> Content
    Migration --> Content
    Runtime --> Content
    Render --> Content
```

矢印はコンパイル・リンク時の依存方向です。実行の公開APIは、入力値、経過時間、ゲーム内の状態・イベントを受け渡す形にします。プレイヤーとエディターの起動点が、入力・描画・音声を組み立てます。既存のメッシュ解析や経路探索は、それぞれインポートとナビゲーションの実装内で利用します。実行を使う側に ImGui、ウィンドウ、Direct3D の即時コンテキスト、音声ボイスや Detour のハンドルを渡す必要はありません。

| 境界 | 持つ責務と呼び出し方 |
|---|---|
| 制作データ | シーンとPrefabの型、安定したID、型付き参照、保存スキーマの既定値と検証を持つ。書き出し、ベイク、旧形式の変換は各ツールから呼ぶ。エディターのウィジェットやゲーム中の変数は制作データ型の外に置く。 |
| 実行世界 | 参照解決、システムへの登録、構造変更、ゲーム時間とゲーム内サービスを管理する。物理は形状と照会を、ナビはベイク済み形状と通行状態を、AI は知覚と行動判断を受け持つ。実際のルールはプレイヤー、敵、仕掛けなど変更理由が近い機能の近くに置く。 |
| エディター | 編集文書、選択、ビュー、編集コマンドの入力を持つ。Play/Stop は実行セッションへの操作、通常の編集は文書への操作、Pause 中の試行編集は特定の実行世界への操作として扱う。 |
| 描画・音声・プラットフォーム | 描画フレーム、入力の採取、実機出力を担当する。描画対象の収集はホスト側で共有し、レンダラーに世界や具体的なゲームオブジェクトを渡さない。ゲーム上の物音の判定は実行世界、出力の音量やボイス管理は音声側が担当する。 |

ゲームオブジェクトに、型付きの状態や振る舞いを持つコンポーネントを組み合わせます。`GameObject` と `Component` の共通継承は、新しい所有権と参加契約に合わせて再設計します。扉であれば、制作時に設定した開き方と参照先、実行中の角度・施錠・進捗、表示に必要な変換を役割ごとのコンポーネントが持ちます。扉のゲームルールは進捗に応じて角度と施錠状態を更新し、必要な接触や音を通知します。Inspector・NavMesh・描画は、それぞれ編集設定、世界の通行状態、描画用の変換を使います。

依存を渡す際は、入力と時間のような値は引数、世界に属する照会のような長寿命の依存はコンストラクターの参照を使います。差し替えが必要な境界だけ、用途を絞ったインターフェースにします。たとえば本番とテストで入力の生成元が違っても、押下・解放・軸の結果は同じ形式で渡せます。派生や差し替えがある境界は、有効な入力、失敗、結果の寿命、出力順を共通の契約としてテストします。

### 仕掛けの追加と変更の例

板付きドアでは、入力と照会から「どの対象への操作が始まったか」を決め、ドア側が長押しの進捗と解除済みの板を所有します。HUD はその進捗を読み、物理とナビは変化した形状や通行条件を受け取り、音声と描画は確定した結果を使います。視線を外す、アイテムを持ち替える、対象が破棄されるといった中断も、同じ操作の契約で扱います。板の本数や解除条件を変えるときは、制作設定・ドアのルール・対応テストの変更が中心です。UI や音声の出力順を維持できるかは、この実例の比較で確かめます。 [現行の長押しと中断](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp#L103) · [実シーンでの板外しと進捗](../tests/DoorBarricadeTests.cpp#L879)

### 正本と同期の契約

| データ | 正本と変更者 | 複製・同期・無効化 |
|---|---|---|
| 配置・設定・Prefab | 編集セッションの文書が未保存変更を含む制作データの正本。変更するのは編集操作。保存済みファイルは永続化した版。Prefab のローカルID、シーンUUID、インスタンス固有の変更を区別する。 | Play 開始時に確定した文書の版から実行用データを作る。Stop は実行世界を捨て、編集文書を再表示する。Prefab 更新は参照対応と個別変更を検証してから適用する。保存は確定済み文書を読み取る操作とする。 |
| 実行中の進行・変換・衝突・通行状態 | 実行世界と、各状態を所有するシステム。親子関係は世界、ドアの施錠と角度は仕掛け、通行状態はナビゲーションが所有する。 | 派生したワールド行列・境界・ナビ照会結果は、元の変換や障害物の変更を反映した段階で更新する。世界が変わるか対象が破棄されたときにハンドルを無効化する。 |
| アセットの制作値・公開データ | 編集側が作業コピーを持ち、アセットストアが検証・公開済みの版を保持する。ID は元データを指し、版は公開した内容を区別する。 | 作業コピーから公開版への反映時点を、保存・プレビュー・明示的な再読込など項目ごとに決める。更新に失敗した場合は直前の有効版を使う。既存データの意図的なその場反映は同じ操作で再現し、反映範囲が変わる場合は仕様差分として扱う。 |
| 骨姿勢・描画フレーム | クリップ時刻と姿勢は実行世界が確定する。ビューの設定はプレイヤーまたはエディターが所有する。 | 影・通常描画・各ビューが同じ更新から収集した姿勢を読む。描画フレームは参照と必要な値を保持し、提出した版は描画完了まで有効とする。ゲーム内で骨を使う処理も、現在または前回のどの段階の姿勢を読むかを明示する。 |
| ゲーム内の音・出力された音 | 物音と聴覚の購読は世界が所有し、再生用のボイスは音声出力が所有する。 | 世界から再生要求を一方向に送る。Pause・遷移・Stop はセッションに属する音と購読を対象にする。発生元は識別子で渡し、世界の破棄後に音声が実行オブジェクトを参照する経路をなくす。 |

実行参照の基本は「世界と対象の識別子」です。スロットを再利用する場合は世代を照合し、制作 UUID は保存・編集・診断のために使います。短時間の借用は、構造変更が確定する前までに限定します。値・単一所有を優先し、非同期処理やGPU提出が版を使い続ける箇所でだけ、読み取り専用データの共有所有を使います。

### ライフサイクルと資源の寿命

```mermaid
sequenceDiagram
    participant Editor as エディター
    participant Document as 編集文書
    participant Session as 実行セッション
    participant Worker as ロード準備
    participant World as 実行世界
    participant Output as 描画と音声
    Editor->>Document: 制作値の変更を確定
    Editor->>Session: Play要求と文書の版
    Session->>Worker: 候補の読み込みと検証
    Worker-->>Session: 準備済みの候補と要求ID
    Session->>World: 配置、参照解決、初期化、登録
    Session->>World: 成功した候補を有効にする
    loop Playの更新
        Session->>World: 入力とゲーム時間
        World->>World: ルール実行と構造変更の確定
        World-->>Session: 状態とイベントの確定
        Session->>Output: 描画フレームと再生要求
    end
    opt PauseとResume
        Editor->>Session: Pauseと実行世界への編集を要求
        Session->>World: 時間を停止し追加と編集を確定
        Editor->>Session: 同じ実行世界をResume
    end
    Editor->>Session: Stopを要求
    Session->>Worker: 要求を無効にして中断と完了を待つ
    Session->>Output: 当該セッションの提出と音声を終了
    Session->>World: 購読と登録を解除して破棄
    Editor->>Document: 保持していた編集文書を表示
```

1. **準備と公開。** デシリアライズは型付きデータの読み取りと検証を行う。ワーカーは解析と CPU 側の準備を行い、現在有効な世界やゲームシステムへ登録しない。メイン側が候補の要求IDを確かめ、全対象の配置、親子・Prefab・アセット参照の解決、必要な初期化、サービス登録を順に行う。成功した候補を一度だけ公開する。キャンセルや失敗時は候補側で取得した資源と登録を戻す。
2. **更新と構造変更。** 所属システムが更新する。オブジェクトを追加・削除する操作は走査が終わるまで保留し、定めた地点で参照、登録と合わせて確定する。値の更新は担当システムの段階で行う。既存挙動に必要な初期化と、アクティブになった後の更新は別に指定する。Pause 中に追加された対象は必要な参照解決と初期化を済ませ、ゲーム時間を進めずに編集できる。
3. **時刻と観測順。** 入力の押下・解放、ゲーム時間、編集プレビューの実時間、描画の頻度を明示する。移植初期は現行版で記録した経過時間と、AI の割り込み・接触・物音・アニメーションイベントの観測順を比較する。60 Hz 固定ステップは選択肢とし、フレームレートを変えたときの移動、接触、押下の消費、攻撃・音の時刻を比較して採否を決める。仕様に影響する差は個別に承認してから切り替える。
4. **描画・編集の同時性。** 描画の入力は、更新・姿勢評価・ビュー収集を終えた後で確定する。影と本体は同じ版を読む。描画中のギズモ操作は次の反映点に送る。各パスが読む画像、書く面、深度・ブレンドを明示し、影・ガラス・半透明・ポスト処理・UI の現行順序と出力を検証する。
5. **停止と解放。** Stop は有効化待ちのロードを無効にする。新しい仕事を止め、ワーカー完了を待ち、音声・ビューの参照と登録・購読を解除し、世界を破棄する。ウィンドウと GPU などの実機資源は所有スレッドで解放する。D3D/COM は `ComPtr`、ファイルやスレッドは対応するRAII型を使い、音声ボイスなど既存の専用解放手順は所有型にまとめる。明示的な終了で非同期の順序を確定し、RAIIで途中失敗・通常終了の解放を保証する。 [現行のロード停止と受け取り](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L47) · [現行の即時コンテキストの境界](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L199)

### データ移行と再利用

JSON のスキーマバージョン、安定した制作ID、型付きの参照、Prefab の局所IDと上書き、アセットIDを定義します。旧形式は移行ツールで読み、元データへの参照と変換結果を照合します。空間区分・有効状態の既定値、数値 enum、相対パス、制作UUID、Prefab内外の参照、実際に解決されたアセットも比較対象です。Inspector の項目と保存は型・既定値・参照先種別を共有し、表示の選択やファイルの入出力は別の責務にします。

幾何、スキニング・IK、Recast/Detour の照会とベイク、Assimp の読み込み、既存 HLSL、BGM のフェードは、入出力と境界条件を確認して再利用します。同じ仕様を表すデータ・処理は一つにそろえますが、例えば線分の端点判定で異なる結果を返す実装は、仕様差を評価してから統合します。 [既存の線分距離計算の差](ProjectRefactoringProposal.md#L131) · [SkeletalMesh の姿勢評価](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501) · [BGMFader](../DirectXFrameworkVer2/Source/System/Sound/BGMFader.cpp)

## 11. 設計判断とトレードオフ

| 適用する原則 | 採る判断 | 理由・コスト・見直し条件 |
|---|---|---|
| SRP・SoC | 制作文書、実行世界、物理・ナビ、描画、音声を変更理由と寿命で分ける。扉の開閉と施錠など同じ仕様に属する状態とロジックは機能内に置く。 | 分離する単位は、独立して変更・検証できる責務。プラットフォームとゲームの境界はビルドで分け、同じ責務の処理は一つの機能として読みやすく保つ。 |
| OCP・KISS・YAGNI | 既存の扉、アイテム、ライトを移すために実際に共通する操作経路・登録だけを用意する。 | 個別機能を追加したとき、Sceneの開始処理、別機能、描画パイプラインへの変更を求めない。複数の実例が現れたときに、その共通点に絞って拡張する。 |
| ISP・DIP・DI・Clean Architecture | 実行が入力値・ゲーム時間・用途別の照会を受ける。外部出力や差し替えが必要な境界にだけ、小さな契約を置く。起動点で依存を渡し、所有者を明記する。 | ヘッドレスで実行でき、ツール導入でゲームの公開型が変わりにくい。ライブラリ内の既存の数値型や計算は活用する。層の数やインターフェースの数で評価しない。 |
| LSP | 差し替える入出力は、成功・失敗・未対応、有効期限、同じ入力の扱いを共通化する。既存の継承型を再利用する場合も、利用側が契約外の型判定を必要とするか確認する。 | たとえば「照会が未対応」と「衝突がなかった」を区別すれば、簡易なテスト実装と実機実装の差を検出できる。 |
| RAII・ライフサイクル | 排他的所有とスコープを標準にし、途中の取得失敗でも逆順に解放する。非同期とスレッドに依存する解放は所有側で順序を決める。 | 明示的な停止と自動解放を併用することで、ジョブや出力から破棄済みデータへ戻る経路を制御する。二重停止やロード失敗もテストする。 |
| SSOT・DRY | 制作文書、実行状態、公開アセットの正本を明示する。パス入力や照会高速化用の派生データには出所と版、無効化条件を持たせる。 | 少量の描画値をコピーすると編集による競合を減らせる。頂点バッファやテクスチャは版付き参照を共有し、コピー量・寿命・割り当てを計測する。 |
| 既存仕様・性能・開発速度 | 更新順、データ変換、表示の差を別々に検証し、重要な採用理由と差分を移植対象ごとに記録する。 | 固定ステップ、GPUスキニング、より汎用的なパス管理は、目的・比較結果・影響範囲で採否を決める。C++ の分割は再ビルド範囲とテストの時間も測って調整する。 |

実装レビューでは、変更理由と責務、正本と書き手、依存の向き、失敗と破棄の順、既存仕様に出る差、検証結果を確認します。設計原則が競合する判断は、その機能の実例と計測を添えて記録します。

## 12. 移植計画と開発の進め方

現行ターゲットは比較と制作に使い、新ターゲットで機能を順に成立させます。移植の接続点は旧データの変換と動作の比較です。新機能と旧クラスの双方へ同じ変更を加える必要が生じる場合は、切り替え順と担当範囲を先に見直します。

| 段階 | 実装と受け入れ条件 |
|---|---|
| 0. 比較基準と依存の検査 | 現行コミット、代表データ、失敗条件、入力と時間、主要表示、ゲーム内通知を記録する。新実行ライブラリと小さいテストを作り、GUI・GPU・音声を起動せずに世界を生成・破棄する。 |
| 1. 編集から実行までの一本道 | TitleScene の文書を読み、未保存の変更、Play・Pause・Stop、保存と再読込、配布用起動を通す。構築途中の失敗、二重Stop、遷移とStopの競合、別世界の同一制作UUIDを検証する。 |
| 2. AlphaScene で機能を縦断 | 「板を外して扉を通る」「物音で敵が調査する」を移す。入力、物理、AI、音、姿勢、影・ガラスと表示まで接続し、旧版で確認できる挙動と新設計の契約を比較する。 |
| 3. 残る機能と制作ツール | 他のゲームルール、描画パス、Prefab、ベイク、編集とプレビューを移す。既存のユースケースごとに保存・再読込、ロード・停止、対象破棄も確認する。 |
| 4. 切り替え | 切り替え時点の全制作データを再変換し、配布起動、既存機能、描画、編集、性能とリークを照合する。仕様差を明示し、承認範囲と検証済みの結果で判定する。比較に使える旧実行物と変換前データを保持する。 |

開発速度の比較には、扉の条件変更、描画パスの変更、Prefab の編集を使います。編集から結果確認までの時間、再ビルド対象、修正が波及したターゲットの数に加え、CPU/GPU時間とメモリを確認します。短いヘッドレステスト、GPU を使う回帰、実際の制作操作をそれぞれ実行できる形を最初の移植から用意します。

## 13. テスト計画

| 自動化の層 | 対象と判定方法 | 既存テストと活用方法 |
|---|---|---|
| 依存と公開契約 | 実行ライブラリをエディター、Win32出力、GPU実装をリンクせずにビルド・テストする。ビルドターゲットの参照に循環がないことを確認し、差し替え対象の入力、失敗、参照の期限、出力順を共通のケースで検証する。 | [クラスと依存関係の索引](ProjectArchitectureClassInventory.md) を現行の比較基準にする。既存のスタブを使うテストは、新しい引数と境界から起動する形に移す。 |
| 単体テスト | 固定値で幾何計算、カプセルの接触端点、Sweep、親子変換、UI アンカー、座標と骨行列、アニメーション時刻・ループ・イベント、BGM フェードを比較する。最接近点や法線も判定する。 | [MeshColliderDepthTests](../tests/MeshColliderDepthTests.cpp) · [RectTransformHierarchyTests](../tests/RectTransformHierarchyTests.cpp) · [TwoBoneIKTests](../tests/TwoBoneIKTests.cpp) · [SkeletalMeshTests](../tests/SkeletalMeshTests.cpp) · [BGMFaderTests](../tests/BGMFaderTests.cpp) |
| 世界・モードの統合 | GPU と音声の出力を用意せず、2つの世界に同一制作 UUID を置く。開始回数、構造変更、無効化、親子解決、Stop 後の文書と購読の状態を確認する。停止要求とロード完了の競合、登録途中の失敗、二重Stop、解放済みの参照を試し、候補・登録・音声が残らないことを検証する。 | [EditorStateTests](../tests/EditorStateTests.cpp) · [SceneLoaderTests](../tests/SceneLoaderTests.cpp#L553) の期待を移す。非同期テストは完了・中断を制御できる入力を使い、時間待ちだけで成否を決めない。 |
| データの移行テスト | 6シーン・36Prefabを変換・再ロードし、個数、配置、親子、Prefab 内外の参照、既定値、有効状態、アセット解決先を比較する。旧 `Space/Enable` の欠落、未登録型、欠損ファイル、保存中断を入力にする。NavMesh は階層・経路・障害物を比較する。 | [ComponentSerializationTests](../tests/ComponentSerializationTests.cpp) · [PrefabTests](../tests/PrefabTests.cpp) · [NavMeshObstacleTests](../tests/NavMeshObstacleTests.cpp) |
| ゲームの統合 | 入力・シミュレーション時刻・乱数を記録し、移動、長押し中断、扉、投擲、AIの割り込み・捜索、演出中の死亡・クリアを比較する。異なる描画頻度でも入力の押下が一度だけ消費されることを確認する。許容差は位置・角度・時間ごとに決め、観測される通知の回数と順序を比較する。 | [PlayerLeanTests](../tests/PlayerLeanTests.cpp) · [DoorBarricadeTests](../tests/DoorBarricadeTests.cpp) · [EnemySearchTests](../tests/EnemySearchTests.cpp) · [GameClearTests](../tests/GameClearTests.cpp) |
| 描画・音声の統合 | 固定カメラ・固定時刻で影マップや描画結果の関心領域を読み戻し、ガラス前後、色、輪郭、文字、影と本体の姿勢を検証する。シェーダー反射で C++ と HLSL のスロット・サイズを比較する。音声は発生ラベル、時刻、ループの数、音量と停止を記録する。 | [ShadowRenderingTests](../tests/ShadowRenderingTests.cpp) · [WindowGlassTests](../tests/WindowGlassTests.cpp) · [ParticleTests](../tests/ParticleTests.cpp) · [DiscoverySoundTests](../tests/DiscoverySoundTests.cpp) |
| エディター操作と配布 | データ操作は自動化し、フォーカス移動、ギズモ、ドラッグ、画面の表示、配布フォルダーからの起動は操作シナリオで確認する。ゲームと編集ビューの混入防止、ロード中の Leave/Stop、安全なリサイズと終了を含める。 | [PrefabTests](../tests/PrefabTests.cpp) · [EditorStateTests](../tests/EditorStateTests.cpp) · [SceneLoaderTests](../tests/SceneLoaderTests.cpp) を土台に、実際のウィンドウ操作の確認を補う。 |
| 性能と寿命 | AlphaScene の固定カメラで、CPU更新、影、ポスト処理、GPU区間、各ビューの Present、ロード時間を別々に計測する。PlayとStop、失敗ロード、リサイズを繰り返し、オブジェクト・購読・音声インスタンス・GPU資源の数が基準へ戻るか確認する。 | [FrameCostProfileTests](../tests/FrameCostProfileTests.cpp) · [描画性能調査](RenderingPerformanceInvestigation.md)。機能の比較を通し、同じ負荷条件を揃えてから性能差を判断する。 |

### 現行版の確認記録と今回の検証範囲

- 先行調査で Debug x64 はビルド成功。Release x64 は既定設定で MSVC `C1902`、デバッグ情報をオブジェクトに埋め込む一時設定でビルド成功。外部ライブラリの PDB が見つからない `LNK4099` の警告が出た。次の比較基準では既定設定の成功と、配布フォルダーからの起動を独立して確認する。
- 先行調査で、モード・ローダー・シリアライズ・Prefab・UI・衝突・NavMesh・AI・音声などの代表18本を実行し、15本成功。瓶の開始部屋の床・天井、板付き玄関の照準レイ、ゲームBGMの半音量で3本失敗した。この3本は新実装の結果と比較するため、旧版の現状値として明示する。 [瓶](../tests/BottleThrowTests.cpp#L744) · [玄関の板付きドア](../tests/DoorBarricadeTests.cpp#L841) · [ゲーム中のBGM](../tests/GameBGMTests.cpp#L59)
- 現行のテストスクリプトは直前の Debug x64 のリンクログを読み、入力の差し替えでは `INPUTACTION.obj` などを除外する。移植先では、テストするライブラリ・フィクスチャ・実行設定をビルドターゲットから直接指定し、D3D の読み戻しを伴うテストと計算だけのテストを明確に実行できるようにする。今回追加した検証は、ソース・依存・制作データ・報告書の読み取り確認。実行結果は上記の先行調査を基準とする。 [TestCommon.ps1](../tests/TestCommon.ps1#L18) · [RunPlayerLeanTests.ps1](../tests/RunPlayerLeanTests.ps1#L6)
