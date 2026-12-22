# DirectXFrameworkVer2 刷新後のクラス図

[リライトとリアーキテクチャリング実施案](ProjectRearchitecturePlan.md)に対応する設計案です。コンポーネント指向、ゲームの動作と見た目、既存の制作操作を移植の基準とします。図は実装前の型構成を示します。主要な所有者と境界を全体図に置き、内部の型は領域別の図で示します。

図中の各クラス名の下に役割を示し、箱の中には主要なメンバ変数と関数を載せています。表の型名から、型・引数・戻り値・所有権を記した[クラス別メンバと関数](ProjectRearchitectureClassDetails.md)へ移動できます。 [Mermaid のクラスラベル](https://mermaid.js.org/syntax/classDiagram.html#class-labels)

| 記号 | 意味 |
|---|---|
| `A *-- B` | A が B の寿命を所有する |
| `A --> B` | A が B を借用するか、寿命を共有する。関係の意味は線の説明に示す |
| `A ..> B` | A が B を処理の入力・出力や呼び出しで利用する |
| `A <|-- B` | B は A の契約を実装する |
| `0..1`、`0..*` | 0または1個、0個以上 |

## 0. main から1フレームを追う

現行の `main()` は `Application::Run()` を呼び、フレーム内で `Game::Update → Draw → EndFrame` の順に動きます。刷新後もこの順序を比較の基準とし、配布用は `GameApplication`、制作時は `EditorApplication` を入口にします。コード例は、起動と1フレームの流れを示します。 [現行の main](../DirectXFrameworkVer2/Source/System/Meta/main.cpp#L6) · [現行のメインループ](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L108)


### main を起点とするクラス図

配布版とエディター版は、それぞれの `main()` から起動します。図の `main()` は起動関数を表し、実行時に所有されるオブジェクトは、その先から示しています。

```mermaid
classDiagram
direction TB
class EntryPoint["main()<br/>実行ファイルごとの起動関数"]
EntryPoint : +main() int
class GameApplication["GameApplication<br/>配布版を組み立てる"]
GameApplication : -mWindowManager
GameApplication : -mRuntimeSession
GameApplication : -mRenderer
GameApplication : +Init()
GameApplication : +WaitForNextFrame()
GameApplication : +RunFrame()
GameApplication : +Uninit()
class EditorApplication["EditorApplication<br/>エディター版を組み立てる"]
EditorApplication : -mWindowManager
EditorApplication : -mEditorSession
EditorApplication : -mRenderer
EditorApplication : +Init()
EditorApplication : +WaitForNextFrame()
EditorApplication : +RunFrame()
EditorApplication : +Uninit()
class WindowManager["WindowManager<br/>Win32ウィンドウの寿命と通知"]
WindowManager : -mWindows
WindowManager : -mEvents
WindowManager : +OpenWindow(viewID, desc)
WindowManager : +PumpMessages()
WindowManager : +GetFocusedView()
WindowManager : +TakeEvents()
class EditorSession["EditorSession<br/>編集と試遊を管理する"]
EditorSession : -mDocument
EditorSession : -mRuntimeSession
EditorSession : +ApplyPendingEdits()
EditorSession : +UpdateFrame(input, deltaTime)
EditorSession : +ApplyPendingTransitions()
class SceneDocument["SceneDocument<br/>未保存の編集を持つ"]
SceneDocument : -mData
SceneDocument : -mRevision
SceneDocument : +Apply(edit)
SceneDocument : +CreateSceneData()
class SceneData["SceneData<br/>配置と初期設定を表す"]
SceneData : +version
SceneData : +sceneID
class RuntimeSession["RuntimeSession<br/>実行世界と遷移を管理する"]
RuntimeSession : -mWorld
RuntimeSession : -mMode
RuntimeSession : +UpdateFrame(input, deltaTime)
RuntimeSession : +ApplyPendingChanges()
class SceneLoader["SceneLoader<br/>次のシーンを準備する"]
SceneLoader : -mWorker
SceneLoader : -mResult
SceneLoader : +Begin(requestID, source)
SceneLoader : +Cancel()
SceneLoader : +TakeResult()
class WorldBuilder["WorldBuilder<br/>シーンから実行世界を作る"]
WorldBuilder : -mComponentRegistry
WorldBuilder : -mPrefabResolver
WorldBuilder : +Build(prepared, worldID)
class World["World<br/>実行中の状態を所有する"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class GameObject["GameObject<br/>コンポーネントを組み合わせる"]
GameObject : -mComponents
GameObject : -mIsSelfActive
GameObject : +FindComponent(id)
GameObject : +FindComponents(typeID)
class Component["Component<br/>機能と個体の状態を持つ"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
class FrameBuilder["FrameBuilder<br/>確定した表示データを集める"]
FrameBuilder : -mAssetStore
FrameBuilder : +Build(frameID, viewInputs)
class RenderFrame["RenderFrame<br/>1フレームの描画入力"]
RenderFrame : +id
RenderFrame : +views
class Renderer["Renderer<br/>各ビューに描画する"]
Renderer : -mRenderDevice
Renderer : -mPipeline
Renderer : +AttachSurface(viewID, window, extent)
Renderer : +Render(frame)
Renderer : +ResizeSurface(viewID, extent)
class ViewSurface["ViewSurface<br/>出力先ごとのGPU資源"]
ViewSurface : -mSwapChain
ViewSurface : -mTargets
ViewSurface : +Init(renderDevice, window, extent)

EntryPoint ..> GameApplication : 配布ターゲット
EntryPoint ..> EditorApplication : 編集ターゲット
GameApplication *-- "1" WindowManager : GameView
EditorApplication *-- "1" WindowManager : GameView と SceneView
GameApplication *-- "0..1" RuntimeSession
EditorApplication *-- "0..1" EditorSession
EditorSession *-- "1" SceneDocument : Edit
SceneDocument *-- "1" SceneData : 編集中の制作値
EditorSession *-- "0..1" RuntimeSession : PlayとPause
RuntimeSession *-- "1" SceneLoader : 遷移候補を準備
SceneLoader ..> SceneData : 読み込みと検証
GameApplication *-- "1" WorldBuilder
EditorApplication *-- "1" WorldBuilder
RuntimeSession --> WorldBuilder : 構成元から借用
WorldBuilder ..> SceneData : 初期設定を読む
WorldBuilder ..> World : 配置と参照解決
RuntimeSession *-- "0..1" World : 有効な実行世界
World *-- "0..*" GameObject
GameObject *-- "0..*" Component
GameApplication *-- "1" FrameBuilder
EditorApplication *-- "1" FrameBuilder
FrameBuilder ..> SceneData : 編集文書が貸し出す制作値
FrameBuilder ..> World : 実行ビュー
FrameBuilder ..> RenderFrame : 描画入力を確定
GameApplication *-- "1" Renderer
EditorApplication *-- "1" Renderer
Renderer *-- "0..*" ViewSurface : 同じ ViewID で出力先を管理
Renderer ..> RenderFrame : 各ビューへ描画
```

### WindowManager と描画・入力の接続

現行の `Application` はウィンドウごとに `WindowManager` を持っています。現行の `WindowManager` は `HWND` に加えて `Renderer` とカメラ参照を保持し、`WndProc()` から描画面のサイズを直接変更します。 [現行の Application](../DirectXFrameworkVer2/Source/System/Meta/Application.h#L6) · [現行の WindowManager](../DirectXFrameworkVer2/Source/System/Window/WindowManager.h#L29) · [現行の WndProc](../DirectXFrameworkVer2/Source/System/Window/WindowManager.cpp#L215)

刷新案では、各アプリケーションが **`WindowManager mWindowManager` を1個所有**します。配布版は GameView を開き、エディター版は GameView と SceneView を開きます。`WindowManager` が Win32 ウィンドウとその状態を所有し、アプリケーションが `ViewID` と借用した `HWND` を `Renderer::AttachSurface()` に渡します。`Renderer` は `ViewSurface` のGPU資源を所有し、描画に使うカメラは `FrameBuilder` がビュー設定とシーンから確定します。 [メンバ変数と関数の宣言案](ProjectRearchitectureClassDetails.md#windowmanager)

| 起点 | 担当と呼び出し |
|---|---|
| `Init()` | `WindowManager` がDPIと作業領域を考慮してウィンドウを生成します。アプリケーションが正のクライアント寸法で出力面を準備し、エディターでは SceneView を ImGui のホストにします。 |
| `WaitForNextFrame()` | `WindowManager::PumpMessages()` が Win32 メッセージを処理します。アプリケーションがリサイズ通知を受け取り、描画開始前に該当ビューの `ResizeSurface()` を呼びます。最小化中はその出力先への描画提出を休止し、復元時に実クライアント寸法で再開します。 |
| 入力 | アプリケーションは `GetFocusedView()` の結果を `InputRouter` に渡します。エディターでは ImGui の分離窓で直前の入力先を維持する扱いと、GameView に実際にフォーカスがある場合のカーソルロック条件を区別します。 |
| `Uninit()` | エディターの ImGui と出力面を解放し、対応する `HWND` を `WindowManager` が破棄します。現行と同様に、アプリケーションの管理対象のウィンドウを閉じるとアプリケーション全体を終了します。 |

移植時は、F11・Alt+Enter の対象ウィンドウだけが枠なし表示になること、解除すると元の位置とサイズに戻ること、GameView の入力が SceneView の ImGui に混入しないことを現行版と比較します。 [現行のフォーカスとカーソルロック](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L41) · [現行の全画面切り替えと終了](../DirectXFrameworkVer2/Source/System/Window/WindowManager.cpp#L229)

### World と Scene の違い

| 用語・型 | 何を表すか | AlphaScene の例 |
|---|---|---|
| シーンの設定 `SceneData` | 配置UUID、名前、親子関係、コンポーネントの型と初期値。ファイルから読み込めて、実行世界を作る入力になります。 | 扉の初期位置、板の初期本数、敵の巡回経路。 |
| 編集文書 `SceneDocument` | 編集中の `SceneData` と未保存の変更。保存と Play が参照する制作データの正本です。 | Inspector で扉を移動し、まだ保存していない配置。 |
| 実行世界 `World` | 実行用の `GameObject` とコンポーネントの実体、親子関係、衝突・ナビの登録、実行中の状態。更新と生成・破棄を担当します。 | 遊んでいる間に外れた板、現在の扉の角度、敵の現在位置と疑念。 |

現行の `Scene` クラスは、配置の読み書き、実行オブジェクトの所有・更新、描画を兼ねています。刷新案では、**シーンの内容は `SceneData`、編集の状態は `SceneDocument`、ゲームとして動いている実体は `World`** に置きます。配布版は `SceneData` から直接 `World` を作り、エディターでは未保存値を含む `SceneDocument` から作ります。Play で外した板は `World` に属するため、Stop で世界を破棄すれば、Play 前に編集した扉の配置が文書に残ります。シーン切り替えは、別の `SceneData` から次の `World` を準備し、実行セッションが有効な世界を入れ替える操作です。 [現行の Scene の責務](../DirectXFrameworkVer2/Source/Scene/Base/Scene.h#L15) · [現行の Play と Stop](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L211)

### 起動と終了

配布ターゲットでは `main()` が `GameApplication` を作ります。

```cpp
#include <cstdlib>

#include "GameApplication.h"

/**
 * @brief 配布版を起動し、終了要求までフレームを処理する
 * @return 初期化に失敗した場合は EXIT_FAILURE、正常終了した場合は EXIT_SUCCESS
 */
int main()
{
    GameApplication app;
    if (!app.Init())
    {
        return EXIT_FAILURE;
    }

    while (app.WaitForNextFrame())
    {
        app.RunFrame();
    }

    app.Uninit();
    return EXIT_SUCCESS;
}
```

エディターターゲットでは `main()` が `EditorApplication` を作ります。

```cpp
#include <cstdlib>

#include "EditorApplication.h"

/**
 * @brief エディター版を起動し、終了要求までフレームを処理する
 * @return 初期化に失敗した場合は EXIT_FAILURE、正常終了した場合は EXIT_SUCCESS
 */
int main()
{
    EditorApplication app;
    if (!app.Init())
    {
        return EXIT_FAILURE;
    }

    while (app.WaitForNextFrame())
    {
        app.RunFrame();
    }

    app.Uninit();
    return EXIT_SUCCESS;
}
```

- `Init()` は、ウィンドウの生成前にDPIを設定し、入力と描画デバイスを準備してから `WindowManager` でウィンドウを生成します。各出力面を接続し、音声とコンポーネント型を準備した後、配布版はタイトル、エディター版は編集文書を開きます。起動時の途中失敗は、取得済みの資源の所有者が後片付けします。
- `WaitForNextFrame()` は `mWindowManager.PumpMessages()` を呼び、終了要求と出力面の変更を処理します。終了要求があれば次のフレームを開始しません。フレーム時刻はアプリケーションが管理します。
- `Uninit()` はロード処理の中止と完了待ち、音声停止、実行世界の登録解除と破棄、ImGui と出力面の解放、`WindowManager::Uninit()` によるウィンドウ破棄、描画デバイスの解放を順に行います。

### 1フレームの処理

`RunFrame()` は `Init()` が成功してセッションが存在する状態で呼びます。配布版のフレームは、入力を実行セッションに渡し、GameView を描画してからモード・シーンの変更要求を確定します。

```cpp
/**
 * @brief ゲームを1フレーム進め、表示を提出した後に次の状態を確定する
 */
void GameApplication::RunFrame()
{
    RuntimeSession& runtime = *mRuntimeSession;
    const float deltaTime = ReadFrameDeltaTime();
    const InputFrame input =
        mInputRouter.ResolveActions(ReadInputDevices(), GetInputRoutingContext());

    runtime.UpdateFrame(input, deltaTime);
    mAudioEngine.Submit(runtime.TakeAudioRequests());
    mAudioEngine.Update(deltaTime);

    const std::array viewInputs{
        ViewInput{mGameView, runtime.GetWorld(), runtime.GetGameFlowState()}
    };
    const RenderFrame frame = mFrameBuilder.Build(input.frameID, viewInputs);
    mRenderer.Render(frame);

    // 表示を確定してから世界を入れ替え、同じフレーム内の表示をそろえる。
    runtime.ApplyPendingChanges();
}
```

エディター版では、入力を受けた後に編集操作を適用し、セッションが返すビューをまとめて描画します。

```cpp
/**
 * @brief 入力と編集を取り込み、同じ時点の世界を各ビューに描いてから遷移を確定する
 */
void EditorApplication::RunFrame()
{
    EditorSession& editor = *mEditorSession;
    const float deltaTime = ReadFrameDeltaTime();
    const InputFrame input =
        mInputRouter.ResolveActions(ReadInputDevices(), GetInputRoutingContext());

    editor.ApplyPendingEdits();
    editor.UpdateFrame(input, deltaTime);
    mAudioEngine.Submit(editor.TakeAudioRequests());
    mAudioEngine.Update(deltaTime);

    const auto viewInputs = editor.GetViewInputs();
    const RenderFrame frame = mFrameBuilder.Build(input.frameID, viewInputs);
    mRenderer.Render(frame);

    // 両ビューへの描画提出が済んでから、停止やロード先の公開を反映する。
    editor.ApplyPendingTransitions();
}
```

| 呼び出し | その段階の責務 |
|---|---|
| `InputRouter::ResolveActions` | ウィンドウのフォーカスに合わせ、ゲーム・メニュー・編集操作へ入力を振り分けます。 |
| `EditorSession::ApplyPendingEdits` | 編集操作の対象を選び、Edit の変更は編集文書、Pause 中の試行編集は対象の実行世界へ適用します。 |
| `EditorSession::UpdateFrame` | Edit では編集ビューとプレビュー、Play では `RuntimeSession` を通じた `World::Step`、Pause では編集と必要な初期化を進めます。Pause ではゲーム時間や通常のゲーム更新を進めません。 |
| `AudioEngine::Submit` | そのフレームで確定した再生要求を一度届けます。GameView と SceneView の描画回数が音の再生回数に影響しないようにします。 |
| `FrameBuilder::Build` と `Renderer::Render` | 表示対象のシーン、カメラ、確定した姿勢、UI から各ビューの入力を作り、影から画面 UI と Present までを実行します。描画中に発行した編集操作は、次の反映点へ送ります。 |
| `EditorSession::ApplyPendingTransitions` | `RuntimeSession::ApplyPendingChanges` にモード操作とシーン遷移を渡します。Stop がロード完了と重なった場合は Stop を先に扱い、旧要求のロード結果の公開を取り消します。 |

`World::Step` の中では、ゲーム処理が依存する変換・知覚・移動・接触・アニメーション・イベントの観測順を定義します。追加・削除の要求は安全な時点にまとめ、姿勢と表示用の値を確定してから描画へ渡します。描画の提出後に世界を切り替えても、使用中のGPUリソースは描画が完了するまで有効にします。移植時は現行版と入力・経過時間・イベントの順序を揃えて比較します。

## 1. 全体図

```mermaid
classDiagram
direction LR
class GameApplication["GameApplication<br/>配布版の起動と接続"]
GameApplication : -mWindowManager
GameApplication : -mRuntimeSession
GameApplication : -mRenderer
GameApplication : +Init()
GameApplication : +WaitForNextFrame()
GameApplication : +RunFrame()
GameApplication : +Uninit()
class EditorApplication["EditorApplication<br/>エディターの起動と接続"]
EditorApplication : -mWindowManager
EditorApplication : -mEditorSession
EditorApplication : -mRenderer
EditorApplication : +Init()
EditorApplication : +WaitForNextFrame()
EditorApplication : +RunFrame()
EditorApplication : +Uninit()
class WindowManager["WindowManager<br/>Win32ウィンドウの寿命と通知"]
WindowManager : -mWindows
WindowManager : -mEvents
WindowManager : +OpenWindow(viewID, desc)
WindowManager : +PumpMessages()
WindowManager : +GetFocusedView()
class EditorSession["EditorSession<br/>編集操作と試遊の管理"]
EditorSession : -mDocument
EditorSession : -mRuntimeSession
EditorSession : +ApplyPendingEdits()
EditorSession : +UpdateFrame(input, deltaTime)
EditorSession : +ApplyPendingTransitions()
class SceneDocument["SceneDocument<br/>未保存の編集の正本"]
SceneDocument : -mData
SceneDocument : -mRevision
SceneDocument : +Apply(edit)
SceneDocument : +CreateSceneData()
class RuntimeSession["RuntimeSession<br/>実行世界とモードの管理"]
RuntimeSession : -mWorld
RuntimeSession : -mMode
RuntimeSession : +UpdateFrame(input, deltaTime)
RuntimeSession : +ApplyPendingChanges()
class SceneLoader["SceneLoader<br/>シーンの読込と中止"]
SceneLoader : -mWorker
SceneLoader : -mResult
SceneLoader : +Begin(requestID, source)
SceneLoader : +Cancel()
SceneLoader : +TakeResult()
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class GameObject["GameObject<br/>コンポーネントを組み合わせる"]
GameObject : -mComponents
GameObject : -mIsSelfActive
GameObject : +FindComponent(id)
GameObject : +FindComponents(typeID)
class Component["Component<br/>機能単位の共通契約"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
class ComponentRegistry["ComponentRegistry<br/>型IDから生成と設定を引く"]
ComponentRegistry : -mTypes
ComponentRegistry : +Register(typeInfo)
ComponentRegistry : +Find(typeID)
class AssetStore["AssetStore<br/>公開済みアセットを保持"]
AssetStore : -mPublished
AssetStore : +GetModel(id)
AssetStore : +GetClip(id)
class InputRouter["InputRouter<br/>入力を操作先に振り分ける"]
InputRouter : -mBindings
InputRouter : -mPreviousActions
InputRouter : +ResolveActions(devices, context)
InputRouter : +ResetTransitions()
class FrameBuilder["FrameBuilder<br/>描画に渡す値を収集"]
FrameBuilder : -mAssetStore
FrameBuilder : +Build(frameID, viewInputs)
class RenderFrame["RenderFrame<br/>一回の描画に使う確定データ"]
RenderFrame : +id
RenderFrame : +views
class Renderer["Renderer<br/>ビューに描画して出力する"]
Renderer : -mRenderDevice
Renderer : -mPipeline
Renderer : +Render(frame)
Renderer : +ResizeSurface(viewID, extent)
class AudioEngine["AudioEngine<br/>実機の音量と再生を管理"]
AudioEngine : -mBackend
AudioEngine : -mVoices
AudioEngine : +Submit(requests)
AudioEngine : +StopSession(sessionID)
class GameFlow["GameFlow<br/>タイトルから終了までの進行"]
GameFlow : -mState
GameFlow : -mPendingTransition
GameFlow : +ApplyEvent(event)
GameFlow : +TakeTransition()

GameApplication *-- "1" WindowManager : GameView
EditorApplication *-- "1" WindowManager : GameView と SceneView
GameApplication *-- "0..1" RuntimeSession : 実行セッション
EditorApplication *-- "0..1" EditorSession : 編集作業
EditorSession *-- "1" SceneDocument : 編集の正本
EditorSession *-- "0..1" RuntimeSession : Play中の実行
RuntimeSession *-- "0..1" World : 有効な世界
RuntimeSession *-- "1" SceneLoader : 遷移候補
RuntimeSession *-- "1" GameFlow : ゲーム進行
World *-- "0..*" GameObject
GameObject *-- "0..*" Component
GameApplication *-- "1" ComponentRegistry : 型登録
EditorApplication *-- "1" ComponentRegistry : 型登録
GameApplication *-- "1" AssetStore : 公開済みデータ
EditorApplication *-- "1" AssetStore : 公開済みデータ
GameApplication *-- "1" InputRouter : ゲーム入力
EditorApplication *-- "1" InputRouter : 編集とゲーム入力
GameApplication *-- "1" FrameBuilder : 表示を収集
EditorApplication *-- "1" FrameBuilder : 各ビューを収集
GameApplication *-- "1" Renderer : GameView の出力
EditorApplication *-- "1" Renderer : 編集と試遊の出力
FrameBuilder --> AssetStore : 提出する版を取得
FrameBuilder ..> World : 確定状態を読む
FrameBuilder ..> RenderFrame : 作成
Renderer ..> RenderFrame : 描画
GameApplication *-- "1" AudioEngine : 再生要求
EditorApplication *-- "1" AudioEngine : プレビューと再生要求
```

`GameApplication` と `EditorApplication` は構成の入口です。実行セッション1個の所有者はホストのどちらか一方です。実行世界はプラットフォームの実機入力、ImGui、レンダラー、音声ボイスを直接参照しません。全体図の `Component` はゲームオブジェクトに属する最小の共通契約で、有効状態と型・個体の識別を表します。具体型の更新、描画、保存を一つの仮想関数群に集める必要はありません。

| クラス・型 | 担当すること |
|---|---|
| [`GameApplication`](ProjectRearchitectureClassDetails.md#gameapplication) | 配布用ゲームを起動し、入力・実行セッション・描画・音声を接続する。初期シーンにタイトルを指定し、各サービスを終了順に停止する。 |
| [`EditorApplication`](ProjectRearchitectureClassDetails.md#editorapplication) | 編集用ウィンドウ、UI、入力と出力を準備し、編集セッションを起動する。制作データそのものは SceneDocument が所有する。 |
| [`WindowManager`](ProjectRearchitectureClassDetails.md#windowmanager) | アプリごとのウィンドウと `HWND` を所有し、Win32メッセージ、フォーカス、サイズ、枠なし表示を扱う。アプリケーションが入力と描画への接続を行う。 |
| [`EditorSession`](ProjectRearchitectureClassDetails.md#editorsession) | 開いている文書、選択、編集ビューを管理する。Edit の操作を文書へ、Pause 中の試行操作を対象の実行世界へ渡す。 |
| [`SceneDocument`](ProjectRearchitectureClassDetails.md#scenedocument) | 配置、親子、コンポーネント設定と未保存の変更を持つ。保存や Play に使う確定済みの制作データを取り出せるようにする。 |
| [`RuntimeSession`](ProjectRearchitectureClassDetails.md#runtimesession) | 実行世界を所有し、Play、Pause、Resume、Stop、シーン遷移の要求をフレーム境界で裁定する。 |
| [`SceneLoader`](ProjectRearchitectureClassDetails.md#sceneloader) | ワーカーで準備したシーン候補を要求IDと対応付け、進捗・完了・失敗を実行セッションに返す。有効化の判断は実行セッションに任せる。 |
| [`World`](ProjectRearchitectureClassDetails.md#world) | オブジェクト・階層・物理・ナビなどの所属先。構造変更の確定時点と、ハンドルを解決できる範囲を定める。 |
| [`GameObject`](ProjectRearchitectureClassDetails.md#gameobject) | 一つの対象の識別子とアクティブ状態を持ち、その対象に属するコンポーネントを所有する。各機能の状態と振る舞いはコンポーネントや担当システムに置く。 |
| [`Component`](ProjectRearchitectureClassDetails.md#component) | 具体的な機能をオブジェクトに付けるための識別と有効状態を表す。機能ごとの設定と実行値は具体型が持つ。 |
| [`ComponentRegistry`](ProjectRearchitectureClassDetails.md#componentregistry) | 保存用の型IDを生成方法、設定項目、追加制約へ対応付ける。Inspector と読込処理が同じ型定義を使えるようにする。 |
| [`AssetStore`](ProjectRearchitectureClassDetails.md#assetstore) | 安定したアセットIDから検証・公開済みの版を取得できるようにし、使用中の版の寿命を管理する。GPUキャッシュは描画側が持つ。 |
| [`InputRouter`](ProjectRearchitectureClassDetails.md#inputrouter) | 入力の生状態を、フォーカス・モード・操作マップに応じてゲーム、メニュー、SceneView の操作へ変換する。 |
| [`FrameBuilder`](ProjectRearchitectureClassDetails.md#framebuilder) | 確定した世界の状態とビュー設定から、変換、姿勢、ライト、描画対象、UI を収集して描画フレームを作る。 |
| [`RenderFrame`](ProjectRearchitectureClassDetails.md#renderframe) | その描画に用いるビューと骨姿勢の版をまとめ、影・本体・複数ビューが同じ時点の値を参照できるようにする。 |
| [`Renderer`](ProjectRearchitectureClassDetails.md#renderer) | 描画フレームを受け取り、ビューごとの出力面と描画パイプラインを使って描画する。 |
| [`AudioEngine`](ProjectRearchitectureClassDetails.md#audioengine) | セッション付きの再生要求からボイスを作り、音量、ループ、BGM フェード、Pause・Stop の停止対象を管理する。 |
| [`GameFlow`](ProjectRearchitectureClassDetails.md#gameflow) | タイトル、ロード、起床、プレイ、死亡、クリア、再試行の状態を進め、操作権限と画面遷移の要求を決める。 |

## 2. 世界とコンポーネント

```mermaid
classDiagram
direction LR
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class GameObject["GameObject<br/>コンポーネントを組み合わせる"]
GameObject : -mComponents
GameObject : -mIsSelfActive
GameObject : +FindComponent(id)
GameObject : +FindComponents(typeID)
class Component["Component<br/>機能単位の共通契約"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
<<abstract>> Component
class ObjectHandle["ObjectHandle<br/>世界を指定するオブジェクト参照"]
ObjectHandle : +worldID
ObjectHandle : +objectID
<<datatype>> ObjectHandle
class ComponentHandle["ComponentHandle<br/>取り付けた機能の個体参照"]
ComponentHandle : +object
ComponentHandle : +componentID
<<datatype>> ComponentHandle
class WorldHierarchy["WorldHierarchy<br/>親子関係の正本"]
WorldHierarchy : -mParentByChild
WorldHierarchy : -mChildrenByParent
WorldHierarchy : +GetParent(childID)
WorldHierarchy : +GetChildren(parentID)
class WorldChangeQueue["WorldChangeQueue<br/>構造変更の保留"]
WorldChangeQueue : -mPendingChanges
WorldChangeQueue : +RequestCreate(data)
WorldChangeQueue : +RequestDestroy(handle)
class TransformComponent["TransformComponent<br/>3Dのローカル変換"]
TransformComponent : -mLocalTransform
TransformComponent : +GetLocalTransform()
TransformComponent : +SetLocalTransform(transform)
class RectTransformComponent["RectTransformComponent<br/>UIのローカル配置"]
RectTransformComponent : -mLayout
RectTransformComponent : +GetLayout()
RectTransformComponent : +SetLayout(layout)
class ComponentRegistry["ComponentRegistry<br/>型IDから生成と設定を引く"]
ComponentRegistry : -mTypes
ComponentRegistry : +Register(typeInfo)
ComponentRegistry : +Find(typeID)
class ComponentTypeInfo["ComponentTypeInfo<br/>型ごとの登録情報"]
ComponentTypeInfo : +typeID
ComponentTypeInfo : +multiplicity
<<datatype>> ComponentTypeInfo

World *-- "0..*" GameObject : 所有
World *-- "1" WorldHierarchy : 親子関係の正本
World *-- "1" WorldChangeQueue : 変更要求
World ..> ObjectHandle : 所属と世代を検証
World ..> ComponentHandle : 個体を解決
GameObject *-- "0..*" Component : 組み合わせ
ComponentHandle *-- "1" ObjectHandle : 所属オブジェクト
Component <|-- TransformComponent
Component <|-- RectTransformComponent
ComponentRegistry *-- "0..*" ComponentTypeInfo
```

`WorldHierarchy` の親子リンクはIDの関係です。子の実体は `World` が所有します。3Dのローカル変換は `TransformComponent`、UIの配置は `RectTransformComponent` が持ちます。同じ型を複数追加できる場合は `ComponentId` で区別し、一つに制限する型では登録情報から制約を検証します。削除要求を確定すると参照を解決できなくなり、その後に登録解除と資源の解放を行います。更新ループに持ち込む借用参照は、変更確定前の有効な区間でだけ使います。

| クラス・型 | 担当すること |
|---|---|
| [`ObjectHandle`](ProjectRearchitectureClassDetails.md#objecthandle) | 世界ID、オブジェクトID、世代を一緒に持つ。解決時に同じ世界・同じ世代かを確かめる。 |
| [`ComponentHandle`](ProjectRearchitectureClassDetails.md#componenthandle) | 所有者の ObjectHandle とコンポーネントIDを持つ。同じ型が複数付いていても、対象の個体を区別できる。 |
| [`WorldHierarchy`](ProjectRearchitectureClassDetails.md#worldhierarchy) | 親子のIDと関連を管理し、参照解決と親変更を扱う。子オブジェクトの実体は World が所有する。 |
| [`WorldChangeQueue`](ProjectRearchitectureClassDetails.md#worldchangequeue) | オブジェクト生成・破棄とコンポーネントの追加・削除要求を一時保持する。World が安全な時点で要求を確定する。 |
| [`TransformComponent`](ProjectRearchitectureClassDetails.md#transformcomponent) | オブジェクトのローカル位置、回転、スケールを持つ。親子リンクは WorldHierarchy の情報を使う。 |
| [`RectTransformComponent`](ProjectRearchitectureClassDetails.md#recttransformcomponent) | アンカー、画面内の位置・大きさを持つ。UI の親子関係を使って配置を解決する。 |
| [`ComponentTypeInfo`](ProjectRearchitectureClassDetails.md#componenttypeinfo) | 保存型ID、設定スキーマ、同型の追加個数など、型全体で共通の制約を記述する。 |

## 3. シーン遷移、編集文書、Prefab

```mermaid
classDiagram
direction TB
class EditorSession["EditorSession<br/>編集操作と試遊の管理"]
EditorSession : -mDocument
EditorSession : -mRuntimeSession
EditorSession : +ApplyPendingEdits()
EditorSession : +UpdateFrame(input, deltaTime)
EditorSession : +ApplyPendingTransitions()
class Inspector["Inspector<br/>選択対象の設定を表示"]
Inspector : -mComponentRegistry
Inspector : +Draw(view)
class EditorCommand["EditorCommand<br/>対象と変更内容を表す"]
EditorCommand : +target
EditorCommand : +edit
class SceneDocument["SceneDocument<br/>未保存の編集の正本"]
SceneDocument : -mData
SceneDocument : -mRevision
SceneDocument : +Apply(edit)
SceneDocument : +CreateSceneData()
class SceneData["SceneData<br/>シーンの構成を渡すデータ"]
SceneData : +version
SceneData : +sceneID
<<datatype>> SceneData
class ObjectData["ObjectData<br/>一つの配置と親IDの設定"]
ObjectData : +uuid
ObjectData : +parentUUID
<<datatype>> ObjectData
class ComponentData["ComponentData<br/>一つの機能の保存設定"]
ComponentData : +typeID
ComponentData : +localID
<<datatype>> ComponentData
class PrefabData["PrefabData<br/>再利用するオブジェクト階層"]
PrefabData : +version
PrefabData : +prefabID
<<datatype>> PrefabData
class PrefabInstanceData["PrefabInstanceData<br/>配置先の対応と上書き"]
PrefabInstanceData : +prefabID
PrefabInstanceData : +objectMapping
<<datatype>> PrefabInstanceData
class SceneCodec["SceneCodec<br/>シーン形式の読み書き"]
SceneCodec : -mComponentRegistry
SceneCodec : +Read(file)
SceneCodec : +Write(file, data)
class PrefabResolver["PrefabResolver<br/>配置と上書きを解決"]
PrefabResolver : +Resolve(prefab, instance)
class LegacySceneConverter["LegacySceneConverter<br/>従来の保存形式を変換"]
LegacySceneConverter : -mComponentRegistry
LegacySceneConverter : -mLegacyAssetMapping
LegacySceneConverter : +Convert(legacyFile)
class ComponentRegistry["ComponentRegistry<br/>型IDから生成と設定を引く"]
ComponentRegistry : -mTypes
ComponentRegistry : +Register(typeInfo)
ComponentRegistry : +Find(typeID)
class RuntimeSession["RuntimeSession<br/>実行世界とモードの管理"]
RuntimeSession : -mWorld
RuntimeSession : -mMode
RuntimeSession : +UpdateFrame(input, deltaTime)
RuntimeSession : +ApplyPendingChanges()
class SceneLoader["SceneLoader<br/>シーンの読込と中止"]
SceneLoader : -mWorker
SceneLoader : -mResult
SceneLoader : +Begin(requestID, source)
SceneLoader : +Cancel()
SceneLoader : +TakeResult()
class PreparedScene["PreparedScene<br/>公開前のシーン候補"]
PreparedScene : +requestID
PreparedScene : +data
<<datatype>> PreparedScene
class WorldBuilder["WorldBuilder<br/>配置と初期化を確定"]
WorldBuilder : -mComponentRegistry
WorldBuilder : -mPrefabResolver
WorldBuilder : +Build(prepared, worldID)
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()

EditorSession *-- "1" SceneDocument
EditorSession *-- "1" Inspector
EditorSession *-- "0..1" RuntimeSession
Inspector ..> EditorCommand : 変更を要求
Inspector ..> ComponentRegistry : 設定項目と制約
EditorSession ..> EditorCommand : 実行先を選択
SceneDocument *-- "1" SceneData : 制作値
SceneData *-- "0..*" ObjectData
ObjectData *-- "0..*" ComponentData
ObjectData *-- "0..1" PrefabInstanceData
PrefabData *-- "0..*" ObjectData : 局所IDの階層
PrefabInstanceData ..> PrefabData : アセットIDで特定
PrefabResolver ..> SceneData : 参照と上書きを解決
PrefabResolver ..> PrefabData
SceneCodec ..> SceneData
SceneCodec ..> ComponentRegistry : 保存型と既定値
LegacySceneConverter ..> SceneData : 移行出力
RuntimeSession *-- "1" SceneLoader
RuntimeSession *-- "0..1" World : 公開済み
RuntimeSession --> WorldBuilder : 構成元から借用
SceneLoader *-- "0..1" PreparedScene : 有効化待ち
SceneLoader --> SceneCodec : 読込を借用
PreparedScene *-- "1" SceneData : 候補の値
WorldBuilder ..> PreparedScene
WorldBuilder --> ComponentRegistry : 保存型と生成方法を借用
WorldBuilder --> PrefabResolver : Prefab 解決を借用
WorldBuilder ..> World : 配置と登録
```

`SceneDocument` は未保存値を含む制作データの正本です。Play では確定した `SceneData` から別の実行世界を構築します。Pause の操作先は実行世界、Stop 後に復帰する先は保持した編集文書です。`SceneLoader` の準備結果は読み取り・検証済みの値で、物理・描画・音声の実行登録は `WorldBuilder` が配置と参照解決の後に行います。候補の所有は受け渡し時に移り、Stop または別の遷移で対象外となった要求IDは公開しません。旧 JSON の変換は移行用の入口です。 [移植計画](ProjectRearchitecturePlan.md#移植計画)

| クラス・型 | 担当すること |
|---|---|
| [`Inspector`](ProjectRearchitectureClassDetails.md#inspector) | 型の登録情報に従って設定項目を表示し、値の変更や追加・削除を EditorCommand にする。 |
| [`EditorCommand`](ProjectRearchitectureClassDetails.md#editorcommand) | 追加、削除、値の変更などの要求と対象IDを値として携える。EditorSession が対象文書または実行世界への適用を決める。 |
| [`SceneData`](ProjectRearchitectureClassDetails.md#scenedata) | スキーマの版とオブジェクトの構成を持ち、保存・読み込み・実行世界の構築の境界を渡る。 |
| [`ObjectData`](ProjectRearchitectureClassDetails.md#objectdata) | 制作UUID、親UUID、アクティブ状態とコンポーネントの設定を持つ。実行時のハンドルとは別に扱う。 |
| [`ComponentData`](ProjectRearchitectureClassDetails.md#componentdata) | 保存型ID、個体を示すローカルIDとプロパティ値を持つ。ロード時に具体型を生成する入力になる。 |
| [`PrefabData`](ProjectRearchitectureClassDetails.md#prefabdata) | Prefab のアセットIDと、局所IDで記述した階層・初期値を持つ。 |
| [`PrefabInstanceData`](ProjectRearchitectureClassDetails.md#prefabinstancedata) | Prefab のID、局所IDとシーン内UUIDの対応、配置ごとの上書きを保持する。 |
| [`SceneCodec`](ProjectRearchitectureClassDetails.md#scenecodec) | JSONを型付きの SceneData へ読み込み、検証済みの SceneData を書き出す。型情報で既定値と参照を検証する。 |
| [`PrefabResolver`](ProjectRearchitectureClassDetails.md#prefabresolver) | Prefab の局所IDを配置先に対応付け、親子やコンポーネント参照を張り直し、インスタンス固有の値を適用する。 |
| [`LegacySceneConverter`](ProjectRearchitectureClassDetails.md#legacysceneconverter) | 旧形式の型名・既定値・参照を読み、新しい SceneData の意味へ変換する。変換の対象を移行ツール側に置く。 |
| [`PreparedScene`](ProjectRearchitectureClassDetails.md#preparedscene) | 読み取り・検証を済ませた SceneData と元のロード要求IDを持つ。まだ実行中の世界には登録されていない。 |
| [`WorldBuilder`](ProjectRearchitectureClassDetails.md#worldbuilder) | 準備済みのシーンから全オブジェクトを配置し、参照解決、コンポーネント初期化、必要なサービスへの登録を済ませて実行世界を作る。 |

## 4. 入力、プレイヤー、操作対象とゲーム進行

```mermaid
classDiagram
direction TB
class InputDeviceState["InputDeviceState<br/>採取したボタンや軸の値"]
InputDeviceState : +deviceID
InputDeviceState : +buttons
<<datatype>> InputDeviceState
class InputRouter["InputRouter<br/>入力を操作先に振り分ける"]
InputRouter : -mBindings
InputRouter : -mPreviousActions
InputRouter : +ResolveActions(devices, context)
InputRouter : +ResetTransitions()
class InputFrame["InputFrame<br/>一回の更新に渡す操作"]
InputFrame : +frameID
InputFrame : +actions
<<datatype>> InputFrame
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class Component["Component<br/>機能単位の共通契約"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
class CharacterMotorComponent["CharacterMotorComponent<br/>移動する個体の状態"]
CharacterMotorComponent : -mVelocity
CharacterMotorComponent : -mSettings
CharacterMotorComponent : +GetVelocity()
CharacterMotorComponent : +GetPosture()
class PlayerInteractionComponent["PlayerInteractionComponent<br/>プレイヤーが操作中の対象"]
PlayerInteractionComponent : -mTarget
PlayerInteractionComponent : -mPhase
PlayerInteractionComponent : +GetTarget()
PlayerInteractionComponent : +GetPhase()
class PlayerHealthComponent["PlayerHealthComponent<br/>体力と生死の状態"]
PlayerHealthComponent : -mHealth
PlayerHealthComponent : -mMaxHealth
PlayerHealthComponent : +GetHealth()
PlayerHealthComponent : +IsDead()
class InventoryComponent["InventoryComponent<br/>所持品と使用スロット"]
InventoryComponent : -mItems
InventoryComponent : -mSelectedSlot
InventoryComponent : +TryAdd(item)
InventoryComponent : +Remove(item)
class ItemComponent["ItemComponent<br/>アイテムに共通する状態"]
ItemComponent : -mDefinitionID
ItemComponent : -mHolder
ItemComponent : +GetDefinitionID()
ItemComponent : +GetHolder()
class DoorComponent["DoorComponent<br/>扉の開閉と施錠"]
DoorComponent : -mSettings
DoorComponent : -mAngle
DoorComponent : +TryOpen(operation)
DoorComponent : +Update(deltaTime)
class BarricadeComponent["BarricadeComponent<br/>板の解除状態と長押し進捗"]
BarricadeComponent : -mDoor
BarricadeComponent : -mPlanks
BarricadeComponent : +CanBegin(context)
BarricadeComponent : +Begin(interactor)
class BottleComponent["BottleComponent<br/>瓶の投擲と破砕"]
BottleComponent : -mSettings
BottleComponent : -mState
BottleComponent : +Launch(velocity)
BottleComponent : +ApplyFlightResult(result)
class LightSwitchComponent["LightSwitchComponent<br/>操作で照明の状態を変える"]
LightSwitchComponent : -mTargetLights
LightSwitchComponent : +Toggle(world)
class CameraComponent["CameraComponent<br/>視点と投影の設定"]
CameraComponent : -mProjection
CameraComponent : +GetProjection()
CameraComponent : +MakeView(worldTransform, extent)
class InteractionSystem["InteractionSystem<br/>対象を選び操作を振り分ける"]
InteractionSystem : +FindTarget(world, query)
InteractionSystem : +AdvanceInteraction(world, input, deltaTime)
class CharacterMovementSystem["CharacterMovementSystem<br/>接触を解決して移動する"]
CharacterMovementSystem : +Update(world, input, deltaTime)
class GameFlow["GameFlow<br/>タイトルから終了までの進行"]
GameFlow : -mState
GameFlow : -mPendingTransition
GameFlow : +ApplyEvent(event)
GameFlow : +TakeTransition()
class RuntimeSession["RuntimeSession<br/>実行世界とモードの管理"]
RuntimeSession : -mWorld
RuntimeSession : -mMode
RuntimeSession : +UpdateFrame(input, deltaTime)
RuntimeSession : +ApplyPendingChanges()
class GameEvent["GameEvent<br/>進行に使うゲーム内の通知"]
GameEvent : +kind
GameEvent : +source
<<datatype>> GameEvent
class UIModel["UIModel<br/>HUDや画面に必要な表示値"]
UIModel : +widgets
UIModel : +interactionPrompt
<<datatype>> UIModel
class UIViewBuilder["UIViewBuilder<br/>ゲーム状態から表示値を作る"]
UIViewBuilder : +Build(world, flowState)

InputRouter ..> InputDeviceState : デバイス入力
InputRouter ..> InputFrame : モード別の操作
CharacterMovementSystem ..> InputFrame
CharacterMovementSystem ..> World
CharacterMovementSystem ..> CharacterMotorComponent
InteractionSystem ..> InputFrame
InteractionSystem ..> World
InteractionSystem ..> PlayerInteractionComponent : 対象と操作状態
InteractionSystem ..> InventoryComponent : 使用できる所持品
InteractionSystem ..> DoorComponent : 開閉
InteractionSystem ..> BarricadeComponent : 長押し解除
InteractionSystem ..> ItemComponent : 拾うと使う
InteractionSystem ..> LightSwitchComponent : 点灯切替
RuntimeSession *-- "1" GameFlow
GameFlow ..> GameEvent : 開始、死亡、クリア
GameFlow ..> PlayerHealthComponent : 状態確認
UIViewBuilder ..> GameFlow : 画面の状態
UIViewBuilder ..> InteractionSystem : 表示する対象と進捗
UIViewBuilder ..> UIModel : 表示用の値
Component <|-- CharacterMotorComponent
Component <|-- PlayerInteractionComponent
Component <|-- PlayerHealthComponent
Component <|-- InventoryComponent
Component <|-- ItemComponent
Component <|-- DoorComponent
Component <|-- BarricadeComponent
Component <|-- BottleComponent
Component <|-- LightSwitchComponent
Component <|-- CameraComponent
```

`ItemComponent` はアイテムとしての共通設定と所持状態、`BottleComponent` は瓶の投擲と破砕の状態です。同じオブジェクトへ両方を付けられます。扉と板、ライトとスイッチも、オブジェクト間・コンポーネント間の参照で構成します。ロッカー、通気口、机、時計、テレビ、ライターなどは同じ操作経路に個別の振る舞いを接続します。`GameFlow` がタイトル、ロード、起床、死亡、クリア、再試行の進行と操作権限を決め、カメラとUIに観測できる状態を渡します。

| クラス・型 | 担当すること |
|---|---|
| [`InputDeviceState`](ProjectRearchitectureClassDetails.md#inputdevicestate) | キーボード、マウス、ゲームパッドの採取結果を持つ。ゲーム上の「移動」「操作」などへの割り当ては InputRouter が決める。 |
| [`InputFrame`](ProjectRearchitectureClassDetails.md#inputframe) | 操作に変換した押下、解放、保持、軸の値を持ち、その更新の入力としてシステムに渡る。 |
| [`CharacterMotorComponent`](ProjectRearchitectureClassDetails.md#charactermotorcomponent) | 速度、姿勢、移動に必要な設定と結果を保持する。衝突を使う移動計算は CharacterMovementSystem が実行する。 |
| [`PlayerInteractionComponent`](ProjectRearchitectureClassDetails.md#playerinteractioncomponent) | 注視・選択した対象へのハンドルと操作の状態を持つ。進捗の正本は長押し対象など各仕掛けが持つ。 |
| [`PlayerHealthComponent`](ProjectRearchitectureClassDetails.md#playerhealthcomponent) | 体力、回復・ダメージの結果、生死を保持する。死亡後の画面や進行の切り替えは GameFlow が担当する。 |
| [`InventoryComponent`](ProjectRearchitectureClassDetails.md#inventorycomponent) | 所持しているアイテム、選択スロット、使用に必要な状態を保持する。 |
| [`ItemComponent`](ProjectRearchitectureClassDetails.md#itemcomponent) | 拾う・持つ・使うのに共通する設定と所持状態を持つ。瓶や回復など個別の効果は対応するコンポーネントが担当する。 |
| [`DoorComponent`](ProjectRearchitectureClassDetails.md#doorcomponent) | 扉の角度、施錠、開閉規則を担当する。接触や操作の結果を更新し、確定した状態を表示や通行に使えるようにする。 |
| [`BarricadeComponent`](ProjectRearchitectureClassDetails.md#barricadecomponent) | 板の本数、必要なアイテム、解除済みの板、長押しの進捗を管理する。解除が完了した結果を扉側へ伝える。 |
| [`BottleComponent`](ProjectRearchitectureClassDetails.md#bottlecomponent) | 飛行中かどうか、投擲と破砕の状態を持つ。破砕が確定した時点で音と粒子の発生に必要な結果を出す。 |
| [`LightSwitchComponent`](ProjectRearchitectureClassDetails.md#lightswitchcomponent) | 参照した照明や回路への切替を扱う。見た目の点灯状態は確定した切替結果を使う。 |
| [`CameraComponent`](ProjectRearchitectureClassDetails.md#cameracomponent) | カメラ固有の投影設定と、ビューを組み立てるための視点データを持つ。各ウィンドウでどの視点を使うかはホストが選ぶ。 |
| [`InteractionSystem`](ProjectRearchitectureClassDetails.md#interactionsystem) | 入力と世界への照会から操作対象を決め、開始・継続・中断を該当の仕掛けに渡す。対象固有の成功条件は各機能が判断する。 |
| [`CharacterMovementSystem`](ProjectRearchitectureClassDetails.md#charactermovementsystem) | 入力または移動目標と形状を使い、物理への照会から実際の移動量、姿勢、接触結果を確定する。 |
| [`GameEvent`](ProjectRearchitectureClassDetails.md#gameevent) | 死亡やクリアなど世界で確定した事実を値で伝える。受け取った GameFlow が状態遷移を判断する。 |
| [`UIModel`](ProjectRearchitectureClassDetails.md#uimodel) | 進捗、アイテム、説明、画面の状態を表示向けにまとめる。ゲームの体力や解除進捗は所有元から取得する。 |
| [`UIViewBuilder`](ProjectRearchitectureClassDetails.md#uiviewbuilder) | 進行状態、対象、操作の進捗から、その画面で必要な UIModel を組み立てる。 |

## 5. 物理、ナビゲーション、敵AI

```mermaid
classDiagram
direction LR
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class PhysicsWorld["PhysicsWorld<br/>世界ごとの衝突と形状照会"]
PhysicsWorld : -mBroadphase
PhysicsWorld : -mRegisteredColliders
PhysicsWorld : +Register(handle, collider)
PhysicsWorld : +Update(handle, collider)
class NavigationWorld["NavigationWorld<br/>世界ごとの通行状態と経路照会"]
NavigationWorld : -mAsset
NavigationWorld : -mQuery
NavigationWorld : +Bind(asset)
NavigationWorld : +FindPath(query)
class NavMeshAsset["NavMeshAsset<br/>ベイク済みの通行形状"]
NavMeshAsset : +id
NavMeshAsset : +version
class NavMeshBaker["NavMeshBaker<br/>形状からナビを生成"]
NavMeshBaker : +Bake(geometry, settings)
class Component["Component<br/>機能単位の共通契約"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
class ColliderComponent["ColliderComponent<br/>衝突形状と判定の設定"]
ColliderComponent : -mShape
ColliderComponent : -mLayer
ColliderComponent : +GetShape()
ColliderComponent : +GetLayer()
class NavObstacleComponent["NavObstacleComponent<br/>通行を変える障害物の設定"]
NavObstacleComponent : -mObstacleID
NavObstacleComponent : -mSettings
NavObstacleComponent : +GetObstacleID()
NavObstacleComponent : +IsBlocked()
class NavAgentComponent["NavAgentComponent<br/>エージェントごとの経路状態"]
NavAgentComponent : -mDestination
NavAgentComponent : -mPath
NavAgentComponent : +SetDestination(position)
NavAgentComponent : +SetPath(path, revision)
class CharacterMovementSystem["CharacterMovementSystem<br/>接触を解決して移動する"]
CharacterMovementSystem : +Update(world, input, deltaTime)
class EnemyAISystem["EnemyAISystem<br/>知覚から敵の行動を決める"]
EnemyAISystem : +Update(world, deltaTime)
class EnemyAIComponent["EnemyAIComponent<br/>敵ごとのAI状態を保持"]
EnemyAIComponent : -mState
EnemyAIComponent : -mBlackboard
EnemyAIComponent : +GetState()
EnemyAIComponent : +ChangeState(state)
class EnemyBlackboard["EnemyBlackboard<br/>敵の疑念と知覚の記憶"]
EnemyBlackboard : +target
EnemyBlackboard : +lastSeenPosition
class PerceptionSystem["PerceptionSystem<br/>視界と物音を評価する"]
PerceptionSystem : +Evaluate(world, observer)
class VisionComponent["VisionComponent<br/>敵の視界の設定"]
VisionComponent : -mSettings
VisionComponent : +GetSettings()
VisionComponent : +SetSettings(settings)
class HearingComponent["HearingComponent<br/>敵の聴取の設定"]
HearingComponent : -mSettings
HearingComponent : +GetSettings()
HearingComponent : +SetSettings(settings)
class PatrolRouteComponent["PatrolRouteComponent<br/>巡回地点と順番"]
PatrolRouteComponent : -mPoints
PatrolRouteComponent : -mIsLooping
PatrolRouteComponent : +GetPoints()
PatrolRouteComponent : +IsLooping()
class PeekPointComponent["PeekPointComponent<br/>覗ける地点と姿勢の設定"]
PeekPointComponent : -mSettings
PeekPointComponent : +GetSettings()
class EnemyAttackComponent["EnemyAttackComponent<br/>敵の攻撃状態と設定"]
EnemyAttackComponent : -mSettings
EnemyAttackComponent : -mState
EnemyAttackComponent : +BeginAttack()
EnemyAttackComponent : +AdvanceAttack(deltaTime, context)
class SoundEventBuffer["SoundEventBuffer<br/>物音を世界内に蓄える"]
SoundEventBuffer : -mEvents
SoundEventBuffer : +Emit(event)
SoundEventBuffer : +ReadForStep()

World *-- "1" PhysicsWorld
World *-- "1" NavigationWorld
World *-- "1" SoundEventBuffer
PhysicsWorld ..> ColliderComponent : 形状を登録
NavigationWorld --> NavMeshAsset : 不変のベイク結果
NavigationWorld ..> NavObstacleComponent : 通行状態を更新
NavMeshBaker ..> NavMeshAsset : 生成
CharacterMovementSystem ..> PhysicsWorld : 移動と接触
CharacterMovementSystem ..> NavigationWorld : 歩行経路
CharacterMovementSystem ..> NavAgentComponent : 移動先
EnemyAISystem ..> EnemyAIComponent : 意思決定
EnemyAIComponent *-- "1" EnemyBlackboard : 記憶と疑念
EnemyAISystem ..> PerceptionSystem : 知覚結果
EnemyAISystem ..> NavigationWorld : 目的地の候補
EnemyAISystem ..> PatrolRouteComponent
EnemyAISystem ..> PeekPointComponent
EnemyAISystem ..> EnemyAttackComponent : 攻撃を進める
PerceptionSystem ..> VisionComponent : 視界条件
PerceptionSystem ..> HearingComponent : 聴取条件
PerceptionSystem ..> PhysicsWorld : 遮蔽物の照会
PerceptionSystem ..> SoundEventBuffer : 物音
Component <|-- ColliderComponent
Component <|-- NavObstacleComponent
Component <|-- NavAgentComponent
Component <|-- EnemyAIComponent
Component <|-- VisionComponent
Component <|-- HearingComponent
Component <|-- PatrolRouteComponent
Component <|-- PeekPointComponent
Component <|-- EnemyAttackComponent
```

`PhysicsWorld` と `NavigationWorld` は所属世界の登録・問い合わせを受け持ちます。ランタイムの通行状態とベイク済みの `NavMeshAsset` を分けます。箱・カプセル・メッシュは `ColliderShape` の具体形状です。形状の実装は、対応できる問い合わせ、接触の意味、戻り値を契約にそろえます。敵の発見・接触・物音の優先順位、巡回・調理・捜索・覗き・攻撃は `EnemyAISystem` 側に置き、描画の有無で判断が変わらないようにします。

| クラス・型 | 担当すること |
|---|---|
| [`PhysicsWorld`](ProjectRearchitectureClassDetails.md#physicsworld) | 登録された形状を管理し、Raycast、Sweep、Overlap などの問い合わせをその世界の対象に絞って実行する。 |
| [`NavigationWorld`](ProjectRearchitectureClassDetails.md#navigationworld) | 確定済み NavMesh を読み、動的な通行状態を世界ごとに更新して経路を返す。 |
| [`NavMeshAsset`](ProjectRearchitectureClassDetails.md#navmeshasset) | 経路探索に使う読み取り専用の地形・タイルデータを持つ。実行中の障害物フラグは NavigationWorld が持つ。 |
| [`NavMeshBaker`](ProjectRearchitectureClassDetails.md#navmeshbaker) | 編集・制作側の入力形状と設定から、保存可能な NavMeshAsset を作る。 |
| [`ColliderComponent`](ProjectRearchitectureClassDetails.md#collidercomponent) | 箱・カプセル・メッシュなどの形状と照会時の条件を持つ。照会の実行と登録一覧は PhysicsWorld が担当する。 |
| [`NavObstacleComponent`](ProjectRearchitectureClassDetails.md#navobstaclecomponent) | 世界に登録する障害物の識別・体積・状態を持つ。実際の通行フラグと経路照会の管理は NavigationWorld が行う。 |
| [`NavAgentComponent`](ProjectRearchitectureClassDetails.md#navagentcomponent) | 現在の目的地、得られた経路、再探索に必要な状態を保持する。 |
| [`EnemyAISystem`](ProjectRearchitectureClassDetails.md#enemyaisystem) | 視聴覚・接触・記憶を基に、巡回・捜索・追跡・攻撃などの状態と次の行動を決める。 |
| [`EnemyAIComponent`](ProjectRearchitectureClassDetails.md#enemyaicomponent) | 敵の現在の行動状態と EnemyBlackboard を所有する。意思決定の順序とルールは EnemyAISystem で扱う。 |
| [`EnemyBlackboard`](ProjectRearchitectureClassDetails.md#enemyblackboard) | 最後に見聞きした位置、疑念、検知結果など、次の意思決定に引き継ぐ情報を持つ。 |
| [`PerceptionSystem`](ProjectRearchitectureClassDetails.md#perceptionsystem) | センサーの設定、遮蔽物の照会、物音を使って、敵がいま得られる知覚結果を作る。 |
| [`VisionComponent`](ProjectRearchitectureClassDetails.md#visioncomponent) | 視野角・距離・視点に関する条件を持つ。対象が見えるかは PerceptionSystem が照会する。 |
| [`HearingComponent`](ProjectRearchitectureClassDetails.md#hearingcomponent) | 敵ごとの聴取条件を持つ。物音の発生は世界の SoundEventBuffer から受ける。 |
| [`PatrolRouteComponent`](ProjectRearchitectureClassDetails.md#patrolroutecomponent) | 巡回する地点の参照と順番を保持する。次に巡回するかどうかは EnemyAISystem が判断する。 |
| [`PeekPointComponent`](ProjectRearchitectureClassDetails.md#peekpointcomponent) | 覗きに使える位置、向き、姿勢や候補条件を保持する。 |
| [`EnemyAttackComponent`](ProjectRearchitectureClassDetails.md#enemyattackcomponent) | 攻撃範囲、発生時刻、進行状態を保持する。命中・効果の結果をゲーム内処理に渡す。 |
| [`SoundEventBuffer`](ProjectRearchitectureClassDetails.md#soundeventbuffer) | 発生源と位置を含むゲーム内の物音を、その世界の知覚処理が読む区間だけ保持する。 |

## 6. アセット、アニメーション、モデルと描画

```mermaid
classDiagram
direction TB
class AssetStore["AssetStore<br/>公開済みアセットを保持"]
AssetStore : -mPublished
AssetStore : +GetModel(id)
AssetStore : +GetClip(id)
class ModelImporter["ModelImporter<br/>元モデルをCPUデータに変換"]
ModelImporter : +Import(file, settings)
class ModelAsset["ModelAsset<br/>モデルの構成と素材参照"]
ModelAsset : +id
ModelAsset : +version
class MeshData["MeshData<br/>頂点と面のCPUデータ"]
MeshData : +vertices
MeshData : +indices
class MaterialAsset["MaterialAsset<br/>共有する素材の規定値"]
MaterialAsset : +id
MaterialAsset : +version
class SkeletonAsset["SkeletonAsset<br/>骨階層と基準姿勢"]
SkeletonAsset : +joints
SkeletonAsset : +jointByName
class AnimationClipAsset["AnimationClipAsset<br/>アニメーションの元データ"]
AnimationClipAsset : +id
AnimationClipAsset : +version
class Component["Component<br/>機能単位の共通契約"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
class AnimatorComponent["AnimatorComponent<br/>個体ごとの再生状態"]
AnimatorComponent : -mPlayback
AnimatorComponent : -mPose
AnimatorComponent : +Play(clipID, settings)
AnimatorComponent : +Stop()
class MeshRenderComponent["MeshRenderComponent<br/>個体が表示するモデルと素材"]
MeshRenderComponent : -mModelID
MeshRenderComponent : -mMaterialOverrides
MeshRenderComponent : +GetModelID()
MeshRenderComponent : +SetModelID(modelID)
class Pose["Pose<br/>世界内で確定した骨姿勢"]
Pose : +version
Pose : +jointWorldMatrices
class AnimationSystem["AnimationSystem<br/>姿勢とイベントを評価する"]
AnimationSystem : +Advance(world, deltaTime)
AnimationSystem : +EvaluatePose(world, assets)
class FrameBuilder["FrameBuilder<br/>描画に渡す値を収集"]
FrameBuilder : -mAssetStore
FrameBuilder : +Build(frameID, viewInputs)
class RenderFrame["RenderFrame<br/>一回の描画に使う確定データ"]
RenderFrame : +id
RenderFrame : +views
<<datatype>> RenderFrame
class PoseSnapshot["PoseSnapshot<br/>描画中に参照する骨姿勢"]
PoseSnapshot : +version
PoseSnapshot : +skinningMatrices
<<datatype>> PoseSnapshot
class ViewFrame["ViewFrame<br/>ビュー別の確定描画データ"]
ViewFrame : +viewID
ViewFrame : +camera
<<datatype>> ViewFrame
class DrawItem["DrawItem<br/>一つの描画提出項目"]
DrawItem : +model
DrawItem : +worldMatrix
<<datatype>> DrawItem
class Renderer["Renderer<br/>ビューに描画して出力する"]
Renderer : -mRenderDevice
Renderer : -mPipeline
Renderer : +Render(frame)
Renderer : +ResizeSurface(viewID, extent)
class RenderPipeline["RenderPipeline<br/>描画パスの順序と合成"]
RenderPipeline : -mTextRenderer
RenderPipeline : -mPostProcess
RenderPipeline : +Init(renderDevice)
RenderPipeline : +RenderShadows(frame, renderDevice)
class RenderDevice["RenderDevice<br/>デバイスと共有GPU資源"]
RenderDevice : -mDevice
RenderDevice : -mContext
RenderDevice : +Init()
RenderDevice : +GetDevice()
class GpuAssetCache["GpuAssetCache<br/>版ごとのGPU資源を再利用"]
GpuAssetCache : -mResources
GpuAssetCache : +Find(key)
GpuAssetCache : +EnsureModel(model, device)
class ViewSurface["ViewSurface<br/>一つのビューの出力面"]
ViewSurface : -mSwapChain
ViewSurface : -mTargets
ViewSurface : +Init(renderDevice, window, extent)
ViewSurface : +Resize(renderDevice, extent)

ModelImporter ..> ModelAsset : CPU上で作成
AssetStore --> "0..*" ModelAsset : 公開済みの版を共有
AssetStore --> "0..*" AnimationClipAsset : 公開済みの版を共有
AssetStore --> "0..*" MaterialAsset : 公開済みの版を共有
ModelAsset *-- "1..*" MeshData
ModelAsset *-- "0..1" SkeletonAsset
ModelAsset ..> MaterialAsset : 素材ID
Component <|-- AnimatorComponent
Component <|-- MeshRenderComponent
AnimatorComponent *-- "0..1" Pose : 確定した骨姿勢
AnimatorComponent ..> AnimationClipAsset : クリップID
MeshRenderComponent ..> ModelAsset : モデルID
AnimationSystem ..> AnimatorComponent : 評価とイベント
AnimationSystem ..> SkeletonAsset : 骨階層
AnimationSystem ..> AnimationClipAsset : 補間とクロスフェード
FrameBuilder ..> AnimatorComponent : 確定姿勢を取得
FrameBuilder ..> MeshRenderComponent : 描画対象を取得
FrameBuilder ..> RenderFrame : 収集結果を作る
RenderFrame *-- "0..*" ViewFrame
RenderFrame *-- "0..*" PoseSnapshot : 確定済みの姿勢
ViewFrame *-- "0..*" DrawItem
DrawItem ..> ModelAsset : モデルの版を指す
DrawItem --> PoseSnapshot : フレーム内の姿勢を参照
Renderer *-- "1" RenderPipeline
Renderer *-- "0..*" ViewSurface : 出力先ごとの資源
Renderer --> RenderDevice : デバイスを借用
Renderer ..> RenderFrame : 確定済みの入力
RenderDevice *-- "1" GpuAssetCache : デバイスの寿命
RenderPipeline ..> GpuAssetCache : 描画で使う資源
```

`AnimatorComponent` が再生状態を持ち、`AnimationSystem` が姿勢を確定します。`MeshRenderComponent` は表示するモデルと素材上書きを持ち、アニメーションがある場合は確定した姿勢を利用します。`RenderFrame` が所有する `PoseSnapshot` を影と本体、各ビューで共有します。フレームが使うアセットの版も、対応する描画が終わるまで有効にします。`RenderPipeline` は影、ワールド不透明、ガラス、半透明、ポスト処理、ワールドUI、デバッグ、画面UIを処理します。各パスは深度、ブレンド、読み書きする画像を明示し、現行版と同じ画面を比較します。GPUスキニングへの変更は、この境界の内側で別途検証できます。

| クラス・型 | 担当すること |
|---|---|
| [`ModelImporter`](ProjectRearchitectureClassDetails.md#modelimporter) | モデルファイルからメッシュ、素材参照、骨などを読み、ModelAsset の制作・実行用データを作る。 |
| [`ModelAsset`](ProjectRearchitectureClassDetails.md#modelasset) | メッシュの集合、必要に応じた骨格、素材への参照を持つ。個別オブジェクトの姿勢・素材上書きは含めない。 |
| [`MeshData`](ProjectRearchitectureClassDetails.md#meshdata) | 頂点、インデックス、サブセットと境界など、描画や形状処理に使うデータを保持する。 |
| [`MaterialAsset`](ProjectRearchitectureClassDetails.md#materialasset) | 色、テクスチャ参照、シェーダーに渡す素材の値を持つ。個体ごとの上書きは MeshRenderComponent 側で持つ。 |
| [`SkeletonAsset`](ProjectRearchitectureClassDetails.md#skeletonasset) | 骨名・親子、バインド姿勢やメッシュとの対応を持つ。現在の骨姿勢は AnimatorComponent と Pose が持つ。 |
| [`AnimationClipAsset`](ProjectRearchitectureClassDetails.md#animationclipasset) | キーフレーム、時間範囲、イベントなどクリップに共通するデータを保持する。個体ごとの再生時刻は含めない。 |
| [`AnimatorComponent`](ProjectRearchitectureClassDetails.md#animatorcomponent) | 再生中のクリップ、時刻、ブレンド状態、確定した Pose を持つ。 |
| [`MeshRenderComponent`](ProjectRearchitectureClassDetails.md#meshrendercomponent) | モデルID、素材の上書き、表示や影の設定を保持する。Direct3D のバッファ操作はレンダラー側が行う。 |
| [`Pose`](ProjectRearchitectureClassDetails.md#pose) | 一個体の最新の評価済み骨行列を持ち、ゲーム側の骨照会や描画フレームの収集に使う。 |
| [`AnimationSystem`](ProjectRearchitectureClassDetails.md#animationsystem) | 再生時刻を進め、補間とブレンド、必要な IK を評価し、通知と骨姿勢を確定する。 |
| [`PoseSnapshot`](ProjectRearchitectureClassDetails.md#posesnapshot) | 確定した Pose を描画用の版として保持する。提出したフレーム内の影と本体が同じ値を読む。 |
| [`ViewFrame`](ProjectRearchitectureClassDetails.md#viewframe) | カメラと、そのビューに提出するメッシュ・UIなどの描画項目をまとめる。 |
| [`DrawItem`](ProjectRearchitectureClassDetails.md#drawitem) | モデルの版、変換、素材、必要な姿勢の参照を携える。ゲームオブジェクトを探す処理は FrameBuilder が担当する。 |
| [`RenderPipeline`](ProjectRearchitectureClassDetails.md#renderpipeline) | 影、不透明、ガラス、半透明、ポスト処理、UI などの入力・出力・実行順を管理する。 |
| [`RenderDevice`](ProjectRearchitectureClassDetails.md#renderdevice) | Direct3D 11 のデバイス、コンテキスト、共有キャッシュの所有とデバイス寿命を管理する。 |
| [`GpuAssetCache`](ProjectRearchitectureClassDetails.md#gpuassetcache) | モデルやテクスチャの版から GPU バッファ・テクスチャを作り、該当デバイス内で共有する。 |
| [`ViewSurface`](ProjectRearchitectureClassDetails.md#viewsurface) | 色・深度・中間面など、ビューやウィンドウの寸法に従う GPU リソースを保持する。 |

## 7. ライト、画面UI、粒子とビュー

```mermaid
classDiagram
direction LR
class Component["Component<br/>機能単位の共通契約"]
Component : -mTypeID
Component : -mIsEnabled
Component : +GetTypeID()
Component : +IsEnabled()
class LightComponent["LightComponent<br/>シーンに置く光源の設定"]
LightComponent : -mSettings
LightComponent : -mIsOn
LightComponent : +GetSettings()
LightComponent : +IsOn()
class CameraComponent["CameraComponent<br/>視点と投影の設定"]
CameraComponent : -mProjection
CameraComponent : +GetProjection()
CameraComponent : +MakeView(worldTransform, extent)
class RectTransformComponent["RectTransformComponent<br/>UIのローカル配置"]
RectTransformComponent : -mLayout
RectTransformComponent : +GetLayout()
RectTransformComponent : +SetLayout(layout)
class ImageComponent["ImageComponent<br/>UI画像の表示設定"]
ImageComponent : -mTextureID
ImageComponent : -mTint
ImageComponent : +GetTextureID()
ImageComponent : +GetTint()
class TextComponent["TextComponent<br/>UI文字列と書式"]
TextComponent : -mText
TextComponent : -mStyle
TextComponent : +GetText()
TextComponent : +SetText(text)
class ButtonComponent["ButtonComponent<br/>ボタンの状態と操作先"]
ButtonComponent : -mActionID
ButtonComponent : -mState
ButtonComponent : +GetActionID()
ButtonComponent : +GetState()
class ParticleEmitterComponent["ParticleEmitterComponent<br/>個体の粒子発生設定"]
ParticleEmitterComponent : -mEffectID
ParticleEmitterComponent : -mEmissionState
ParticleEmitterComponent : +GetEffectID()
ParticleEmitterComponent : +Play()
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class UIModel["UIModel<br/>HUDや画面に必要な表示値"]
UIModel : +widgets
UIModel : +interactionPrompt
class UISystem["UISystem<br/>UI入力と状態を更新"]
UISystem : -mFocusedButton
UISystem : +Update(world, input, deltaTime)
UISystem : +BuildView(world, view)
class ParticleSystem["ParticleSystem<br/>実行中の粒子の計算"]
ParticleSystem : -mParticles
ParticleSystem : +Update(world, assets, deltaTime)
ParticleSystem : +BuildDrawItems()
class ViewSettings["ViewSettings<br/>ビューごとの表示条件"]
ViewSettings : +viewID
ViewSettings : +cameraOverride
<<datatype>> ViewSettings
class FrameBuilder["FrameBuilder<br/>描画に渡す値を収集"]
FrameBuilder : -mAssetStore
FrameBuilder : +Build(frameID, viewInputs)
class RenderFrame["RenderFrame<br/>一回の描画に使う確定データ"]
RenderFrame : +id
RenderFrame : +views
class RenderPipeline["RenderPipeline<br/>描画パスの順序と合成"]
RenderPipeline : -mTextRenderer
RenderPipeline : -mPostProcess
RenderPipeline : +Init(renderDevice)
RenderPipeline : +RenderShadows(frame, renderDevice)
class TextRenderer["TextRenderer<br/>文字を描画可能にする"]
TextRenderer : -mBackend
TextRenderer : -mTextures
TextRenderer : +Init(renderDevice)
TextRenderer : +Measure(layout)
class PostProcess["PostProcess<br/>画面効果を合成する"]
PostProcess : -mPipelineState
PostProcess : -mResources
PostProcess : +Init(renderDevice)
PostProcess : +Execute(input, surface)
class TextureAsset["TextureAsset<br/>画像のアセットデータ"]
TextureAsset : +id
TextureAsset : +version
class ParticleEffectAsset["ParticleEffectAsset<br/>粒子の共有定義"]
ParticleEffectAsset : +id
ParticleEffectAsset : +version

Component <|-- LightComponent
Component <|-- CameraComponent
Component <|-- RectTransformComponent
Component <|-- ImageComponent
Component <|-- TextComponent
Component <|-- ButtonComponent
Component <|-- ParticleEmitterComponent
ImageComponent ..> TextureAsset : 画像ID
ParticleEmitterComponent ..> ParticleEffectAsset : 定義ID
World *-- "1" UISystem
World *-- "1" ParticleSystem
UISystem ..> ButtonComponent : 入力とイベント
UISystem ..> RectTransformComponent : レイアウト
UISystem ..> UIModel : HUDと画面の状態
ParticleSystem ..> ParticleEmitterComponent : 発生と更新
FrameBuilder ..> CameraComponent : 視点
FrameBuilder ..> LightComponent : ライトと影
FrameBuilder ..> ViewSettings : ビューの上書きとフィルター
FrameBuilder ..> UIModel : 文字と画像を収集
FrameBuilder ..> ParticleSystem : 粒子の表示を収集
FrameBuilder ..> RenderFrame : 画面とワールドUI
RenderPipeline ..> RenderFrame : 各パスの入力
RenderPipeline *-- "1" PostProcess
RenderPipeline *-- "1" TextRenderer
```

`ViewSettings` は GameView と SceneView の各ホストが持ちます。敵視点やデバッグカテゴリもビューの入力として渡します。粒子の定義と、実行中の粒子の状態は別のデータです。UIのレイアウトやボタン結果は世界側で決め、文字の実機描画とポスト処理は描画側が行います。テレビ、炎、カーテン、ガラス、軌道表示には、それぞれの素材・形状情報を共有の描画フレームへ収集する入口を用意します。

| クラス・型 | 担当すること |
|---|---|
| [`LightComponent`](ProjectRearchitectureClassDetails.md#lightcomponent) | 色、強さ、範囲、影設定などを持つ。照明と影パスに必要な描画用データは FrameBuilder が集める。 |
| [`ImageComponent`](ProjectRearchitectureClassDetails.md#imagecomponent) | 画像アセットID、色などの表示値を保持する。レイアウトと描画資源は担当する型から受け取る。 |
| [`TextComponent`](ProjectRearchitectureClassDetails.md#textcomponent) | 表示する文言・書式・表示状態を持つ。実機での文字の生成・描画は TextRenderer が担当する。 |
| [`ButtonComponent`](ProjectRearchitectureClassDetails.md#buttoncomponent) | 選択、押下、有効状態と実行する操作の設定を持つ。入力からの状態更新は UISystem が担当する。 |
| [`ParticleEmitterComponent`](ProjectRearchitectureClassDetails.md#particleemittercomponent) | 粒子の効果ID、発生位置、発生の設定・開始状態を持つ。 |
| [`UISystem`](ProjectRearchitectureClassDetails.md#uisystem) | ボタンの選択・決定やレイアウトを処理し、画面へ渡せる状態にまとめる。 |
| [`ParticleSystem`](ProjectRearchitectureClassDetails.md#particlesystem) | エミッター設定から発生した粒子の運動・寿命を更新し、描画フレームへ取り出せる結果を用意する。 |
| [`ViewSettings`](ProjectRearchitectureClassDetails.md#viewsettings) | カメラの上書き、表示フィルター、デバッグカテゴリなど、GameView・SceneView 固有の条件を持つ。 |
| [`TextRenderer`](ProjectRearchitectureClassDetails.md#textrenderer) | 文字と書式から描画用資源と寸法を作り、指定された画面またはワールド UI に描画する。 |
| [`PostProcess`](ProjectRearchitectureClassDetails.md#postprocess) | シーンの色を受け取り、指定された効果を順に適用して出力先への画像を作る。 |
| [`TextureAsset`](ProjectRearchitectureClassDetails.md#textureasset) | 画像の版を特定するデータを持つ。利用する Direct3D のテクスチャは GPU キャッシュが管理する。 |
| [`ParticleEffectAsset`](ProjectRearchitectureClassDetails.md#particleeffectasset) | 発生・運動・色・寿命など制作時に設定する共通の値を持つ。発生後の個々の粒子は ParticleSystem が持つ。 |

## 8. 音声とデバッグ出力

```mermaid
classDiagram
direction LR
class RuntimeSession["RuntimeSession<br/>実行世界とモードの管理"]
RuntimeSession : -mWorld
RuntimeSession : -mMode
RuntimeSession : +UpdateFrame(input, deltaTime)
RuntimeSession : +ApplyPendingChanges()
class World["World<br/>実行中のオブジェクトを所有"]
World : -mObjects
World : -mHierarchy
World : +Step(input, deltaTime)
World : +ApplyChanges()
class SoundEventBuffer["SoundEventBuffer<br/>物音を世界内に蓄える"]
SoundEventBuffer : -mEvents
SoundEventBuffer : +Emit(event)
SoundEventBuffer : +ReadForStep()
class SoundEvent["SoundEvent<br/>ゲーム内で起きた物音"]
SoundEvent : +source
SoundEvent : +soundID
<<datatype>> SoundEvent
class PerceptionSystem["PerceptionSystem<br/>視界と物音を評価する"]
PerceptionSystem : +Evaluate(world, observer)
class AudioRequest["AudioRequest<br/>実機再生に渡す命令"]
AudioRequest : +sessionID
AudioRequest : +soundID
<<datatype>> AudioRequest
class AudioEngine["AudioEngine<br/>実機の音量と再生を管理"]
AudioEngine : -mBackend
AudioEngine : -mVoices
AudioEngine : +Submit(requests)
AudioEngine : +StopSession(sessionID)
class BGMFader["BGMFader<br/>BGMのフェード計算"]
BGMFader : -mFades
BGMFader : +BeginFade(voiceID, settings)
BGMFader : +Update(deltaTime)
class Voice["Voice<br/>一つの音声再生を所有"]
Voice : -mID
Voice : -mSessionID
Voice : +GetID()
Voice : +GetSessionID()
class SoundAsset["SoundAsset<br/>共有する音声データ"]
SoundAsset : +id
SoundAsset : +version
class DebugDrawFrame["DebugDrawFrame<br/>描画時点の診断形状"]
DebugDrawFrame : +frameID
DebugDrawFrame : +primitives
<<datatype>> DebugDrawFrame
class FrameBuilder["FrameBuilder<br/>描画に渡す値を収集"]
FrameBuilder : -mAssetStore
FrameBuilder : +Build(frameID, viewInputs)
class EditorSession["EditorSession<br/>編集操作と試遊の管理"]
EditorSession : -mDocument
EditorSession : -mRuntimeSession
EditorSession : +ApplyPendingEdits()
EditorSession : +UpdateFrame(input, deltaTime)
EditorSession : +ApplyPendingTransitions()

RuntimeSession *-- "0..1" World
World *-- "1" SoundEventBuffer
SoundEventBuffer *-- "0..*" SoundEvent : ゲーム内の物音
PerceptionSystem ..> SoundEventBuffer : 敵の聴取
RuntimeSession ..> AudioRequest : 再生に必要な値
AudioEngine ..> AudioRequest : 出力命令
AudioEngine *-- "0..*" Voice
AudioEngine *-- "1" BGMFader
Voice --> SoundAsset : 再生に使うデータ
World ..> DebugDrawFrame : 世界の診断結果
EditorSession ..> DebugDrawFrame : 表示設定で選ぶ
FrameBuilder ..> DebugDrawFrame : 対象ビューへ提出
```

音声出力は `SessionId` で停止対象を判断し、ゲームオブジェクトを直接参照しません。物音を敵が聞く判定と、プレイヤー側へ出力する音を、同じ世界内イベントから用途別に処理します。物理・ナビ・敵知覚のデバッグ形状は診断結果として渡し、描画先やカテゴリの切り替えはエディター側で扱います。

| クラス・型 | 担当すること |
|---|---|
| [`SoundEvent`](ProjectRearchitectureClassDetails.md#soundevent) | 音の種類、位置、発生元などを持ち、実行世界内の聴覚判定に使う。 |
| [`AudioRequest`](ProjectRearchitectureClassDetails.md#audiorequest) | セッションID、音声IDなど出力に必要な値を持つ。AudioEngine が再生対象を作り、停止もセッション単位で扱う。 |
| [`BGMFader`](ProjectRearchitectureClassDetails.md#bgmfader) | 曲ごとのフェードの進み具合と目標音量を扱い、ボイスへ適用する値を AudioEngine に返す。 |
| [`Voice`](ProjectRearchitectureClassDetails.md#voice) | 再生中のボイスの資源と、再生している音声データの参照を保持する。AudioEngine が停止・解放を管理する。 |
| [`SoundAsset`](ProjectRearchitectureClassDetails.md#soundasset) | 再生に使う音源のデータを保持する。個々の再生位置や音量は Voice が扱う。 |
| [`DebugDrawFrame`](ProjectRearchitectureClassDetails.md#debugdrawframe) | 世界が出力した当たり判定、経路、知覚などの形状を、ビュー側でカテゴリを選んで表示できる形にまとめる。 |

## 実装時に確認すること

| 判断 | 確認方法 |
|---|---|
| コンポーネント指向の維持 | 既存 Scene と Prefab を読み、コンポーネントの組み合わせ、個数、設定、参照、有効状態を比較する。Inspector から追加・削除し、保存・再読込できることを確認する。 |
| 所有権と寿命 | 同じ制作 UUID の編集・実行データを共存させ、参照先を混同しないことを確認する。Pause 中の追加、二重Stop、候補ロード中のStop、破棄後の音・描画参照を検証する。 |
| ゲームの動作と見た目 | 現行と同じ入力・カメラ・画質・時刻を用い、移動、AI、進行、音、骨姿勢、影、合成順とUIを照合する。更新時刻や描画方式の変更は、その影響を比較して採否を判断する。 |

この図では、現行で使われている全機能を各領域へ割り付けています。個別の仕掛けや AI 状態は、対応する領域内の実装時に具体型へ落とし込みます。現行クラスの実装位置・直接依存の照合は[クラスと依存関係の索引](ProjectArchitectureClassInventory.md)、移植する機能一覧は[調査報告書](ProjectRearchitectureReport.md#9-維持する機能と動作仕様)を参照してください。
