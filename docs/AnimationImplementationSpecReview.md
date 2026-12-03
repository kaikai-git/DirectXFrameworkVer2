# アニメーション周りの実装仕様書（最終確認版）のレビュー

対象は [AnimationImplementationSpec.md](AnimationImplementationSpec.md)。確認開始時の `HEAD` は仕様書の基準と同じ `f37ff4ca4684afc58491662c38a91e1942e7e02e`。レビュー中に `8477e030c8a46c295a77d70b3a9e69faea6ff6`（女性 NPC のアセット・Prefab・文書を追加）へ進んだため、両リビジョンの差分を確認し、ソースの根拠は `f37ff4ca`、保存データの一覧は両方で照合した。PowerShell で JSON の構造と件数を集計し、補間の分割数と家具の命中時刻の反例を確認した。本体のビルド、既存テストの実行、実機の描画は未実施。「59本中12本」は仕様書に記載された結果であり、今回の実測値には含めない。

## 結論

- フェーズ0の基準取りと A-1 は開始できる。A-2 以降は、実装前に次の契約を仕様書へ加える。
- A は鉈の姿勢・時刻・ワールド変換を同時に記録し、振り始めとシークの扱いを決める。B は終了の判定と家具の命中期限を決める。
- C は Inspector の変更を姿勢と描画へ反映する順を決め、E は Warden の既存の手の重みを維持する。G の投擲確定はカメラ更新と右腕の優先度決定の後に置く。
- `DebugScene` の敵と、AlphaScene・NPCTestScene に保存済みの持ち物を移行表に足せば、B を C より先、H を手と瓶の後にする大順序は維持できる。

## 重点の5つ

### 1. コミットの順番と単独での成立

**判定** 修正が必要。**優先度** 高。

**成り立つ所** B の緩急は `AnimationBlender` に置けるので C を待たなくてよい。F・G は旧アセットキーで動かせるので、H は後でよい。A-5 で結果を捨て、A-6 で区間を合わせ、A-7 でダメージへつなぐ分割は、判定とダメージを別々に確認できる。A-5 は対象がいない場合もカプセル取得と表示を行い、家具の光線と旧 `TryHit` はそのまま通す。 [仕様書の依存表](AnimationImplementationSpec.md#L287) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94)

**修正**

- **高** A-1 はスキンの再生成だけを行い、`PoseRecord` の無効化は A-3 で追加する。A-2 → A-4・A-5、A-3 → A-5・B-2、A-5 → A-6・A-7・B-3、B-1 → B-2・G-1、C-2 → C-3 → C-4 → C-5、E-1 → E-2、F-1 → F-2 → F-3、F-4 → G-2、H-1 → I-1、I-2 → I-3・I-5、E-2 → I-4 を表に補う。A-6 の調整には A-4 の編集と A-5 の表示の両方が要る。B-3 は A-5 の記録を使うが、B-2 のカーブや B-4 の実データは完了判定の必須条件にしなくてよい。D-1 は単独で作れる。 [仕様書 A](AnimationImplementationSpec.md#L350) · [仕様書 B](AnimationImplementationSpec.md#L710) · [仕様書 H・I](AnimationImplementationSpec.md#L1629)
- **高** 勝手に結果が変わる箇所は、そのコミットの合格条件に書く。B-2 ではカーブなしの経路を既存ブレンダーと照合する。C-2 で Renderer が無効・モデルなしのときに再生と通知を止めていた条件を維持し、解除するコミットを指定する。C-4 の Pause の姿勢と敵視点の更新時期、E-2 の覗き込みにかかる二重の補間も、比較対象と許容差を先に決める。C の比較には A-7・B-3 後の鉈と終了の記録を用い、B-4 を採用した場合はカーブありの記録も追加する。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [EnemyAnimator.cpp:173](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L173) · [仕様書フェーズ0](AnimationImplementationSpec.md#L327)
- **中** C-4 は、CPU 側の姿勢評価と仮の IK を同じ呼び出し時期のまま移して比較する変更と、`LateUpdate` へ呼び出しを移す変更の2つに分けると、数値差の原因を追いやすい。既存呼び出しを移す C-5 には `WeaponSparkEmitter` とテストも含める。A-5 で純粋計算・表示・部品を置き、A-7 で判定を有効にする分割は維持できる。H の移動コミットには、その移動で切れる直接パスの最小修正も入れる。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190) · [OutlineSmokeTest.cpp:42](../tests/OutlineSmokeTest.cpp#L42)

### 2. 前のフレームの姿勢と PoseRecord

**判定** 修正が必要。**優先度** 高。

**成り立つ所** Runtime では更新で dirty を立て、影または本体の最初に通った `UpdateSkin` で消費する。通常は同じ頂点バッファを影・本体・複数ビューで使う。現行の `DrawWorld` に視錐台カリングは見当たらず、画面の外にいることだけで Warden の更新は飛ばない。ただし無効・非アクティブ・ビューの非表示・描画対象外・モデルやシェーダーの不成立では、通る描画パスがなければ0回になる。Edit・Pause の変更が影と本体の間に入ると dirty が再び立つので、開発モードも含む「常に1回」は成立しない。 [Scene.cpp:219](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L219) · [GameObject.cpp:281](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L281) · [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) · [RenderPipeline.cpp:42](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L42) · [RenderPipeline.cpp:204](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L204)

**修正**

- **高** A-3 で、描画時の `GetGlobalInverse() * GetRenderWorldMatrix()` を各姿勢と組で保管する。鉈はその変換を使う専用の骨取得から読む。原点から前へ出た鉈は、次の更新で体を90度回すと旧サンプルのまま横へ回り込む。今の `TryGetNodeWorldMatrix` は取得時点の変換を掛けるため、2つのサンプルを結ぶと実際に描いた軌跡と差が出る。頭や火花が使う一般の取得 API の意味は維持できる。旧モデルのノード配列も `SetModel` が既に消しているので、A-1 は「次の描画がバインド姿勢のままになる」修正として説明する。 [仕様書 A-3](AnimationImplementationSpec.md#L398) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565)
- **高** 通し番号は姿勢の重複除去に使い、無効化しても次の発行番号を巻き戻さない。`StateAttack` が振りに入るときに見えている番号は消費対象から外す。記録ではブレンダーの末尾の「現在のトラック」を明示し、以前の攻撃がフェード元に残っていても振りの判定に使わない。現行の Play/CrossFade は前トラックのループ設定を継ぎ、次の Update まで確定しないため、切替時に非ループを確定するか、この初回の姿勢を意図どおり扱う。攻撃クリップは決定どおり有効な `Hitbox` を持つことで選ぶ。最初に届いた攻撃姿勢がすでに進んでいる場合は、最初の見えている姿勢を区間内で点判定する。開始から区間を丸ごと通るケースまで保証するなら、攻撃開始時の実際の合成姿勢を開始のサンプルとして残すか、最初の姿勢で区間に届かないデータ・速度制約を明記する。初回に古い別クリップの骨を開始サンプルとして混ぜない。 [GameObject.cpp:233](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L233) · [EnemyAnimator.cpp:130](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L130) · [AnimationBlender.cpp:75](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L75) · [仕様書の判定図](AnimationImplementationSpec.md#L545)
- **高** `GetTrackTime` から終端を推測せず、自然再生で到達した終端を記録する。ブレンダー側で `再生上の終端` と `骨を評価する安全な終端直前` を区別し、シークでは完了を立てずに補間履歴を切る。サンプルされたクリップの情報と自然終了を、評価に使った同じトラック集合からコピーする。`GetTrackClip` は借用ポインタなので、前フレームをまたぐ保持は共有所有権または必要な値のコピーにする。シーク・モデル交換・提供元の再生成・途中停止では前後を結ばない。 [AnimationBlender.cpp:138](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L138) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [SkeletalMesh.cpp:539](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L539)
- **中** 倍率2以上でも同一の姿勢を1度だけ処理できる。一方、攻撃開始直後の2ステップが描画の前に進む、相手が2ステップの間に動く、FPS が落ちる、という差は残る。テストでは「同一 serial を1度だけ処理する」と「対象と両端を固定した場合に同じダメージ数になる」を別々に確かめる。停止中に古い serial が1回だけ残っていても攻撃させない条件を入れる。 [GameObject.cpp:237](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L237) · [仕様書の近似](AnimationImplementationSpec.md#L696)

### 3. LateUpdate と Animator の移し方

**判定** 修正が必要。**優先度** 高。

**経路の確認** 製品のフレームは `Game::Update → Draw → EndFrame`。Play・Edit・Pause は仕様書の3つに合流し、DebugScene・LoadingScene に別の GameObject 更新ループは見当たらなかった。UI の部品も通常の GameObject の更新を使う。Prefab のパネルはシーン内に生成・差し替えを要求する。テストは `GameObject`・コンポーネント・描画を直接呼ぶものがあり、Scene の入口を経由しない。1フレームの `Game::Draw` は1回だが、シャドウのライト・面、およびビューごとに複数回の描画がある。 [Application.cpp:149](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L149) · [Game.cpp:123](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L123) · [PrefabEditorPanel.cpp:28](../DirectXFrameworkVer2/Source/System/Debug/PrefabEditorPanel.cpp#L28) · [LimbIKTests.cpp:86](../tests/LimbIKTests.cpp#L86) · [RenderPipeline.cpp:24](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L24)

**修正**

- **高** `Camera0` の製品の Transform 更新は Player の後で、遅い入口を置く根拠は正しい。ただし描画パイプラインの `Debugger::BeginFrame` が Inspector とギズモを処理し、影の後・本体の前に `Transform`、モデル、再生位置を変えられる。通常の Play で後段に別の物理ステップは見当たらないが、Edit・Pause・開発時 Play では上記の変更が残る。エディターの変更を次フレームの更新開始でまとめて適用するか、変更を影より前へ移す。どちらでも姿勢・描画変換・握る点を全パスでそろえ、反映フレームを仕様に書く。描画時の敵視点は `ViewOverride` を骨から取り、C-4 後は最新姿勢を参照できる。旧ルートが以前の姿勢を使う場合との変化を比較に含める。 [AlphaScene.json:214](../DirectXFrameworkVer2/Json/AlphaScene.json#L214) · [AlphaScene.json:250](../DirectXFrameworkVer2/Json/AlphaScene.json#L250) · [FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100) · [RenderPipeline.cpp:151](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L151) · [Debugger.cpp:909](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L909)
- **高** C-2 では再生の唯一の所有者を Animator にし、Renderer から `EvaluateLocalPose` とトラック情報を同じ評価入力から読めるようにする。通知の既存処理は C-3 まで Renderer に置けるが、発火列を渡すタイミングを一つに決め、各サブステップで AI より先に1回だけ配信する。設定変更やモデル差し替えの dirty は再生の更新通知と別に伝える。Renderer の有効・有効なモデルの条件、ロード順に依存しない接続、Play と Edit のプレビュー用の時計を C-2 の表に入れる。C-4 の宣言にある `HumanBone`・`HumanoidRig` の入口は初めて使う D-2/E-1 で足せる。 [SkeletalMeshRenderer.cpp:200](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L200) · [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [GameObject.cpp:630](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L630) · [仕様書 C の下書き](AnimationImplementationSpec.md#L896)
- **高** C-4 では IK の計算式と腕→顔の順を保てる。入力の消費は「そのフレームの最後の指定を一度使う」と明記し、無効・モデルなし・部品が呼ばれないフレームでも古い指定を次のフレームへ持ち越さない。Pause で指定元は Runtime 更新をしない。以前は dirty が立たなければ最後の IK 演算済み頂点が残ったため、毎回仕上げ直して空の指定で腕や顔を戻すと絵が変わる。Pause 直後の無編集の姿勢を保持し、シーク・モデル変更・プレビュー・握る点変更ごとの再評価条件を決める。握る点は F で Pause 用に再解決し、補間の時間は0のままにする。影・本体へは一つの完成姿勢と変換の版を使う。 [Scene.cpp:200](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L200) · [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:348](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L348) · [EnemyAnimator.cpp:78](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L78)
- **中** 既存の受信側は `EnemyMover` が `Footstep`、`EnemyAttack` が `Chop` を扱い、同じ `PlaySE` のコールバックで音が先であることに依存する処理は見当たらない。別トラックのイベントの列順と、1件のイベントの受信側順は別で、後者の実際の順はコンポーネントの更新順と同順内での追加順。音は `SoundEventSystem::Emit` の発生源・位置を維持し、`AnimationEventSound` の重複取り付けと無効時の規則を定義する。既存受信側については現在の配信条件で比較する。 [EnemyMover.cpp:179](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp#L179) · [EnemyAttack.cpp:153](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L153) · [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316) · [GameObject.h:144](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L144)

### 4. 鉈の判定と攻撃の流れ

**判定** 修正が必要。**優先度** 高。

**成り立つ所** `PlayerMover` と同じ本体の移動用 `CapsuleCollider` を選び、`GetWorldCapsule()` でしゃがみを含む現在のカプセルを取れる。`CapsuleOverlapsCapsule(weapon, player, normal, position)` の位置は第2引数の側、法線は相手側から鉈側を向く。中心線が一致した場合はゼロ法線で接触点は相手の中心線上になる。`IsOccluded(ray, owner, target, tolerance)` は owner を除き、最初のヒットが対象かその子なら遮られていないと扱う。対象をレイから除外する関数ではない。 [PlayerMover.cpp:48](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp#L48) · [CapsuleCollider.cpp:105](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L105) · [CollisionMath.cpp:286](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp#L286) · [Physics.cpp:325](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L325)

**修正**

- **高** A-5/A-7 で、射線の始点には鉈と同時に記録した本体位置を使う。接触点との差を正規化し、距離0と壁直前の許容値を定義する。最初の重なりだけを返すと、その接触が壁に遮られた場合に同じフレームの後続の正当な接触を捨てる。上限付きの接触候補を時刻順に返して `EnemyAttack` が最初の有効な候補を使えば、3者の役割を維持できる。`EnemyAttack` の生存確認と、今の `TakeDamage` 後の出血も移す。 [仕様書 A-7](AnimationImplementationSpec.md#L574) · [Physics.cpp:297](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L297) · [EnemyAttack.cpp:131](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L131)
- **中** 16 は処理量の上限として妥当な初期値。保証する刻みとしては刃元・刃先の直線距離だけでは足りない。半径1の点が180度回ると両端の距離は2で2分割になるが、球面線形補間後の隣接距離は約1.41になる。区間へ切った両端を求め、平行移動と回転角×回転中心から刃へ届く距離で刻みを決める。簡単な案は切り出した範囲のワールド端点を線形補間して直線近似を明記すること。どちらもワールド半径の単位、スケール、正かつ有限の半径、分割数とサンプル数、区間開始・終了の包含、上限超過時の警告頻度を定義する。テストに回転だけ・移動だけ・区間丸ごと通過・境界ちょうどを入れる。 [仕様書の分割数](AnimationImplementationSpec.md#L525) · [CapsuleCollider.cpp:135](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L135)
- **高** AI の40で `EnterState`、EnemyAnimator の50で切替、次のサブステップの0で初めて攻撃時刻が進む。倍率が高いと初回描画が時刻0を過ぎる。`ExitState` の後に `EnemyAnimator` が追跡キーへ替える現行の通常経路は続けられる。同じ状態への `ChangeState` は何もしないので、繰り返し呼んでも命中回数をリセットしない。家具とプレイヤーの振りの種類は入場時に確定し、家具の UUID が解決不能になっても同じ振りでプレイヤーへ切り替えない。Skeletal の無い既存テストでも家具の分岐を通るように、家具用時刻と終了を明記する。 [EnemyAIController.h:26](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h#L26) · [EnemyAnimator.h:89](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L89) · [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13) · [EnemyStateMachine.cpp:118](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L118)
- **高** B-3 は最後の鉈の区間を調べてから完了を読む。通常攻撃の終端確認は鉈の形・対象の有無と切り離し、家具側でも毎回同じ完了記録を読めるようにする。家具の終了には同じ自然完了を使えても、家具の `HitTiming` はシミュレーション秒である。2.5秒の攻撃を3倍で進めると約0.83秒で終わり、現在の約1.07秒の光線が出ない。家具用は光線を1回試すまでは自然終了による退出を保留するか、家具専用の有界な時間経路を残す。旧 Inspector とロードの `AttackDuration` 上限も置き換える。明確な無効化・クリップ不成立・速度0は早く追跡へ戻し、0.5秒は有効な攻撃姿勢の**進みがない**時に蓄積する。新しい serial に同じ時刻が入るだけで抜け道を巻き戻すと停止した振りから出られない。ただし B の意図的な平坦区間や遅い正速度では、カーブ前の再生時刻が進むので抜け道をリセットする。現行の `StateChase` での試行が失敗しても通常の追跡更新を続ける。 [仕様書 B-3](AnimationImplementationSpec.md#L761) · [StateAttack.cpp:42](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L42) · [StateChase.cpp:61](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L61) · [EnemyAttack.cpp:165](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L165)

### 5. JSON を直す方針

**判定** 修正が必要。**優先度** 高。

| 項目 | 照合結果と修正 |
|---|---|
| `SkeletalMeshRenderer` | 基準は4シーン6体（Alpha 2、NPC 2、Debug 1、Particle 1）。確認終了時は女性 NPC の Prefab 1体が加わって5ファイル7体。C-2 の「6ファイル」は「基準4ファイル6体／現在5ファイル7体」に直す。 [仕様書 C-2](AnimationImplementationSpec.md#L1054) · [CivilianWomanPrefab:20](../DirectXFrameworkVer2/Json/Prefabs/CivilianWomanPrefab.prefab.json#L20) |
| `EnemyAttack`／`EnemyAnimator` | Alpha・NPC・**Debug** の3体。Debug の Warden も同じ攻撃クリップで、対面の Player には体力とカプセルがある。A-5、B-3、E-1 の対象に Debug を追加する。E-1 は Debug に首の保存キーが無いので、旧既定値で等価な `LookAtIK` を付ける。腕プレビューを維持するなら E-2 でも Debug を含む対象を指定する。 [DebugScene.json:126](../DirectXFrameworkVer2/Json/DebugScene.json#L126) · [DebugScene.json:412](../DirectXFrameworkVer2/Json/DebugScene.json#L412) · [DebugScene.json:424](../DirectXFrameworkVer2/Json/DebugScene.json#L424) |
| `HeldScale`／`GripPointUUID`／`ThrowMotion` | 3 Prefab だけでなく、Alpha と NPC のそれぞれにライター1・バール1・瓶2・時計の分針1の全フィールドが保存されている。シーン読込は保存済みオブジェクトを作り、Prefab 更新は別操作。F-1/F-2/G-2 は両シーンに置かれている対象にも反映する。F-5 でキーをクラスから消すなら、分針の両シーンと Prefab も対象。分針の `HeldScale` と `WorldScale` は共に5。分針を F-1 の Grip 対象に含めない場合は、持った際に腕の指定が無い点をテスト条件に書く。 [AlphaScene.json:4778](../DirectXFrameworkVer2/Json/AlphaScene.json#L4778) · [AlphaScene.json:5602](../DirectXFrameworkVer2/Json/AlphaScene.json#L5602) · [NPCTestScene.json:3426](../DirectXFrameworkVer2/Json/NPCTestScene.json#L3426) · [NPCTestScene.json:4250](../DirectXFrameworkVer2/Json/NPCTestScene.json#L4250) · [Scene.cpp:418](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L418) · [PrefabUtility.cpp:653](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L653) |
| 操作案内と保存キー | F-3 で `LighterUUID` を読書きする。両 Player の `Slots` は空なので保存済みライターの変換は不要。操作案内の行と入力画像がシーン中の UI であれば F-3 のデータ一覧へ加える。 [AlphaScene.json:159](../DirectXFrameworkVer2/Json/AlphaScene.json#L159) · [NPCTestScene.json:159](../DirectXFrameworkVer2/Json/NPCTestScene.json#L159) · [AlphaScene.json:1000](../DirectXFrameworkVer2/Json/AlphaScene.json#L1000) |
| 制作データとイベント | アセット下の `TestScene_before_v04.json` にも対象キーがある。ゲームのシーン一覧外の旧スナップショットとして扱い、対象外と明記する。`.events.json` は両リビジョンで5本。`PlaySE` は `Warden_Kitchen_Work_Loop_v26` の1本に4件。C-3 では現行の調理クリップを使う Alpha・NPC の Warden が必須で、Debug で Inspector から調理クリップを選んだ時も音を保つかを明記する。 [TestScene_before_v04.json:315](../DirectXFrameworkVer2/assets/Model/Mansion_Horror_v04/TestScene_before_v04.json#L315) · [SceneManager.cpp:370](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L370) · [調理イベント](../DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/Warden_Kitchen_Work_Loop_v26.events.json#L5) |

**具体的な移し方** `AnimationPass` を Animator の手書き Load/Save へ移し、`ModelPass` は Renderer に置く。`Playing`・`Loop`・`PlaybackSpeed` は Animator で同名の登録プロパティとして復元・保存する。`GameObject` は `Type` で生成した部品を順次 Load するため、モデルと Animator の接続・有効状態の確認は双方のロード後に行う。`GripPointUUID` の値は Prefab 内の子を指すため、既存の UUID 再割り当てで変換できる。各シーンで既に置かれている子の所属・インスタンスの UUID・保存された位置を検証してから保存する。 [SkeletalMeshRenderer.cpp:130](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L130) · [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [GameObject.cpp:630](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L630) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230)

## 基準コードで確認した事実

| 確認項目 | 結果 |
|---|---|
| `Scene::Destroy` | 印の付いたオブジェクトを `mSceneGameObjects` からその場で除去する。`mPendingDestroySceneGameObjects` は基準のソースでは宣言以外から参照されない。通常の `FindGameObjectByUUID` は既に印の付いた物を飛ばす。 [Scene.cpp:62](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L62) · [Scene.cpp:111](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L111) · [Scene.h:22](../DirectXFrameworkVer2/Source/Scene/Base/Scene.h#L22) |
| 時間倍率とカメラ | 分割数は `max(1, ceil(mTimeScale))`。オブジェクトごとに全サブステップを終える。Alpha の `Camera0` は `Player` の UUID を親として保存し、一覧でも後ろにある。Player 本体のヨーとカメラのピッチは `FirstPersonCamera` の更新で変わる。 [GameObject.cpp:233](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L233) · [AlphaScene.json:211](../DirectXFrameworkVer2/Json/AlphaScene.json#L211) · [AlphaScene.json:250](../DirectXFrameworkVer2/Json/AlphaScene.json#L250) · [FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100) |
| モデルとイベント読込 | `SetModel` は旧ノード姿勢を消すが dirty を立てない。`AnimationEvent.cpp` は `Events` の無いルートや配列以外をエラーにする。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [AnimationEvent.cpp:43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L43) |
| 操作 | ゲームパッドの十字キー上は UI の割り当てだけで、Player に空きがある。L は `KeyCode::L` と `VK_L` の定義があり、基準のソースにアクションやデバッグ操作への割り当ては見当たらない。 [InputAction.cpp:264](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L264) · [Mapping.h:71](../DirectXFrameworkVer2/Source/System/Input/Mapping.h#L71) · [DebugInput.h:44](../DirectXFrameworkVer2/Source/System/Input/DebugInput.h#L44) |
| Prefab の内部参照 | 生成時に UUID の参照元と参照先を一緒に変更する。既存テストでも2インスタンス内の参照がそれぞれの子に向くことを確認している。 [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [PrefabTests.cpp:169](../tests/PrefabTests.cpp#L169) |
| モデル件数と候補 | `assets/Model` の対象拡張子は基準で415件（FBX 297、OBJ 118）、終了時の HEAD は418件（FBX 300、OBJ 118）。どちらも `.x` と拡張子なしキーの重複は0件。269件／約83 MiB は候補抽出の条件つきの値なので、今回のモデル総数とは別に J-1 で再集計する。 [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [仕様書:1783](AnimationImplementationSpec.md#L1783) |

## コミットごとの判定

表の「修正が必要」は、該当コミットを単独でビルドし、その時点の仕様で遊べるようにするための指摘。F-0、J-1 は確認作業、B-4、F-5 は任意として判定した。

| コミット | 判定 | 理由 | 修正 |
|---|---|---|---|
| 0 | 修正が必要 | 基準の `f37ff4ca` には女性 NPC が無い。行列の定点記録だけでは複数段の更新・描画と、IK の違いを検出できない。 [仕様書:333](AnimationImplementationSpec.md#L333) · [TestCommon.ps1:38](../tests/TestCommon.ps1#L38) | 基準を宣言し、両リビジョンを使う場合は女性 NPC を追加確認に分ける。固定した入力でフレームごとの姿勢・体の変換・イベント・家具のレイ・終了を記録し、期待値と比較プログラムを同じコミットに入れる。 |
| A-1 | 同意 | `SetModel` は旧姿勢を消してバインド姿勢の頂点を作るが dirty を立てない。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) | |
| A-2 | 修正が必要 | JSON の不正な値が例外になると現行は全イベントを消す。区間を点通知から除外する処理と、クリップ長を知る場所も必要。 [AnimationEvent.cpp:49](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L49) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [ResourceManager.cpp:120](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L120) | `Time` と `Duration` の型・有限性・正範囲・端点・重複を検証し、不正な区間だけ捨てる。`Hitbox` の0秒や未知の区間名を点イベントとして発火させない。クリップ読込時と編集時に同じ検証を通す。現在の5本と点イベントの通知を往復で比較する。 |
| A-3 | 修正が必要 | 取得時に掛かるワールド変換と、骨を評価した時点の変換が異なる。姿勢の通し番号だけで振りやシークは識別できない。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579) | 姿勢・時刻・変換を一緒に保存し、現在トラックとフェード元を区別できる情報を返す。モデル交換・シーク後は古い組との連続性を切る。砕いた更新と影・本体で評価回数を測る。 |
| A-4 | 修正が必要 | 既存エディターには tick 変換があり、編集・マーカーのドラッグが共有イベントを直接変える。区間だけは A-5 以前にカプセルを描けない。 [AnimationEventEditor.cpp:108](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L108) · [AnimationEventEditor.cpp:195](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L195) | 変換を共用し、「整数 tick → 秒 → 同じ tick」と保存秒の丸め精度をテストする。区間を直接いじる操作すべてで検証を更新し、既存の点ドラッグが区間の開始を動かさないようにする。A-4 は帯・シークまで、鉈の表示と動作チェックは A-5。再生シークで命中しない印も使う。 |
| A-5 | 修正が必要 | デバッグ表示が「攻撃中の Sweep の結果」だけでは、区間の無い段階や Edit・Pause のシークでカプセルを表示できない。`EnemyAIContext` に生ポインタを足す案は5章と矛盾する。 [仕様書:595](AnimationImplementationSpec.md#L595) · [EnemyAIController.cpp:143](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp#L143) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) | 現在姿勢を読む表示と、前後を比較して履歴を進めるゲーム判定を分ける。表示用はマークや判定の状態を書き換えない。使用時に部品を探して欠落・無効を処理し、3シーンの Warden に追加する。この段階の区間なしを通常扱いとして確認し、設定不備の警告は A-7 で有効にする。 |
| A-6 | 同意 | `Warden_Player_Overhead_v26` に区間を入れる位置と順序は妥当。前回レビューで150 tick・60 tick/秒を実測済み。 [AlphaScene.json:811](../DirectXFrameworkVer2/Json/AlphaScene.json#L811) · [前回レビューの刻みの確認](AnimationRedesignReview_v4.md#L40) | |
| A-7 | 修正が必要 | `TryHit` は `ParticleTests` からも呼ばれる。1件目の遮蔽と、振り始め・終わりで当たり損ねる例が残る。 [ParticleTests.cpp:688](../tests/ParticleTests.cpp#L688) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) | 重点2・4の契約でつなぐ。粒子テストは新しいダメージ経路を通し、床の机・消えた机・壁越し・遮られた接触の後の重なりも確認する。A-7 から B-3 まで旧攻撃時間で末尾を切ることがあるため、A-6 の区間が現行速度と倍率で時間内に消費されることも確認する。 |
| B-1 | 同意 | 折れ線は単独の値型としてテストできる。 [仕様書:784](AnimationImplementationSpec.md#L784) | |
| B-2 | 修正が必要 | 現行は尺の直前で骨を評価し、非ループ終端の点イベントは尺ちょうどまで拾う。1更新で1周以上は1周分に抑え、イベントの並び替えは各収集区間内。全てを無条件に正規化すると等速でも差が生じる。 [AnimationBlender.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L269) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [AnimationBlender.cpp:335](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L335) | カーブなしでは旧時間計算を維持し、カーブありでは評価時刻・通過端・完了を明示してシークに逆評価を使う。平坦部の先頭・末尾、1周以上、時刻0と端、同時刻の複数イベント、外部位相で足を動かす Player を試験する。B-2 に緩急の数字編集 UI が必要かを表と本文でそろえる。 |
| B-3 | 修正が必要 | 現行の家具経路とテストはタイマーに依存する。`CanPlayAttack` を入口で呼ぶだけでは、攻撃中の無効化・速度変更・再生失敗・キーの一致での早期 return を扱えない。 [EnemyAnimator.cpp:134](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L134) · [EnemyAttack.cpp:165](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L165) · [BreakableTableBehaviourTests.cpp:116](../tests/BreakableTableBehaviourTests.cpp#L116) | 重点4の家具の期限・自然完了・抜け道を定義する。欠損・非有限または非正の有効速度・非再生・無効な提供元を検査し、同じキーでも新しい振りには確実に再生を始める。`AttackDuration` の参照・登録・UI・テストと DebugScene のデータを同じコミットで直す。欠損と高速な家具攻撃をテストする。 |
| B-4（任意） | 同意 | 実データの緩急は B-2 と B-3 の成立から分離できる。採用時は遊び・見た目の変化に数える。 [仕様書:255](AnimationImplementationSpec.md#L255) | |
| C-1 | 修正が必要 | `Scene` の3経路への追加は可能だが、更新を直接呼ぶテストと、新しい走査の途中で部品が即時追加・削除される場合の契約が抜けている。 [Scene.cpp:171](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L171) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) | 既存と同じ走査中の部品追加・削除を許さない条件を明記し、Pause 0秒、倍率2・0、無効な部品・非アクティブな親、Destroy の前、公式の Scene 更新とテストの直接呼び出しを区別して検証する。 |
| C-2 | 修正が必要 | Renderer と Animator の双方が更新やイベント列を管理すると、サブステップごとの時刻・通知の順が変わる。保存順も初期化に影響する。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146) | 重点3・5の中間 API と初期化順を明記する。Renderer だけを作る既存テストは、旧 API が担っていた初期化も含めて移行する。部品の並びを入れ替えた JSON・シェーダーなしの CPU テスト・Edit の試聴も通す。 |
| C-3 | 修正が必要 | 受信者の順は `mComponents` 順であり、異なる更新順を持つ部品では追加順にならない。既存の通知は空の発火列で走査を省略する。 [GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146) · [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285) | 既存のイベント列と空時の早期終了を保ち、`PlaySE` の発生源と重複・無効の契約、Inspector の位置なし試聴をテストする。複数同時発火の比較では受信側順の変更だけを許容する。 |
| C-4 | 修正が必要 | 旧 `UpdateSkin` は IK 入力を使い切り、描画前のギズモ編集も受ける。`LateUpdate` だけに移すと Pause と複数パスの境界が変わる。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [RenderPipeline.cpp:204](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L204) | 重点3の姿勢の移動と呼ぶ時期を分ける。Renderer 無効の効果を仕様表に記し、再有効化・モデル交換・Pause シーク・ギズモ・二つのビューと敵視点を比較する。新 Rig 型をこの中間段階に要求しない。 |
| C-5 | 修正が必要 | 再生以外にも火花の骨取得・視線・プレイヤーの配置補正が Renderer とつながる。テストも旧 API に依存する。 [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190) · [PlayerAnimator.cpp:179](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L179) · [EnemyHeadVisionTests.cpp:112](../tests/EnemyHeadVisionTests.cpp#L112) | 呼び出し一覧を「再生と骨は Animator、モデルと描画配置は Renderer 側の公開された値」と整理する。火花の位置と頻度、頭の正面、手の姿勢を既存 API の削除と同時にテストする。 |
| D-1 | 同意 | 固定値の `HumanBone` と任意の割り当てで完結する。 [仕様書:1128](AnimationImplementationSpec.md#L1128) | |
| D-2 | 修正が必要 | 読込済みモデルと Rig の所有権が下書きの生ポインタから分からない。モデル読み込みキャッシュの mutex は公開後の中身を守らない。 [仕様書:912](AnimationImplementationSpec.md#L912) · [ResourceManager.cpp:23](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L23) | 同じモデルの共有所有に Rig を含めるか、独立した不変の共有値で渡す。公開の後にモデルと組を更新するときは一緒に切り替える。曖昧な推測と明示した失敗を区別し、手動保存後の再読込、左右の枝、Warden の `forearm_twist.L` を確認する。 |
| E-1 | 修正が必要 | DebugScene は旧既定の首・頭を使う。旧評価は頭を必須とし、首が無くても頭だけを回す。旧数値の比較には同じ頭の基準軸と視野が要る。 [SkeletalMeshRenderer.cpp:461](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461) · [SkeletalMeshRenderer.cpp:558](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L558) | `Head` があれば首なしの旧経路を保持する。3つの Warden の既定値・設定値を移し、`EnemyVision` が得る向きと視野の境界、腕→顔の適用順まで比較する。 |
| E-2 | 修正が必要 | 覗き込みは既にクリップ時刻からウェイトをフェードする。全依頼に0.15秒を重ねると接触時刻と戻りが変わる。生の基準ポインタを消費できる保証も不足。 [EnemyAnimator.cpp:173](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L173) · [SkeletalMeshRenderer.cpp:422](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L422) · [Scene.cpp:75](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L75) | Warden の `ClipHandOffset` は既存の重みだけを使い、他の頼み手への切替時に0.15秒を適用する。基準は UUID を仕上げ時に解決する。フレーム番号で無効時も要求を失効させ、継続する頼みは同じ手として扱う。旧追従骨・手首の向き・開始/接触/離す時刻・左右二部品と、テストの旧 `SetLimbIK` 呼び出しを移す。 |
| F-0 | 同意 | 既存の体の配置補正を含めてカメラ高さ・左右・到達と近接面を確認する作業として妥当。 [PlayerAnimator.cpp:179](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L179) | |
| F-1 | 修正が必要 | Prefab 内の UUID は付け替えられるが、すでにシーンへ置いたオブジェクトのコンポーネントは自動更新されない。 [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [Scene.cpp:418](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L418) | 二つのシーンの既存インスタンスも移行する。二つ生成して別の `Grip` を参照すること、再生成と保存往復を試験する。`localRotation` のゼロ回転は Identity を使い、Quaternion の全成分を0にしない。 |
| F-2 | 修正が必要 | `HeldScale` はカメラ側の基準に対するローカル値。`WorldScale` と同じ値でも親の拡大率が1でなければ実寸にならない。Pause は `PlayerInventory::UpdateRuntime` を通らない。 [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [Transform.cpp:124](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp#L124) · [Scene.cpp:200](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L200) | 両シーンの Player と置済みアイテムを移し、ワールドで置いた実寸と比較する。`HeldPosition`・`HeldRotation` と Grip の両方を F-0 で測る。Pause の保持依頼を編集用更新で再提出し、入力と時間進行は止める。 |
| F-3 | 修正が必要 | `ToggleLighter` の入力は空いているが、1回の物理入力を同一フレームの複数サブステップで再読できる。右手と左手を同じ置き場所にすると両モデルが重なる可能性がある。 [InputAction.cpp:357](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L357) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [PlayerInventory.cpp:266](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L266) | 左手用の配置を明示し、左の取得・状態復元・解放と右の既存選択を別に処理する。Player のフレームで入力エッジを1度ずつ消費し、両入力を同時に試す。通気口とドアでバールの選択を確認する。 |
| F-4 | 修正が必要 | `GetActivePriority` は前フレームの結果。「使用」の優先度でも隠すと、G-2 の振りかぶる瓶が消える。`SetActive(false)` はモデル以外も止める。 [仕様書:1490](AnimationImplementationSpec.md#L1490) · [ItemComponent.cpp:196](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L196) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) | 演出が物と無関係に腕を取る時に表示だけ隠す。自分のアイテムを動かす `Use` では表示する。点灯中の炎・光の扱いは明記し、所有状態や取得判定を崩さない。 |
| F-5（任意） | 修正が必要 | `HeldScale` は基底の設定で、3 Prefab 以外も持つ。 [ClockMinuteHand.prefab.json:73](../DirectXFrameworkVer2/Json/Prefabs/ClockMinuteHand.prefab.json#L73) · [ItemComponent.cpp:190](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L190) | 実寸確認の後に、保存済みシーン・Prefab の全対象と既定値を比較してから削除する。 |
| G-1 | 修正が必要 | `useTime` が経過秒かカーブ後のキーの秒か曖昧だと、飛び越えた使用時刻で腕と瓶がずれる。定義に単位と誤入力時の契約がない。 [仕様書:1537](AnimationImplementationSpec.md#L1537) · [仕様書:1586](AnimationImplementationSpec.md#L1586) | `useTime` はキーと同じ時刻系にし、カーブ後の前後区間で通過を判定する。先頭0・終端・平坦部も1回。時刻昇順・有限性・範囲を検証し、位置は線形、向きは単位 Quaternion で補間する。 |
| G-2 | 修正が必要 | Player の普通の更新ではそのフレームのカメラと右腕の勝者がまだ決まっていない。`BottleItem::Use` は方向と開始位置を読み、回転は実物の Transform から採る。直接呼ぶだけではスロットも外れない。 [FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100) · [BottleItem.cpp:424](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L424) · [PlayerInventory.cpp:155](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L155) | Player 更新では時刻と候補を準備し、カメラ更新とそのフレームの優先度確定の後に、取消確認→キーのワールド姿勢を瓶へ適用→`Use`→成功時のスロット解放を1度実行する。姿勢は同じキーから `Grip` の手首目標を求め、`useDirection` がカメラ前方かキーの前方かを書いておく。後段で投げ始めるなら飛行の最初の更新は次フレーム、と定義し、壊れ・演出・持替え・Pause・同時点火・投擲プレビューを試験する。 |
| H-1 | 修正が必要 | キー一覧だけを分けると `LoadAnimationClip` と先読込は旧 `GetModelPath` に残る。メッシュなしと解析失敗は現行の `LoadSkeletalMesh` の `nullptr` に合流する。 [AssetPreloadUtility.cpp:11](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.cpp#L11) · [ResourceManager.cpp:97](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L97) · [SkeletalMesh.cpp:355](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L355) | 型別のキー解決を実際の読込・先読込・セレクタに通し、ロード時点で読み分けられるエラー情報を返す。両用 FBX は明示した例外データまたはキャッシュ済みの実測分類で扱う。H-1 の旧フォルダを先に試し、H-2 の前に新旧混在を試す。 |
| H-2〜 | 修正が必要 | 移動で直接パス・相対参照・サイドカーが切れる。キーの一致だけでも、読んだテクスチャや Rig を見落とす。 [AssetRegistry.cpp:46](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L46) · [OutlineSmokeTest.cpp:42](../tests/OutlineSmokeTest.cpp#L42) · [ResourceManager.cpp:123](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L123) | まとまりごとに移動とパス修正を同じコミットにする。全キーから種類別の解決先と指紋、サイドカー、相対テクスチャ、実際のモデルと再生を比較する。選択肢が短くなるのは既定の分類が反映されたキーに限る。 |
| H-最後 | 同意 | 旧フォルダへの解決が0件になり、アセット参照とテストを通した後なら削除できる。 [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) | |
| I-1 | 修正が必要 | 独立したパスと既存 CPU 姿勢評価は使える。D3D11 の描画出力・ビューポート・パイプライン状態と SRV の復元方法は現行のパスに合わせて決める必要がある。 [SkeletalMesh.h:98](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L98) · [RenderPipeline.cpp:185](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L185) | プレビューの RT を Scene・Game の影や UI 描画から分離し、SRV の結合を解いてから RTV にする。未確保・サイズ0・閉じる・リサイズ・Release・Debug の複数ビューを試す。 |
| I-2 | 修正が必要 | 現行 `Save` は対象ファイルへ直接書き、ストリームの書込完了を検査せず dirty を消す。失敗時に元のファイルを維持できない。 [AnimationEvent.cpp:107](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L107) | 同一ディレクトリの作業ファイルに書いて完了を検査し、成功時に置換して公開する。失敗時はディスク・ゲーム用公開データ・編集中の状態を保つ。既存のカーブと点イベントを同時に往復する。 |
| I-3 | 修正が必要 | `HumanoidRig*` を置き換えるだけでは使用中の Animator が旧版を読むかポインタが失効する。 [仕様書:912](AnimationImplementationSpec.md#L912) · [仕様書:1757](AnimationImplementationSpec.md#L1757) | D-2 で定めた共有・公開単位を使い、保存成功時に参照する全モデルで対応表を更新する。読込ワーカーと共有する値は不変にする。 |
| I-4 | 修正が必要 | プレビューはコンポーネントを使わないが、同じ腕・首の適用コードを再利用するには E の時点で適用計算を UI やゲームオブジェクトから分ける必要がある。 [仕様書:1285](AnimationImplementationSpec.md#L1285) · [SkeletalMeshRenderer.cpp:380](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L380) | E で数値だけを受ける適用関数を System に置き、I-4 はパネルの試し入力を渡す。旧 UI を外す前に、同じボーンの結果と元に戻す操作を確認する。 |
| I-5 | 修正が必要 | 再生中のカーブを変えると同じ入力時刻で位相が飛び、未通過のイベントを越えたり、既通過の時間へ戻ったりする。 [仕様書:1760](AnimationImplementationSpec.md#L1760) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) | 即時適用する場合は旧クリップ位相を新カーブで逆評価し、交換をイベントなしのシークとして前後の鉈記録を切る。区間の保存はユーザー決定どおり途中から効いてよい。 |
| J-1 | 同意 | 文字列検索は候補集めに使え、H 後に依存を再確認する順で進められる。 [仕様書:1783](AnimationImplementationSpec.md#L1783) | |
| J-2 | 修正が必要 | Blender ファイルのディレクトリに出力するスクリプトがある。制作ファイルの移動だけで次回の書き出し先も変わる。 [export_lighter.py:4](../DirectXFrameworkVer2/assets/Model/Lighter_Flip_v02/export_lighter.py#L4) | FBX の出力先と入力テクスチャの基準を移動先で確かめ、必要なパス修正を同じコミットに入れる。元データを保管する規約も新しい置き場所に明示する。 |
| J-3 | 同意 | 採否を確認したものだけ消す作業として独立できる。削除一覧に未追跡・制作元・実行時派生パス・サイドカーを区別し、全シーンと Prefab の比較を通す。 [仕様書:1786](AnimationImplementationSpec.md#L1786) · [アセット規約](../DirectXFrameworkVer2/assets/Model/AGENTS.md#L6) | |


## 0章　前提

**判定** 修正が必要。

**理由** 1フレーム遅れとデータの直接移行は妥当。`Game::Update` の時刻には上限があり、倍率も別に掛かるので、約17ミリ秒は60fpsでの表示間隔の例。A の姿勢は描画できないフレームでは生成されない。 [Game.cpp:104](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L104) · [SkeletalMeshRenderer.cpp:622](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L622)

**修正** 鉈は「前回完成した姿勢と、その姿勢のワールド変換」を使う。完成しない場合は古い記録で振りを進めず、B-3 の条件に従う。頭と火花の現在変換を使う問い合わせもここで説明する。数えたシーン・Prefab と旧制作スナップショットの扱いを6章へつなぐ。

## 1章　全体像

**判定** 修正が必要。

**理由** ゲーム側の依頼先は `Animator`・`LimbIK`・`LookAtIK` で足り、責務の方向も妥当。シーケンス図では `StateAttack` に更新順が付いているが、実際に40で更新されるのは `EnemyAIController`。C の直後には `IPoseModifier` はまだ存在しない。受信側を「Inspector で付けた順」とする表現も更新順が異なると合わない。 [仕様書:144](AnimationImplementationSpec.md#L144) · [EnemyAIController.h:26](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h#L26) · [GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146)

**修正** 図の見出しを「E-2 後の完成形」にするか、C-4 と E-2 の2つの時点を明記する。40の主体、現在トラックとフェード元、時間倍率と「描画フレーム／サブステップ」の違い、複数パスの順を図に補う。「再生元を見るのはここだけ」は命中判定と状態遷移の情報取得を指すと範囲を示し、`EnemyAnimator::CanPlayAttack` の再生可否確認、頭・火花の姿勢取得を図へ加える。

## 4章　ファイルの置き場所

**判定** 修正が必要。

**理由** `Component → System` は維持できる。ただし図は `System/Animation → System/Mesh/Model` だけを描いており、実際は `AnimationEventTable` が値で `TimeCurve` を持つため、旧モデル側から `System/Animation` へのヘッダー依存も生じる。`StateAttack` の現行フォルダは `Source/AI`。`EnemyAnimator.h` が持つ Renderer の入れ子設定をそのまま Animator の入れ子へ移すと、605bf6af の方針と同じ問題が残る。 [仕様書:811](AnimationImplementationSpec.md#L811) · [仕様書:1837](AnimationImplementationSpec.md#L1837) · [EnemyAnimator.h:54](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L54) · [StateAttack.cpp:1](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L1)

**修正** `TimeCurve` を独立の小さな値型とし、上位の System の型を逆に include しない。`HumanoidRig` の推測実装で `SkeletalMesh` を include し、公開ヘッダーで前方宣言する。型の実体が必要な `optional` やコンテナ用には小さな定義ヘッダーを使う。`PoseModifierContext` の型と CPU の腕・顔の適用関数をプレビューからも使える位置に置き、`WeaponHitbox` の計算ヘルパーと `AnimationAssetEditSession`・`PreviewRenderTarget` の配置を図へ足す。エディターのパネルにゲーム側の部品を include しない。 [仕様書:1847](AnimationImplementationSpec.md#L1847) · [仕様書:1255](AnimationImplementationSpec.md#L1255)

## 5章　共通の決まり・規約とテスト

**判定** 修正が必要。

**理由** `AGENTS.md` の Pascal、メンバの `m`、構造体のフィールドの camel、固定番号の `enum class`、終端値なし、`LimbRole` の `RegisterEnumProperty` は下書きで概ね守られている。関数の契約と複雑な処理の日本語コメントは書き足す箇所がある。`59本中12本` はランナー集合と失敗内容を固定しないと比較できない。現行ツリーには `Run*.ps1` が58本あり、独立した `.vcxproj` もある。スクリプトは更新時刻が最新の Debug リンクログを拾う。 [AGENTS.md:19](../AGENTS.md#L19) · [AGENTS.md:252](../AGENTS.md#L252) · [TestCommon.ps1:38](../tests/TestCommon.ps1#L38) · [PlayerCrouchClearanceTest.vcxproj](../tests/PlayerCrouchClearanceTest.vcxproj)

**修正**

- **規約** `TickToSeconds`、`TimeCurve::Evaluate/InverseEvaluate`、`SetSkeleton`、`TryGetNodeWorldMatrix`、`LimbIK::Request/Find`、`LookAtIK::SetTarget`、`HandMotion::TryEvaluate/GetDuration` に日本語の `@brief`・必要な `@param`・返り値がある場合の `@return` をそろえる。`ModifyPose` の派生は役割の再掲を避け、相対変換・要求の失効・入力消費を記す。`SetLoop` を既存委譲のため一時的に残すなら、Animator の新しい bool 設定は `SetLooping` にできる。補間の端・数値誤差・遮蔽・行列の積順を実装のコメントに置く。`HumanBone` のラベルは `EnumUtility` の列挙から作り、既存 JSON キーは移動後も同じ文字列を使う。 [仕様書:489](AnimationImplementationSpec.md#L489) · [仕様書:792](AnimationImplementationSpec.md#L792) · [仕様書:896](AnimationImplementationSpec.md#L896) · [仕様書:1336](AnimationImplementationSpec.md#L1336) · [仕様書:1594](AnimationImplementationSpec.md#L1594)
- **比較の単位** `0` で実行コマンド、ビルド対象の SHA・構成、ログの場所、個別の失敗テスト名・失敗した項目・例外/終了コードを2回保存する。失敗数が同じでも項目の入れ替わりは失敗扱いにし、既知の失敗が直った場合は明示して基準を更新する。Debug のテストと Release のビルド・起動を区別し、Release のゲーム経路とエディター非生成を確認する。Factory の登録は `Application` の共通初期化と合わせる。 [TestCommon.ps1:38](../tests/TestCommon.ps1#L38) · [Application.cpp:31](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L31)
- **自動化** C の姿勢はモデル空間だけでなくワールド変換・IK 後の頭と両手・時刻・評価回数の許容差付き数値を比較する。A-1 の再バインド、A-5のダメージなし、JSON の正規化した往復、F のインスタンスごとの親子と両手、H のキー解決は自動で比較できる。一人称の欠け・見た目・操作の手触り・試聴は実機確認に残す。Draw を直接呼ぶ既存テストは、新 API の追加と削除の各コミットで更新する。 [EnemyPeekTests.cpp:271](../tests/EnemyPeekTests.cpp#L271) · [PrefabTests.cpp:147](../tests/PrefabTests.cpp#L147) · [仕様書:1855](AnimationImplementationSpec.md#L1855)

## 6章　直す JSON の一覧

**判定** 修正が必要。

**理由** 重点5のとおり、`DebugScene` の攻撃・顔向けと、2つのシーンに保存された持ち物の値が漏れている。`GripPointUUID` の Prefab 内参照は現行の再割り当てで成立する。 [DebugScene.json:412](../DirectXFrameworkVer2/Json/DebugScene.json#L412) · [AlphaScene.json:4927](../DirectXFrameworkVer2/Json/AlphaScene.json#L4927) · [NPCTestScene.json:4282](../DirectXFrameworkVer2/Json/NPCTestScene.json#L4282) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230)

**修正** 各行に `対象のファイル数・対象オブジェクト・移すキー・消すキー` を持たせる。F-1/F-2/G-2 は Prefab と二つのシーンを同時に反映する。B-3/E-1 は DebugScene を含める。C-2 は両基準の件数を分ける。再保存したシーンと Prefab で、モデル・アニメーションキー、階層と内部参照、既存インスタンスで上書きした位置が保たれることを比較する。

## 7章　許容すること

**判定** 修正が必要。

**理由** C5 の再生番号省略は、現在トラックを限定し、振りの入場で古い姿勢を除外し、同じ状態への要求で入場処理が再実行されない前提なら維持できる。D4 の配信中の変更禁止は現行のコールバックには合うが、IK の依頼は更新より後に別の部品が読むので寿命の条件が異なる。I-5 のカーブ保存は E3 の「途中から区間が効く」とは別で、時刻そのものを飛ばし得る。D3 を据え置くなら、Warden の覗き込み用クリップに緩急を入れた場合の時刻と AI の残り秒の差を放置できない。 [EnemyStateMachine.cpp:118](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L118) · [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59) · [EnemyAnimator.cpp:173](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L173) · [仕様書:1902](AnimationImplementationSpec.md#L1902)

**修正** 新しい汎用の再生番号は作らず、今の振りで評価された現在トラックとシークによる不連続を識別する。IK の基準はフレーム内でも安全に解決する。カーブ編集はシーク相当の扱いを定義し、初版は覗き込みクリップの緩急を入れないか、AI の残り秒と手の時間を同時に合わせる。B1・B2・B4・C2・C3・D1・F3・G4・G5・G7 を許容する判断は維持できる。

## 8章　第6版との違い・読みやすさ

**判定** 修正が必要。

**理由** ユーザーが決めた変更の経緯は追える。いっぽう「段階3」「段階4」「6b」と新番号が混在し、`C5`（許容する旧問題）と `C-5`（実装コミット）も近い。`I2`（読み込みスレッド）と `I-2`（プレビュー編集）、`F3` と `F-3` にも同じ混同が起こる。`G` の図では手の位置、下書きでは持ち物の位置がキーになっている。 [仕様書:310](AnimationImplementationSpec.md#L310) · [仕様書:1537](AnimationImplementationSpec.md#L1537) · [仕様書:1750](AnimationImplementationSpec.md#L1750) · [仕様書:1932](AnimationImplementationSpec.md#L1932)

**修正** 歴史を説明する箇所には「第6版の段階4」のように出典を付け、現行の操作は B-3・I-2 の番号へ統一する。「サブステップ」「クリップ秒」「tick」「カーブ前の秒」「位相」を1か所で定義し、振りの開始から描画・次の更新までを倍率1と2の例で示す。表の「遊びが変わる6つ」は B-4 を採用した場合と C の例外（描画無効時の判定、敵視点、Pause）を記述する。A-7 を単独で戻す説明は A の終了時の話とし、後続がその API・データに依存してからは戻す範囲を確認する。

## 9章　決まっていないこと

**判定** 修正が必要。

**理由** 0.15秒、演出中は隠す、実寸を見て `HeldScale` を整理する、部分クリップを後回しにする方針に同意。胸の始点は実際にダメージに使う A-7 の作業で、A-5 は形の表示。家具を光線のままにする理由は、今の破壊の時刻と対象の優先関係を保持できる点にある。B の緩急へ対応すると家具の固定時刻と終了の調整が必要になる。 [仕様書:1934](AnimationImplementationSpec.md#L1934) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [SkeletalMesh.cpp:539](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L539)

**修正** 胸の始点の確定を A-7 に載せ、D の `Chest` はモデルごとの既存定数で問題が出た場合に検討する。0.15秒の対象から旧 `ClipHandOffset` の重み調整を外す。家具の光線を残したまま、有効な期限を B-3 に書く。表末尾の番号だけの未採用案には第6版の該当節をリンクする。I-1 の独立した確認画面を先に評価し、後続の編集は予定した順に移せる。

## 10章　コード量

**判定** 修正が必要。

**理由** 合計値の加算は合っている。A の純増は判定計算とデバッグ表示、B は値型と再生の変更、D は既存骨の検証、H は一覧と解決先で、提示幅を初期値にできる。C の純増だけでは既存コードの移動量と境界を直す変更が隠れる。G-2 の後段処理と I-2 以降の保存・公開の検証は、下限に収まる根拠が薄い。J はアプリ本体の純増0でも制作スクリプトに修正があり得る。 [仕様書:1946](AnimationImplementationSpec.md#L1946) · [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [仕様書:1765](AnimationImplementationSpec.md#L1765) · [export_lighter.py:4](../DirectXFrameworkVer2/assets/Model/Lighter_Flip_v02/export_lighter.py#L4)

**修正** C は既存コードの移動行と新規の境界処理を分けて記録し、E は旧処理の削除後に純増を出す。F/G の実寸と先行確認、H/J のデータ移動、I の描画パス・公開・検証は、行数と別の工数として数える。最初に C-2 の委譲、E-2 の姿勢比較、I-1 の描画先を実装した時点で各フェーズの上限を見直す。

## 仕様書に無い問題

### プレイヤーに向き直らず空振りを繰り返せる

**判定** 修正が必要。**優先度** 高。

**理由** `StateChase` はプレイヤーへの向きや視認を要求せず、円柱内なら攻撃へ移れる。`StateAttack::EnterState` で振り始めに向き直すのは家具を狙う場合だけ。攻撃後すぐ同じ距離条件に入ると、ナビゲーションで向きを変える前にまた停止して、鉈がプレイヤーを通らないことがある。円柱の命中に隠れていたため、A-7 で表面化する。 [StateChase.cpp:61](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L61) · [StateAttack.cpp:21](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L21) · [EnemyMover.cpp:71](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp#L71)

**修正** 攻撃開始の円柱条件は保ち、プレイヤーへの攻撃も入場時の狙いで一度向く。振り中には回り込めるよう向きを固定する。追跡の経路とプレイヤーの方向が異なる初回と、空振り後に追跡へ戻った次の振りを試験する。開始時の旋回を入れない決定なら、追跡で少なくとも一度は向きを直す機会を持ってから再攻撃できる条件を書く。

### 瓶の予測と放物線の始点

**判定** 修正が必要。**優先度** 中。

**理由** 現在の着地点の予測は、持っている実物の位置・回転と `holdAnchor` の前方向から計算する。G-2 は動作キーの時刻の位置と向きで飛び始めるため、腕を付ける前に表示した着地点と投げた結果がずれる。 [BottleItem.cpp:107](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L107) · [BottleItem.cpp:255](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L255) · [BottleItem.cpp:424](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L424)

**修正** 予測にも使用キーの原点・回転・前方向を渡し、同じカメラなら予測と命中点が一致することを試す。使用時刻までカメラを動かせる場合は、見えている予測をその時のカメラで更新する。

### プレビューを広げる前に IK の基準と持ち主を確認する

**判定** 修正が必要。**優先度** 中。

**理由** `LateUpdate` を破棄より前に置いても、依頼の消費を担当する Animator が無効・モデルなし・重複役割のときは `ModifyPose` が来ないことがある。`mActiveRequester` は複数フレームの記録なので、依頼の寿命だけを限定しても Inspector が解放済み部品を参照し得る。倍率2では同じ依頼元が同フレームに2回書けるため、単純な同優先度の検出では毎回競合扱いになる。 [仕様書:1328](AnimationImplementationSpec.md#L1328) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21)

**修正** `LimbIK` は依頼のフレーム番号と、再解決可能な基準またはコピーした値を持つ。切替の表示にはコピーした名前と持ち主を比較できる識別値を使う。同じ頼み手のそのフレームでの再提出は上書きし、異なる頼み手が同じ優先度に来たときだけ警告する。切替の出発点は最後に描いた手首とし、混ぜている途中にさらに頼みが替わる場合や、無効→再有効化で古い要求が復活しないことも確認する。
