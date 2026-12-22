# アニメーション周りの設計見直し案（第3版）のレビュー

対象は [AnimationRedesignProposal.md](AnimationRedesignProposal.md) の第3版。基準と確認時点の `HEAD` は同じ `f37ff4ca4684afc58491662c38a91e1942e7e02e`。ソース、保存済みデータ、アセット一覧と既存テストの内容を確認し、他エンジンとの比較には公式資料を使った。今回はビルド・既存テスト・一時プログラムを実行していない。Assimp の実測値を引用する箇所は前回レビューの計測に基づく。 [AnimationRedesignReview.md:3](AnimationRedesignReview.md#L3)

## 設計の総評

**判定** 修正が必要。骨格・再生・描画を分ける方向と、腕ごとに `LimbIK` を付ける構成には同意する。先行着手の条件は、攻撃の有効区間と、その区間の鉈の姿勢を同じ再生から取り出し、描画の有無にかかわらず同じ判定を行えること。次に、誰が姿勢を確定し、いつゲーム処理から読めるかを決める。ここを決めると、Renderer から IK とイベントを外せる。 [AnimationRedesignProposal.md:524](AnimationRedesignProposal.md#L524) · [AnimationRedesignProposal.md:599](AnimationRedesignProposal.md#L599) · [AnimationRedesignProposal.md:940](AnimationRedesignProposal.md#L940) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671)

| 観点 | 良い所 | 直すべき所 | 優先度 |
|---|---|---|---|
| 責務 | `Skeleton`、描画用メッシュ、再生、IK、音を分ける。 | 確定姿勢の持ち主を `Animator` 側に一つ決める。`WeaponHitbox` は接触の問い合わせ、`EnemyAttack` はダメージ・破壊、`StateAttack` は攻撃の開始と終了を担当する。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) | 高 |
| 依存方向・ヘッダー | ソルバーとデータを `System` に置く方針は明快。 | `System/Debug → Component/Animation` と描画側による IK 呼び出しを整理する。パネルは共有の評価器を使い、エディターの入口から起動する。イベント受信は細いインターフェースに依存させ、`Animator.h` の取り込みは具体型を呼ぶ `.cpp` に絞る。 [AnimationRedesignProposal.md:959](AnimationRedesignProposal.md#L959) · [AnimationRedesignProposal.md:999](AnimationRedesignProposal.md#L999) · [Component.h:8](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L8) | 高 |
| 部品間の参照 | 左右を手足の役割で選ぶ方針と、読込後の引き継ぎが入った。 | 同一オブジェクトの利用先は必要な時点で解決し、複数候補は役割で選ぶ。他オブジェクトの目標は UUID で解決する。通知・評価中の追加削除と、無効化・再有効化時の扱いを先行段階で決める。 [GameObject.h:177](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L177) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21) | 高 |
| データと寿命 | 不変の共有データと編集用コピーの方針は適切。 | モデルとクリップの世代、再生が握るメタデータの版、`ClipBinding` の破棄条件を明記する。保存した版のイベントと緩急を一緒に公開し、進行中の振りでは開始時の版を使う。 [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) · [AnimationClip.h:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L41) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94) | 高 |
| 1フレームの流れ | 現行の時刻更新順に戻し、影と本体で同じ姿勢を使う。 | 「指示は次フレームから」は時間を進める操作に限る。現行ではシークやクロスフェードの指示はそのフレームの描画にも反映される。判定に必要な区間サンプルと描画用の確定姿勢の用途を明確にし、攻撃の成否を描画パスから切り離す。 [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [SkeletalMeshRenderer.cpp:207](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L207) · [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [SkeletalMeshRenderer.cpp:622](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L622) | 高 |
| 拡張 | 役割表・骨参照・IK の分離は別モデルにも使える。 | 足は接地・骨盤、指は局所回転、上半身レイヤーは骨マスクと明示した合成順が必要。今は IK の入力と姿勢合成の境界だけ用意する。ノブには安定したシーン参照を使い、ドア角はドア側が決める。 [AnimationRedesignProposal.md:612](AnimationRedesignProposal.md#L612) · [AnimationRedesignProposal.md:746](AnimationRedesignProposal.md#L746) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) | 中 |
| 最小構成 | 既存ブレンダーとイベント編集画面を再利用できる。 | 先行は非ループ攻撃の区間1本、数字入力と帯表示まで。`HandMotion` はまず1動作のキー列と実行用状態を値型で持つ。プレビューはモデル1体の表示・再生・シークから始める。 [AnimationEventEditor.cpp:176](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L176) · [AnimationEventEditor.cpp:312](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L312) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [AnimationRedesignProposal.md:803](AnimationRedesignProposal.md#L803) | 中 |
| 他エンジン | 1チェーン1制約、編集用タイムライン、動きに同期する目印は事例がある。 | 取り入れるのは制約の明示順と再生終了・中断の区別。リターゲット、汎用グラフ、任意メソッド呼び出しは現要件から外せる。 | 中 |

### 現行の依存

実線はヘッダーの直接 include または値メンバーによる型の依存、破線は `.cpp` からの操作・問い合わせ、または実行時の通知を示す。代表的な依存を記した。通知先の具体型は描画部品に含まれない。 [EnemyAnimator.h:3](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L3) · [PlayerAnimator.h:8](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L8) · [SkeletalMeshRenderer.h:3](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L3) · [AnimationBlender.h:3](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L3) · [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285) · [WeaponSparkEmitter.cpp:167](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L167) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [EnemyPeekPlanner.cpp:255](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L255) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119)

```mermaid
flowchart LR
    EA[EnemyAnimator] --> R[SkeletalMeshRenderer]
    EA -. 計画と接触重み .-> EP[EnemyPeekPlanner]
    EP -. クリップ尺 .-> RM[ResourceManager]
    EP -. クリップパス .-> AR[AssetRegistry]
    PA[PlayerAnimator] -. 再生と位相 .-> R
    WS[WeaponSparkEmitter] -. 刃の点と骨行列 .-> R
    R --> M[SkeletalMesh]
    R --> B[AnimationBlender]
    B --> Clip[AnimationClip / AnimationEvent]
    B --> M
    RM -. ロード .-> M
    R --> EE[AnimationEventEditor]
    R -. モデル・クリップのパス .-> AR
    EE -. イベント表を編集 .-> Clip
    R -. 受信型を照会 .-> Rec[IAnimationEventReceiver]
    A[EnemyAttack / EnemyMover] --> Rec
    R -. 受信側へ通知 .-> A
    ST[StateAttack] -. 時刻と攻撃結果 .-> A
    Inv[PlayerInventory] -. 使用と所持 .-> Item[ItemComponent]
```

### 第3版の依存と、推奨する整理

下図は第3版に書かれた依存を中心に、必要な受け渡しを補ったもの。太線は解消する箇所。現時点で新規ヘッダーの循環が存在するという意味ではない。レンダラーが確定姿勢を Animator に要求し、Animator が Renderer から骨格・描画補正を都度取得する構成にすると、互いの初期化・更新に依存する。Renderer の型が必要な箇所は部品側の接続点に閉じ、評価器に骨格・ルート変換を値または読み取り専用参照で渡す。 [AnimationRedesignProposal.md:912](AnimationRedesignProposal.md#L912) · [AnimationRedesignProposal.md:938](AnimationRedesignProposal.md#L938) · [AnimationRedesignProposal.md:959](AnimationRedesignProposal.md#L959) · [AnimationRedesignProposal.md:1011](AnimationRedesignProposal.md#L1011) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695)

```mermaid
flowchart LR
    subgraph S["System のデータと評価処理"]
        Sk[Skeleton]
        M[SkeletalMesh] --> Sk
        CB[ClipBinding] --> Sk
        CB --> Clip["AnimationClip / Event / TimeCurve"]
        Rig[HumanoidRig] --> Sk
        Bone[BoneReference] --> Sk
        Eval[姿勢評価と IK ソルバー] --> Sk
    end
    subgraph C["Component"]
        A[Animator]
        P[IPoseModifier]
        IK[LimbIK / LookAtIK] --> P
        Render[SkeletalMeshRenderer]
        Rec[IAnimationEventReceiver]
        Sound[AnimationEventSound] --> Rec
        W[WeaponHitbox] --> Rec
        H[HandMotion]
    end
    A --> CB
    A -. 姿勢を求める .-> Eval
    IK --> Rig
    IK -. 数学処理 .-> Eval
    Render --> M
    Render -. 最終姿勢を読む .-> A
    Render == 提案では描画側が適用 ==> P
    A -. 推奨する適用の持ち主 .-> P
    A -. 通知 .-> Rec
    W --> Bone
    H -. 片手の目標 .-> IK
    Ed["System/Debug の Preview"] == 提案の依存 ==> C
    Ed -. 推奨する依存 .-> Eval
    Game[ゲーム側の判断] -. 再生の指示 .-> A
```

- **消える依存**。移行後の `SkeletalMeshRenderer.h → AnimationEventEditor.h / AnimationBlender.h`、`EnemyAnimator.h → SkeletalMeshRenderer.h`。後者は設定が Renderer の内部型なので現状は include が必要。新しい API では `Animator`、`LimbIK`、`LookAtIK` のポインタは前方宣言し、具体型のメソッド呼び出しは `.cpp` から直接 include する。既存の `AnimationBlender` にある `SkeletalMesh::NodeTransform` も独立した姿勢型に移すと、評価側からメッシュヘッダーを外せる。 [EnemyAnimator.h:3](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L3) · [EnemyAnimator.h:46](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L46) · [AnimationBlender.h:5](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L5) · [SkeletalMeshRenderer.h:3](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L3)
- **増える依存**。Renderer は確定姿勢、Animator は `ClipBinding`・評価器・受信インターフェース、IK は解決済み Rig とソルバーを見る。プレビューは評価器と描画用入口を直接使う。現行の Debugger は具体的なゲーム部品も扱うので、エディター統合側の既存境界として扱う。ファクトリー、デバッグパネルの起動、シーン構築のような配線はアプリケーション側に寄せ、`System/Animation` には GameObject・ImGui・物理問い合わせを持ち込まない。現行の `PhysicsQuery` はゲーム側 Collider を扱う既存境界なので、アニメーション計算からは呼ばない。 [ComponentFactory.cpp:83](../DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp#L83) · [Debugger.cpp:346](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L346) · [PhysicsQuery.cpp:24](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L24) · [Application.cpp:73](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L73)
- **循環を防ぐ受け渡し**。Animator と Renderer は同じ不変骨格を共有し、根元の描画補正を姿勢評価の入力として渡す。パネルから C++ のゲーム部品をまとめて引く依存を外し、共通の `AnimationBlender` と姿勢評価・描画ヘルパーでプレビューを組む。過渡期の旧 API は片方向の委譲に限定する。 [AnimationRedesignProposal.md:386](AnimationRedesignProposal.md#L386) · [AnimationRedesignProposal.md:917](AnimationRedesignProposal.md#L917) · [AnimationRedesignProposal.md:1013](AnimationRedesignProposal.md#L1013)
- **`605bf6af` との整合**。同コミットは Component と GameObject のヘッダーから Renderer と SceneManager を外し、実処理を `.cpp` に寄せた。今回も `PoseModifierContext` を参照で受けるインターフェースや `AnimationEventInfo` の宣言は前方宣言で済む。値型と継承元は必要な小さいヘッダーを直接読む。テストも推移的 include に依存している箇所を確認する。 [Component.h:8](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L8) · [GameObject.h:13](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L13) · [GameObject.cpp:15](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L15) · [IAnimationEventReceiver.h:4](../DirectXFrameworkVer2/Source/Component/Common/IAnimationEventReceiver.h#L4)

### ゲーム側の移行先と参照方法

| 呼び出し側 | 依存先と責務 | 参照方法 |
|---|---|---|
| `EnemyAnimator` | `Animator` の再生と、片腕・顔の目標設定。姿勢計算やクリップ解析は共通側。 | 同一オブジェクトの Animator は一つ、LimbIK は役割で選ぶ。現在の問い合わせに対応する頭方向を確定姿勢の読み取り側へ公開する。 [EnemyAnimator.cpp:144](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L144) · [EnemyAnimator.cpp:266](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L266) |
| `EnemyPeekPlanner` | 計画、固定したクリップの長さと4点のメタデータ。 | 用意済みの共有クリップないし必要な4時刻を読む。Rig、Renderer、LimbIK は不要。現在どの再生を評価するかは EnemyAnimator が決める。 [EnemyPeekPlanner.cpp:255](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L255) · [EnemyPeekPlanner.cpp:267](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L267) · [EnemyAnimator.cpp:174](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L174) |
| `EnemyAttack` | 既存のダメージ・出血・壊す対象の方針。調理の `Chop` は既存の受信経路。 | `WeaponHitbox` からは検証済みの候補を受け取る。ダメージのために Animator や骨格を参照する必要はない。 [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [EnemyAttack.cpp:131](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L131) · [EnemyAttack.cpp:153](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L153) |
| `StateAttack` | 攻撃試行・中断・ステート遷移。 | `EnemyAttack` / ゲーム側の窓口が、開始した再生の識別子と完了状態を管理する。イベント名、Renderer、物理問い合わせは状態クラスに広げない。 [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [StateAttack.cpp:67](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L67) |
| `WeaponSparkEmitter` | `BoneReference`、刃に属するメッシュ点、確定姿勢。 | メッシュの版が変われば点と参照を再解決し、火花には前回姿勢を使ってよいか個別に決める。Hitbox との相互参照は不要。 [WeaponSparkEmitter.cpp:160](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L160) · [WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177) · [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190) |
| `PlayerAnimator` | `Animator` の枠と外部位相、既存の体の描画補正。 | 一意の再生部品に指示し、描画補正の接続は当面 `.cpp` に置く。持ち物、HandMotion、個々の IK の寿命を管理しない。 [PlayerAnimator.cpp:127](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L127) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175) |
| `PlayerInventory` | 所持 UUID、左手専用状態と選択スロット、使用の開始・キャンセル。 | 手の状態を片方向に渡す。G3 では手の目標を決める入口を一つにし、Inventory と HandMotion が同じ腕へ別々に書き込む構成を避ける。 [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:243](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L243) · [PlayerInventory.cpp:268](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L268) |
| `ItemComponent` | 握る点、所持時とワールドの設定、使用・解放の結果。 | 手の API は不要。`HandMotion` は目標と時刻の印を返し、所有者側が既存の `Use` を呼ぶ。 [ItemComponent.cpp:134](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L134) · [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [PlayerInventory.cpp:155](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L155) |

`LimbIK → HumanoidRig` は現在のモデルに結び付いた読み取り専用の共有値を使い、Skeleton が変われば同時に再解決する。`WeaponHitbox → Animator` は開始のための購読登録を保持する必要はなく、攻撃の再生識別子付きの通過区間を、その更新でゲーム側から渡す。実行の都合で受信インターフェースを使う場合も、その参照をイベント処理外まで保持しない。`HandMotion → LimbIK` は左右の役割で解決し、同時に複数の動作が同じ手を要求する場合の優先権を決める。`GameObjectReference` は現在のシーンに対して解決するのでワーカーの `LoadComponent` で呼ばず、ロード完了後か使用直前に解決する。生ポインタをキャッシュするのは、所有者と世代を検証できる場合に限る。 [GameObject.h:177](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L177) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21) · [SceneBuilder.cpp:125](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L125) · [Scene.cpp:135](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L135)

### データの持ち主

| データ | 作成・所有 | 更新時の扱い |
|---|---|---|
| クリップのキー・Skeleton・メッシュ | ローダーが作成し `ResourceManager` が共有する。再生トラックと利用部品が必要な世代を保持する。 | パスに加え再読込を区別する。再生中のキーやノード配列を直接変更せず、次の再生または切替境界で新世代を使う。 [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) · [ResourceManager.cpp:97](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L97) · [ResourceManager.cpp:115](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L115) |
| イベント・緩急 | クリップの補助ファイルから一組の不変データを読み、トラック開始時にその版を取得する。 | パネルの編集はコピー。検証とファイル保存が成功した後に公開し、進行中のトラックと有効区間は元の版で完走または中断する。 [AnimationClip.h:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L41) · [AnimationEvent.cpp:71](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L71) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94) |
| `.rig.json` | モデルごとの名前と役割を値として読む。解決済み番号は骨格の版にひも付ける。 | 同名でも再読込時は再解決。モデルと Rig の両方がそろった時点で切り替える。 [SkeletalMesh.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L80) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) |
| `ClipBinding` | 最初は再生トラックまたは Animator が保持し、骨格とクリップのキーの寿命を握る。 | キーデータまたは骨格の版が変われば再生成。メタデータだけの変更でチャンネル対応を作り直す必要はない。全体共有は同一ペアの重複が実測で効いてから追加する。 [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) |
| 確定姿勢 | オブジェクト単位で Animator 側が保持し、描画側には読み取り専用で渡す。 | 更新・モデル・シーク・IK 入力が変われば無効化する。初回や描画しない場合も必要な購読側から利用できる。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680) |

### 公式資料との比較

- **Unity**。Animation Rigging の Two Bone IK は Root・Mid・Tip に対して Target と任意の Hint を取る。Rig の階層走査順が評価順になるため、1チェーンにつき一つの制約と、順番を操作できることの両方が参考になる。Avatar は必須骨の割り当てを検査する。Animation Event は指定時刻で名前の一致する関数を呼ぶ点イベント。本案では固定の型でゲーム側の入口を限定する方が扱いやすい。 [Two Bone IK Constraint](https://docs.unity3d.com/Packages/com.unity.animation.rigging@1.2/manual/constraints/TwoBoneIKConstraint.html) · [Rigging Workflow](https://docs.unity3d.com/Packages/com.unity.animation.rigging@1.2/manual/RiggingWorkflow.html) · [Avatar 設定](https://docs.unity3d.com/Manual/ConfiguringtheAvatar.html) · [Animation Events](https://docs.unity3d.com/Manual/AnimationEventsOnImportedClips.html)
- **Unreal Engine**。Notify State は Begin・Tick・End を持ち、発火にブレンド重みの設定がある。Montage は完了と中断を別に扱う。これを参考に、攻撃の取消は通知の重みとは別に扱い、自然終了と中断を区別する。IK Rig のチェーンと Retargeter は異なる骨格への転送を行う機能で、B3 の役割表より対象が広い。Two Bone IK のノードには肘の目安に相当する入力がある。 [Animation Notifies](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-notifies-in-unreal-engine) · [Animation Montage Editor](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-montage-editor-in-unreal-engine) · [IK Rig Retargeting](https://dev.epicgames.com/documentation/en-us/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine) · [Two Bone IK](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-two-bone-ik-in-unreal-engine)
- **Godot**。BoneMap の自動割り当ては名前のパターンに基づき、親子不整合や重複は診断される。アニメーションデータと遷移を `AnimationPlayer` / `AnimationTree` で分け、骨を変更する入口に `SkeletonModifier3D` がある。安定版の `TwoBoneIK3D` はポールの指定を前提にする。本案が既存 Warden に対してポール無しのフォールバックを保持するのは合理的。汎用のトラック・ノードグラフまで増やす必要はない。 [3D Skeleton Retargeting](https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/retargeting_3d_skeletons.html) · [AnimationTree](https://docs.godotengine.org/en/stable/tutorials/animation/animation_tree.html) · [SkeletonModifier3D](https://docs.godotengine.org/en/stable/classes/class_skeletonmodifier3d.html) · [TwoBoneIK3D](https://docs.godotengine.org/en/stable/classes/class_twoboneik3d.html)

## 前回の指摘の反映状況

### 事実確認

| 前回の指摘 | 状況 | 第3版での扱い |
|---|---|---|
| 問題1　インポート失敗と頂点なし | 反映済み | 原因3種と未登録キーの挙動を記述した。 [AnimationRedesignReview.md:7](AnimationRedesignReview.md#L7) · [AnimationRedesignProposal.md:176](AnimationRedesignProposal.md#L176) |
| 問題2　ローカル姿勢と最終姿勢 | 一部 | ローカル姿勢の説明を足したが、未一致の結果を T ポーズのまま止まると記述した。親・ブレンド・IK を反映する。 [AnimationRedesignReview.md:15](AnimationRedesignReview.md#L15) · [AnimationRedesignProposal.md:247](AnimationRedesignProposal.md#L247) |
| 問題3　モデルとクリップの一覧 | 反映済み | 事実を保持し、フォルダで分ける方針にした。 [AnimationRedesignReview.md:23](AnimationRedesignReview.md#L23) · [AnimationRedesignProposal.md:156](AnimationRedesignProposal.md#L156) |
| 問題4　Renderer の9役割と IK 1組 | 反映済み | C1 と F1 に分けて記述した。 [AnimationRedesignReview.md:29](AnimationRedesignReview.md#L29) · [AnimationRedesignProposal.md:353](AnimationRedesignProposal.md#L353) · [AnimationRedesignProposal.md:583](AnimationRedesignProposal.md#L583) |
| 問題5　クリップ名と各部品の先読み | 反映済み | 3本目の先読み経路まで明記した。 [AnimationRedesignReview.md:35](AnimationRedesignReview.md#L35) · [AnimationRedesignProposal.md:389](AnimationRedesignProposal.md#L389) |
| 問題6　頭は2回、刃は頂点の取得もある | 一部 | 頭の重複検索は記載。刃の頂点キャッシュを移行する契約が不足。 [AnimationRedesignReview.md:41](AnimationRedesignReview.md#L41) · [AnimationRedesignProposal.md:328](AnimationRedesignProposal.md#L328) |
| 問題7　Peek の旧値と攻撃時刻 | 一部 | v40 の保存場所、Low の未採用、別の攻撃時刻は反映した。攻撃値がシーンで上書きされる点と、v41 を直接再生するテストの記載が不足。 [AnimationRedesignReview.md:47](AnimationRedesignReview.md#L47) · [AnimationRedesignProposal.md:478](AnimationRedesignProposal.md#L478) · [AnimationRedesignProposal.md:535](AnimationRedesignProposal.md#L535) |
| 問題8　未知名と音の引数 | 一部 | 未知イベントでも配信することと種別・件数は修正。未知の SE 引数へのランタイム警告の明記が残る。 [AnimationRedesignReview.md:55](AnimationRedesignReview.md#L55) · [AnimationRedesignProposal.md:439](AnimationRedesignProposal.md#L439) |
| 問題9　位相シーク・フェード | 反映済み | 外部位相での無発火と別時計のフェードを記載した。 [AnimationRedesignReview.md:63](AnimationRedesignReview.md#L63) · [AnimationRedesignProposal.md:413](AnimationRedesignProposal.md#L413) |
| 問題10　件数と削除判断 | 一部 | 作業ツリーの正しい件数と文字列検索の限界を記載した。基準コミットの件数との比較を本文から外している。「269件を削除」とする見積もりも一致なし件数との混同。 [AnimationRedesignReview.md:69](AnimationRedesignReview.md#L69) · [AnimationRedesignProposal.md:191](AnimationRedesignProposal.md#L191) · [AnimationRedesignProposal.md:1087](AnimationRedesignProposal.md#L1087) |

### 設計・移行・未決事項

| 前回の指摘 | 状況 | 第3版での扱い |
|---|---|---|
| Skeleton とスキン用パレット、アセット分類 | 反映済み | パレット、仮想骨と純粋な計算の分離を明記し、両用 FBX を許した。フォルダ移行の条件は A1 で補う。 [AnimationRedesignReview.md:84](AnimationRedesignReview.md#L84) · [AnimationRedesignProposal.md:167](AnimationRedesignProposal.md#L167) · [AnimationRedesignProposal.md:224](AnimationRedesignProposal.md#L224) |
| ClipBinding の方向・寿命・全トラック | 一部 | 索引の方向、部分クリップ、しきい値撤回は反映した。モデル差し替え時に存続中の全トラックを結び直す契約が不足。 [AnimationRedesignReview.md:92](AnimationRedesignReview.md#L92) · [AnimationRedesignProposal.md:266](AnimationRedesignProposal.md#L266) |
| HumanoidRig の固定値・検証と追従骨 | 反映済み | 固定値、親子、曖昧名、機能ごとの欠落、追従骨の扱いを明記した。 [AnimationRedesignReview.md:100](AnimationRedesignReview.md#L100) · [AnimationRedesignProposal.md:286](AnimationRedesignProposal.md#L286) |
| BoneReference のモデル・名前変更と刃の点 | 一部 | 骨一覧・保存名・頭の役割を記載。索引と骨格の世代、再解決、刃の点の入口が未記載。 [AnimationRedesignReview.md:108](AnimationRedesignReview.md#L108) · [AnimationRedesignProposal.md:344](AnimationRedesignProposal.md#L344) |
| Animator の順と旧 API・JSON・先読み | 一部 | 更新順と委譲、旧キーを維持。描画への即時反映と次回の時間更新が文中で混同されている。 [AnimationRedesignReview.md:116](AnimationRedesignReview.md#L116) · [AnimationRedesignProposal.md:384](AnimationRedesignProposal.md#L384) · [AnimationRedesignProposal.md:942](AnimationRedesignProposal.md#L942) |
| イベントの互換、音、Peek、攻撃 | 一部 | 未知名の保存、音の順、v41 の未採用は反映。4点の厳密な検証と上書き優先、攻撃終了の仕様、中断と受信寿命の先行実装が残る。 [AnimationRedesignReview.md:124](AnimationRedesignReview.md#L124) · [AnimationRedesignProposal.md:488](AnimationRedesignProposal.md#L488) · [AnimationRedesignProposal.md:544](AnimationRedesignProposal.md#L544) |
| IK の評価主体・変換・順とコメント | 一部 | コンテキストと明示順、Warden の互換を追加。図では Renderer が適用し、コンテキストの内容と評価者が決まっていない。 [AnimationRedesignReview.md:132](AnimationRedesignReview.md#L132) · [AnimationRedesignProposal.md:656](AnimationRedesignProposal.md#L656) · [AnimationRedesignProposal.md:959](AnimationRedesignProposal.md#L959) |
| プレビューの独立状態と編集用コピー | 一部 | 専用描画先とコピーは反映。旧 Inspector の操作をいつ移すかと、実行中の再生に公開する境界が不足。 [AnimationRedesignReview.md:140](AnimationRedesignReview.md#L140) · [AnimationRedesignProposal.md:798](AnimationRedesignProposal.md#L798) |
| 先に基準採取・検証対象の明確化 | 一部 | 段階別テスト、既知失敗の比較、削除を最後にする点は反映。新設の「先行」が基準採取より前に置かれた。 [AnimationRedesignReview.md:148](AnimationRedesignReview.md#L148) · [AnimationRedesignProposal.md:1019](AnimationRedesignProposal.md#L1019) |
| .rig.json の版・項目 | 反映済み | Version と Role・NodeName を持つ配列にした。 [AnimationRedesignReview.md:170](AnimationRedesignReview.md#L170) · [AnimationRedesignProposal.md:297](AnimationRedesignProposal.md#L297) |
| ClipBinding のしきい値 | 反映済み | 固定の線を引かず、合うものを一覧の先頭にする。 [AnimationRedesignReview.md:178](AnimationRedesignReview.md#L178) · [AnimationRedesignProposal.md:270](AnimationRedesignProposal.md#L270) · [AnimationRedesignProposal.md:400](AnimationRedesignProposal.md#L400) |
| プレビューの描画先 | 反映済み | 専用 RTV・DSV・SRV と状態復元を決定した。 [AnimationRedesignReview.md:186](AnimationRedesignReview.md#L186) · [AnimationRedesignProposal.md:801](AnimationRedesignProposal.md#L801) |
| 緩急カーブ | 反映済み | 単調な折れ線、等速既定、変換後の時刻で発火を採用。段階はユーザー決定により前倒し。 [AnimationRedesignReview.md:194](AnimationRedesignReview.md#L194) · [AnimationRedesignProposal.md:430](AnimationRedesignProposal.md#L430) |
| 制作用ファイルを保持 | 反映済み | 制作専用フォルダに移して元モデルを残す方針。 [AnimationRedesignReview.md:202](AnimationRedesignReview.md#L202) · [AnimationRedesignProposal.md:203](AnimationRedesignProposal.md#L203) |

### 前回の「提案に無い問題」

| 前回の指摘 | 状況 | 第3版での扱い |
|---|---|---|
| シーン・Prefab の旧形式 | 一部 | 旧 Renderer の互換と型の優先を記載。登録・保存・再生成の状態遷移と、非既定値の検証内容を補う。 [AnimationRedesignReview.md:210](AnimationRedesignReview.md#L210) · [AnimationRedesignProposal.md:822](AnimationRedesignProposal.md#L822) |
| ワーカーと公開後のデータ | 一部 | ミューテックスの範囲と不変データは反映。参照解決先と実行中トラックの版を決める。 [AnimationRedesignReview.md:218](AnimationRedesignReview.md#L218) · [AnimationRedesignProposal.md:828](AnimationRedesignProposal.md#L828) |
| Release の初期化とリンク | 反映済み | タイトル、ロード、AlphaScene と Assimp のリンク差を記載した。Debugger がコンパイルされる点は I3 で補正。 [AnimationRedesignReview.md:226](AnimationRedesignReview.md#L226) · [AnimationRedesignProposal.md:838](AnimationRedesignProposal.md#L838) |
| モデル差し替えと骨の姿勢 | 一部 | 再評価フラグと2種類の姿勢を記載したが、新しい攻撃判定で旧姿勢を使う問題が残る。 [AnimationRedesignReview.md:234](AnimationRedesignReview.md#L234) · [AnimationRedesignProposal.md:685](AnimationRedesignProposal.md#L685) · [AnimationRedesignProposal.md:531](AnimationRedesignProposal.md#L531) |
| 受信者の寿命と有効状態 | 一部 | 問題は明記。受信者を追加する先行段階の処置が段階4まで先送りされる。複数トラックの順序も未記載。 [AnimationRedesignReview.md:242](AnimationRedesignReview.md#L242) · [AnimationRedesignProposal.md:496](AnimationRedesignProposal.md#L496) · [AnimationRedesignProposal.md:1030](AnimationRedesignProposal.md#L1030) |
| 持ち物と手の座標の所有者 | 一部 | カメラ基準で循環を断った。新規のドア基準で、ノブ・操作・手の評価順を決める必要がある。 [AnimationRedesignReview.md:250](AnimationRedesignReview.md#L250) · [AnimationRedesignProposal.md:712](AnimationRedesignProposal.md#L712) · [AnimationRedesignProposal.md:748](AnimationRedesignProposal.md#L748) |

## 2章の各節

### A1　フォルダでモデルとクリップを分ける

**判定** 修正が必要。

**理由** 現行の両選択欄は同じマップで合っている。ファイル名が同じだけでは旧キーの解決を保証できない。今の登録は先に見つけた同名を保持し、旧ルートと新ルートを並行走査する期間に競合し得る。外部テクスチャの探索には親フォルダも関係し、実際に親相対の MTL を持つ OBJ もある。両用 FBX の補助ファイルの置き場所が A1 の一般則では決まらない。 [AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18) · [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [SkeletalMeshRenderer.cpp:718](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L718) · [AssimpParse.cpp:171](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L171) · [COL_Door_BathroomHall_v04.obj:2](../DirectXFrameworkVer2/assets/Model/Mansion_Horror_v04/doors/COL_Door_BathroomHall_v04.obj#L2) · [AnimationEvent.cpp:20](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L20)

**修正** 新旧の配下を段階的に扱い、種別・キーごとに新パス優先、旧パスは未移行時のフォールバック、重複は診断する。配布環境と同条件で旧全キーの解決先を一覧比較し、競合は移動前に解消する。両用 FBX は同じ実体を両マップに登録し、補助ファイルもその実体の横に置く。FBX・OBJ・MTL・画像を依存単位で移し、静的 `MeshRenderer`、Curtain、先読みと候補選択も通す。 [AssetRegistry.cpp:194](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L194) · [MeshRenderer.cpp:215](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L215) · [CurtainRenderer.cpp:147](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp#L147) · [AssetPreloadUtility.cpp:5](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.cpp#L5)

### A2　ロード失敗を区別する

**判定** 同意。

**理由** 未登録なら即座に戻り、登録済みキーで失敗した場合は汎用ログを出す。Assimp の読み込み失敗と頂点なしは異なる経路。失敗前に現在キーを記録するため、旧 JSON の不正値が再保存され得る。原因を返す責務はローダーに置き、Inspector は結果を表示する。表示中の有効値と、旧保存データ中の解決できない値を区別して扱う。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [SkeletalMesh.cpp:161](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L161) · [SkeletalMesh.cpp:355](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L355)

### A3　アセット削除候補

**判定** 修正が必要。

**理由** 418件中269件と約577 MiB は未追跡 NPC を含む前回の作業ツリー集計。基準コミットは415件中268件、全体約568 MiB。`_009` は破片に使われる。候補は引用符付きでの検索結果で、実際の未使用件数や、Git から復元できる件数は別。 [AnimationRedesignReview.md:69](AnimationRedesignReview.md#L69) · [CivilianWomanPrefab.prefab.json:7](../DirectXFrameworkVer2/Json/Prefabs/CivilianWomanPrefab.prefab.json#L7) · [BreakableTableBehaviour.cpp:28](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L28) · [AnimationRedesignProposal.md:1087](AnimationRedesignProposal.md#L1087)

**修正** 基準と作業ツリーを併記し、見積もりの269件を「調査候補」とする。移行後に同じ基準で一覧を取り直し、相対パスと制作元を含む依存を確認してから独立変更にする。未追跡ファイルの保存は Git 復元の前提に含めない。 [AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18) · [AssimpParse.cpp:171](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L171) · [AGENTS.md:6](../DirectXFrameworkVer2/assets/Model/AGENTS.md#L6)

### B1　Skeleton とメッシュの境界

**判定** 同意。

**理由** 階層・バインド・ルート補正を `Skeleton`、頂点とスキン用パレットを `SkeletalMesh`、アニメーションのトラックを `AnimationClipLoader` に分ける形は妥当。パレットのオフセットと仮想骨を保持し、行列を掛ける順を変えない小さな抽出から進められる。旧 API で結果を比べる間も、姿勢型を独立させると `AnimationBlender` のヘッダーを軽くできる。 [SkeletalMesh.cpp:169](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L169) · [SkeletalMesh.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L269) · [SkeletalMesh.cpp:309](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L309) · [SkeletalMesh.cpp:713](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L713) · [AnimationBlender.h:5](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L5)

### B2　名前照合と ClipBinding

**判定** 修正が必要。

**理由** 515行の検索はクリップ評価時の全階層ノードが対象で、フェード中には複数トラックを評価する。見つからないノードは**そのトラックの親相対の変換**にバインド値を使う。子は動く親について移動し、他トラックと IK の結果も入る。T ポーズや「一部だけ動く」は一般の結果として断定できない。前回の例では Warden の歩行85チャンネルすべてが Warden の全145ノード中に一致し、Captive 側との一致は0だった。 [SkeletalMesh.cpp:501](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501) · [SkeletalMesh.cpp:577](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L577) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [SkeletalMeshRenderer.cpp:355](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L355) · [AnimationRedesignReview.md:94](AnimationRedesignReview.md#L94)

**修正** 「動く上腕と、キーが無い前腕。前腕は相対の曲がりを保って上腕について動く」と図の例を替える。クリップの一部だけが一致する場合も再生可能とし、一致数・主要骨の情報を表示する。モデル差し替え時はフェード中を含む全トラックを再結合する。将来の上半身レイヤーは別途マスクが必要。B2 の部分クリップは全身トラックに載せた場合、未設定部位にバインド値が使われる。 [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522) · [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351)

### B3　HumanoidRig

**判定** 同意。

**理由** 役割に固定番号を割り当て、保存する名前と実行時の索引を分ける形式は適切。骨の一意性、軸、機能ごとの必須骨を検査できる。Warden の追従骨が見つからない場合の安全側の処理と、追従骨が不要な Captive の違いも保てる。他エンジンの説明は用途ごとの差が大きいので、「違いは既知の骨格を知るか程度」を削り、リターゲットの有無も示すと伝わる。 [AnimationRedesignProposal.md:286](AnimationRedesignProposal.md#L286) · [AnimationRedesignProposal.md:309](AnimationRedesignProposal.md#L309) · [SkeletalMesh.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L80) · [SkeletalMeshRenderer.cpp:395](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L395) · [AGENTS.md:252](../AGENTS.md#L252) · [Unreal Engine の IK Rig](https://dev.epicgames.com/documentation/en-us/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine) · [Godot の BoneMap](https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/retargeting_3d_skeletons.html)

### B4　BoneReference と骨の問い合わせ

**判定** 修正が必要。

**理由** 頭の2回の名前照合は記述どおり。鉈の火花は毎回使うワールド行列に加えて、形状から刃の点を抽出しキャッシュする。刃の点が見つからないときは既に警告を出すため、「エラーは出ない」は訂正する。番号は同じモデルの中でのみ意味を持つ。B4 の「読み込んだときに1回」では、モデルを後から設定・再読込した場合や Inspector で名前を変えた場合を扱えない。頭は人型の役割なので、表で鉈のような固有骨とは用途を分ける。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:572](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L572) · [SkeletalMeshRenderer.cpp:599](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L599) · [WeaponSparkEmitter.cpp:160](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L160) · [WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177) · [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190)

**修正** 保存する骨名、解決した骨格の世代、解決済みの番号を分け、名・モデル・世代が変わったときに再解決する。頭の向きの問い合わせと刃に属する点の収集の両方を番号から使えるようにする。Inspector の一覧はエディターで作り、`BoneReference` は純粋な値と索引だけで使える形にする。 [SkeletalMesh.cpp:640](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L640) · [SkeletalMesh.cpp:650](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L650) · [SkeletalMeshRenderer.cpp:585](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L585)

### C1　Renderer から再生・IK・音を分離

**判定** 修正が必要。

**理由** 9役割の整理と旧 API を委譲させる案は妥当。図で姿勢を作り IK を掛けるのは依然 Renderer になっており、C1 の役割表と一致しない。現行には前回の骨行列をゲーム側へ公開する使い方もある。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [AnimationRedesignProposal.md:376](AnimationRedesignProposal.md#L376) · [AnimationRedesignProposal.md:959](AnimationRedesignProposal.md#L959)

**修正** Animator 側が確定姿勢を作る。Renderer はその読み取りと頂点転送、描画を担当する。描画補正は姿勢評価に値で渡し、IK を描画から起動しない。旧 API の接続は段階4という期限を明示する。参照文中の IK の「E章」は「F章」に直す。 [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) · [AnimationRedesignProposal.md:380](AnimationRedesignProposal.md#L380)

### C2　クリップの枠と先読み

**判定** 同意。

**理由** プレイヤー6・敵5、Peek High/Low、3部品の先読みは一致する。既存キーとクリップ別速度をゲーム側の設定に残し、枠と共通の先読み処理だけ整理するのが小さい。互換度で候補を並べ替えても、旧キー・空・未分類を表示・再生できるようにする。C2 の枠の整理は4章の段階2の作業にも明記するとよい。 [PlayerAnimator.h:49](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L49) · [EnemyAnimator.h:30](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L30) · [EnemyAnimator.cpp:21](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L21) · [EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38) · [EnemyPeekPlanner.cpp:65](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L65) · [AnimationRedesignProposal.md:400](AnimationRedesignProposal.md#L400)

### C3　外部位相と再生モード

**判定** 修正が必要。

**理由** 歩き・しゃがみ中に現在トラックを停止し位相を直接設定する点は一致。ブレンダーは現在トラックの Playing と Loop を更新し、フェード元は状態を保持する。全体速度は毎更新すべての再生中トラックに掛かる。次回まで再生時間が進まなくても、同フレームの描画は新しい位相で評価する。 [PlayerAnimator.cpp:148](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L148) · [PlayerAnimator.cpp:163](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L163) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [SkeletalMeshRenderer.cpp:219](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L219)

**修正** 「トラック固有の速度とループ」「全トラック共通の倍率」「フェードの実時間」「外部シークによる無発火」を別々の契約にする。位相を外から進めるアニメーションで将来に通知を出す場合は、イベントを飛ばすシークと区別した API にする。 [AnimationBlender.cpp:102](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L102) · [AnimationBlender.cpp:128](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L128) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146)

### C4　クリップの緩急

**判定** 修正が必要。

**理由** 自動再生は速度の積で進む。変換したクリップ秒を姿勢・点イベント・攻撃区間で共有する案は妥当。入力時間の進捗とサンプル時刻を同じ変数にするとカーブを二度適用する。平らな区間、ループ越え、終端、シークを決めないと、1更新で狭い攻撃区間を飛び越えたり、終端を繰り返し処理したりする。 [AnimationBlender.cpp:128](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L128) · [AnimationBlender.cpp:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L246) · [AnimationRedesignProposal.md:430](AnimationRedesignProposal.md#L430)

**修正** トラックが速度適用後の未変換時刻を持ち、前後の進捗をそれぞれクリップ秒へ変換する。入力キーは昇順・有限、出力は単調、両端を固定。停滞中は通過なし。ループは折り返し前後を分け、終端到達の事実と描画用の停止位置を分ける。区間では変換後の通過部分を取り出し、判定用の骨もその時刻で評価する。シークは明示されたクリップ位相として扱い、フェードは実時間を維持する。段階5の参照は「4章」。 [AnimationBlender.cpp:106](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L106) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L269) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [AnimationRedesignProposal.md:1031](AnimationRedesignProposal.md#L1031)

### D1　イベント名の型と互換性

**判定** 同意。

**理由** 5ファイル、8・4・4件と未知名の配信を確認した。固定番号と旧文字列の両方を読める形は妥当。既知値は `EnumUtility` の表示を使い、未知の文字列や将来の番号は壊さず警告し、旧 `Name` キー、引数、`AlwaysFire` を保つ。未知の SE 引数は現行も音の再生時に別途警告される。 [AnimationEvent.cpp:52](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L52) · [SkeletalMeshTests.cpp:674](../tests/SkeletalMeshTests.cpp#L674) · [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316) · [AnimationRedesignReview.md:55](AnimationRedesignReview.md#L55) · [AGENTS.md:252](../AGENTS.md#L252)

### D2　AnimationEventSound

**判定** 修正が必要。

**理由** 現行では組み込み音を各イベントで先に発生し、その後ほかの受信側へ通知する。音の部品を通常の受信リストに加えるだけではその順と旧保存データでの発音が確定しない。位置と発生源は聴覚に効く。 [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303) · [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316)

**修正** 再生の配信入口で音の受け取りを先に扱い、通常の受信順に依存させない。旧データは互換経路、明示した音部品があれば現行と同じ発生源・位置でその一件だけを使う。音部品を明示して無効にした場合は無音とし、プレビューは直接の試聴を使う。 [SkeletalMeshRenderer.cpp:270](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L270) · [SkeletalMeshRenderer.cpp:325](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L325)

### D3　覗き込みの4時刻

**判定** 修正が必要。

**理由** v40 の0.55・1.35・3.93・4.65秒は High のコード既定と AlphaScene の保存値にある。v40・v41 用の隣接 `.events.json` はない。AlphaScene の Low は未設定だが、v41 を直接再生するテストがある。現行の重みは `GetAnimationTime()` で得るクリップ内の秒を使うので、再生速度や緩急が変われば必ずずれるという記述は誤り。別時計で Peek の終了を待つ方は影響を受ける。届く範囲もあるので重み1は完全に接触する保証にはならない。 [EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38) · [AlphaScene.json:836](../DirectXFrameworkVer2/Json/AlphaScene.json#L836) · [AlphaScene.json:848](../DirectXFrameworkVer2/Json/AlphaScene.json#L848) · [LimbIKTests.cpp:441](../tests/LimbIKTests.cpp#L441) · [EnemyAnimator.cpp:174](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L174) · [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59) · [SkeletalMeshRenderer.cpp:427](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L427)

**修正** 4点は配信されるイベントに頼らず、開始時にクリップ内時刻のメタデータから読み、一意・範囲内・昇順を検証する。既存シーンで明示した独自値を優先するかを決め、欠けた場合は旧4点一式へ戻す。Low は測定と採用まで空のまま。Peek 自体に緩急や速度を使う段階では、終了時計も実再生とそろえる。 [EnemyPeekPlanner.cpp:50](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L50) · [EnemyPeekPlanner.cpp:255](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L255) · [EnemyPeekPlanner.cpp:267](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L267) · [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59)

### D4　受信側の寿命

**判定** 修正が必要。

**理由** 現行は生ポインタの写しで配信し、`Enable` を検査しない。削除は即時で、ランタイム更新も同じ vector を反復する。受信者に変更を許すと、受信リストだけ安全にしても外側の反復が壊れる。第3版では新規受信者を追加する先行段階と、その契約を決める段階4が離れている。 [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [AnimationRedesignProposal.md:1025](AnimationRedesignProposal.md#L1025) · [AnimationRedesignProposal.md:1030](AnimationRedesignProposal.md#L1030)

**修正** 先行段階ではローカル通知中の構造変更を行わず、必要な変更は安全な更新境界に予約する。受信者と `Enable` を配信時に検証する。既存の点イベントの順・無効時の現挙動をテストで記録し、挙動を変える場合は独立させる。イベントをキューへ渡す場合は、クリップの生ポインタに依存しない情報か再生データの所有参照を渡す。 [SkeletalMeshRenderer.cpp:295](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L295) · [AnimationBlender.cpp:319](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L319) · [GameObject.cpp:167](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L167)

### E1　WeaponHitbox と鉈の姿勢

**判定** 修正が必要。再設計より先に作る方針には同意する。

**理由** プレイヤーへの現行攻撃は `StateAttack` が一度だけ `TryHit` を呼び、水平距離・足元の高さの差を調べる。3.0 は既定値で AlphaScene の Warden は11.4を保存している。壊せる物を優先する追跡経路があり、実際の破壊には方向付きレイを使う。調理の `Chop` は別。提案の骨問い合わせは前回スキニングの骨行列に**現在**の Transform を掛ける。判定側が現在の区間を読んでも、刃は別の時刻の形になる。影・ビュー・描画の有無で初回や更新時期も変わる。 [EnemyAttack.h:19](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h#L19) · [AlphaScene.json:777](../DirectXFrameworkVer2/Json/AlphaScene.json#L777) · [StateChase.cpp:70](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L70) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [EnemyAttack.cpp:131](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L131) · [EnemyAttack.cpp:153](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L153) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671)

**修正**

- 既存のブレンダーと姿勢評価から、攻撃の通過区間に対応する前後の鉈の行列を CPU で取得する小さな入口を作る。描画用バッファの更新やワンショット IK の消費と分離し、最初の描画前と描画なしでも使う。先行版では鉈に影響する再生を限定し、短いフェード中の軌跡が見た目から大きくずれないか比較する。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579) · [SkeletalMesh.cpp:561](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L561) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351)
- `WeaponHitbox` は同じ再生 ID の有効な範囲だけ調べ、接触候補を返す。開始直前・終了後の軌跡やモデル交換・ワープを補間しない。両端の移動と回転から分割数を決め、半径に応じた間隔を使い、最大回数を計測して決める。例えば半径の1/4を初期比較に使えるが、既存の `CapsuleCast` は平行移動なので鉈の回転には別のサンプルが要る。上限を超えた場合や急な角度変化は、追加サンプルまたは安全側の扱いを規定し、薄い相手への保証を言い切らない。 [Physics.cpp:69](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L69) · [Physics.cpp:474](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L474) · [CapsuleCollider.cpp:115](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L115)
- プレイヤー一人を対象とする最小版では、指定姿勢の無効な `CapsuleCollider` を形状だけに使って `OverlapCollider` を呼ぶ方法、または値型のワールドカプセルをゼロ変位で `CapsuleCast` する方法を選べる。前者は実体 Collider が必要で、登録を有効にすると移動側の問い合わせからも見える。後者は既存の処理をそのまま利用できる。どちらも所有者の階層を除外し、対象レイヤーと対象個体を確認する。複数対象に広げるなら、現行の問い合わせは1結果を返すため全候補を扱う別の入口が必要。 [Physics.cpp:354](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L354) · [Physics.cpp:446](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L446) · [PhysicsQuery.cpp:24](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L24) · [PhysicsQuery.cpp:50](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L50)
- 壁は障害物だけのマスクで、短い有限長の線分を使い、採用した接触候補への遮蔽を調べる。胸を起点にするなら、曲がり角や低い障害物で刃が見えていても遮られる仕様をプレイで検証する。命中済みは攻撃試行単位で持ち、候補が遮られた場合は消費せず、有効なダメージまたは破壊を一度だけ適用する。破壊対象は先行版では旧レイの経路を維持し、鉈判定へ変える際に壁と机の優先を決める。デバッグ表示には判定に使った行列と色を渡す。 [Physics.cpp:297](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L297) · [Physics.cpp:127](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L127) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [CapsuleCollider.cpp:175](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L175)

### E2　攻撃の命中と終了

**判定** 修正が必要。

**理由** 現行の命中と終了は `EnemyAttack` の保存値を参照し、`StateAttack` の秒で管理する。クリップ尺2.5秒の一致は、速度・フェード・開始時刻の同期を保証しない。アニメーションはステートを見て後から切り替わる。単に「現在のクリップが終わったか」を聞くと、別のトラックや中断後の状態を誤認し得る。 [EnemyAttack.cpp:49](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L49) · [StateAttack.cpp:42](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L42) · [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61) · [EnemyAnimator.cpp:144](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L144) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [AnimationRedesignReview.md:126](AnimationRedesignReview.md#L126)

**修正** 攻撃開始のたびに、非ループの再生を一つ識別できる ID をゲーム側へ返す。最後の有効な区間を消費してから同じ ID の完了を反映する。停止・差し替え・無効化は自然終了と区別して判定を解除し、AI の復帰を決める。クリップ欠落、速度0で進まない場合、キャンセルの復帰条件を明記する。先行の時点では状態終了を旧 `AttackDuration` にし、旧攻撃と新攻撃の同時実行を避ける。段階5で再生による終了に交換し、机を壊す経路を同じ区間へ移すのは別の検証単位にする。 [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13) · [StateAttack.cpp:50](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L50) · [StateAttack.cpp:67](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L67) · [BreakableTableBehaviourTests.cpp:127](../tests/BreakableTableBehaviourTests.cpp#L127)

### E3　区間イベント

**判定** 修正が必要。

**理由** 現行イベントは点のみで、攻撃の `.events.json` は存在しない。`HitTiming` はゲーム時間の秒で、64は60で割った既定値の分子。現在の編集画面の「フレーム」表示は `ticksPerSecond` に基づくため、そのまま FBX の64フレームとは断定できない。現行のブレンダーは点イベントを優勢トラックなどに絞り、フェード完了・再割当でトラックを消す。開始だけ発火し、減衰により終了が発火しない事態や、開始と終了を同じ更新で通過して一度も判定されない事態が起き得る。無効化時には通常更新が呼ばれず、削除済みの受信者へ終了通知は届けられない。 [AnimationEvent.h:16](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L16) · [AnimationEvent.cpp:20](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L20) · [EnemyAttack.h:21](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h#L21) · [AnimationEventEditor.cpp:30](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L30) · [AnimationBlender.cpp:55](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L55) · [AnimationBlender.cpp:138](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L138) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.cpp:235](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L235)

**修正** `Duration` がないか0なら既存どおりの点。区間は `[開始, 終了)` として、負値・非有限値・尺外や型違いをロード・保存時に診断する。先行版は「攻撃の非ループトラックに区間1本」とし、編集は開始・終了の数値と帯表示を先に作る。現在の `AnimationBlender` は点イベントを維持し、指定された再生 ID について各更新の時刻の通過範囲を返す。現行の Renderer 側がゲームへ仲介すれば Animator 分離より先に導入できる。ID 付きの通過部分を姿勢サンプルとセットで扱い、Begin/End は UI・演出や継続状態の通知に使う。 [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L246) · [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [AnimationEventEditor.cpp:312](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L312)

| 場面 | 先行版と将来の契約 |
|---|---|
| 通常進行・大きいデルタ | 前回から今回までの再生範囲と有効区間の交差を先に消費する。1更新で区間全部をまたいでも開始、区間内の判定、終了の順になる。 |
| クロスフェード・再生差し替え | 攻撃の権限を渡した再生 ID だけを採用。中断・トラック消去の時点でその ID を失効させる。一般の演出で `AlwaysFire` を使う場合は開始条件にだけ適用し、開始済みの終了・取消には重み条件を掛けない。 |
| Pause、Stop、シーク | エディターの Pause は進行・命中なしで凍結し、Resume は前回位置から再開。明示 Stop とシークは現在の攻撃判定を取り消す。シーク先の帯は表示できるが、飛ばした区間を命中にしない。 |
| Loop | 攻撃の先行版では拒否。一般化時は区間をループの継ぎ目で分割し周回を区別する。点イベントの多周回抑制とは独立に仕様を決める。 |
| 受信部品やオブジェクトの無効化・削除 | 「終了を必ず通知」から「区間の効力が必ず消える」に直す。判定は有効な ID と有効状態に従う。残っている受信側へは取消を一度渡し、破棄済み部品への通知は不要。再有効化で古い攻撃を復活させない。無効状態を挟んで更新が一度も呼ばれない場合は、親を含む有効状態の遷移時に失効させるか、ゲーム側から明示的に攻撃を取り消す。 |

先行の回帰には、旧5ファイル、区間通過と境界、重みが下がる中断、停止・シーク・無効後の再開、同時刻の順、表示なしでの命中を入れる。帯のドラッグ、汎用の重複区間や逆再生対応は実際の用途が出てから追加できる。 [AnimationBlender.cpp:128](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L128) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L269) · [SkeletalMeshTests.cpp:567](../tests/SkeletalMeshTests.cpp#L567) · [SkeletalMeshTests.cpp:618](../tests/SkeletalMeshTests.cpp#L618) · [GameObject.h:231](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L231)

### F1　1腕につき1つの LimbIK

**判定** 修正が必要。腕ごとの部品構成には同意する。

**理由** `SetLimbIK` はオフセット・重み・設定を1組に上書きし、次のスキニング1回で消費される。`GameObject` は同じ型の追加ができ、保存も各要素を書き、Inspector は各部品ポインタで GUI の ID を分けている。一方、`GetComponent<LimbIK>()` は最初の1件しか返さない。Prefab 更新ではインスタンスを再生成する。左右の部品を区別できるキー、読み込み完了後の参照解決、適用順が必要。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:373](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L373) · [GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146) · [GameObject.h:177](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L177) · [GameObject.cpp:597](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L597) · [Debugger.cpp:538](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L538) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230)

**修正** `enum class` の固定した手足の役割を各部品に保存し、同一役割が複数なら診断する。対象を画面で識別できるよう見出しに左右を出す。Warden のワンショット入力とプレイヤーの持続入力を区別し、無効・削除・参照切れで自然に基礎姿勢へ戻す。`PoseModifierContext` には編集対象の姿勢、骨格、解決した Rig と root/world 変換を渡し、Animator の適用で腕→顔、同順位は安定順にする。両腕、左右の Prefab 参照と UUID 再割り当て、削除・読込順、影パスを経由しても一度しか適用されないことを検証する。`weight=1` は届く範囲内で目標に近づく指定と説明する。 [AnimationRedesignProposal.md:646](AnimationRedesignProposal.md#L646) · [SkeletalMeshRenderer.cpp:412](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L412) · [SkeletalMeshRenderer.cpp:427](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L427) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [AGENTS.md:252](../AGENTS.md#L252)

### F2　LookAtIK

**判定** 修正が必要。

**理由** 首・頭を役割で指定し、顔向けの目標をゲーム側で決める構成は妥当。現行は描画補正とバインド姿勢から骨の前向きを求め、頭と首の範囲・配分・順を使う。頭の正面を読む `EnemyVision` もその結果を使うため、描画だけを比較しても挙動を保ったか分からない。 [EnemyAnimator.cpp:184](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L184) · [EnemyAnimator.cpp:266](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L266) · [EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100) · [SkeletalMeshRenderer.cpp:461](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461) · [SkeletalMeshRenderer.cpp:558](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L558)

**修正** LookAtIK に設定と適用を置き、`System` の純粋な計算には変換と姿勢を渡す。`EnemyAnimator` は目標をセットし、視野は前回の確定姿勢の読み手にする。可動域・ブレンドと、未解決のときに現行の視野フォールバックになることをテストする。 [SkeletalMeshRenderer.cpp:585](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L585) · [EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100) · [EnemyHeadVisionTests.cpp:94](../tests/EnemyHeadVisionTests.cpp#L94)

### F3　肘の目安

**判定** 修正が必要。

**理由** 現行は上腕を肩→目標の軸に直交する面へ投影し、軸とほぼ平行なら別の方向を使う。ポールがあれば安定化できるが、指定空間、軸と一致するとき、目標が肩に近いとき、左右での反転を決める必要がある。自然な曲がり方は画面での検証事項。 [TwoBoneIK.cpp:130](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp#L130) · [TwoBoneIKTests.cpp:23](../tests/TwoBoneIKTests.cpp#L23) · [AnimationRedesignProposal.md:672](AnimationRedesignProposal.md#L672)

**修正** まずキャラ側の基準で任意の肘の方向を設定し、解く空間へ変換する。肩→目標に直交する成分が十分なら使い、退化なら現行の上腕由来の方向にフォールバックする。到達限界、向き・重みを変えた場合、モデル回転補正付きの左右を比べる。意図を日本語 Doxygen と投影・退化処理のコメントに残す。 [TwoBoneIK.cpp:130](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp#L130) · [SkeletalMeshRenderer.cpp:412](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L412) · [AGENTS.md:22](../AGENTS.md#L22) · [AGENTS.md:56](../AGENTS.md#L56)

### F4　姿勢の無効化と確定時点

**判定** 修正が必要。

**理由** `SetModel` の無効化漏れと、前回描画に依存する骨問い合わせの指摘は一致する。提案の「描画前に確定」だけでは攻撃の先行実装とつながらず、非表示・Update の複数ステップ・複数ビューを区別できない。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241) · [RenderPipeline.cpp:72](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L72)

**修正** モデル変更時にノード参照と姿勢を一緒に無効化する。更新中のゲーム判定は該当ステップの時刻で必要な骨を評価する。目標更新後の確定姿勢は1回だけ作って影・本体・複数ビューで読み、前回確定姿勢を読む利用者にはその時点を明示する。CPU の時間サンプルと、描画頂点バッファの更新を別に検証する。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680)

### G1　カメラ基準で持つ

**判定** 修正が必要。

**理由** 選択品は `HoldAnchorUUID` の Transform の子になり、AlphaScene ではカメラ。一般には任意の基準を指定できる。`HeldScale` のクラス既定は0.25で、Prefab と個々のアイテムの世界スケール・手持ちスケールも異なる。「常に実寸の1/5」ではない。右肩から53 cmという数値は、どのアイテムの握り点、ルート補正・姿勢・単位で求めた値か示してほしい。 [PlayerInventory.cpp:192](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L192) · [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [ItemComponent.h:31](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L31) · [AlphaScene.json:159](../DirectXFrameworkVer2/Json/AlphaScene.json#L159) · [AlphaScene.json:4778](../DirectXFrameworkVer2/Json/AlphaScene.json#L4778) · [LighterPrefab.prefab.json:74](../DirectXFrameworkVer2/Json/Prefabs/LighterPrefab.prefab.json#L74) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175)

**修正** カメラ→手持ちの基準→アイテムの握り点→腕という片方向を保つ。握り点とアイテムの向きをモデルごとに調整し、ワールドへ戻す際のスケールも旧保存値でテストする。既定値・具体的な測定例・比較した一人称の姿勢を分けて記載する。 [ItemComponent.cpp:185](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L185) · [ItemComponent.cpp:212](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L212) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) · [PlayerBodyTests.cpp:121](../tests/PlayerBodyTests.cpp#L121)

### G2　左手のライターと入力

**判定** 修正が必要。操作キーの選択には同意する。

**理由** 十字キーの上は UI の上下選択に割り当てられており、Player 側に登録はない。L はキー定義にはあるが、確認した `Source` のゲーム操作とデバッグの利用箇所には割り当てが見つからない。問題は入力より所有状態。既存の所持品復元・取得は UUID とスロットに依存し、使用は選択中のアイテムに対して行う。 [InputAction.cpp:172](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L172) · [InputAction.cpp:278](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L278) · [Mapping.h:71](../DirectXFrameworkVer2/Source/System/Input/Mapping.h#L71) · [DebugInput.h:44](../DirectXFrameworkVer2/Source/System/Input/DebugInput.h#L44) · [PlayerInventory.cpp:32](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L32) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119)

**修正** `ToggleLighter` は Player マップの押下イベントに追加し、案内のキーボード列とパッド列を更新する。左手の所持 UUID を別に保持し、旧スロットから復元したライターは重複しないよう移す。満杯で拾う場合、2個目、無効・消失、保存と再読込、UI や Pause では切り替えないことを決める。点火処理自体は `LighterItem` の既存の光・音・モデル切替を再利用する。 [PlayerInventory.cpp:81](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L81) · [PlayerInventory.cpp:383](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L383) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) · [ControlGuide.cpp:11](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.cpp#L11) · [InputAction.cpp:278](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L278)

### G3　HandMotion と基準付きのキー

**判定** 修正が必要。

**理由** 現在の瓶は既存の使用処理ですでに所持から外れて飛ぶ。ライターの見た目も切り替わる。足りないのは、使用前後に腕と手持ち品を連動させる動き。設計では Camera またはドアが基準になるが、Inventory と HandMotion が両方 LimbIK へ書くと競合する。手の最終姿勢で同じドアの角度を決め、同じフレームのノブを目標として使うと循環する。 [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:155](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L155) · [BottleItem.cpp:443](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L443) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [AnimationRedesignProposal.md:922](AnimationRedesignProposal.md#L922) · [AnimationRedesignProposal.md:934](AnimationRedesignProposal.md#L934)

**修正** 最初は1動作の有限なキー列、任意の共通カーブ、1個の使用時刻、実行中の進行状態を持つ小さな値型にする。既存の Inventory が実行状態と使用の可否を持ち、手の目標を1か所から渡す。カメラ基準の場合はカメラ→動作キー→アイテムの姿勢と握り点→手の IK。発火時の瓶はその位置で離し、以後は既存の飛行へ委ねる。ドア基準ではドア側が操作を受理し、角度→ノブの Transform→手の目標→IK の順にする。持ち物を外すか反対の手を使うかもドア操作開始時に選ぶ。コールバックで発火時の手姿勢を使う場合は、時刻に対応した目標を求めてから使用し、対象消失・視線外れ・ロック・手の切替で取消する。開始時の版を確保し、ゲーム処理は一度だけ。専用の外部アセットや汎用編集画面は二例目以降に分ける。 [PlayerInventory.cpp:135](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L135) · [PlayerInventory.cpp:155](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L155) · [ItemComponent.cpp:212](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L212) · [DoorBehaviour.cpp:187](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L187) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [DoorBehaviour.cpp:251](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L251)

### G4　手首のねじれ

**判定** 同意。

**理由** 握る点と骨のローカル回転の補正を先に調整するのが小さい。現行 IK は手をアニメーション上の向きに戻すので、重み付きで目標の向きを適用する処理は追加になる。前腕へ回転を配る場合は前腕の長手軸のねじれに限定し、手首位置と追従骨に余計な回転を加えないことを比較する。 [SkeletalMeshRenderer.cpp:432](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L432) · [SkeletalMeshRenderer.cpp:447](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L447) · [SkeletalMeshRenderer.cpp:454](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L454) · [AnimationRedesignProposal.md:754](AnimationRedesignProposal.md#L754)

### G5　指の握り

**判定** 同意。

**理由** 既存の二関節 IK が評価するのは上・中・先端のチェーン。指の関節を追加する場合はスキンとクリップにも波及する。まず持ち物の形と画面上の見え方で、既存の指の付け根に局所回転を重ねれば足りるかを確認する。役割表は必要になった時点で追加する。 [SkeletalMeshRenderer.cpp:387](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L387) · [SkeletalMeshRenderer.cpp:454](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L454) · [AnimationRedesignProposal.md:143](AnimationRedesignProposal.md#L143) · [AnimationRedesignProposal.md:293](AnimationRedesignProposal.md#L293)

### G6　一人称とニアクリップ

**判定** 同意。

**理由** 現行の `NearPlane` は1.0で、カメラ射影に使われる。オフラインの試作では実際のカメラの視野角・アスペクト、体のスケールと回転補正も使う。実機で通常・しゃがみ・上下の視線と、複数の解像度や持ち物で動かして初めて、欠けや到達範囲を確認できる。 [CameraComponent.h:30](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h#L30) · [CameraComponent.cpp:52](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.cpp#L52) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175) · [PlayerBodyTests.cpp:121](../tests/PlayerBodyTests.cpp#L121)

### H1　AnimationPreviewPanel

**判定** 修正が必要。

**理由** 独立した状態と専用の RTV・DSV・SRV は妥当。現在はシーンの Inspector から編集し、イベント表を直接変更する。レンダーの状態や再生オブジェクトまでシーンと共有すると、表示の上書きや AI への通知が起きる。段階3と5にすでに役割・カーブの編集画面が見積もられているので、段階8のパネルと所有者が重なる。 [SkeletalMeshRenderer.cpp:728](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L728) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94) · [Renderer.cpp:525](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L525) · [RenderPipeline.cpp:204](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L204) · [AnimationRedesignProposal.md:1079](AnimationRedesignProposal.md#L1079)

**修正** プレビューは `AnimationBlender` と姿勢評価を使い、対象1モデル、照明1個、表示・再生・シーク・数値の時刻表示までを最初の版にする。専用の描画先とカメラを持ち、RTV と SRV の同時バインドを避け、ビューポートと定数バッファ等を復元し、リサイズ・終了で資源を解放する。点と区間を表示できた後に編集を移す。旧 Inspector は同等の操作が用意される段階まで維持する。Preview の試聴はローカル。Play 中の保存は次回再生で使う版を作り、進行中の再生を変えない。 [Application.cpp:170](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L170) · [Renderer.cpp:732](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L732) · [Debugger.cpp:283](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L283) · [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257)

### I1　保存データと Prefab

**判定** 修正が必要。

**理由** `SaveComponent` の手書きは ModelPass・AnimationPass。再生値は登録プロパティ、Enable は GameObject が書く。Prefab 更新ではルートの名前と Active も保存され、部品から引き継ぐのは Transform 系。現行の `ComponentSerializationTests` は既定生成の型・件数・Enable と TitleScene を主に見ており、非既定のアニメーション値を十分に検証しない。 [SkeletalMeshRenderer.cpp:130](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L130) · [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [GameObject.cpp:597](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L597) · [GameObject.cpp:630](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L630) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [ComponentSerializationTests.cpp:66](../tests/ComponentSerializationTests.cpp#L66) · [ComponentSerializationTests.cpp:93](../tests/ComponentSerializationTests.cpp#L93)

**修正** ロード後の一つの接続点で旧 Renderer 単独・新 Animator あり・双方無効などの扱いを決める。双方ある場合の優先も保存仕様にし、ロード中に部品を重複生成しない。旧 `AnimationPass`、`Playing`、`Loop`、`PlaybackSpeed` と非既定のゲーム側クリップ名・速度、影設定、Enable を実データで往復する。コンポーネントの順を変えた旧／新 JSON と、Prefab の左右参照・Play→Stop の復元も確認する。 [AlphaScene.json:654](../DirectXFrameworkVer2/Json/AlphaScene.json#L654) · [AlphaScene.json:811](../DirectXFrameworkVer2/Json/AlphaScene.json#L811) · [ParticleScene.json:192](../DirectXFrameworkVer2/Json/ParticleScene.json#L192) · [PrefabTests.cpp:473](../tests/PrefabTests.cpp#L473) · [EditorStateTests.cpp:159](../tests/EditorStateTests.cpp#L159)

### I2　読み込みスレッドとデータ公開

**判定** 修正が必要。

**理由** `SceneBuilder` はワーカーで `LoadComponent` まで進める。キャッシュのロックは検索・挿入・クリアを保護し、インポートは外で行う。競合ロードの場合は先に挿入された実体が返る。現行の const クリップからはイベント表を変更できる。早い段階で Peek・判定・プレビューを加えると、途中の編集や異なる版の読み合わせが問題になる。 [SceneBuilder.cpp:40](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L40) · [SceneBuilder.cpp:125](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L125) · [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) · [ResourceManager.cpp:49](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L49) · [ResourceManager.cpp:115](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L115) · [AnimationClip.h:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L41)

**修正** CPU の解析と不変データの公開をワーカーで許し、公開後の編集はコピーから一括で差し替える。シーン参照の解決、GPU 即時コンテキスト、UI はメイン側で行う。同じパスの同時ロード、編集中の再生、ロード中断、終了順を検証する。モデル・クリップの同名再読込は世代を変え、既に保持しているデータを破棄しない。 [SceneBuilder.cpp:47](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L47) · [Renderer.h:207](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L207) · [Application.cpp:165](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L165) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21)

### I3　Release 専用経路

**判定** 修正が必要。

**理由** Release は GameView のみ、タイトルから開始し、AlphaScene にロード画面を通って入る。Assimp のリンク方式も記載どおり。Debugger のコードは Release のプロジェクトにもコンパイルされ、アプリが ImGui のホストを初期化しないため機能しない、という区別が正確。 [Application.cpp:47](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L47) · [Application.cpp:73](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L73) · [Game.cpp:22](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L22) · [TitleMenuController.cpp:139](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.cpp#L139) · [Debugger.cpp:90](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L90) · [DirectXFrameworkVer2.vcxproj:319](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L319) · [AssimpParse.cpp:7](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L7)

**修正** 実行に必要なファクトリー登録、Rig・カーブ・イベントのロードをアプリ／ゲーム側の通常入口に置く。新しいプレビューはエディターの初期化内で組む。ローダー移設ごとに Debug DLL と Release 静的リンクを両方確認し、Release でタイトルから AlphaScene の最初の攻撃・再生まで通す。 [Application.cpp:28](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L28) · [SceneManager.cpp:177](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L177) · [AssimpParse.cpp:7](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L7)

## 3章　構造と1フレーム

**判定** 修正が必要。

**理由** クラス図はデータとゲーム部品の分離を示している。シーケンス図は Renderer に姿勢作成と IK を残し、ファイル図は `System/Debug` から Component に依存を足している。クラス図にはイベントの受信インターフェース、確定姿勢の所有者、時刻サンプルを使う攻撃の経路がない。現行では影が先に描かれ、GameObject ごとの更新は時間倍率で複数回に分かれる。単純な「フレームにつき1回」の計算だけでは、同じ更新で起きた複数の攻撃区間を扱えない。 [AnimationRedesignProposal.md:912](AnimationRedesignProposal.md#L912) · [AnimationRedesignProposal.md:959](AnimationRedesignProposal.md#L959) · [AnimationRedesignProposal.md:1013](AnimationRedesignProposal.md#L1013) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680) · [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241)

**修正** 設計の総評の依存図と、次の処理順に差し替える。互換移行では点イベントの順は現行どおり。ゲーム向けの攻撃判定は結果が必要なシミュレーションステップから呼び、描画パスの有無に依存させない。先行段階は `SkeletalMeshRenderer` が持つブレンダーから同じ入口を供給し、段階4で Animator 側に移す。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [Game.cpp:132](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L132) · [Game.cpp:155](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L155)

1. 各シミュレーションステップで、時刻を進めて点イベントを現行順で通知し、攻撃の ID と通過範囲、対応する姿勢評価入力を確保する。ステートの新しい再生指示やシークは、その場で描画側の姿勢を無効化する。新トラックの自然な時間経過は次のステップから始まる。 [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [SkeletalMeshRenderer.cpp:207](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L207) · [SkeletalMeshRenderer.cpp:219](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L219)
2. ゲーム判定で、そのステップの変換と区間サンプルを用いて攻撃結果を一度処理する。攻撃完了は区間を消費した後。対象の移動とどの順に処理するかを明文化する。同じ時刻・変換の評価結果は再利用し、区間の途中を調べる場合だけ追加評価する。 [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579)
3. 移動・カメラ・目標が確定した後、Animator 側で現在の姿勢を取り、明示順で IK を適用する。前回姿勢の問い合わせは既存の AI 用に区別する。影・通常描画・各ビューは読み取り専用の同じ姿勢とスキニング結果を使う。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) · [RenderPipeline.cpp:72](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L72)

## 4章　進める順番

**判定** 修正が必要。

**理由** 既知の失敗を比較する方針と、プロジェクト・フィルター・ファクトリー・ランナーを同時にそろえる点は適切。先行の表には新攻撃を利用するゲーム側の切替、正しい時刻の骨評価、D4 の契約などが前提として書かれていない。また第3版では B3・C4 の画面、H1 の統合 UI、HandMotion 編集を複数段階に含めている。テストは実装経路を確認する形にそろえる必要がある。 [AnimationRedesignProposal.md:1019](AnimationRedesignProposal.md#L1019) · [AnimationRedesignProposal.md:1025](AnimationRedesignProposal.md#L1025) · [AnimationRedesignProposal.md:1079](AnimationRedesignProposal.md#L1079) · [TestCommon.ps1:33](../tests/TestCommon.ps1#L33) · [ComponentFactory.cpp:83](../DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp#L83)

**修正** 各段階を次の検証単位に整理する。移設と挙動変更の差が比較でき、それぞれ Debug・Release x64 をビルドできる形にする。 [DirectXFrameworkVer2.vcxproj:124](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L124) · [DirectXFrameworkVer2.vcxproj:141](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L141) · [DirectXFrameworkVer2.vcxproj.filters:370](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj.filters#L370)

| 段階 | 修正する順番と確認 |
|---|---|
| 0 | 先行前に基準を採り、旧姿勢、点イベント、`StateAttack` の命中・破壊・終了、旧データと Release の起動結果を記録する。 [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [BreakableTableBehaviourTests.cpp:127](../tests/BreakableTableBehaviourTests.cpp#L127) |
| 先行 | `Duration` の互換ロードと通過範囲 → 旧 API 上の区間時刻の鉈サンプル → Hitbox とゲーム側の明示切替 → 数字入力と帯。途中は旧攻撃を動かせるようにし、旧・新で二重命中しないことと描画なし、切替、遮蔽、台の破壊を確認する。 [AnimationBlender.cpp:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L246) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) |
| 1 | 骨格抽出とバインディングは別変更。旧結果との比較で親に追従する未一致ノード、複数トラック、メッシュ差し替え、影を確認。新旧が同じサンプラーを呼ぶ比較だけを根拠にしない。 [SkeletalMeshTests.cpp:73](../tests/SkeletalMeshTests.cpp#L73) · [SkeletalMeshTests.cpp:313](../tests/SkeletalMeshTests.cpp#L313) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680) |
| 2・3 | レジストリと旧ルートの互換を先にテストしてから、依存単位でファイル移動。Rig・BoneReference とイベントの文字列／番号移行を別変更にする。役割の編集は最初は簡単な選択欄で足りる。 [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [SkeletalMeshRenderer.cpp:714](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L714) · [SkeletalMeshTests.cpp:674](../tests/SkeletalMeshTests.cpp#L674) |
| 4 | 旧 Renderer 経由と Animator 経由を比較。非既定クリップ、Play/Stop 復元、受信順・発音一回、Update で必要になる確定姿勢の扱いを検証。HeadVision・LimbIK の旧入口のテストはこの段階では互換の確認として扱う。 [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [ComponentSerializationTests.cpp:66](../tests/ComponentSerializationTests.cpp#L66) · [EditorStateTests.cpp:159](../tests/EditorStateTests.cpp#L159) |
| 5 | 等速比較→カーブ→攻撃終了の同期を小分けにする。境界、終端、攻撃の速度0／欠落／中断、全区間飛び越えと最後の命中の順を確認。`EnemyAttackTests` やテーブルテストにゲーム側経路を足す。 [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [EnemyAttackTests.cpp:38](../tests/EnemyAttackTests.cpp#L38) · [BreakableTableBehaviourTests.cpp:127](../tests/BreakableTableBehaviourTests.cpp#L127) |
| 6・7 | まず Warden の新規部品、次に Peek の4点。直接旧 API を呼ぶテストとは別に、Factory と旧シーンから新部品を使う経路を通す。旧時間の上書き、欠損、Low 空、期限とクリップ時計を確認する。 [LimbIKTests.cpp:380](../tests/LimbIKTests.cpp#L380) · [EnemyHeadVisionTests.cpp:112](../tests/EnemyHeadVisionTests.cpp#L112) · [EnemyPeekTests.cpp:168](../tests/EnemyPeekTests.cpp#L168) · [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59) |
| 8・9 | 最小のプレビューとプレイヤーの左右処理は並行可能。プレビューの状態復元、ゲームへの無通知、役割別の Prefab 参照、旧ライター保存、Release の通常再生、一人称実機を比較する。 [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [PlayerInventory.cpp:383](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L383) · [PlayerBodyTests.cpp:121](../tests/PlayerBodyTests.cpp#L121) · [Application.cpp:73](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L73) |
| 10・11 | 一つの使用動作を固定キーまたは小さな保存データで確認してから編集追加。最後に独立したアセット整理。 [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [BottleItem.cpp:443](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L443) · [AnimationRedesignProposal.md:1036](AnimationRedesignProposal.md#L1036) |

### 4.1　依存図

**判定** 修正が必要。

**理由** 現図は「先行→基準」、プレビューを含む段階8→使用動作を必須にする一方で、カーブ確認や IK 編集に必要な先行リンクを図に入れていない。フォルダ移動は Animator 分離の技術前提ではない。旧 API を経由できれば寿命を分けて検証できる。Peek の目印を読む作業は IK 移行と別に比較することもできる。 [AnimationRedesignProposal.md:1042](AnimationRedesignProposal.md#L1042) · [AnimationRedesignProposal.md:803](AnimationRedesignProposal.md#L803) · [SkeletalMeshRenderer.cpp:200](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L200) · [EnemyPeekPlanner.cpp:255](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L255)

**修正** 時間順と必須依存を区別する。下図は必須依存を中心に示す。4章の表は比較しやすい推奨順とする。プレビューのカーブ・Rig・IK 編集には、それぞれ対応するデータと操作が必要。アセット削除は利用調査の完了と採用アセット確定後に行う。 [AnimationRedesignProposal.md:1061](AnimationRedesignProposal.md#L1061) · [AnimationRedesignProposal.md:1067](AnimationRedesignProposal.md#L1067)

```mermaid
flowchart LR
    Base["0 基準"] --> First["先行 区間・姿勢・判定"]
    Base --> Skeleton["1 骨格・Binding"]
    Base --> Assets["2 レジストリ互換・移動"]
    Skeleton --> Rig["3 Rig / BoneReference"]
    Skeleton --> Anim["4 Animator・確定姿勢"]
    First --> Anim
    Anim --> Curve["5 カーブ・攻撃完了"]
    Rig --> IK["6 Warden の IK"]
    Anim --> IK
    Anim --> Preview["8a 最小プレビュー"]
    Curve --> PreviewEdit["8b カーブ等の編集"]
    IK --> PreviewEdit
    Preview --> PreviewEdit
    IK --> Hand["9 プレイヤーの手"]
    Hand --> Motion["10 使用動作"]
    Curve --> Motion
    Motion --> MotionEdit["使用動作の編集"]
    Preview --> MotionEdit
    Base --> Peek["7 Peek の目印"]
    Assets --> Cleanup["11 採用確定後の整理"]
```

### 4.2　コード量の見積もり

**判定** 修正が必要。

**理由** 行を足すと本体は **+5,800**、テストは **+3,200**。資料の本体合計は +5,750 になっている。1,600行の「移す」はファイル間の移動なので、同じコードを総行数に再加算しない。Renderer からの移動は段階4・6・8の合計で約1,100行という記載になり、元1,155行から約400行残るという値との対応が追えない。現行の Renderer の腕・顔の適用は380〜563行の184行、イベント編集と IK 確認の GUI 本体は760〜823行の64行。一方で、別ファイルのイベントエディターは .cpp 415＋.h 70行あり再利用できる。比較対象も定義した方がよい。第1版の機能一覧に挙がる17種別は、`.h` と `.cpp` を個別に数えると32ファイルで、確認時点の空行込みで6,604行。第3版の「18ファイル」の内訳は不明。 [AnimationRedesignProposal.md:1073](AnimationRedesignProposal.md#L1073) · [SkeletalMeshRenderer.cpp:380](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L380) · [SkeletalMeshRenderer.cpp:760](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L760) · [AnimationEventEditor.cpp:415](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L415) · [AnimationEventEditor.h:70](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L70)

**修正** 下表を段階ごとの**純増の目安**にする。移動は純増から除き、旧互換コードを残す期間は残存行を含める。数字には日本語のコメントを見込む。先行は現在姿勢を取り出す入口、境界・中断、判定とゲーム統合を含むため550行より多め。段階3・5・8・10は初期 UI を絞り、編集機能を二重に作らない。範囲は実装前の推定で、すべての追加編集機能を一度に作る見積もりとは分ける。 [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [AnimationBlender.cpp:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L246) · [AnimationEventEditor.cpp:176](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L176) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119)

| 段階 | 本体の純増 | テストの純増 | 根拠 |
|---|---:|---:|---|
| 先行 | 600〜950 | 350〜550 | 接触処理、区間の通過と取消、正しい時刻の骨評価、旧経路との切替。既存タイムラインの帯と数値欄は再利用。 |
| 0 | 0 | 250〜400 | 姿勢、点イベント、旧攻撃の基準。既存テストを流用。 |
| 1 | 250〜450 | 250〜400 | `SkeletalMesh` 1,032行から解析・姿勢の処理を移動。純増は対応表、互換入口と無効化。 |
| 2 | 250〜400 | 150〜250 | 現行 `AssetRegistry.cpp` 209行に対して、追加ルート、重複、失敗の診断と候補。ファイル移動分は除く。 |
| 3 | 400〜650 | 250〜400 | Rig の読み書きと検証、骨参照、簡単な候補欄、イベント形式。単独の高機能エディターは含めない。 |
| 4 | 350〜600 | 300〜500 | `AnimationBlender` 573行と Renderer の該当処理を再利用。主な追加は接続、旧形式互換、評価の境界。 |
| 5 | 250〜450 | 200〜350 | 変換・ロード・完了連携。編集を後に回す。 |
| 6 | 200〜350 | 180〜300 | 腕・顔の数学を移動。追加は部品、解決と順序。 |
| 7 | 100〜200 | 100〜180 | 既存 Planner の重み計算を保存データに接続。 |
| 8 | 450〜700 | 150〜250 | パネル・専用描画先と状態復元。既存のイベント画面とレンダーを再利用。 |
| 9 | 400〜650 | 250〜400 | 左右の接続、入力・旧保存データ、ポールと目標姿勢。 |
| 10 | 300〜500 | 180〜300 | 値型のキーと一動作の使用、簡単な調整欄。汎用画面とドアは後続。 |
| 11 | 0 | 0 | 利用確認とアセット整理。 |
| 合計 | 3,550〜5,900 | 2,610〜4,280 | 最小構成と段階追加を前提にした概算。 |

比較に使う実サイズは `SkeletalMeshRenderer` 1,155行、`SkeletalMesh` 1,032行、`AnimationBlender` 573行、`AnimationEventEditor` 485行、`PlayerInventory.cpp` 410行。概算の幅は追加機能に依存する。段階4と6で同じ関数を二重に移した行として数えず、移動前後の実測を出す。 [SkeletalMeshRenderer.h:307](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L307) · [SkeletalMeshRenderer.cpp:848](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L848) · [SkeletalMesh.h:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L246) · [SkeletalMesh.cpp:786](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L786) · [AnimationBlender.h:144](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L144) · [AnimationBlender.cpp:429](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L429) · [PlayerInventory.cpp:410](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L410)

## 5章　未決事項

### 緩急のファイル形式

**判定** 同意。

**理由** 既存の `.events.json` をクリップ付属データとして拡張し、任意の `TimeCurve` を同じファイルに入れる案を勧める。同じ編集・公開単位で区間とカーブを扱える。イベント無し・カーブだけのファイルを読み書きでき、キーがなければ等速にする。現行の `Save` は JSON を作り直すので、新旧の保存がカーブを黙って落とさないことを仕様化する。 [AnimationEvent.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L29) · [AnimationEvent.cpp:71](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L71) · [ResourceManager.cpp:115](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L115) · [AnimationRedesignProposal.md:1097](AnimationRedesignProposal.md#L1097)

### 攻撃区間のイベント名

**判定** 同意。

**理由** 先行は `Hitbox` の文字列1種、D1 の導入時に同じ文字列を固定値の列挙子へ対応させる案でよい。攻撃側に文字列判定を散らさず、ロードまたは再生準備で一度変換する。保存キーの `Name` と `Duration` は維持し、先行版のアセットを旧文字列から読み続ける。 [AnimationEvent.cpp:52](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L52) · [AnimationEvent.h:24](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L24) · [AnimationRedesignProposal.md:449](AnimationRedesignProposal.md#L449) · [AnimationRedesignProposal.md:1098](AnimationRedesignProposal.md#L1098)

### HandMotion のデータ置き場

**判定** 修正が必要。

**理由** 今のアイテムは型固有の使用ロジックと Prefab 上の保持設定を持つ。最初から動作ファイル、参照解決、プレビュー専用編集を追加すると、1種類の動きだけでも変更点が分散する。 [ItemComponent.cpp:134](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L134) · [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [BottleItem.cpp:443](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L443) · [AnimationRedesignProposal.md:1099](AnimationRedesignProposal.md#L1099)

**修正** 初回は対象アイテムの Prefab に短いキー列か既定値を置き、基準は `enum class` として保持する。時刻、相対位置・回転、使用の1点だけを渡す。共通動作を複数アイテムで再利用すると決まったら、同じデータ型を参照できる動作ファイルへ抽出する。 [ItemComponent.h:31](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L31) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [AGENTS.md:252](../AGENTS.md#L252)

### 上半身のアニメーション

**判定** 同意。

**理由** 必要になるまで見送る。今の全身ブレンドで部分クリップを使うと、未指定箇所をバインド姿勢として混ぜるため、歩きの上半身だけを置き換える機能にはならない。必要になれば局所姿勢を骨マスクと重みで合成し、その後に IK を適用する。首、武器、ルートをどの層で動かすかも決める。 [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342)

### ドアを開ける動き

**判定** 修正が必要。

**理由** 一人称では Prefab のノブに握り点を付ける案から始められる。現状のドアは接触やインタラクションによって角度と開閉を決めるため、手が到着したという通知で角度を毎フレーム決める必要はない。 [DoorBehaviour.cpp:78](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L78) · [DoorBehaviour.cpp:187](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L187) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [AnimationRedesignProposal.md:1101](AnimationRedesignProposal.md#L1101)

**修正** ノブの参照と開閉権限はドア側に置き、手は確定したノブへ追従する。施錠や対象の消失で動作を取り消せるようにし、先に片手の到達範囲と操作中の移動を確かめる。全身の姿勢が必要になるのは、この実装で足や体の動きが不足したと確認できた段階。 [DoorBehaviour.cpp:189](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L189) · [DoorBehaviour.cpp:251](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L251) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21)

## 読みやすさと規約

**判定** 修正が必要。

**理由** 「今 → 困ること → 直し方」と、覗き込みの4つの時刻の表は追いやすい。新しく入った時間・座標・責務の説明には、表と図を合わせて読んでも判断しにくい箇所がある。命名の骨格は規約に沿うが、新しい列挙値・関数に規約を適用する時点を明記すると実装レビューがしやすくなる。 [AnimationRedesignProposal.md:8](AnimationRedesignProposal.md#L8) · [AnimationRedesignProposal.md:471](AnimationRedesignProposal.md#L471) · [AnimationRedesignProposal.md:286](AnimationRedesignProposal.md#L286) · [AGENTS.md:22](../AGENTS.md#L22) · [AGENTS.md:252](../AGENTS.md#L252)

**修正**

- 1章の現行図は矢印を「呼ぶ側 → 呼ばれる側」に統一する。`AssetRegistry → ResourceManager` はデータの流れで、実際のパス解決は呼び出し側が Registry、次に Manager を使う。`StateAttack` は `Chop` の受信側から分離する。 [AnimationRedesignProposal.md:100](AnimationRedesignProposal.md#L100) · [SkeletalMeshRenderer.cpp:225](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L225) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [EnemyAttack.cpp:153](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L153)
- B2 で「位置・向き・大きさを親から見たもの」をローカル姿勢と定義し、変換は親の順に合成すると説明する。骨の姿勢の「足し合わせ」や T ポーズ固定という例を動く親と未設定の子に置き換える。Warden のモデル例はシーンの `Warden_Mesh_v30` に合わせる。 [AnimationRedesignProposal.md:238](AnimationRedesignProposal.md#L238) · [SkeletalMesh.cpp:577](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L577) · [AlphaScene.json:658](../DirectXFrameworkVer2/Json/AlphaScene.json#L658)
- 「時間を進める」「再生する箇所を直接指定する」「画面で評価する」を別の操作として図で示す。E3 は「40に入ると有効、52に達すると無効」の例を添え、「フレーム」は編集用のインポート単位でゲーム更新の回数と区別する。E1 の「円柱」比喩は足元の高さ差の説明と、既定値／実シーン値を添える。 [AnimationRedesignProposal.md:558](AnimationRedesignProposal.md#L558) · [AnimationRedesignProposal.md:942](AnimationRedesignProposal.md#L942) · [AnimationEventEditor.cpp:30](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L30) · [AlphaScene.json:777](../DirectXFrameworkVer2/Json/AlphaScene.json#L777)
- C1 の「E章」は F章、C4 の「6章」は4章へ。4章の段階3・5の編集機能と段階8を整理し、「帯の表示」と「帯端をドラッグして編集」の着手時期を分ける。G3 の例はカメラ基準とノブ基準のどちらが各 Transform を所有するか、簡単な矢印で示す。 [AnimationRedesignProposal.md:380](AnimationRedesignProposal.md#L380) · [AnimationRedesignProposal.md:435](AnimationRedesignProposal.md#L435) · [AnimationRedesignProposal.md:746](AnimationRedesignProposal.md#L746) · [AnimationRedesignProposal.md:1079](AnimationRedesignProposal.md#L1079)
- 型・関数の Pascal 名、`I`、`m`、`s` の区別を適用する。列挙型と固定番号、未設定の `std::optional`、表示時の `EnumUtility` と `RegisterEnumProperty`、既存キーの保持を規約に合わせる。新規・大幅変更関数には規約の例外を除いて日本語 Doxygen を付け、親相対の変換・ポールの投影・区間の端・カプセル分割の理由をコメントに残す。移す処理の既存コメントも引き継ぎ、基底の契約で自明な override への重複は避ける。 [AGENTS.md:22](../AGENTS.md#L22) · [AGENTS.md:56](../AGENTS.md#L56) · [AGENTS.md:154](../AGENTS.md#L154) · [AGENTS.md:185](../AGENTS.md#L185) · [AGENTS.md:252](../AGENTS.md#L252) · [AGENTS.md:296](../AGENTS.md#L296)

## 提案に無い問題

### 同じクリップを再攻撃で使うときの再開始

**判定** 修正が必要。

**理由** 現行の `EnemyAnimator` はクリップ名が同じなら主に速度の更新を行う。区間命中や完了をクリップ名で識別する設計では、同じクリップを次の攻撃でも使う場合や、別のステートに同じアセットを割り当てた場合に、終了済みトラックを再利用してしまう。 [EnemyAnimator.cpp:104](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L104) · [EnemyAnimator.cpp:132](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L132) · [EnemyAnimator.cpp:144](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L144) · [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13)

**修正** 攻撃の開始はステートへの入場に対応する一度限りの再生要求とし、クリップキーと再生 ID を区別する。連続攻撃、同名の別用途、攻撃途中の状態遷移をテストする。他のステートで現行の同名継続が必要ならその動作を保つ。 [SkeletalMeshRenderer.cpp:200](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L200) · [AnimationBlender.cpp:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L10) · [StateAttack.cpp:67](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L67)

### 物理問い合わせで返る候補と破壊の優先

**判定** 修正が必要。

**理由** ゼロ変位のカプセル問い合わせは重なった候補を一つ返し、同順位では先に見つかった候補を維持する。プレイヤー、移動床、破壊可能物を一つの問い合わせに入れると、結果の優先が走査順になる。現行では追跡が壊す対象を選び、攻撃中に同じ物へレイが届くかを再確認する。プレイヤーのダメージと家具破壊で用件が異なる。 [Physics.cpp:118](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L118) · [Physics.cpp:354](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L354) · [PhysicsQuery.cpp:24](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L24) · [StateChase.cpp:70](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L70) · [EnemyAttack.cpp:105](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L105) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116)

**修正** 先行段階で対象を「今回狙うプレイヤー」か「今回狙う壊せる物」に固定する。後者は旧レイ経路で開始し、将来に鉈判定へ統合する際は、遮蔽、手前の破壊物、プレイヤーに同時に触れたケースの優先を明示する。カプセルの問い合わせ結果の点が遮蔽判定で使えるよう、各形状の接触点も確認する。 [StateAttack.cpp:50](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L50) · [Physics.cpp:88](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L88) · [Physics.cpp:127](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L127) · [BreakableTableBehaviourTests.cpp:127](../tests/BreakableTableBehaviourTests.cpp#L127)

### フォルダ名を直接参照するテストと制作データ

**判定** 修正が必要。

**理由** ランタイムの拡張子なしキーが保たれても、`OutlineSmokeTest.cpp` はロッカーの OBJ パスを直接持つ。OBJ 自身の親相対の参照もある。アセットの移動件数が多いので、キーの比較だけでは移行漏れを検出できない。 [OutlineSmokeTest.cpp:42](../tests/OutlineSmokeTest.cpp#L42) · [AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18) · [COL_Door_BathroomHall_v04.obj:2](../DirectXFrameworkVer2/assets/Model/Mansion_Horror_v04/doors/COL_Door_BathroomHall_v04.obj#L2) · [AssimpParse.cpp:171](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L171)

**修正** 移動コミットごとに旧ルート文字列の使用先を確認し、直接パスを使うテストや制作スクリプトも同時に更新する。両用途 FBX の補助ファイルと相対テクスチャは実際に開き、旧ルートへのフォールバックで漏れが隠れないことを確認する。 [SkeletalMeshTests.cpp:676](../tests/SkeletalMeshTests.cpp#L676) · [MeshRenderer.cpp:228](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L228) · [ResourceManager.cpp:115](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L115)

### ライター点火時のモデル差し替えと握り点

**判定** 修正が必要。

**理由** 既存の `LighterItem::Use` は点火時にオブジェクトの MeshRenderer のモデルを変え、子のライトも切り替える。開閉で柄・火口の基準が異なると、握り点を単なる共通子のまま置いた場合にずれる。点火中の拾い直しや保存・復元で、左手の目標と見た目も一致する必要がある。 [LighterItem.cpp:26](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L26) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) · [LighterPrefab.prefab.json:74](../DirectXFrameworkVer2/Json/Prefabs/LighterPrefab.prefab.json#L74)

**修正** 開閉両モデルをコモンの原点・握り位置に合わせるか、モデルごとの握り補正を Item 側で持つ。点火中の影、光源、再ロード、持ち物の解放を既存のライターテストに足す。 [LighterItem.cpp:47](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L47) · [ItemComponent.cpp:212](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L212) · [LighterFlameTests.cpp:1](../tests/LighterFlameTests.cpp#L1)
