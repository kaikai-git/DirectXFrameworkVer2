# DirectXFrameworkVer2 刷新後のクラス別メンバと関数

[クラス図](ProjectRearchitectureClassDiagram.md)の106種類のクラス・データ型を、メンバ変数と関数の宣言案に落とし込んだ資料です。コンポーネント指向を維持し、編集文書、実行世界、描画用フレームを別の所有単位にします。配布版の起動クラスは `GameApplication`、制作時は `EditorApplication` です。

図では各型の代表的な変数・関数を表示し、ここでは設計上必要な宣言を並べています。C++の型で表記していますが、実装前の設計資料です。ID・設定・結果などの補助値型と、具体的なコンテナの選択は実装時に確認します。

| 表記 | 所有権と利用条件 |
|---|---|
| 値、`std::unique_ptr` | そのクラスが寿命を管理する |
| `std::shared_ptr<const T>` | 公開済みアセットの不変な版を、フレームや再生が完了するまで共有する |
| 参照、ポインター、`std::span` | 借用。ポインターの空は未設定または解決不能を表す。span と World の照会結果は構造変更をまたいで保持しない |
| `ObjectHandle`、`ComponentHandle` | 実体と分離した実行参照。所属する世界と世代を解決時に確認する |
| `Result<T>` | 成功値または失敗理由を返す値。空の `std::optional<T>` は通常の未発見などに使う |

## 0. main と補助値型

| 項目 | 宣言または意味 |
|---|---|
| 配布版・エディター版のエントリーポイント | 各実行ターゲットの `int main()`。それぞれ `GameApplication` と `EditorApplication` を作り、`Init → WaitForNextFrame / RunFrame → Uninit` を呼ぶ。main 自身にはメンバ変数を置かない。 |
| `ViewInput` | `ViewSettings settings`、`std::variant<const SceneData*, const World*> source`、`std::optional<GameFlowState> flowState`。参照は収集中だけ借用する。`source` が空なら、ロード中などの画面を GUI だけで組み立てられる。 |
| `RuntimeRequests` と `SceneLoadResult` | 前者はモード・シーン変更の保留要求。後者は要求IDを付けた候補データまたは読込の失敗理由。Play中のロード進行と Pause の状態は独立する。 |
| `ObjectStorage` と `WorldSystems` | 前者はオブジェクトの所有スロットと世代、制作UUIDの検索を扱う。後者は各段階で呼ぶ移動・操作・AIなどの集合。実行順は World の更新契約で決める。 |

## 1. 全体図

### GameApplication

配布用ゲームを起動し、入力・実行セッション・描画・音声を接続する。初期シーンにタイトルを指定し、各サービスを終了順に停止する。

| メンバ変数 | 型の扱い |
|---|---|
| `WindowManager mWindowManager` | アプリがWin32ウィンドウの寿命を管理する |
| `ComponentRegistry mComponentRegistry` | クラスの所有・状態 |
| `AssetStore mAssets` | クラスの所有・状態 |
| `SceneCodec mSceneCodec` | クラスの所有・状態 |
| `PrefabResolver mPrefabResolver` | クラスの所有・状態 |
| `WorldBuilder mWorldBuilder` | クラスの所有・状態 |
| `RenderDevice mRenderDevice` | クラスの所有・状態 |
| `Renderer mRenderer` | クラスの所有・状態 |
| `AudioEngine mAudioEngine` | クラスの所有・状態 |
| `InputRouter mInputRouter` | クラスの所有・状態 |
| `FrameBuilder mFrameBuilder` | クラスの所有・状態 |
| `ViewSettings mGameView` | クラスの所有・状態 |
| `std::optional<RuntimeSession> mRuntimeSession` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `GameApplication()` | public |
| `bool Init()` | public |
| `bool WaitForNextFrame()` | public |
| `void RunFrame()` | public |
| `void Uninit()` | public |
| `float ReadFrameDeltaTime()` | private |
| `InputDeviceState ReadInputDevices()` | private |
| `InputRoutingContext GetInputRoutingContext() const` | private |

配布版の所有者。初期化で GameView を開いて出力面を接続し、タイトルを要求する。終了時は実行セッションを停止し、出力面を解放してからウィンドウを破棄する。

### EditorApplication

編集用ウィンドウ、UI、入力と出力を準備し、編集セッションを起動する。制作データそのものは SceneDocument が所有する。

| メンバ変数 | 型の扱い |
|---|---|
| `WindowManager mWindowManager` | アプリがWin32ウィンドウの寿命を管理する |
| `ComponentRegistry mComponentRegistry` | クラスの所有・状態 |
| `AssetStore mAssets` | クラスの所有・状態 |
| `SceneCodec mSceneCodec` | クラスの所有・状態 |
| `PrefabResolver mPrefabResolver` | クラスの所有・状態 |
| `WorldBuilder mWorldBuilder` | クラスの所有・状態 |
| `RenderDevice mRenderDevice` | クラスの所有・状態 |
| `Renderer mRenderer` | クラスの所有・状態 |
| `AudioEngine mAudioEngine` | クラスの所有・状態 |
| `InputRouter mInputRouter` | クラスの所有・状態 |
| `FrameBuilder mFrameBuilder` | クラスの所有・状態 |
| `std::optional<EditorSession> mEditorSession` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `EditorApplication()` | public |
| `bool Init()` | public |
| `bool WaitForNextFrame()` | public |
| `void RunFrame()` | public |
| `void Uninit()` | public |
| `float ReadFrameDeltaTime()` | private |
| `InputDeviceState ReadInputDevices()` | private |
| `InputRoutingContext GetInputRoutingContext() const` | private |

エディター版の所有者。GameView と SceneView を開き、SceneView を ImGui のホストにする。終了時は ImGui のメッセージ転送を解除し、ImGui と出力面を解放してからウィンドウを破棄する。

### WindowManager

アプリケーションごとに1個を所有する。各 `ViewID` のWin32ウィンドウを所有し、ウィンドウの生成・破棄、メッセージ処理、フォーカス、枠なし表示の切り替えを担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `WindowClassRegistration mWindowClass` | Win32ウィンドウクラスの登録を所有する |
| `std::unordered_map<ViewID, std::unique_ptr<WindowState>> mWindows` | `ViewID` ごとの `HWND` とウィンドウ状態を所有する。コールバックが参照する個体のアドレスを固定する |
| `std::vector<WindowEvent> mEvents` | 描画と終了に関する未処理の通知を所有する |
| `WindowInputHandler mInputHandler` | 起動時に受け取る同期入力コールバック |
| `std::optional<WindowUIBinding> mUIHost` | エディターが指定したホストのIDと同期コールバック |

| 関数の宣言 | アクセス |
|---|---|
| `~WindowManager()` | public |
| `bool Init(WindowInputHandler inputHandler)` | public |
| `bool OpenWindow(ViewID viewID, const WindowDesc& desc)` | public |
| `bool PumpMessages()` | public |
| `std::vector<WindowEvent> TakeEvents()` | public |
| `std::optional<ViewID> GetFocusedView() const` | public |
| `std::optional<Extent2D> GetClientExtent(ViewID viewID) const` | public |
| `NativeWindowHandle GetNativeHandle(ViewID viewID) const` | public |
| `bool IsFullscreen(ViewID viewID) const` | public |
| `bool SetFullscreen(ViewID viewID, bool fullscreen)` | public |
| `void SetUIHost(std::optional<WindowUIBinding> binding)` | public |
| `void Uninit()` | public |
| `static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` | private |

`WindowDesc` は希望クライアント寸法、タイトル、リサイズ可否の生成設定です。`WindowState` は `HWND`、枠なし切り替え前の配置とスタイルを保持します。実際の描画寸法はWin32のクライアント領域から取得します。サイズ変更、最小化、終了要求を `ViewID` 付きの `WindowEvent` で返し、復元時には実寸を通知します。`PumpMessages()` は `WM_QUIT` を受け取ると `false` を返します。

入力コールバックにはWin32メッセージを同期的に渡します。F11・Alt+Enter は初回押下で通知元のウィンドウだけを切り替えます。ImGui のコールバックはエディターが登録した SceneView に限定します。`WM_CLOSE` は終了要求としてアプリに渡し、アプリが描画面を解放した後に `Uninit()` で `HWND` を破棄します。`Uninit()` は破棄時のメッセージが解放済みの入力やUIへ届かないよう、先にコールバックを解除します。`GetNativeHandle()` が返すハンドルの有効範囲は対象のウィンドウが存在する間です。

### EditorSession

開いている文書、選択、編集ビューを管理する。Edit の操作を文書へ、Pause 中の試行操作を対象の実行世界へ渡す。

| メンバ変数 | 型の扱い |
|---|---|
| `const SceneCodec& mSceneCodec` | 借用 |
| `const WorldBuilder& mWorldBuilder` | 借用 |
| `SceneDocument mDocument` | クラスの所有・状態 |
| `Inspector mInspector` | クラスの所有・状態 |
| `std::optional<RuntimeSession> mRuntimeSession` | クラスの所有・状態 |
| `std::vector<EditorCommand> mPendingEdits` | クラスの所有・状態 |
| `std::optional<ObjectUUID> mSelectedObject` | クラスの所有・状態 |
| `std::vector<ViewSettings> mViews` | クラスの所有・状態 |
| `std::vector<AudioRequest> mPreviewAudioRequests` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `EditorSession(const ComponentRegistry& componentRegistry, const SceneCodec& sceneCodec, const WorldBuilder& worldBuilder)` | public |
| `bool OpenScene(SceneData sceneData)` | public |
| `bool QueueEdit(EditorCommand command)` | public |
| `void ApplyPendingEdits()` | public |
| `void UpdateFrame(const InputFrame& input, float deltaTime)` | public |
| `void RequestPlay()` | public |
| `void RequestPause()` | public |
| `void RequestResume()` | public |
| `void RequestStop()` | public |
| `std::vector<ViewInput> GetViewInputs() const` | public |
| `std::vector<AudioRequest> TakeAudioRequests()` | public |
| `void ApplyPendingTransitions()` | public |

制作値と試遊の変更要求を対象で振り分ける。試遊の実行世界を破棄しても文書と編集ビューは保持する。

### SceneDocument

配置、親子、コンポーネント設定と未保存の変更を持つ。保存や Play に使う確定済みの制作データを取り出せるようにする。

| メンバ変数 | 型の扱い |
|---|---|
| `SceneData mData` | クラスの所有・状態 |
| `DocumentRevision mRevision` | クラスの所有・状態 |
| `DocumentRevision mSavedRevision` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit SceneDocument(SceneData data)` | public |
| `bool Apply(const EditorEdit& edit)` | public |
| `SceneData CreateSceneData() const` | public |
| `void MarkSaved(DocumentRevision revision)` | public |
| `DocumentRevision GetRevision() const` | public |
| `bool HasUnsavedChanges() const` | public |

制作値の正本。MarkSaved は書き出した版を記録し、保存中に加わった次の版は未保存として扱う。

### RuntimeSession

実行世界を所有し、Play、Pause、Resume、Stop、シーン遷移の要求をフレーム境界で裁定する。

| メンバ変数 | 型の扱い |
|---|---|
| `SessionID mID` | クラスの所有・状態 |
| `std::unique_ptr<World> mWorld` | クラスの所有・状態 |
| `SceneLoader mSceneLoader` | クラスの所有・状態 |
| `GameFlow mGameFlow` | クラスの所有・状態 |
| `RuntimeMode mMode` | クラスの所有・状態 |
| `RuntimeRequests mPendingRequests` | クラスの所有・状態 |
| `std::optional<SceneRequestID> mActiveRequestID` | クラスの所有・状態 |
| `const WorldBuilder& mWorldBuilder` | 借用 |
| `std::vector<AudioRequest> mAudioRequests` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `RuntimeSession(SessionID id, const WorldBuilder& worldBuilder, const SceneCodec& sceneCodec)` | public |
| `~RuntimeSession()` | public |
| `void RequestPlay(SceneData initialScene)` | public |
| `void RequestPause()` | public |
| `void RequestResume()` | public |
| `void RequestStop()` | public |
| `void RequestSceneChange(AssetID sceneID)` | public |
| `void UpdateFrame(const InputFrame& input, float deltaTime)` | public |
| `void ApplyPendingChanges()` | public |
| `bool ApplyPausedEdit(const EditorEdit& edit)` | public |
| `const World* GetWorld() const` | public |
| `RuntimeMode GetMode() const` | public |
| `GameFlowState GetGameFlowState() const` | public |
| `std::vector<AudioRequest> TakeAudioRequests()` | public |
| `void Uninit()` | public |

World を排他的に所有する。フレーム境界で Stop・Pause・ロード公開を裁定し、WorldBuilder は構成元から借りる。Pause の変更には対象の世界が確定済みの `EditorEdit` だけを受け取り、`EditorCommand` のビューや対象世界の検証は `EditorSession` が担当する。

### SceneLoader

ワーカーで準備したシーン候補を要求IDと対応付け、進捗・完了・失敗を実行セッションに返す。有効化の判断は実行セッションに任せる。

| メンバ変数 | 型の扱い |
|---|---|
| `const SceneCodec& mSceneCodec` | 借用 |
| `std::mutex mResultMutex` | クラスの所有・状態 |
| `std::optional<SceneLoadResult> mResult` | クラスの所有・状態 |
| `std::atomic<float> mProgress` | クラスの所有・状態 |
| `std::jthread mWorker` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit SceneLoader(const SceneCodec& sceneCodec)` | public |
| `~SceneLoader()` | public |
| `void Begin(SceneRequestID requestID, SceneLoadSource source)` | public |
| `void Cancel()` | public |
| `std::optional<SceneLoadResult> TakeResult()` | public |
| `float GetProgress() const` | public |

候補の値・エラーを要求ID付きで返す。Cancel は停止要求とワーカーの完了待ちを行う。ワーカーを最後に宣言し、共有する結果や進捗が破棄される前に停止させる。

### World

オブジェクト・階層・物理・ナビなどの所属先。構造変更の確定時点と、ハンドルを解決できる範囲を定める。

| メンバ変数 | 型の扱い |
|---|---|
| `WorldID mID` | クラスの所有・状態 |
| `ObjectStorage mObjects` | クラスの所有・状態 |
| `WorldHierarchy mHierarchy` | クラスの所有・状態 |
| `WorldChangeQueue mChanges` | クラスの所有・状態 |
| `PhysicsWorld mPhysics` | クラスの所有・状態 |
| `NavigationWorld mNavigation` | クラスの所有・状態 |
| `SoundEventBuffer mSoundEvents` | クラスの所有・状態 |
| `UISystem mUI` | クラスの所有・状態 |
| `ParticleSystem mParticles` | クラスの所有・状態 |
| `WorldSystems mSystems` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit World(WorldID id)` | public |
| `WorldID GetID() const` | public |
| `GameObject* FindObject(ObjectHandle handle)` | public |
| `const GameObject* FindObject(ObjectHandle handle) const` | public |
| `Component* FindComponent(ComponentHandle handle)` | public |
| `const Component* FindComponent(ComponentHandle handle) const` | public |
| `bool IsActiveInHierarchy(ObjectHandle handle) const` | public |
| `WorldChangeQueue& GetChanges()` | public |
| `void ApplyChanges()` | public |
| `void Step(const InputFrame& input, float deltaTime)` | public |

実体と世界サービスの所有者。更新段階を管理し、登録と構造変更をまとめて確定する。返すポインターは借用。

### GameObject

一つの対象の識別子とアクティブ状態を持ち、その対象に属するコンポーネントを所有する。各機能の状態と振る舞いはコンポーネントや担当システムに置く。

| メンバ変数 | 型の扱い |
|---|---|
| `ObjectID mID` | クラスの所有・状態 |
| `ObjectUUID mSourceUUID` | クラスの所有・状態 |
| `std::string mName` | クラスの所有・状態 |
| `bool mIsSelfActive` | クラスの所有・状態 |
| `std::vector<std::unique_ptr<Component>> mComponents` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `GameObject(ObjectID id, ObjectUUID sourceUUID, std::string name)` | public |
| `ObjectID GetID() const` | public |
| `std::string_view GetName() const` | public |
| `bool IsSelfActive() const` | public |
| `Component* FindComponent(ComponentID id)` | public |
| `std::vector<ComponentID> FindComponents(ComponentTypeID typeID) const` | public |
| `void AttachComponent(std::unique_ptr<Component> component)` | private |
| `std::unique_ptr<Component> DetachComponent(ComponentID id)` | private |

AttachComponent・DetachComponent は World の変更確定で使う内部操作。親子の正本は WorldHierarchy。

### Component

具体的な機能をオブジェクトに付けるための識別と有効状態を表す。機能ごとの設定と実行値は具体型が持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `ComponentID mID` | クラスの所有・状態 |
| `ComponentTypeID mTypeID` | クラスの所有・状態 |
| `bool mIsEnabled` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `Component(ComponentID id, ComponentTypeID typeID)` | protected |
| `virtual ~Component()` | public |
| `ComponentID GetID() const` | public |
| `ComponentTypeID GetTypeID() const` | public |
| `bool IsEnabled() const` | public |
| `void SetEnabled(bool enabled)` | public |

型・個体識別と有効状態を持つ。個別の更新、描画、保存は用途別の処理へ渡す。

### ComponentRegistry

保存用の型IDを生成方法、設定項目、追加制約へ対応付ける。Inspector と読込処理が同じ型定義を使えるようにする。

| メンバ変数 | 型の扱い |
|---|---|
| `std::unordered_map<ComponentTypeID, ComponentTypeInfo> mTypes` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Register(ComponentTypeInfo typeInfo)` | public |
| `const ComponentTypeInfo* Find(ComponentTypeID typeID) const` | public |
| `std::unique_ptr<Component> Create(const ComponentData& data) const` | public |
| `bool Validate(const ComponentData& data) const` | public |

起動時に登録し、実行中は型情報を読み出す。表示と保存は同じスキーマを参照する。

### AssetStore

安定したアセットIDから検証・公開済みの版を取得できるようにし、使用中の版の寿命を管理する。GPUキャッシュは描画側が持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `std::unordered_map<AssetID, std::shared_ptr<const AssetRevision>> mPublished` | 共有する不変の値 |

| 関数の宣言 | アクセス |
|---|---|
| `std::shared_ptr<const ModelAsset> GetModel(AssetID id) const` | public |
| `std::shared_ptr<const AnimationClipAsset> GetClip(AssetID id) const` | public |
| `std::shared_ptr<const TextureAsset> GetTexture(AssetID id) const` | public |
| `std::shared_ptr<const MaterialAsset> GetMaterial(AssetID id) const` | public |
| `std::shared_ptr<const SoundAsset> GetSound(SoundID id) const` | public |
| `std::shared_ptr<const AssetRevision> GetRevision(AssetID id) const` | public |
| `bool Publish(std::shared_ptr<const AssetRevision> revision)` | public |

公開済みの版を保持する。公開後は不変で、更新前の版を参照しているフレーム・再生側まで寿命を延ばせる。

### InputRouter

入力の生状態を、フォーカス・モード・操作マップに応じてゲーム、メニュー、SceneView の操作へ変換する。

| メンバ変数 | 型の扱い |
|---|---|
| `ActionBindings mBindings` | クラスの所有・状態 |
| `ActionState mPreviousActions` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit InputRouter(ActionBindings bindings)` | public |
| `InputFrame ResolveActions(const InputDeviceState& devices, const InputRoutingContext& context)` | public |
| `void ResetTransitions()` | public |

物理デバイス値から操作を構成する。フォーカス・モードの変更時も押下と解放を一回ずつ扱う。

### FrameBuilder

確定した世界の状態とビュー設定から、変換、姿勢、ライト、描画対象、UI を収集して描画フレームを作る。

| メンバ変数 | 型の扱い |
|---|---|
| `const AssetStore& mAssetStore` | 借用 |
| `UIViewBuilder mUIBuilder` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit FrameBuilder(const AssetStore& assetStore)` | public |
| `RenderFrame Build(FrameID frameID, std::span<const ViewInput> viewInputs) const` | public |

編集文書または世界を収集の間だけ借り、描画用の確定値・アセットの版を返す。

### RenderFrame

その描画に用いるビューと骨姿勢の版をまとめ、影・本体・複数ビューが同じ時点の値を参照できるようにする。

| メンバ変数 | 型の扱い |
|---|---|
| `FrameID id` | 公開値 |
| `std::vector<ViewFrame> views` | 公開値 |
| `std::vector<PoseSnapshot> poses` | 公開値 |
| `std::vector<LightDrawData> shadowLights` | 公開値 |
| `std::unordered_map<AssetID, std::shared_ptr<const AssetRevision>> assets` | 共有する不変の値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

提出用の値。描画項目の姿勢は `poses` 内のインデックスで参照し、素材や画像は `assets` に固定した版を使う。描画中に最新版を検索すると、影パス、本体パス、ビューの間で版が混在するため、描画パイプラインは提出された版を使う。

### Renderer

描画フレームを受け取り、ビューごとの出力面と描画パイプラインを使って描画する。

| メンバ変数 | 型の扱い |
|---|---|
| `RenderDevice& mRenderDevice` | 借用 |
| `RenderPipeline mPipeline` | クラスの所有・状態 |
| `std::unordered_map<ViewID, ViewSurface> mSurfaces` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit Renderer(RenderDevice& renderDevice)` | public |
| `bool AttachSurface(ViewID viewID, NativeWindowHandle window, Extent2D extent)` | public |
| `bool ResizeSurface(ViewID viewID, Extent2D extent)` | public |
| `void DetachSurface(ViewID viewID)` | public |
| `void Render(const RenderFrame& frame)` | public |
| `void Uninit()` | public |

RenderDevice を借り、ビューごとの出力面を所有する。ウィンドウのハンドルと実クライアント寸法はアプリケーションから受け取り、ハンドルは出力面の存続中だけ借用する。描画に必要な素材や姿勢は RenderFrame が保持する版から取得する。

### AudioEngine

セッション付きの再生要求からボイスを作り、音量、ループ、BGM フェード、Pause・Stop の停止対象を管理する。

| メンバ変数 | 型の扱い |
|---|---|
| `const AssetStore* mAssets` | 借用 |
| `AudioBackend mBackend` | クラスの所有・状態 |
| `std::vector<Voice> mVoices` | クラスの所有・状態 |
| `BGMFader mBGMFader` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Init(const AssetStore& assets)` | public |
| `void Submit(std::span<const AudioRequest> requests)` | public |
| `void Update(float deltaTime)` | public |
| `void PauseSession(SessionID sessionID)` | public |
| `void ResumeSession(SessionID sessionID)` | public |
| `void StopSession(SessionID sessionID)` | public |
| `void Uninit()` | public |

ゲーム世界を所有しない実機出力。セッションIDでボイスとフェードを管理する。

### GameFlow

タイトル、ロード、起床、プレイ、死亡、クリア、再試行の状態を進め、操作権限と画面遷移の要求を決める。

| メンバ変数 | 型の扱い |
|---|---|
| `GameFlowState mState` | クラスの所有・状態 |
| `std::optional<SceneChangeRequest> mPendingTransition` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void ApplyEvent(const GameEvent& event)` | public |
| `std::optional<SceneChangeRequest> TakeTransition()` | public |
| `GameFlowState GetState() const` | public |
| `bool CanAcceptGameplayInput() const` | public |

タイトル・ロード・プレイ・死亡・クリアの進行を持つ。画面効果そのものやロード処理は担当サービスに渡す。

## 2. 世界とコンポーネント

### ObjectHandle

世界ID、オブジェクトID、世代を一緒に持つ。解決時に同じ世界・同じ世代かを確かめる。

| メンバ変数 | 型の扱い |
|---|---|
| `WorldID worldID` | 公開値 |
| `ObjectID objectID` | 公開値 |
| `std::uint32_t generation` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

制作UUIDと別の実行参照。別世界または古い世代は解決しない。

### ComponentHandle

所有者の ObjectHandle とコンポーネントIDを持つ。同じ型が複数付いていても、対象の個体を区別できる。

| メンバ変数 | 型の扱い |
|---|---|
| `ObjectHandle object` | 公開値 |
| `ComponentID componentID` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

対象のオブジェクトと、その中で識別したコンポーネントの組。

### WorldHierarchy

親子のIDと関連を管理し、参照解決と親変更を扱う。子オブジェクトの実体は World が所有する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::unordered_map<ObjectID, ObjectID> mParentByChild` | クラスの所有・状態 |
| `std::unordered_map<ObjectID, std::vector<ObjectID>> mChildrenByParent` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `std::optional<ObjectID> GetParent(ObjectID childID) const` | public |
| `std::span<const ObjectID> GetChildren(ObjectID parentID) const` | public |
| `bool SetParent(ObjectID childID, std::optional<ObjectID> parentID)` | public |
| `void Remove(ObjectID id)` | public |

親子の正本。子一覧は同じ関係を照会する逆引きで、SetParent と Remove が両方を同時に更新する。

### WorldChangeQueue

オブジェクト生成・破棄とコンポーネントの追加・削除要求を一時保持する。World が安全な時点で要求を確定する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<WorldChange> mPendingChanges` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void RequestCreate(ObjectData data)` | public |
| `void RequestDestroy(ObjectHandle handle)` | public |
| `void RequestAttach(ObjectHandle owner, ComponentData data)` | public |
| `void RequestDetach(ComponentHandle handle)` | public |
| `std::vector<WorldChange> TakePendingChanges()` | public |

更新中に生成・破棄・追加・削除を記録し、世界の構造を直接変更しない。

### TransformComponent

オブジェクトのローカル位置、回転、スケールを持つ。親子リンクは WorldHierarchy の情報を使う。

| メンバ変数 | 型の扱い |
|---|---|
| `Transform mLocalTransform` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const Transform& GetLocalTransform() const` | public |
| `void SetLocalTransform(const Transform& transform)` | public |

親参照は WorldHierarchy に問い合わせる。行列キャッシュは実装側の派生データで、保存するのはローカル値。

### RectTransformComponent

アンカー、画面内の位置・大きさを持つ。UI の親子関係を使って配置を解決する。

| メンバ変数 | 型の扱い |
|---|---|
| `UIRectLayout mLayout` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const UIRectLayout& GetLayout() const` | public |
| `void SetLayout(const UIRectLayout& layout)` | public |

アンカー・位置・大きさなど設定を持つ。解決後の画面矩形は UISystem がビューと親から計算する。

### ComponentTypeInfo

保存型ID、設定スキーマ、同型の追加個数など、型全体で共通の制約を記述する。

| メンバ変数 | 型の扱い |
|---|---|
| `ComponentTypeID typeID` | 公開値 |
| `ComponentMultiplicity multiplicity` | 公開値 |
| `PropertySchema schema` | 公開値 |
| `ComponentFactoryFunction create` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

多重度・設定スキーマ・生成入口を共有する型情報。

## 3. シーン遷移、編集文書、Prefab

### Inspector

型の登録情報に従って設定項目を表示し、値の変更や追加・削除を EditorCommand にする。

| メンバ変数 | 型の扱い |
|---|---|
| `const ComponentRegistry& mComponentRegistry` | 借用 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit Inspector(const ComponentRegistry& componentRegistry)` | public |
| `std::vector<EditorCommand> Draw(const InspectionView& view)` | public |

編集中の値を描画し、編集要求を返す。世界や SceneDocument の所有者ではない。

### EditorCommand

追加、削除、値の変更などの要求と対象IDを値として携える。EditorSession が対象文書または実行世界への適用を決める。

| メンバ変数 | 型の扱い |
|---|---|
| `EditorTarget target` | 公開値 |
| `EditorEdit edit` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

対象と編集内容の値。適用する文書または実行世界は EditorSession が検証する。

### SceneData

スキーマの版とオブジェクトの構成を持ち、保存・読み込み・実行世界の構築の境界を渡る。

| メンバ変数 | 型の扱い |
|---|---|
| `SchemaVersion version` | 公開値 |
| `SceneID sceneID` | 公開値 |
| `std::vector<ObjectData> objects` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

保存・変換・実行準備で受け渡す初期値。実行用オブジェクトを所有しない。

### ObjectData

制作UUID、親UUID、アクティブ状態とコンポーネントの設定を持つ。実行時のハンドルとは別に扱う。

| メンバ変数 | 型の扱い |
|---|---|
| `ObjectUUID uuid` | 公開値 |
| `std::optional<ObjectUUID> parentUUID` | 公開値 |
| `std::string name` | 公開値 |
| `bool isActive` | 公開値 |
| `std::vector<ComponentData> components` | 公開値 |
| `std::optional<PrefabInstanceData> prefabInstance` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

制作側の識別子と構成。実行用スロットや衝突キャッシュは持たない。

### ComponentData

保存型ID、個体を示すローカルIDとプロパティ値を持つ。ロード時に具体型を生成する入力になる。

| メンバ変数 | 型の扱い |
|---|---|
| `ComponentTypeID typeID` | 公開値 |
| `ComponentID localID` | 公開値 |
| `bool isEnabled` | 公開値 |
| `PropertyValues values` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

同型が複数ある場合は localID で区別する。古い既定値は移行時に明示する。

### PrefabData

Prefab のアセットIDと、局所IDで記述した階層・初期値を持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `SchemaVersion version` | 公開値 |
| `AssetID prefabID` | 公開値 |
| `std::vector<ObjectData> objects` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

Prefab 階層の ObjectData の UUID は Prefab 内の局所IDとして扱う。

### PrefabInstanceData

Prefab のID、局所IDとシーン内UUIDの対応、配置ごとの上書きを保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID prefabID` | 公開値 |
| `PrefabLocalIDMapping objectMapping` | 公開値 |
| `OverrideValues overrides` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

局所IDと配置先 UUID の対応、および制作側の上書きの値。

### SceneCodec

JSONを型付きの SceneData へ読み込み、検証済みの SceneData を書き出す。型情報で既定値と参照を検証する。

| メンバ変数 | 型の扱い |
|---|---|
| `const ComponentRegistry& mComponentRegistry` | 借用 |

| 関数の宣言 | アクセス |
|---|---|
| `explicit SceneCodec(const ComponentRegistry& componentRegistry)` | public |
| `Result<SceneData> Read(const std::filesystem::path& file) const` | public |
| `bool Write(const std::filesystem::path& file, const SceneData& data) const` | public |

入力と出力の検証を担当する。書き込みは検証した内容を一時出力し、成功時に対象へ反映する。

### PrefabResolver

Prefab の局所IDを配置先に対応付け、親子やコンポーネント参照を張り直し、インスタンス固有の値を適用する。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `Result<SceneData> Resolve(const PrefabData& prefab, const PrefabInstanceData& instance) const` | public |

入力から参照と上書きを適用した構成を返す。編集文書や実行世界を直接変更しない。

### LegacySceneConverter

旧形式の型名・既定値・参照を読み、新しい SceneData の意味へ変換する。変換の対象を移行ツール側に置く。

| メンバ変数 | 型の扱い |
|---|---|
| `const ComponentRegistry& mComponentRegistry` | 借用 |
| `LegacyAssetMapping mLegacyAssetMapping` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `LegacySceneConverter(const ComponentRegistry& componentRegistry, LegacyAssetMapping assetMapping)` | public |
| `Result<SceneData> Convert(const std::filesystem::path& legacyFile) const` | public |

旧形式の既定値とアセット解決先を新しい形式へ移す。通常の実行ロードは SceneCodec を使う。

### PreparedScene

読み取り・検証を済ませた SceneData と元のロード要求IDを持つ。まだ実行中の世界には登録されていない。

| メンバ変数 | 型の扱い |
|---|---|
| `SceneRequestID requestID` | 公開値 |
| `SceneData data` | 公開値 |
| `std::vector<AssetID> requiredAssets` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

読み取り・検証後、世界への登録前の値。

### WorldBuilder

準備済みのシーンから全オブジェクトを配置し、参照解決、コンポーネント初期化、必要なサービスへの登録を済ませて実行世界を作る。

| メンバ変数 | 型の扱い |
|---|---|
| `const ComponentRegistry& mComponentRegistry` | 借用 |
| `const PrefabResolver& mPrefabResolver` | 借用 |

| 関数の宣言 | アクセス |
|---|---|
| `WorldBuilder(const ComponentRegistry& componentRegistry, const PrefabResolver& prefabResolver)` | public |
| `Result<std::unique_ptr<World>> Build(const PreparedScene& prepared, WorldID worldID) const` | public |

全オブジェクトを配置してから参照と登録を解決し、成功した世界の所有権を呼び出し側へ渡す。

## 4. 入力、プレイヤー、操作対象とゲーム進行

### InputDeviceState

キーボード、マウス、ゲームパッドの採取結果を持つ。ゲーム上の「移動」「操作」などへの割り当ては InputRouter が決める。

| メンバ変数 | 型の扱い |
|---|---|
| `DeviceID deviceID` | 公開値 |
| `DeviceButtons buttons` | 公開値 |
| `AnalogAxes axes` | 公開値 |
| `PointerState pointer` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

機器から採取した値。ゲーム内の操作への対応は InputRouter が決める。

### InputFrame

操作に変換した押下、解放、保持、軸の値を持ち、その更新の入力としてシステムに渡る。

| メンバ変数 | 型の扱い |
|---|---|
| `FrameID frameID` | 公開値 |
| `ActionState actions` | 公開値 |
| `PointerState pointer` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

操作に変換した値。押下と解放は受け取った更新で一度だけ消費する。

### CharacterMotorComponent

速度、姿勢、移動に必要な設定と結果を保持する。衝突を使う移動計算は CharacterMovementSystem が実行する。

| メンバ変数 | 型の扱い |
|---|---|
| `Vector3 mVelocity` | クラスの所有・状態 |
| `LocomotionSettings mSettings` | クラスの所有・状態 |
| `CharacterPosture mPosture` | クラスの所有・状態 |
| `bool mIsGrounded` | クラスの所有・状態 |
| `std::optional<ComponentHandle> mBodyCollider` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const Vector3& GetVelocity() const` | public |
| `CharacterPosture GetPosture() const` | public |
| `bool IsGrounded() const` | public |
| `void ApplyMovement(const CharacterMoveResult& result)` | public |

移動の現在値と個体設定を保持し、形状そのものは ColliderComponent を参照する。

### PlayerInteractionComponent

注視・選択した対象へのハンドルと操作の状態を持つ。進捗の正本は長押し対象など各仕掛けが持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `std::optional<ComponentHandle> mTarget` | クラスの所有・状態 |
| `InteractionPhase mPhase` | クラスの所有・状態 |
| `InteractionSettings mSettings` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `std::optional<ComponentHandle> GetTarget() const` | public |
| `InteractionPhase GetPhase() const` | public |
| `void BeginInteraction(ComponentHandle target)` | public |
| `void ClearInteraction()` | public |

プレイヤーの操作先と状態を保持する。板付きドアの解除進捗など、対象自身の値は対象が所有する。

### PlayerHealthComponent

体力、回復・ダメージの結果、生死を保持する。死亡後の画面や進行の切り替えは GameFlow が担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `float mHealth` | クラスの所有・状態 |
| `float mMaxHealth` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `float GetHealth() const` | public |
| `bool IsDead() const` | public |
| `DamageResult ApplyDamage(float amount)` | public |
| `float Heal(float amount)` | public |

生死は体力から求める。死亡・受傷が確定した結果を返し、ゲーム進行を直接切り替えない。

### InventoryComponent

所持しているアイテム、選択スロット、使用に必要な状態を保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<ObjectHandle> mItems` | クラスの所有・状態 |
| `std::optional<std::size_t> mSelectedSlot` | クラスの所有・状態 |
| `std::size_t mCapacity` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool TryAdd(ObjectHandle item)` | public |
| `bool Remove(ObjectHandle item)` | public |
| `bool Select(std::size_t slot)` | public |
| `std::optional<ObjectHandle> GetSelectedItem() const` | public |

アイテム実体は世界が所有する。所持スロットの対象が無効になった場合は確定段階で外す。

### ItemComponent

拾う・持つ・使うのに共通する設定と所持状態を持つ。瓶や回復など個別の効果は対応するコンポーネントが担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `ItemDefinitionID mDefinitionID` | クラスの所有・状態 |
| `std::optional<ObjectHandle> mHolder` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `ItemDefinitionID GetDefinitionID() const` | public |
| `std::optional<ObjectHandle> GetHolder() const` | public |
| `void SetHolder(std::optional<ObjectHandle> holder)` | private |

インベントリーの所持スロットが正本。所持先の逆引き mHolder はインベントリーの追加・削除と同じ変更で反映する。

### DoorComponent

扉の角度、施錠、開閉規則を担当する。接触や操作の結果を更新し、確定した状態を表示や通行に使えるようにする。

| メンバ変数 | 型の扱い |
|---|---|
| `DoorSettings mSettings` | クラスの所有・状態 |
| `float mAngle` | クラスの所有・状態 |
| `float mAngularVelocity` | クラスの所有・状態 |
| `bool mIsLocked` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool TryOpen(const DoorOperation& operation)` | public |
| `void Update(float deltaTime)` | public |
| `void SetLocked(bool locked)` | public |
| `float GetAngle() const` | public |

扉の角度と施錠の正本。衝突と描画は確定した変換を使う。

### BarricadeComponent

板の本数、必要なアイテム、解除済みの板、長押しの進捗を管理する。解除が完了した結果を扉側へ伝える。

| メンバ変数 | 型の扱い |
|---|---|
| `ComponentHandle mDoor` | クラスの所有・状態 |
| `std::vector<ObjectHandle> mPlanks` | クラスの所有・状態 |
| `BarricadeSettings mSettings` | クラスの所有・状態 |
| `std::optional<ObjectHandle> mInteractor` | クラスの所有・状態 |
| `float mProgress` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool CanBegin(const InteractionContext& context) const` | public |
| `void Begin(ObjectHandle interactor)` | public |
| `BarricadeResult Continue(const InteractionContext& context, float deltaTime)` | public |
| `void End()` | public |
| `float GetProgress() const` | public |

解除状態と進捗の正本。板の破棄と扉の施錠変更は結果を通じて同じ確定段階で処理する。

### BottleComponent

飛行中かどうか、投擲と破砕の状態を持つ。破砕が確定した時点で音と粒子の発生に必要な結果を出す。

| メンバ変数 | 型の扱い |
|---|---|
| `BottleSettings mSettings` | クラスの所有・状態 |
| `BottleState mState` | クラスの所有・状態 |
| `Vector3 mVelocity` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Launch(const Vector3& velocity)` | public |
| `void ApplyFlightResult(const ProjectileStepResult& result)` | public |
| `BottleBreakResult Break(const Hit& hit)` | public |
| `BottleState GetState() const` | public |

所有・所持判定と投擲予測の判定条件を共有する。軌道表示は予測結果から作り、瓶の現在位置の正本は TransformComponent。

### LightSwitchComponent

参照した照明や回路への切替を扱う。見た目の点灯状態は確定した切替結果を使う。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<ComponentHandle> mTargetLights` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `LightChangeRequest Toggle(const World& world) const` | public |

照明のオン・オフは参照する光源の状態を読み、光源の変更要求を返す。

### CameraComponent

カメラ固有の投影設定と、ビューを組み立てるための視点データを持つ。各ウィンドウでどの視点を使うかはホストが選ぶ。

| メンバ変数 | 型の扱い |
|---|---|
| `CameraProjection mProjection` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const CameraProjection& GetProjection() const` | public |
| `CameraView MakeView(const Transform& worldTransform, Extent2D extent) const` | public |

投影設定を持つ。視点位置は世界の確定変換、どのビューへ使うかはホストの指定による。

### InteractionSystem

入力と世界への照会から操作対象を決め、開始・継続・中断を該当の仕掛けに渡す。対象固有の成功条件は各機能が判断する。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `std::optional<InteractionTarget> FindTarget(const World& world, const InteractionQuery& query) const` | public |
| `void AdvanceInteraction(World& world, const InputFrame& input, float deltaTime) const` | public |

対象を探し、特定の操作契約へ開始・継続・中断を振り分ける。可否と進捗は対象側が持つ。

### CharacterMovementSystem

入力または移動目標と形状を使い、物理への照会から実際の移動量、姿勢、接触結果を確定する。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `void Update(World& world, const InputFrame& input, float deltaTime) const` | public |

入力や移動目標から PhysicsWorld に照会し、各 CharacterMotorComponent と変換へ結果を反映する。

### GameEvent

死亡やクリアなど世界で確定した事実を値で伝える。受け取った GameFlow が状態遷移を判断する。

| メンバ変数 | 型の扱い |
|---|---|
| `GameEventKind kind` | 公開値 |
| `ObjectHandle source` | 公開値 |
| `GameEventPayload payload` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

死亡・クリアなど状態変化の値。破棄された source を解決できない場合も event の内容を扱える。

### UIModel

進捗、アイテム、説明、画面の状態を表示向けにまとめる。ゲームの体力や解除進捗は所有元から取得する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<UIWidgetViewData> widgets` | 公開値 |
| `std::optional<InteractionPromptData> interactionPrompt` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

確認済みのゲーム状態を読んで作る表示データ。実行中の体力・進捗などの正本はそれぞれのコンポーネント。

### UIViewBuilder

進行状態、対象、操作の進捗から、その画面で必要な UIModel を組み立てる。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `UIModel Build(const World* world, GameFlowState flowState) const` | public |

現在のゲーム状態から表示値を組み立てる。世界を準備中のフレームは進行状態からロード画面などを作る。

## 5. 物理、ナビゲーション、敵AI

### PhysicsWorld

登録された形状を管理し、Raycast、Sweep、Overlap などの問い合わせをその世界の対象に絞って実行する。

| メンバ変数 | 型の扱い |
|---|---|
| `CollisionBroadphase mBroadphase` | クラスの所有・状態 |
| `std::unordered_map<ComponentHandle, ColliderProxy> mRegisteredColliders` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Register(ComponentHandle handle, const ColliderSnapshot& collider)` | public |
| `void Update(ComponentHandle handle, const ColliderSnapshot& collider)` | public |
| `void Unregister(ComponentHandle handle)` | public |
| `std::optional<Hit> Raycast(const RayQuery& query) const` | public |
| `std::optional<Hit> Sweep(const SweepQuery& query) const` | public |
| `std::vector<Hit> Overlap(const OverlapQuery& query) const` | public |

形状の登録と広域候補は世界単位。形状設定は ColliderComponent、ワールド変換は確定した Transform から取得する。

### NavigationWorld

確定済み NavMesh を読み、動的な通行状態を世界ごとに更新して経路を返す。

| メンバ変数 | 型の扱い |
|---|---|
| `std::shared_ptr<const NavMeshAsset> mAsset` | 共有する不変の値 |
| `NavigationQueryService mQuery` | クラスの所有・状態 |
| `std::unordered_map<ObstacleID, bool> mBlockedObstacles` | クラスの所有・状態 |
| `NavigationRevision mRevision` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Bind(std::shared_ptr<const NavMeshAsset> asset)` | public |
| `std::optional<Path> FindPath(const PathQuery& query) const` | public |
| `void SetBlocked(ObstacleID obstacleID, bool blocked)` | public |
| `NavigationRevision GetRevision() const` | public |

ベイク結果の版を共有する。通行状態と問い合わせ用の実行資源は世界ごとに独立する。

### NavMeshAsset

経路探索に使う読み取り専用の地形・タイルデータを持つ。実行中の障害物フラグは NavigationWorld が持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `NavSettings settings` | 公開値 |
| `std::vector<NavMeshTile> tiles` | 公開値 |
| `std::vector<ObstacleDefinition> obstacles` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

ベイク済みのタイルと障害物IDの対応。実行中の通行フラグとは分離する。

### NavMeshBaker

編集・制作側の入力形状と設定から、保存可能な NavMeshAsset を作る。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `Result<NavMeshAsset> Bake(std::span<const BakeGeometry> geometry, const NavSettings& settings) const` | public |

形状と設定から公開前のベイク結果を作成する。NavigationWorld を直接置き換えない。

### ColliderComponent

箱・カプセル・メッシュなどの形状と照会時の条件を持つ。照会の実行と登録一覧は PhysicsWorld が担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `ColliderShape mShape` | クラスの所有・状態 |
| `CollisionLayer mLayer` | クラスの所有・状態 |
| `CollisionMask mMask` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const ColliderShape& GetShape() const` | public |
| `CollisionLayer GetLayer() const` | public |
| `CollisionMask GetMask() const` | public |
| `void SetShape(ColliderShape shape)` | public |

形状やレイヤーが変わった場合は次の変更確定で PhysicsWorld の派生値を更新する。

### NavObstacleComponent

世界に登録する障害物の識別・体積・状態を持つ。実際の通行フラグと経路照会の管理は NavigationWorld が行う。

| メンバ変数 | 型の扱い |
|---|---|
| `ObstacleID mObstacleID` | クラスの所有・状態 |
| `ObstacleSettings mSettings` | クラスの所有・状態 |
| `bool mIsBlocked` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `ObstacleID GetObstacleID() const` | public |
| `bool IsBlocked() const` | public |
| `void SetBlocked(bool blocked)` | public |

オブジェクト側の障害物状態。照会側の通行状態に反映するのは所属世界の登録処理。

### NavAgentComponent

現在の目的地、得られた経路、再探索に必要な状態を保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::optional<Vector3> mDestination` | クラスの所有・状態 |
| `std::optional<Path> mPath` | クラスの所有・状態 |
| `NavigationRevision mPathRevision` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void SetDestination(Vector3 position)` | public |
| `void SetPath(Path path, NavigationRevision revision)` | public |
| `void ClearPath()` | public |
| `std::span<const Vector3> GetPathPoints() const` | public |

移動目標と個体ごとの経路を持つ。再探索は所属世界のナビ版を比較して行う。

### EnemyAISystem

視聴覚・接触・記憶を基に、巡回・捜索・追跡・攻撃などの状態と次の行動を決める。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `void Update(World& world, float deltaTime) const` | public |

知覚・記憶を入力に行動を決める。発見、接触、物音の優先順をこの段階で明示する。

### EnemyAIComponent

敵の現在の行動状態と EnemyBlackboard を所有する。意思決定の順序とルールは EnemyAISystem で扱う。

| メンバ変数 | 型の扱い |
|---|---|
| `EnemyState mState` | クラスの所有・状態 |
| `EnemyBlackboard mBlackboard` | クラスの所有・状態 |
| `float mStateElapsedTime` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `EnemyState GetState() const` | public |
| `void ChangeState(EnemyState state)` | public |
| `EnemyBlackboard& GetBlackboard()` | public |
| `float GetStateElapsedTime() const` | public |
| `void AdvanceStateTime(float deltaTime)` | public |

個体の状態と記憶を所有する。知覚の取得と行動の適用は担当システムが行う。

### EnemyBlackboard

最後に見聞きした位置、疑念、検知結果など、次の意思決定に引き継ぐ情報を持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `std::optional<ObjectHandle> target` | 公開値 |
| `std::optional<Vector3> lastSeenPosition` | 公開値 |
| `std::optional<Vector3> lastHeardPosition` | 公開値 |
| `float suspicion` | 公開値 |
| `PerceptionFlags perceptions` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

判断のための保持値。視線や物音の発生源を所有しない。

### PerceptionSystem

センサーの設定、遮蔽物の照会、物音を使って、敵がいま得られる知覚結果を作る。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `PerceptionResult Evaluate(const World& world, ObjectHandle observer) const` | public |

視聴覚や遮蔽の結果を値で返す。AIの状態・描画カメラを変更しない。

### VisionComponent

視野角・距離・視点に関する条件を持つ。対象が見えるかは PerceptionSystem が照会する。

| メンバ変数 | 型の扱い |
|---|---|
| `VisionSettings mSettings` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const VisionSettings& GetSettings() const` | public |
| `void SetSettings(const VisionSettings& settings)` | public |

視野角、距離、視点指定を持つ。実際の遮蔽判定は PerceptionSystem に渡す。

### HearingComponent

敵ごとの聴取条件を持つ。物音の発生は世界の SoundEventBuffer から受ける。

| メンバ変数 | 型の扱い |
|---|---|
| `HearingSettings mSettings` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const HearingSettings& GetSettings() const` | public |
| `void SetSettings(const HearingSettings& settings)` | public |

聴取の条件。購読自体は所属世界のイベント経路に登録する。

### PatrolRouteComponent

巡回する地点の参照と順番を保持する。次に巡回するかどうかは EnemyAISystem が判断する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<ObjectHandle> mPoints` | クラスの所有・状態 |
| `bool mIsLooping` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `std::span<const ObjectHandle> GetPoints() const` | public |
| `bool IsLooping() const` | public |

巡回地点の制作設定。敵の現在の巡回位置は個体の実行状態として扱う。

### PeekPointComponent

覗きに使える位置、向き、姿勢や候補条件を保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `PeekSettings mSettings` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const PeekSettings& GetSettings() const` | public |

覗きの向き、姿勢、候補条件。覗く判断や進捗は敵のAI側が持つ。

### EnemyAttackComponent

攻撃範囲、発生時刻、進行状態を保持する。命中・効果の結果をゲーム内処理に渡す。

| メンバ変数 | 型の扱い |
|---|---|
| `AttackSettings mSettings` | クラスの所有・状態 |
| `AttackState mState` | クラスの所有・状態 |
| `float mElapsedTime` | クラスの所有・状態 |
| `bool mHasAppliedHit` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void BeginAttack()` | public |
| `AttackResult AdvanceAttack(float deltaTime, const AttackContext& context)` | public |
| `void CancelAttack()` | public |
| `bool IsAttacking() const` | public |

攻撃の進行値と命中の重複防止を持つ。移植時は現行の設定時刻・命中順と比較する。

### SoundEventBuffer

発生源と位置を含むゲーム内の物音を、その世界の知覚処理が読む区間だけ保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<SoundEvent> mEvents` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void Emit(SoundEvent event)` | public |
| `std::span<const SoundEvent> ReadForStep() const` | public |
| `void ClearStep()` | public |

世界内の音イベントを保持する。知覚と再生要求の生成に使った段階の終わりに消去する。

## 6. アセット、アニメーション、モデルと描画

### ModelImporter

モデルファイルからメッシュ、素材参照、骨などを読み、ModelAsset の制作・実行用データを作る。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `Result<ModelAsset> Import(const std::filesystem::path& file, const ModelImportSettings& settings) const` | public |

元モデルから頂点・素材・骨のCPUデータを作る。GPUリソースは作らない。

### ModelAsset

メッシュの集合、必要に応じた骨格、素材への参照を持つ。個別オブジェクトの姿勢・素材上書きは含めない。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `std::vector<MeshData> meshes` | 公開値 |
| `std::vector<AssetID> materialIDs` | 公開値 |
| `std::optional<SkeletonAsset> skeleton` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

モデルの一つの公開版。個体の再生時刻、姿勢、素材の上書きは持たない。

### MeshData

頂点、インデックス、サブセットと境界など、描画や形状処理に使うデータを保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `VertexData vertices` | 公開値 |
| `std::vector<std::uint32_t> indices` | 公開値 |
| `std::vector<MeshSubset> subsets` | 公開値 |
| `BoundingBox bounds` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

描画用サブセットと形状。衝突とベイクは同じ元形状を入力に使える。

### MaterialAsset

色、テクスチャ参照、シェーダーに渡す素材の値を持つ。個体ごとの上書きは MeshRenderComponent 側で持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `MaterialParameters parameters` | 公開値 |
| `MaterialTextureIDs textureIDs` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

共有するマテリアル定義。個体の上書きとは区別する。

### SkeletonAsset

骨名・親子、バインド姿勢やメッシュとの対応を持つ。現在の骨姿勢は AnimatorComponent と Pose が持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<SkeletonJoint> joints` | 公開値 |
| `std::unordered_map<std::string, JointIndex> jointByName` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

骨の並びと親・バインドの情報。名前索引は公開前に対応を確定する。

### AnimationClipAsset

キーフレーム、時間範囲、イベントなどクリップに共通するデータを保持する。個体ごとの再生時刻は含めない。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `float duration` | 公開値 |
| `std::vector<AnimationChannel> channels` | 公開値 |
| `std::vector<AnimationEvent> events` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

クリップの公開版。イベントはその版のデータで、個体ごとの再生値を持たない。

### AnimatorComponent

再生中のクリップ、時刻、ブレンド状態、確定した Pose を持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `AnimationPlaybackState mPlayback` | クラスの所有・状態 |
| `std::optional<Pose> mPose` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void Play(AssetID clipID, const PlaybackSettings& settings)` | public |
| `void Stop()` | public |
| `const AnimationPlaybackState& GetPlayback() const` | public |
| `const Pose* TryGetPose() const` | public |
| `void SetPose(Pose pose)` | public |

アニメーションの更新段階で姿勢を確定し、描画はその結果を取得する。

### MeshRenderComponent

モデルID、素材の上書き、表示や影の設定を保持する。Direct3D のバッファ操作はレンダラー側が行う。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID mModelID` | クラスの所有・状態 |
| `MaterialOverrides mMaterialOverrides` | クラスの所有・状態 |
| `bool mCastsShadow` | クラスの所有・状態 |
| `bool mReceivesShadow` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `AssetID GetModelID() const` | public |
| `void SetModelID(AssetID modelID)` | public |
| `const MaterialOverrides& GetMaterialOverrides() const` | public |
| `bool CastsShadow() const` | public |
| `bool ReceivesShadow() const` | public |

表示と影に必要な個体設定。頂点バッファの寿命は描画側が持つ。

### Pose

一個体の最新の評価済み骨行列を持ち、ゲーム側の骨照会や描画フレームの収集に使う。

| メンバ変数 | 型の扱い |
|---|---|
| `PoseVersion version` | 公開値 |
| `std::vector<Matrix> jointWorldMatrices` | 公開値 |
| `std::vector<Matrix> skinningMatrices` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

実行世界で確定した姿勢。骨照会と描画収集は更新段階を指定してこの値を参照する。

### AnimationSystem

再生時刻を進め、補間とブレンド、必要な IK を評価し、通知と骨姿勢を確定する。

| メンバ変数 | 型の扱い |
|---|---|
| — | 保持する状態なし |

| 関数の宣言 | アクセス |
|---|---|
| `void Advance(World& world, float deltaTime) const` | public |
| `void EvaluatePose(World& world, const AssetStore& assets) const` | public |

再生を進めて通知を確定し、世界の変換とクリップから姿勢を作る。GPU提出とは独立。

### PoseSnapshot

確定した Pose を描画用の版として保持する。提出したフレーム内の影と本体が同じ値を読む。

| メンバ変数 | 型の扱い |
|---|---|
| `PoseVersion version` | 公開値 |
| `std::vector<Matrix> skinningMatrices` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

一つの描画フレーム内で共有する姿勢の値。以降の更新で変化しない。

### ViewFrame

カメラと、そのビューに提出するメッシュ・UIなどの描画項目をまとめる。

| メンバ変数 | 型の扱い |
|---|---|
| `ViewID viewID` | 公開値 |
| `CameraView camera` | 公開値 |
| `ViewSettings settings` | 公開値 |
| `std::vector<DrawItem> drawItems` | 公開値 |
| `UIModel ui` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

一つのビューの確定済み描画入力。

### DrawItem

モデルの版、変換、素材、必要な姿勢の参照を携える。ゲームオブジェクトを探す処理は FrameBuilder が担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::shared_ptr<const ModelAsset> model` | 公開値 |
| `Matrix worldMatrix` | 公開値 |
| `std::optional<PoseIndex> poseIndex` | 公開値 |
| `MaterialOverrides materialOverrides` | 公開値 |
| `RenderFlags flags` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

モデルの版を保持する。姿勢は同じ RenderFrame の中で参照する。実行世界のポインターは保持しない。

### RenderPipeline

影、不透明、ガラス、半透明、ポスト処理、UI などの入力・出力・実行順を管理する。

| メンバ変数 | 型の扱い |
|---|---|
| `TextRenderer mTextRenderer` | クラスの所有・状態 |
| `PostProcess mPostProcess` | クラスの所有・状態 |
| `RenderPassResources mResources` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Init(RenderDevice& renderDevice)` | public |
| `void RenderShadows(const RenderFrame& frame, RenderDevice& renderDevice)` | public |
| `void RenderView(const RenderFrame& frame, const ViewFrame& view, ViewSurface& surface, RenderDevice& renderDevice)` | public |
| `void Uninit()` | public |

パスの順序と読み書きする資源を管理する。影の候補はフレーム単位で再利用する。

### RenderDevice

Direct3D 11 のデバイス、コンテキスト、共有キャッシュの所有とデバイス寿命を管理する。

| メンバ変数 | 型の扱い |
|---|---|
| `Microsoft::WRL::ComPtr<ID3D11Device> mDevice` | クラスの所有・状態 |
| `Microsoft::WRL::ComPtr<ID3D11DeviceContext> mContext` | クラスの所有・状態 |
| `GpuAssetCache mGpuAssetCache` | クラスの所有・状態 |
| `std::thread::id mOwnerThread` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Init()` | public |
| `ID3D11Device* GetDevice() const` | public |
| `ID3D11DeviceContext* GetContext() const` | public |
| `GpuAssetCache& GetAssetCache()` | public |
| `void Uninit()` | public |

デバイスとコンテキストを所有する。コンテキストは所有スレッドに限り借用できる。

### GpuAssetCache

モデルやテクスチャの版から GPU バッファ・テクスチャを作り、該当デバイス内で共有する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::unordered_map<GpuAssetKey, GpuResource> mResources` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const GpuResource* Find(GpuAssetKey key) const` | public |
| `Result<GpuAssetKey> EnsureModel(const ModelAsset& model, ID3D11Device& device)` | public |
| `Result<GpuAssetKey> EnsureTexture(const TextureAsset& texture, ID3D11Device& device)` | public |
| `void ReleaseUnused()` | public |
| `void Uninit()` | public |

アセットのIDと版をキーにGPU資源を共有する。GCとデバイス解放は、まだ描画が参照する資源を除外する。

### ViewSurface

色・深度・中間面など、ビューやウィンドウの寸法に従う GPU リソースを保持する。

| メンバ変数 | 型の扱い |
|---|---|
| `Microsoft::WRL::ComPtr<IDXGISwapChain> mSwapChain` | クラスの所有・状態 |
| `ViewTargets mTargets` | クラスの所有・状態 |
| `Extent2D mExtent` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Init(RenderDevice& renderDevice, NativeWindowHandle window, Extent2D extent)` | public |
| `bool Resize(RenderDevice& renderDevice, Extent2D extent)` | public |
| `bool Present()` | public |
| `void Uninit()` | public |

一つの出力先のサイズ依存資源を所有する。リサイズ時に対象ビューの資源だけを更新する。

## 7. ライト、画面UI、粒子とビュー

### LightComponent

色、強さ、範囲、影設定などを持つ。照明と影パスに必要な描画用データは FrameBuilder が集める。

| メンバ変数 | 型の扱い |
|---|---|
| `LightSettings mSettings` | クラスの所有・状態 |
| `bool mIsOn` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `const LightSettings& GetSettings() const` | public |
| `bool IsOn() const` | public |
| `void SetOn(bool enabled)` | public |

光源の制作設定と実行中の点灯状態の正本。描画用ライトはそこから収集する。

### ImageComponent

画像アセットID、色などの表示値を保持する。レイアウトと描画資源は担当する型から受け取る。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID mTextureID` | クラスの所有・状態 |
| `Color mTint` | クラスの所有・状態 |
| `ImageLayout mImageLayout` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `AssetID GetTextureID() const` | public |
| `Color GetTint() const` | public |
| `void SetTextureID(AssetID textureID)` | public |
| `void SetTint(Color tint)` | public |

画像と色を持つ。画面内矩形は UI のレイアウトから取得する。

### TextComponent

表示する文言・書式・表示状態を持つ。実機での文字の生成・描画は TextRenderer が担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::string mText` | クラスの所有・状態 |
| `TextStyle mStyle` | クラスの所有・状態 |
| `std::size_t mVisibleCharacters` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `std::string_view GetText() const` | public |
| `void SetText(std::string text)` | public |
| `void SetVisibleCharacters(std::size_t count)` | public |

文字列・書式・文字送りの表示状態を持つ。実機文字資源は描画側で作る。

### ButtonComponent

選択、押下、有効状態と実行する操作の設定を持つ。入力からの状態更新は UISystem が担当する。

| メンバ変数 | 型の扱い |
|---|---|
| `ActionID mActionID` | クラスの所有・状態 |
| `ButtonState mState` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `ActionID GetActionID() const` | public |
| `ButtonState GetState() const` | public |
| `void SetState(ButtonState state)` | public |

選択・押下を UISystem が更新する。表示と押下の結果は同じ状態を読む。

### ParticleEmitterComponent

粒子の効果ID、発生位置、発生の設定・開始状態を持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID mEffectID` | クラスの所有・状態 |
| `ParticleEmissionState mEmissionState` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `AssetID GetEffectID() const` | public |
| `void Play()` | public |
| `void Stop()` | public |
| `bool IsPlaying() const` | public |

発生を制御する。実際の粒子一覧とその運動は ParticleSystem が所有する。

### UISystem

ボタンの選択・決定やレイアウトを処理し、画面へ渡せる状態にまとめる。

| メンバ変数 | 型の扱い |
|---|---|
| `std::optional<ComponentHandle> mFocusedButton` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void Update(World& world, const InputFrame& input, float deltaTime)` | public |
| `UIModel BuildView(const World& world, const UIViewInput& view) const` | public |

選択と入力を更新し、親子のレイアウトから表示値を組み立てる。

### ParticleSystem

エミッター設定から発生した粒子の運動・寿命を更新し、描画フレームへ取り出せる結果を用意する。

| メンバ変数 | 型の扱い |
|---|---|
| `std::vector<ParticleState> mParticles` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void Update(World& world, const AssetStore& assets, float deltaTime)` | public |
| `std::vector<ParticleDrawItem> BuildDrawItems() const` | public |
| `void Clear()` | public |

実行中の粒子の正本を持つ。描画用に必要な値を取り出せる。

### ViewSettings

カメラの上書き、表示フィルター、デバッグカテゴリなど、GameView・SceneView 固有の条件を持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `ViewID viewID` | 公開値 |
| `std::optional<CameraView> cameraOverride` | 公開値 |
| `RenderFilter filter` | 公開値 |
| `DebugCategories debugCategories` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

ウィンドウ側で指定する視点と表示条件。ゲーム世界のカメラ自体は書き換えない。

### TextRenderer

文字と書式から描画用資源と寸法を作り、指定された画面またはワールド UI に描画する。

| メンバ変数 | 型の扱い |
|---|---|
| `TextBackend mBackend` | クラスの所有・状態 |
| `std::unordered_map<TextTextureKey, TextTexture> mTextures` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Init(RenderDevice& renderDevice)` | public |
| `TextMetrics Measure(const TextLayout& layout) const` | public |
| `void Draw(const TextDrawItem& item, ViewSurface& surface)` | public |
| `void Uninit()` | public |

文字の実機資源と描画を担当し、文字送りの状態は参照する値から受ける。

### PostProcess

シーンの色を受け取り、指定された効果を順に適用して出力先への画像を作る。

| メンバ変数 | 型の扱い |
|---|---|
| `PostProcessPipelineState mPipelineState` | クラスの所有・状態 |
| `PostProcessResources mResources` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `bool Init(RenderDevice& renderDevice)` | public |
| `void Execute(const PostProcessInput& input, ViewSurface& surface)` | public |
| `void Uninit()` | public |

シーンカラーと画面効果の指定を受け、出力面へ合成する。

### TextureAsset

画像の版を特定するデータを持つ。利用する Direct3D のテクスチャは GPU キャッシュが管理する。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `TextureDescription description` | 公開値 |
| `std::vector<std::byte> imageData` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

画像の公開版。D3Dテクスチャは GpuAssetCache が作る。

### ParticleEffectAsset

発生・運動・色・寿命など制作時に設定する共通の値を持つ。発生後の個々の粒子は ParticleSystem が持つ。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `ParticleSettings settings` | 公開値 |
| `AssetID textureID` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

粒子の共通定義。実行個体の寿命・位置は ParticleSystem が管理する。

## 8. 音声とデバッグ出力

### SoundEvent

音の種類、位置、発生元などを持ち、実行世界内の聴覚判定に使う。

| メンバ変数 | 型の扱い |
|---|---|
| `ObjectHandle source` | 公開値 |
| `SoundID soundID` | 公開値 |
| `Vector3 position` | 公開値 |
| `float strength` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

世界内で聞こえる物音の発生値。実機出力のボイスは含まない。

### AudioRequest

セッションID、音声IDなど出力に必要な値を持つ。AudioEngine が再生対象を作り、停止もセッション単位で扱う。

| メンバ変数 | 型の扱い |
|---|---|
| `SessionID sessionID` | 公開値 |
| `SoundID soundID` | 公開値 |
| `AudioAction action` | 公開値 |
| `float volume` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

再生・停止など音声側へ渡す値。所有世界や発生オブジェクトのポインターを含まない。

### BGMFader

曲ごとのフェードの進み具合と目標音量を扱い、ボイスへ適用する値を AudioEngine に返す。

| メンバ変数 | 型の扱い |
|---|---|
| `std::unordered_map<VoiceID, FadeState> mFades` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `void BeginFade(VoiceID voiceID, const FadeSettings& settings)` | public |
| `std::vector<VoiceGainChange> Update(float deltaTime)` | public |
| `void Cancel(VoiceID voiceID)` | public |

フェードの進捗を値として持ち、Voice に適用する変更量を返す。

### Voice

再生中のボイスの資源と、再生している音声データの参照を保持する。AudioEngine が停止・解放を管理する。

| メンバ変数 | 型の扱い |
|---|---|
| `VoiceID mID` | クラスの所有・状態 |
| `SessionID mSessionID` | クラスの所有・状態 |
| `std::shared_ptr<const SoundAsset> mAsset` | 共有する不変の値 |
| `NativeAudioVoice mVoice` | クラスの所有・状態 |

| 関数の宣言 | アクセス |
|---|---|
| `VoiceID GetID() const` | public |
| `SessionID GetSessionID() const` | public |
| `void SetVolume(float volume)` | public |
| `void Pause()` | public |
| `void Resume()` | public |
| `void Stop()` | public |

実機の音声と版の参照を保持する。資源は AudioEngine の管理下で解放される。

### SoundAsset

再生に使う音源のデータを保持する。個々の再生位置や音量は Voice が扱う。

| メンバ変数 | 型の扱い |
|---|---|
| `AssetID id` | 公開値 |
| `AssetVersion version` | 公開値 |
| `AudioFormat format` | 公開値 |
| `std::vector<std::byte> samples` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

再生される音声の公開版。再生位置やボイスの音量を持たない。

### DebugDrawFrame

世界が出力した当たり判定、経路、知覚などの形状を、ビュー側でカテゴリを選んで表示できる形にまとめる。

| メンバ変数 | 型の扱い |
|---|---|
| `FrameID frameID` | 公開値 |
| `std::vector<DebugPrimitive> primitives` | 公開値 |

| 関数の宣言 | アクセス |
|---|---|
| — | 値の受け渡しに使う。独自メソッドなし |

そのフレームの診断形状。選択されたビュー向けにカテゴリで絞り込める。
