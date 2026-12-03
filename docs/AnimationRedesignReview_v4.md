# アニメーション周りの設計見直し案（第4版）のレビュー

対象は [AnimationRedesignProposal.md](AnimationRedesignProposal.md) の第4版。基準と確認時点の `HEAD` は同じ `f37ff4ca4684afc58491662c38a91e1942e7e02e`。ソース・シーン・Prefab・既存テストの内容を照合した。VS2022 x64 の一時プログラムを2本実行し、エンジンと同じ Assimp 5.2.5 と読み込みフラグで、Captive の待機先頭の骨、攻撃クリップの刻み、Warden の鉈の親子関係を確認した。本体のビルド、既存テスト、実機の当たり判定・表示確認は未実施。 [SkeletalMesh.cpp:23](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L23)

## 重点の4つ

### 1. 再生番号と1回だけの攻撃

**判定** 修正が必要。**優先度** 高。現行ブレンダーに追加できる。再生の開始・中断・区間の読み取りを決めてから先行①へ進める。

**成り立つ所** `Play` と `CrossFade` は末尾に新しいトラックを作るため、同じクリップでも再生ごとに番号を発行できる。先行版は現在の `SkeletalMeshRenderer` を窓口にして、トラックとステップの結果は `AnimationBlender` が持てる。先行の形は、非ループの `PlayOneShot` が `std::optional<PlaybackID>` を返し、`TryGetPlaybackStep` がその番号の現在ステップと通過秒の交差・終了状態を返す構成で足りる。骨評価は同じステップの入力を受け取る別の CPU の入口にする。既存の `StateAttack` の AI は更新順40で動き、Renderer の時刻更新0の後、`EnemyAnimator` の50の前に入場する。攻撃の再生指示を1か所にまとめられる順番になっている。 [AnimationBlender.cpp:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L10) · [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [EnemyAIController.h:26](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h#L26) · [EnemyAIController.cpp:158](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp#L158) · [EnemyAnimator.h:89](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L89) · [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245)

**成り立たない所** C5 のサンプルにある `mContext->animator` は現行に存在せず、攻撃のキー・速度・フェードは `EnemyAnimator` の保存値。加えて、同部品は毎フレーム同名なら速度を書き、切替時はループと再生状態も更新する。単に攻撃分岐を飛ばすと、追跡に戻ったときに `mCurrentAnimationKey` に残った走りキーを根拠に復帰を省いてしまえる。`StateAttack` が入場時に再生を始めても、そのステップの時刻更新は済んでいる。攻撃の番号に対して走りの通過範囲を返すと、開始前の途中から命中する。さらに、トラックは旧クリップのフェード残存・途中の間引きで生存したり消えたりするので、vector の位置やトラックの存在だけで判定の権限は追えない。 [EnemyAIContext.h:18](../DirectXFrameworkVer2/Source/AI/EnemyAIContext.h#L18) · [EnemyAnimator.cpp:25](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L25) · [EnemyAnimator.cpp:104](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L104) · [EnemyAnimator.cpp:130](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L130) · [AnimationBlender.cpp:53](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L53) · [AnimationBlender.cpp:138](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L138) · [AnimationRedesignProposal.md:510](AnimationRedesignProposal.md#L510)

**修正**

- `StateAttack::EnterState` は現在どおり停止・対象の向き決めを行い、ゲーム側の攻撃再生の窓口へ1回依頼する。窓口は `EnemyAnimator` の既存設定（`AttackAnimation`、速度、フェード）を使い、非ループと再生中の速度を入場時に設定して先行では Renderer、段階4から Animator へ渡す。毎回の更新でも旧 `mLoop` などで上書きしない。攻撃モード中は `EnemyAnimator` の通常の再生・速度・ループ書き換えを止め、首・腕の目標更新は続ける。通常再生に復帰するときは実テークの種類とキーを見て切り替える。再生提供元のない旧テストや旧モードは旧経路で動かし、新モードでキーが失敗した場合の挙動は明示する。 [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13) · [EnemyAnimator.cpp:20](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L20) · [EnemyAnimator.cpp:78](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L78) · [EnemyAnimator.cpp:134](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L134) · [BreakableTableBehaviourTests.cpp:64](../tests/BreakableTableBehaviourTests.cpp#L64)
- 番号は単一の再生提供元に対する `PlaybackID` とし、再生成した提供元への取り違えを防ぐ。空は `std::optional` で表す。**攻撃に使える再生**と**見た目に残るトラック**を区別し、新しい再生へ切り替えた時点で旧番号の攻撃を取消。自然終了は最終ステップの区間を残してから完了とし、停止・シーク・明示的な攻撃取消・実際のモデル交換は区間ごと失効させる。フェードの重みやトラックの削除で完了を推測しない。ファイルの新版を公開するだけなら、実行中の再生は保持した版を使う。 [AnimationBlender.cpp:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L10) · [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [AGENTS.md:252](../AGENTS.md#L252)
- 無効化については現行の `SetEnabled` と `SetActive` がフラグ代入だけで、親の無効化も `IsActive` に継承される。無効時は更新ごと飛ぶので、false→true が更新間に起きれば後から検出できない。先行版では攻撃を無効にする既存の操作の入口から明示的に取消し、削除・再作成は提供元の再解決で弾く。任意の親やコンポーネントの切替でも保証するなら、安全な境界で無効化を通知するか世代を進める仕組みが別途必要。編集状態の Pause は命中・時間を凍結し、明示 Stop やシークで取消。Pause 中に Inspector が再生を変えた場合も、変更した旧番号は復活させない。 [Component.h:130](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L130) · [GameObject.h:231](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L231) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.cpp:111](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L111) · [GameObject.cpp:233](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L233) · [Scene.cpp:200](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L200) · [SkeletalMeshRenderer.cpp:797](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L797)
- 通過範囲は `AnimationBlender::Update` **1回**の結果に限定し、時間倍率で同じ描画フレームに複数回進んでもそのステップ内で使う。問い合わせるだけでは消費せず、`StateAttack::UpdateState` から同じステップの判定を1回だけ処理する。新規再生の開始直後は空、速度0や停止では空、最終ステップは「区間の処理 → 完了 → 遷移」。中断済みの番号には当たり判定を返さない。AI が同じステートへの遷移を要求しても現行は `EnterState` を再実行しないため、将来 Attack→Attack を作る時は明示的な連撃開始を入れる。 [GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [EnemyStateMachine.cpp:108](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L108) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37)

### 2. 完成した姿勢と描画を待たない骨評価

**判定** 修正が必要。**優先度** 高。CPU 評価を切り出せる。クリップ単体の時刻、実際に混ざった姿勢、完成した姿勢を区別する。

**成り立つ所** 現行の `UpdateSkin` はローカル姿勢の評価 → 親子を掛けてモデルのノード行列を作る → IK → スキン用行列と頂点を作る → GPU 更新の順。前2つを出力先バッファを受ける CPU 処理として呼べる。判定用の一時バッファで評価すれば、描画用の dirty フラグ、既存の骨の公開値、IK の一回限りの指定を消費しない。行列は現行どおり `nodePose * globalInverse * renderWorld`。 `renderWorld` は正面補正・外部の配置補正・GameObject のワールド行列をこの順で合成する。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) · [SkeletalMesh.cpp:561](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L561)

**成り立たない所** `EvaluateLocalPose` は現在のトラック群の**各時刻と重み**を読む。攻撃の秒だけでは他のトラックの時刻・重み・ワールド変換を決められない。最大4トラックで、AlphaScene の攻撃フェードは0.1秒。さらに `SampleLocalPose` は尺ちょうどで先頭に折り返すため、最終ステップの端をそのまま評価すると鉈が先頭の位置に飛ぶ。Warden は攻撃中でも顔向け IK を掛ける。腕の IK は通常 Peek 用だが、Inspector の腕プレビューもある。Assimp で AlphaScene の `Warden_Mesh_v30` を確認すると、鉈は手→前腕→上腕→鎖骨→胸の右腕の枝で、首・頭や Peek の左腕の部分木には属さない。このモデルの現行設定では、鉈のサンプルから両方の IK を外せる。IK の対象やモデルを変える場合は、この前提を検証する。 [AnimationBlender.h:21](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L21) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [AlphaScene.json:658](../DirectXFrameworkVer2/Json/AlphaScene.json#L658) · [AlphaScene.json:813](../DirectXFrameworkVer2/Json/AlphaScene.json#L813) · [SkeletalMesh.cpp:539](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L539) · [EnemyAnimator.cpp:159](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L159) · [EnemyAnimator.cpp:231](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L231) · [SkeletalMeshRenderer.cpp:348](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L348) · [SkeletalMeshRenderer.cpp:461](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461)

**修正**

- 先行版は同じ CPU 評価関数を描画とサンプルで共有する。最も小さい案は、判定範囲が攻撃へのフェードと重ならないことを再生時の設定とテストで保証し、その範囲だけ攻撃トラックを評価すること。等速で速度を開始時に固定するなら、有効区間開始のクリップ秒を実効再生倍率で割った値が、フェードの秒数以上かを検証できる。フェードをまたぐ区間も有効にするなら、ステップ前後のトラック時刻・重みの入力とモデル世代を確保し、各サンプルに同じ補間規則を適用する。「開始でフェードなし」にするなら見た目の仕様変更として扱う。ワールド変換は対象ステップの値を使い、移動中を再現する場合は前後の変換からサンプルする。非ループの終端は再生の完了と描画用末尾の評価を分け、CPU の評価で先頭に折り返さない。 [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [AnimationBlender.cpp:207](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L207) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [SkeletalMesh.cpp:539](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L539) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695)
- 鉈の軌跡は区間でクリップした範囲内を調べる。両端の刃先が同じでも途中で大きく動けるので、刃先の端点距離だけで分割するとすり抜ける。攻撃区間で最低1つの有効なサンプルを取り、時間刻みまたは中点を使いつつ、刃元・刃先の移動と回転、半径に応じて細分する。上限に達した際の扱いを決め、見た目との一致を無条件には保証しない。停止位置、ゼロ秒、薄い相手、区間全体を飛び越えたステップを検証する。 [Physics.cpp:69](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L69) · [Physics.cpp:474](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L474) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [SkeletalMesh.cpp:539](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L539)
- 段階4ではシーンまたはアプリの更新末尾を明示的な呼び出し元にする。入力はモデル・骨格の共有参照、モデル補正と現在のワールド変換、役割表、目標。モデル・補正を管理する接続箇所から**変更ごと**に値を渡せば `Animator` が Renderer を読む必要はなくなる。姿勢は描画開始までに1回だけ完成させ、影と描画はその世代を読む。頭の旧問い合わせを保つなら「前回のモデル空間姿勢＋現在の描画変換」とし、前回のワールド姿勢を返す仕様と混同しない。 [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [Game.cpp:132](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L132) · [Game.cpp:155](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L155) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) · [SkeletalMeshRenderer.h:200](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L200)

### 3. 区間の問い合わせと編集

**判定** 修正が必要。**優先度** 高。非ループ攻撃の範囲問い合わせは実装できる。返すものを「有効だったか」の真偽から、実際に通過した秒の範囲にする。

**成り立つ所** 現行の `AdvanceTrack` は前回と今回の時刻を持ち、非ループ末尾では描画位置と点イベントの探索終端も分けている。旧の点イベントを保ちつつ、区間では開始・終了のコールバックなしで判定できる。`AnimationEventEditor` はすでに `ticksPerSecond` で整数の目盛りを作るため、数字欄と帯を追加できる。実測した攻撃 FBX は150 tick、60 tick/s なのでこのファイルに限れば64/60秒は64 tick。現在の `HitTiming` は AI の秒であり、クリップ上の命中キーとは別。 [AnimationBlender.cpp:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L246) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [AnimationEvent.cpp:49](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L49) · [AnimationEventEditor.cpp:30](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L30) · [EnemyAttack.h:21](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h#L21) · [StateAttack.cpp:42](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L42)

**成り立たない所** 「そのフレームは有効」とだけ返すと、通過前後の区間外まで判定してしまう。終端到達と中断を同じ無効扱いにすると最後の区間が消える。D4 の「区間の通知も受け取り側へ」は E3 の問い合わせと矛盾する。また非ループは現行では FBX の属性ではなく再生側の指定。エディターでクリップだけを見ても、そのクリップが実行時にループするかは決まらない。 [AnimationRedesignProposal.md:601](AnimationRedesignProposal.md#L601) · [AnimationRedesignProposal.md:690](AnimationRedesignProposal.md#L690) · [AnimationBlender.cpp:102](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L102) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [EnemyAnimator.cpp:144](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L144)

**修正**

- 提供元は番号・更新番号とクリップ内の秒の交差を返す。例として、`[40,52)` を39→53まで進んだら返るのは40から52未満。52以降は調べない。39→40で開始丁度に着く場合に40の姿勢を一度含めるか、次の進行で最初に採るかを決める。実装を小さくするなら正の長さの交差だけを返し、次の進行で40のサンプルを含める。前後時刻が等しい、シーク、取消は空。丸ごと通過した場合も区間内のサンプルを取り、完了結果と同じステップ内で使えるようにする。 [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:262](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L262) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [AnimationRedesignProposal.md:675](AnimationRedesignProposal.md#L675)
- `Time` と `Duration` はクリップ内の秒。欠落・0は点、負値・非有限・不正型・尺外・先行版で複数の `Hitbox` は診断する。終端側の数字の丸めで尺を超えないようにし、`ticksPerSecond` の有限・正を前提にする。数字欄は整数 tick・帯は秒から描く。プレビューのシークはその位置で**帯とカプセルを表示**するだけで、ゲームの区間問い合わせからは空。非ループ制約は開始 API とランタイムで検証し、パネルではその条件を表示する。 [AnimationEvent.cpp:43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L43) · [AnimationEvent.cpp:91](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L91) · [AnimationEventEditor.cpp:108](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L108) · [AnimationEventEditor.cpp:312](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L312) · [SkeletalMesh.cpp:374](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L374)
- 初期版に残すのは既存の点イベント、区間の交差、表示用の現在時刻と所属判定、完了／取消の区別まで。足音は点のままで足り、足が接地する範囲が要るときは現在時刻で確認できる。使用動作は1回の目印の通過で発火させる。継続エフェクトは交差だけだと Pause 中に消えたり、更新されないと残ったりするので、表示側が「今区間内か」を読み、無効化や破棄で表示を解放する。用途が増えたら発生中の効果の寿命だけを別に設計する。 `AlwaysFire` は初期版の点イベントにだけ適用する。 [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285) · [GameObject.cpp:235](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L235) · [AnimationRedesignProposal.md:937](AnimationRedesignProposal.md#L937)

### 4. PlayerInventory が手の目標を一つに決める

**判定** 修正が必要。**優先度** 高。書き手を1か所にする方針は採用できる。現在の更新順のままワールド座標を渡すとカメラ・ノブとずれる。

**成り立つ所** `PlayerInventory` はすでに選択・使用・所持 UUID を持つため、左手ライターと右手の選択品、保持か使用中かの決定に置き場所がある。左右の最終的な指定はここ一つでよい。`HandMotion` をキーと時刻から相対姿勢を返す値の型にすると、武器やドアから `LimbIK` への直接の書き込みを増やさずに済む。現在のドアも `OnInteracting` の呼び出し内で角度を求め、`TryRotateTo` がドアのワールド回転を変える。通常の長押しの経路には「ドアが先、手が後」が成り立つ区間がある。 [PlayerInventory.cpp:32](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L32) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:383](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L383) · [PlayerDetector.cpp:137](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.cpp#L137) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [DoorBehaviour.cpp:382](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L382)

**成り立たない所** 更新順は GameObject **内**の規則。AlphaScene はプレイヤー本体とカメラが別オブジェクトで、カメラの yaw/pitch はカメラ側の更新で変わる。本体の Inventory（15）で先にワールド座標にすると、その後に動いたカメラに親子追従したアイテムと手がずれる。ドアは長押し時の即時回転以外に固有更新や接触で動く。`PlayerDetector` はその瞬間に検出した物にだけ終了を送るので、視線外れで前のドアに終了が届かない。また G3 は「計算だけ」と「今どこまで進んだかを Prefab の `HandMotion` に持つ」を両方書いている。 [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [PlayerInventory.h:43](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.h#L43) · [AlphaScene.json:211](../DirectXFrameworkVer2/Json/AlphaScene.json#L211) · [AlphaScene.json:248](../DirectXFrameworkVer2/Json/AlphaScene.json#L248) · [FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100) · [DoorBehaviour.cpp:78](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L78) · [PlayerDetector.cpp:106](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.cpp#L106) · [AnimationRedesignProposal.md:928](AnimationRedesignProposal.md#L928)

**修正**

- `PlayerInventory` は保持／使用、左右、対象 UUID、使用の可否と一度だけ実行する権限を持つ。 `HandMotion` の保存データは相対キーと発火時刻だけ。経過・発火済み・開始時のデータの版は実行状態に分け、最初は Inventory の小さな値または補助関数に閉じる。複数の操作で複雑になればゲーム側に実行状態を分けるが、LimbIK への書き手は増やさない。ドア、アイテムは参照と結果を渡す。 [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:155](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L155) · [ItemComponent.cpp:134](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L134) · [AnimationRedesignProposal.md:935](AnimationRedesignProposal.md#L935)
- Inventory が渡すのは「どちらの手が、どの基準の、どの相対姿勢へ行くか」。**ワールドへの変換は全 GameObject 更新後**に確定する。カメラ追従はアイテムに相対姿勢を置き、同じ版の握り点を読んで IK を掛ける。ノブはドアの操作受理・回転後の参照を使い、視線外れ・離す・対象消失で現在の操作 ID を解除する。既存の役割を保った小さい入口として、Inventory が基準参照とローカル目標を渡し、姿勢を確定する直前に解決できる。初回のカメラ基準ではこれで足りる。 [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [Transform.cpp:124](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp#L124) · [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [Game.cpp:155](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L155) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [DoorBehaviour.cpp:251](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L251)
- 瓶の使用は姿勢の表示とは別のゲーム処理。現行 `UseSelectedItem` は**その時点**のアイテムのワールド位置と基準の前方向を計算し、`BottleItem::Use` は `useOrigin` で親を外す。発火時刻の姿勢・方向を組み立ててから `Use` を呼び、成功したら同じ動きを再発火させない。使用の場所を表示側だけ後ろに回しても、この時刻差は直らない。持ち替え・同時の点火・キーの長押し、再開直後に二重発火しないことを確認する。 [PlayerInventory.cpp:135](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L135) · [ItemComponent.cpp:202](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L202) · [BottleItem.cpp:424](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L424) · [BottleItem.cpp:467](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L467)

## 前回の指摘の反映状況

「反映済み」は前回の指摘に対する反映状況。第4版で加わった仕様の判定は後の各節に記載した。

| 第3版レビューでの指摘 | 状況 | 第4版での結果 |
|---|---|---|
| A1 新旧ルート・重複・相対パス・両用 FBX | 反映済み | 優先順、旧キーの比較、依存単位の移動を明記。 [AnimationRedesignReview_v3.md:173](AnimationRedesignReview_v3.md#L173) · [AnimationRedesignProposal.md:190](AnimationRedesignProposal.md#L190) |
| A2 ロード失敗の区別 | 反映済み | 失敗の3種類を表示する方針を維持。 [AnimationRedesignReview_v3.md:181](AnimationRedesignReview_v3.md#L181) · [AnimationRedesignProposal.md:204](AnimationRedesignProposal.md#L204) |
| A3 基準と作業ツリー、調査候補と削除 | 反映済み | 415/418と268/269を分離し、削除を独立させた。 [AnimationRedesignReview_v3.md:187](AnimationRedesignReview_v3.md#L187) · [AnimationRedesignProposal.md:219](AnimationRedesignProposal.md#L219) |
| B1 Skeleton・パレット・CPU 評価 | 反映済み | 分離と旧 API による数値比較を維持。 [AnimationRedesignReview_v3.md:195](AnimationRedesignReview_v3.md#L195) · [AnimationRedesignProposal.md:253](AnimationRedesignProposal.md#L253) |
| B2 未一致のローカル姿勢・全トラック | 一部 | 親への追従、全トラックの再結合、部分クリップの制約を反映。角度だけという説明と、合成・IK の条件が残る。 [AnimationRedesignReview_v3.md:201](AnimationRedesignReview_v3.md#L201) · [AnimationRedesignProposal.md:277](AnimationRedesignProposal.md#L277) |
| B3 役割表とリターゲットの差 | 反映済み | 固定値・検証と追従骨を維持し、目的の差を追記。 [AnimationRedesignReview_v3.md:209](AnimationRedesignReview_v3.md#L209) · [AnimationRedesignProposal.md:340](AnimationRedesignProposal.md#L340) |
| B4 BoneReference と刃の点 | 反映済み | モデル・名前変更時の再解決、刃頂点のキャッシュ、既存警告を記載。 [AnimationRedesignReview_v3.md:215](AnimationRedesignReview_v3.md#L215) · [AnimationRedesignProposal.md:375](AnimationRedesignProposal.md#L375) |
| C1 姿勢所有者と循環回避 | 一部 | Animator が作る方針と Renderer の読み取りを反映。実際の呼び出し元と交換後の入力の渡し方が不足。 [AnimationRedesignReview_v3.md:223](AnimationRedesignReview_v3.md#L223) · [AnimationRedesignProposal.md:419](AnimationRedesignProposal.md#L419) |
| C2 枠・旧キー・先読み | 一部 | 本文で維持。段階2の仕事に枠・先読みの移行そのものが入っていない。 [AnimationRedesignReview_v3.md:231](AnimationRedesignReview_v3.md#L231) · [AnimationRedesignProposal.md:438](AnimationRedesignProposal.md#L438) · [AnimationRedesignProposal.md:1311](AnimationRedesignProposal.md#L1311) |
| C3 シーク・トラック速度・フェード | 反映済み | 各時計を分け、シークが当フレームの描画に反映される点を記載。 [AnimationRedesignReview_v3.md:237](AnimationRedesignReview_v3.md#L237) · [AnimationRedesignProposal.md:453](AnimationRedesignProposal.md#L453) |
| C4 緩急の時計と境界 | 一部 | 未変換時刻、停滞、終端を反映。シークから自動再生へ戻る時の逆変換が不足。 [AnimationRedesignReview_v3.md:245](AnimationRedesignReview_v3.md#L245) · [AnimationRedesignProposal.md:471](AnimationRedesignProposal.md#L471) |
| D1 旧名・新番号・不明値 | 一部 | 旧文字列は残す。未知の数値や未知の SE 引数への扱いは記述が足りない。 [AnimationRedesignReview_v3.md:253](AnimationRedesignReview_v3.md#L253) · [AnimationRedesignProposal.md:530](AnimationRedesignProposal.md#L530) |
| D2 音の順・旧データ・試聴 | 一部 | 音を先に扱い試聴を分離。明示した無効部品と旧フォールバックの優先順を補う。 [AnimationRedesignReview_v3.md:259](AnimationRedesignReview_v3.md#L259) · [AnimationRedesignProposal.md:543](AnimationRedesignProposal.md#L543) |
| D3 Peek の4点・旧値と実再生 | 一部 | 時計の違い、4点の検証と優先を記載。v41 の直接テスト、ブレンド中と到達限界、変更の分割が残る。 [AnimationRedesignReview_v3.md:267](AnimationRedesignReview_v3.md#L267) · [AnimationRedesignProposal.md:562](AnimationRedesignProposal.md#L562) |
| D4 点イベントの受信寿命 | 誤って反映 | 先行段階へ前倒ししたが、区間通知をインターフェースに足す記述は新 E3 と矛盾。通知後すぐの削除も危険。 [AnimationRedesignReview_v3.md:275](AnimationRedesignReview_v3.md#L275) · [AnimationRedesignProposal.md:596](AnimationRedesignProposal.md#L596) |
| E1 新しい骨評価・対象の限定 | 一部 | 役割、対象、描画非依存を採用。フェード済みポーズと攻撃クリップ単体の差、遮蔽のレイヤーが不足。 [AnimationRedesignReview_v3.md:283](AnimationRedesignReview_v3.md#L283) · [AnimationRedesignProposal.md:627](AnimationRedesignProposal.md#L627) |
| E2 ID の完了と中断 | 一部 | 再生番号、命中優先、欠落中断を採用。速度0、先行→段階5の線、家具を同じ区間に移す時期が不足。 [AnimationRedesignReview_v3.md:296](AnimationRedesignReview_v3.md#L296) · [AnimationRedesignProposal.md:651](AnimationRedesignProposal.md#L651) |
| E3 交差と取消、初期編集 | 一部 | 問い合わせと数字欄に絞った。交差の返却値、ステップの版、再生モードと有効化の保証が未決。 [AnimationRedesignReview_v3.md:304](AnimationRedesignReview_v3.md#L304) · [AnimationRedesignProposal.md:690](AnimationRedesignProposal.md#L690) |
| F1 左右・所有者・適用順 | 一部 | `LimbRole`、コンテキスト、左右検証を反映。重複の実行時処置と腕→顔の理由を補正する。 [AnimationRedesignReview_v3.md:322](AnimationRedesignReview_v3.md#L322) · [AnimationRedesignProposal.md:789](AnimationRedesignProposal.md#L789) |
| F2 顔向け・視野の互換 | 反映済み | 前回姿勢の読み手とフォールバックのテストを追記。ワールド変換の契約は F4 で補う。 [AnimationRedesignReview_v3.md:330](AnimationRedesignReview_v3.md#L330) · [AnimationRedesignProposal.md:809](AnimationRedesignProposal.md#L809) |
| F3 ポールの空間・退化 | 反映済み | キャラ基準と退化時のフォールバックを明記。 [AnimationRedesignReview_v3.md:338](AnimationRedesignReview_v3.md#L338) · [AnimationRedesignProposal.md:824](AnimationRedesignProposal.md#L824) |
| F4 dirty・ゲーム用と描画用 | 一部 | 3つの用途と更新分割を書いた。完成の呼び出し元と履歴の時点を補う。 [AnimationRedesignReview_v3.md:346](AnimationRedesignReview_v3.md#L346) · [AnimationRedesignProposal.md:840](AnimationRedesignProposal.md#L840) |
| G1 カメラ基準、測定条件、復元 | 一部 | 保持比と座標の流れを明記。右肩からの距離の姿勢・換算条件が足りず、位置が全品共通という記述も異なる。 [AnimationRedesignReview_v3.md:354](AnimationRedesignReview_v3.md#L354) · [AnimationRedesignProposal.md:864](AnimationRedesignProposal.md#L864) |
| G2 所持 UUID と入力 | 一部 | 旧スロット、満杯、2個目、消失を追加。2個目を右手で使えるかと復元の順序を決める必要がある。 [AnimationRedesignReview_v3.md:362](AnimationRedesignReview_v3.md#L362) · [AnimationRedesignProposal.md:901](AnimationRedesignProposal.md#L901) |
| G3 HandMotion・使用の一回性・ノブ | 一部 | 書き手は一つにした。編集用データと進行状態が混在し、「今、持ち物も動かない」は残った。 [AnimationRedesignReview_v3.md:370](AnimationRedesignReview_v3.md#L370) · [AnimationRedesignProposal.md:909](AnimationRedesignProposal.md#L909) |
| G4 手首の軸と位置 | 未反映 | 握り向き調整の方針は維持。前腕へ配る軸・追従骨・手首位置の検証は記載されていない。 [AnimationRedesignReview_v3.md:378](AnimationRedesignReview_v3.md#L378) · [AnimationRedesignProposal.md:955](AnimationRedesignProposal.md#L955) |
| G5 指の握りの延期 | 反映済み | 選択肢だけを残して延期。 [AnimationRedesignReview_v3.md:384](AnimationRedesignReview_v3.md#L384) · [AnimationRedesignProposal.md:967](AnimationRedesignProposal.md#L967) |
| G6 画像と一人称実機の違い | 一部 | 静止 PNG は残った。視野・アスペクト・体の補正と実機確認条件が不足。 [AnimationRedesignReview_v3.md:390](AnimationRedesignReview_v3.md#L390) · [AnimationRedesignProposal.md:978](AnimationRedesignProposal.md#L978) |
| H1 専用描画先・最小版・版の公開 | 反映済み | 8a/8b、旧 Inspector を残す条件、次の再生からの適用を追加。旧 Inspector の書込み経路にも同じ公開手順が必要。 [AnimationRedesignReview_v3.md:396](AnimationRedesignReview_v3.md#L396) · [AnimationRedesignProposal.md:1014](AnimationRedesignProposal.md#L1014) |
| I1 旧形式の接続・実データ往復 | 一部 | 接続時期とテストは明記。Enable の組合せと旧・新の保存の優先、Prefab の説明を補う。 [AnimationRedesignReview_v3.md:404](AnimationRedesignReview_v3.md#L404) · [AnimationRedesignProposal.md:1041](AnimationRedesignProposal.md#L1041) |
| I2 不変データ・世代・スレッド | 一部 | 新版と旧版の寿命、メインでの参照解決を記載。公開の実装と既存の即時コンテキスト経路の整理が必要。 [AnimationRedesignReview_v3.md:412](AnimationRedesignReview_v3.md#L412) · [AnimationRedesignProposal.md:1057](AnimationRedesignProposal.md#L1057) |
| I3 Release とエディター初期化 | 反映済み | Debugger がコンパイルされる点と起動経路を訂正。 [AnimationRedesignReview_v3.md:420](AnimationRedesignReview_v3.md#L420) · [AnimationRedesignProposal.md:1064](AnimationRedesignProposal.md#L1064) |
| 3章の依存・ヘッダー・処理順 | 一部 | 評価者、Preview の依存、前方宣言は改善。削除後の生ポインタ、ステップ完了の順と接続の循環が残る。 [AnimationRedesignReview_v3.md:47](AnimationRedesignReview_v3.md#L47) · [AnimationRedesignReview_v3.md:428](AnimationRedesignReview_v3.md#L428) · [AnimationRedesignProposal.md:1201](AnimationRedesignProposal.md#L1201) |
| 4章の基準・独立した変更 | 反映済み | 基準を最初へ移し先行を4つに分けた。個別のゲート・終了の扱いは今回補う。 [AnimationRedesignReview_v3.md:440](AnimationRedesignReview_v3.md#L440) · [AnimationRedesignProposal.md:1308](AnimationRedesignProposal.md#L1308) |
| 4.1 必須依存と推奨順 | 一部 | 2→4と8→10の不要な依存を外した。7の終了と8bの HandMotion の依存が不足。 [AnimationRedesignReview_v3.md:460](AnimationRedesignReview_v3.md#L460) · [AnimationRedesignProposal.md:1324](AnimationRedesignProposal.md#L1324) |
| 4.2 純増と最小範囲 | 一部 | 表と合計を採用。8bまで含めた範囲の定義と、増えた契約の見直しが必要。 [AnimationRedesignReview_v3.md:492](AnimationRedesignReview_v3.md#L492) · [AnimationRedesignProposal.md:1362](AnimationRedesignProposal.md#L1362) |
| 5章 カーブ・名前・HandMotion・上半身・ドア | 反映済み | 推奨案は表に反映。ドアは使う動きの保存構成と分離し、5章の各判定で補う。 [AnimationRedesignReview_v3.md:519](AnimationRedesignReview_v3.md#L519) · [AnimationRedesignProposal.md:1402](AnimationRedesignProposal.md#L1402) |
| 読みやすさ・規約 | 一部 | 章番号と B2 の説明を修正。C5 の例や E3 の用語と、表との食い違いが残る。 [AnimationRedesignReview_v3.md:555](AnimationRedesignReview_v3.md#L555) · [AnimationRedesignProposal.md:510](AnimationRedesignProposal.md#L510) |
| 同一キーでの再攻撃 | 一部 | C5 を新設。既存ステートの同一遷移は入場を再実行しない。 [AnimationRedesignReview_v3.md:571](AnimationRedesignReview_v3.md#L571) · [AnimationRedesignProposal.md:496](AnimationRedesignProposal.md#L496) |
| 物理の一件返却と破壊の優先 | 一部 | 対象を限定し旧レイを残す。既存の「指定相手だけ」「壁だけ」を実装できるフィルターが未定。 [AnimationRedesignReview_v3.md:579](AnimationRedesignReview_v3.md#L579) · [AnimationRedesignProposal.md:632](AnimationRedesignProposal.md#L632) |
| 直接パスを使うテストと制作データ | 反映済み | A1 へ追記。 [AnimationRedesignReview_v3.md:587](AnimationRedesignReview_v3.md#L587) · [AnimationRedesignProposal.md:198](AnimationRedesignProposal.md#L198) |
| ライターのモデル差し替え | 反映済み | G7 を追加。開閉時の握り補正と見た目の検証を明記。 [AnimationRedesignReview_v3.md:595](AnimationRedesignReview_v3.md#L595) · [AnimationRedesignProposal.md:989](AnimationRedesignProposal.md#L989) |

## 1章の事実確認

| 対象 | 確認結果 |
|---|---|
| 1.2 更新と骨問い合わせ | 時刻更新0、PlayerAnimator 5、EnemyAIController 40、EnemyAnimator 50は現行の既定。影または通常描画の最初の dirty 消費で姿勢を作る。問い合わせは「最後に作ったモデル空間姿勢×現在の描画変換」。前回に描画しなければさらに古く、モデル差し替え直後も未取得になり得る。 [SkeletalMeshRenderer.h:62](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L62) · [PlayerAnimator.h:21](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L21) · [EnemyAIController.h:26](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h#L26) · [EnemyAnimator.h:89](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L89) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) |
| 1.3 攻撃値と破壊 | 水平距離の既定3.0、AlphaScene 約11.4、高さ差15、既定の攻撃時刻64/60秒と終了2.5秒は一致。プレイヤーへの `TryHit` は距離・高さに加え生存を確認する。追跡中に視認している間は壊せる物を探し、それが見つかるだけでも Attack に入る。破壊は狙いを保存し、攻撃時にレイの最初の物体が同じ対象か再確認する。 [EnemyAttack.h:19](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h#L19) · [AlphaScene.json:777](../DirectXFrameworkVer2/Json/AlphaScene.json#L777) · [StateChase.cpp:61](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L61) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [EnemyAttack.cpp:84](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L84) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [EnemyAttack.cpp:131](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L131) |
| 1.4 手持ちの値 | クラス既定 `HeldScale=0.25`。Prefab の保持／ワールド比はライター10/50、バール2/10、瓶0.0025/0.05で一致。位置はライター (0.60,−0.45,2)、バール (0.95,−0.65,2)、瓶 (1.15,−0.45,2)。AlphaScene はカメラを基準に使うが、別の `HoldAnchorUUID` も許す。 [ItemComponent.h:31](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L31) · [LighterPrefab.prefab.json:64](../DirectXFrameworkVer2/Json/Prefabs/LighterPrefab.prefab.json#L64) · [CrowbarPrefab.prefab.json:63](../DirectXFrameworkVer2/Json/Prefabs/CrowbarPrefab.prefab.json#L63) · [BottlePrefab.prefab.json:66](../DirectXFrameworkVer2/Json/Prefabs/BottlePrefab.prefab.json#L66) · [AlphaScene.json:159](../DirectXFrameworkVer2/Json/AlphaScene.json#L159) · [PlayerInventory.cpp:192](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L192) |
| B2 未一致の骨 | 未一致ではそのトラックのローカル位置・回転・スケールをバインド値にし、バインド行列を使う。親が動けばモデル空間でも動く。全ノード未一致なら単体で評価した姿勢はバインド。フェードや IK があれば完成姿勢は別。 [SkeletalMesh.cpp:501](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501) · [SkeletalMesh.cpp:577](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L577) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [SkeletalMeshRenderer.cpp:355](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L355) |
| C5 連続攻撃の現行動作 | 通常は Attack 終了で Chase に移り、同じ更新ステップの順50で Run を選ぶ。次の AI 更新で Attack に戻れば別キーなので先頭から始まる。「必ず走りを描く」の意味ではなく、Run が非空かつ攻撃キーと異なる設定での話。 [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61) · [EnemyStateMachine.cpp:108](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L108) · [EnemyAnimator.cpp:97](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L97) · [EnemyAnimator.cpp:130](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L130) |
| D3 覗き込みの時計 | High の0.55・1.35・3.93・4.65秒は既定値と AlphaScene の保存値。重みは現在のクリップ内秒、残り時間は `PeekAction` がシミュレーション秒で減らす。Low はシーンでは未設定で、v41 を直接再生するテストは存在する。隣接する v40・v41 の `.events.json` は無い。 [EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38) · [AlphaScene.json:836](../DirectXFrameworkVer2/Json/AlphaScene.json#L836) · [AlphaScene.json:848](../DirectXFrameworkVer2/Json/AlphaScene.json#L848) · [EnemyAnimator.cpp:174](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L174) · [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59) · [LimbIKTests.cpp:441](../tests/LimbIKTests.cpp#L441) |
| G1 測った例 | 待機先頭の CPU 計測で肩は左右方向0.1907・高さ1.3887、上腕0.2577・前腕0.2661、0.97倍の最大到達は約0.508。コードのモデル目高1.635も一致。保持基準の距離と肩からの距離は姿勢・縮尺・対象の原点で変わる。G1 で再計算条件を示す。 [PlayerAnimator.cpp:17](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L17) · [PlayerAnimator.cpp:77](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L77) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175) · [AlphaScene.json:105](../DirectXFrameworkVer2/Json/AlphaScene.json#L105) |

## 2章の各節

### A1　フォルダでモデルとクリップを分ける

**判定** 同意。

**理由** 新規フォルダ優先、重複診断、旧キーの比較、両用 FBX と補助ファイルの同居、直接パスと相対 MTL の確認まで入り、前回の修正を満たす。重複診断は各用途マップ内でも必要。418件は作業ツリーの検索と同じ時点を示すと誤読しにくい。 [AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18) · [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [OutlineSmokeTest.cpp:42](../tests/OutlineSmokeTest.cpp#L42) · [AnimationRedesignProposal.md:190](AnimationRedesignProposal.md#L190)

### A2　ロード失敗の区別

前回のまま。 [AnimationRedesignReview_v3.md:181](AnimationRedesignReview_v3.md#L181)

### A3　アセット削除候補

**判定** 同意。

**理由** 基準415件中268、作業ツリー418件中269と分け、文字列検索の候補と削除対象を分離した。対象の依存と確認がそろってから削除できる。`.blend` 72は作業ツリーで基準は71、`.py` は双方74。 [AnimationRedesignReview.md:69](AnimationRedesignReview.md#L69) · [AnimationRedesignProposal.md:219](AnimationRedesignProposal.md#L219) · [AGENTS.md:6](../DirectXFrameworkVer2/assets/Model/AGENTS.md#L6)

### B1　Skeleton とメッシュ

前回のまま。 [AnimationRedesignReview_v3.md:195](AnimationRedesignReview_v3.md#L195)

### B2　名前照合と ClipBinding

**判定** 修正が必要。

**理由** 親に追従する説明と、全トラックを再結合する方針は改善した。「親から見た角度だけ」ではローカルの TRS 全体を保持する実装を説明できない。全不一致でバインドになる例は、単体のクリップから作った基礎姿勢に限る。 [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522) · [SkeletalMesh.cpp:577](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L577) · [SkeletalMeshRenderer.cpp:355](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L355) · [AnimationRedesignProposal.md:277](AnimationRedesignProposal.md#L277)

**修正** 「そのトラックの親相対の位置・回転・スケールがバインド値になる」とし、例に「ブレンドと IK を適用する前」と付ける。再結合された通常トラックは続けられても、モデル交換をまたいだ攻撃 ID と古い骨サンプルは別途無効にする。 [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148)

### B3　HumanoidRig

前回のまま。 [AnimationRedesignReview_v3.md:209](AnimationRedesignReview_v3.md#L209)

### B4　BoneReference

**判定** 同意。

**理由** モデルと番号の対応、名前・モデル・再読込による再解決、刃の点のキャッシュと既存警告を明記した。実装時は同名ノードの曖昧さを診断し、解決済みの索引には骨格の世代を付ける。表の `head` は HumanoidRig を使う例に回すとよい。 [SkeletalMesh.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L80) · [WeaponSparkEmitter.cpp:167](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L167) · [WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177) · [AnimationRedesignProposal.md:375](AnimationRedesignProposal.md#L375)

### C1　完成姿勢の所有者

**判定** 修正が必要。

**理由** Animator が IK を掛けて姿勢を持ち Renderer が読む方針は採用できる。値で渡すのは正面補正だけでは足りず、モデル・骨格の世代と、プレイヤーが毎更新に書く `mLocalRenderMatrix` を含む。誰が姿勢を完成させるかが未定だと、Renderer が再び呼び出し側になる。 [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175) · [AnimationRedesignProposal.md:419](AnimationRedesignProposal.md#L419)

**修正** アプリまたはシーンの更新末尾から Animator を呼ぶ。モデルと補正を変更時に渡す片方向の入口を置き、旧 API の委譲とモデル設定の橋渡しを区別する。Renderer の Enable と旧再生の Enable の対応を先に決める。 [Game.cpp:132](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L132) · [Game.cpp:155](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L155) · [SkeletalMeshRenderer.h:200](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L200) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244)

### C2　クリップ枠と先読み

前回のまま。段階2に、枠と先読み整理の実施時期も追記する。 [AnimationRedesignReview_v3.md:231](AnimationRedesignReview_v3.md#L231) · [AnimationRedesignProposal.md:1311](AnimationRedesignProposal.md#L1311)

### C3　外部位相と速度

**判定** 同意。

**理由** 時刻進行と同フレームの表示、クリップ別と全体の速度、フェードを分けた。本文の「実時間」は厳密には `GameObject` から渡されたシミュレーション秒で、クリップの速度倍率には依存しない。 [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241)

### C4　緩急カーブ

**判定** 修正が必要。

**理由** 前後の未変換時刻を別々に変換する方針は正しい。シークの入力が変換済み位相なら、自動再生に戻るときの未変換時刻が必要。平坦な箇所では対応する入力が複数あり、未変換時刻へそのまま代入すると表示が飛ぶ。 [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L269) · [AnimationRedesignProposal.md:476](AnimationRedesignProposal.md#L476)

**修正** シークした表示位置ではイベントを出さない。自動再生に戻る操作では折れ線を逆変換し、平坦部のどの端を選ぶか固定する。先行は等速の1本に限定する。段階5では前回→今回の変換を必要に応じてカーブ区間・ループ端に分け、末尾の表示位置と生の時計による完了を分けて検証する。 [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [AnimationRedesignProposal.md:1314](AnimationRedesignProposal.md#L1314)

### C5　PlayOneShot

**判定** 修正が必要。

**理由** 攻撃への入場につき1回という設計は採用できる。現行の入場は移動停止と攻撃対象の方向合わせも担当する。例の `mContext->animator` と `attackClipKey` は現行に無く、速度・フェード・非ループ・失敗の引継ぎを省略している。同一ステートへの遷移では入場処理が呼ばれない。 [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13) · [EnemyAIContext.h:18](../DirectXFrameworkVer2/Source/AI/EnemyAIContext.h#L18) · [EnemyAnimator.cpp:20](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L20) · [EnemyStateMachine.cpp:120](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L120) · [AnimationRedesignProposal.md:510](AnimationRedesignProposal.md#L510)

**修正** 重点1の窓口に差し替える。StateAttack は攻撃開始の要求、番号、終了だけを知り、クリップ選択は `EnemyAnimator` の既存設定を使う。新旧の経路と使用する番号は入場時に一度固定する。コード例は既存処理を保つ前提を添え、`mPlaybackID` とし、実装の追加・大幅変更には日本語 Doxygen を適用する。 [StateAttack.cpp:13](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L13) · [EnemyAnimator.cpp:104](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L104) · [AGENTS.md:22](../AGENTS.md#L22) · [AGENTS.md:252](../AGENTS.md#L252)

### D1　イベント名

前回のまま。未知の旧名・数値を保持し、名前とパラメータの不正を区別する。 [AnimationRedesignReview_v3.md:253](AnimationRedesignReview_v3.md#L253) · [AnimationEvent.cpp:53](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L53) · [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316)

### D2　AnimationEventSound

**判定** 修正が必要。

**理由** 発音順とエディター試聴を分けた。旧 Renderer と明示した音部品の両方が存在する場合、片方だけを呼ぶ具体則がまだない。 [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303) · [AnimationRedesignProposal.md:543](AnimationRedesignProposal.md#L543)

**修正** 旧経路は音部品が無い場合に限定し、明示された音部品が無効なら無音とする。通常の受信ループから同じ音の処理を除外し、従来の位置・発生源で1回だけ発生させる。 [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316) · [Component.h:130](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L130)

### D3　覗き込みの時刻と終了

**判定** 修正が必要。

**理由** クリップ秒と AI の残り秒を区別したのは正しい。C4 のカーブが非等速でも、正規化した始終端と再生倍率が同じなら、カーブ自体は総再生秒を変えない。開始時刻の違い、速度変更や停止の方が終了差に直結する。重み1でも腕の到達限界やブレンドは残る。 [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59) · [EnemyAnimator.cpp:168](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L168) · [SkeletalMeshRenderer.cpp:427](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L427) · [AnimationRedesignProposal.md:569](AnimationRedesignProposal.md#L569)

**修正** 4点の検証と旧設定へのフォールバックを先に行い、クリップ優先を採るなら旧シーンの独自値への影響を比較する。次の小変更で、PeekAction が自分の非ループ再生の番号を持ち、完了・取消を受ける。Search 退出と覗き点無効化で番号を解除する。重み1は「最大」と表記する。 [EnemyPeekPlanner.cpp:267](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L267) · [StateSearch.cpp:76](../DirectXFrameworkVer2/Source/AI/StateSearch.cpp#L76) · [PeekAction.cpp:73](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L73) · [EnemyPeekTests.cpp:379](../tests/EnemyPeekTests.cpp#L379)

### D4　受信側の寿命

**判定** 修正が必要。

**理由** E3 が問い合わせなのに D4 は区間通知を追加する。現行の配信を返った直後でも `GameObject::UpdateRuntime` はコンポーネント配列を反復している。そこで削除すると外側の反復も壊れる。既存点イベントを受ける無効部品の扱いを変えるなら挙動変更になる。 [AnimationRedesignProposal.md:597](AnimationRedesignProposal.md#L597) · [AnimationRedesignProposal.md:690](AnimationRedesignProposal.md#L690) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285)

**修正** `IAnimationEventReceiver` は点イベント用のまま。変更は対象のコンポーネント走査を終えた境界へ予約する。先行①の区間処理から受信通知は発生させない。点イベントを変える場合は無効部品・音・順序を別の変更で比較する。 [IAnimationEventReceiver.h:12](../DirectXFrameworkVer2/Source/Component/Common/IAnimationEventReceiver.h#L12) · [Scene.cpp:187](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L187) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303)

### E1　WeaponHitbox と描画前の骨

**判定** 修正が必要。

**理由** 区間、接触、ダメージ、ステートの分離に同意する。本文の水平3.0は既定で、AlphaScene の11.4を再掲する。現行の `Physics::OverlapCollider` は対象を1件返し、カプセルではゼロ変位の問い合わせを使う。指定個体だけに絞る引数はない。AlphaScene の Player と `ContainmentWestWall` は同じ Layer 1 なので、単に「プレイヤーのみ」「壁のみ」のレイヤーマスクを選ぶ方法は現行データでは成立しない。`TryHit` に旧距離判定がある点と、現行の `TakeDamage` に無敵処理・成否の戻り値がない点も実装に関わる。 [EnemyAttack.cpp:66](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L66) · [EnemyAttack.cpp:131](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L131) · [PlayerHealth.cpp:33](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp#L33) · [AlphaScene.json:777](../DirectXFrameworkVer2/Json/AlphaScene.json#L777) · [AlphaScene.json:210](../DirectXFrameworkVer2/Json/AlphaScene.json#L210) · [AlphaScene.json:9396](../DirectXFrameworkVer2/Json/AlphaScene.json#L9396) · [Physics.cpp:354](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L354) · [PhysicsQuery.h:10](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.h#L10)

**修正** 先行版は狙ったプレイヤーの有効な移動用カプセルを取り、既存のカプセル同士の重なり関数を直接使う。遮蔽は既存レイの除外と遮蔽物を指定できる条件を使い、層だけで区別できない場合は対象の絞り方を最小限足す。判定の基礎は重点2の時刻と変換を使う。接触と遮蔽を確認してから、旧射程を再適用しないダメージ入口で生存などを確かめ、一撃を消費する。無敵を追加するなら適用結果を返す必要がある。灰・赤・緑は実際にテストしたカプセルを描き、表示から判定を発生させない。 [CollisionMath.h:51](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.h#L51) · [Physics.cpp:297](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L297) · [CapsuleCollider.cpp:115](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L115) · [PlayerHealth.cpp:33](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp#L33) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579)

### E2　番号で命中と完了を結ぶ

**判定** 修正が必要。

**理由** 命中が完了より先という意図は正しい。ただし自然終了と取消を同時に「無効」とすると、同じステップの最後の区間が読めない。速度0が設定でき、旧タイマーを外すと Attack に残れる。E1 は家具を旧レイ・旧タイミングに残す説明に読め、E2 は同じ区間で家具のレイを行う。再生速度を上げてクリップだけ早く終えれば、旧 `HitTiming` に届かず破壊できなくなる組合せもある。 [EnemyAnimator.cpp:35](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L35) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61) · [AnimationRedesignProposal.md:639](AnimationRedesignProposal.md#L639) · [AnimationRedesignProposal.md:651](AnimationRedesignProposal.md#L651)

**修正** 先行③から段階4の分離完了までは旧の終了時間を使い、段階5で完了を切り替える。速度0はゲームの Pause と区別し、攻撃の開始を拒むか、再生停止で安全に取消す。家具は先行では旧命中・旧終了ともに維持し、後で同じ区間に移すときはレイで狙った一件だけを再確認する。どの経路でも最後の命中を消費した後で遷移する。 [AnimationRedesignProposal.md:1313](AnimationRedesignProposal.md#L1313) · [AnimationRedesignProposal.md:1314](AnimationRedesignProposal.md#L1314) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [BreakableTableBehaviourTests.cpp:127](../tests/BreakableTableBehaviourTests.cpp#L127)

### E3　区間の問い合わせ

**判定** 修正が必要。

**理由** 問い合わせにする方が先行の非ループ攻撃には小さい。現行の点イベントの優勢トラック条件と一緒にすると、攻撃番号が有効でも、フェード開始直後の低い重みだけで区間を落とし得る。攻撃 FBX 自体にはイベント表が無く、既存の5ファイルには点イベントしかない。 [AnimationBlender.cpp:114](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L114) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [AnimationEvent.h:16](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L16) · [AnimationEvent.cpp:20](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L20) · [AnimationRedesignReview_v3.md:304](AnimationRedesignReview_v3.md#L304)

**修正** 重点3の区間結果を定義し、攻撃に使える ID かどうかで選ぶ。フェードアウト中の旧トラックを対象から外す。フェードイン中は「区間をフェード外に制約」か「実際のブレンドをサンプル」のどちらかを採り、優勢になるまで黙って捨てない。帯と数字欄は編集だけ、本体は非ループ再生を検証する。開始・終了の通知については D4 と図もそろえる。 [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [AnimationBlender.cpp:128](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L128) · [AnimationEventEditor.cpp:312](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L312) · [AnimationRedesignProposal.md:695](AnimationRedesignProposal.md#L695)

### F1　LimbRole と適用順

**判定** 修正が必要。

**理由** 腕1本ごと、役割での選択、安定した順、コンテキストでの入力は妥当。重複の警告だけでは、2つとも適用されるのか片方だけかで姿勢が変わる。また第4版の「首を回すと肩も引っ張られる」は現行 Warden の説明として不正確。LookAt は首・頭の部分木を変え、右腕と鉈は胸から出る別枝だった。現行順を移す直接の理由は既存挙動の互換性。 [GameObject.h:177](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L177) · [SkeletalMeshRenderer.cpp:355](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L355) · [SkeletalMeshRenderer.cpp:461](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461) · [SkeletalMeshRenderer.cpp:554](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L554) · [AnimationRedesignProposal.md:789](AnimationRedesignProposal.md#L789)

**修正** 同じ役割が重複したら、その役割を無効にして診断するか、決定的な一件だけを選ぶと明記する。`LimbRole` の固定番号保存、`EnumUtility` / `RegisterEnumProperty` を使う。腕→顔は既存順として維持し、将来同じ部分木に作用する処理を足す場合は順の理由を個別に決める。Prefab の再生成後は左右の参照を再度解決する。 [GameObject.cpp:597](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L597) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [Component.h:113](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L113) · [AGENTS.md:252](../AGENTS.md#L252)

### F2　LookAtIK と視野

**判定** 同意。

**理由** 目標と設定を部品へ、純粋な回転処理を System へ置ける。攻撃中も `DecideLookTarget` はプレイヤーへ向け、フェードする重みを持つ。頭方向の互換は現行の `EnemyAnimator::TryGetHeadPose` を窓口として保てるため、EnemyVision が Animator の管理 API を含む必要はない。 [EnemyAnimator.cpp:184](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L184) · [EnemyAnimator.cpp:231](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L231) · [EnemyAnimator.cpp:266](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L266) · [EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100)

### F3　ポールベクトル

前回のまま。キャラ基準の方向と退化時のフォールバックが明記された。 [AnimationRedesignReview_v3.md:338](AnimationRedesignReview_v3.md#L338) · [AnimationRedesignProposal.md:824](AnimationRedesignProposal.md#L824)

### F4　姿勢の3つの用途

**判定** 修正が必要。

**理由** 判定・前回姿勢・描画を分けた。現在の骨問い合わせは前回のワールド姿勢そのものを返さない。また `SetModel` の無効化は段階1だが、先行②の骨評価・番号とモデル世代の整合にも必要。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [AnimationRedesignProposal.md:840](AnimationRedesignProposal.md#L840) · [AnimationRedesignProposal.md:1310](AnimationRedesignProposal.md#L1310)

**修正** モデル世代と攻撃番号の交換を先行②の完了条件にする。完成姿勢の更新は全体の更新末尾、攻撃サンプルは同一シミュレーションステップ内。初回・非表示・影だけ・差し替え時にどの契約の値が読めるか固定する。 [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680) · [Game.cpp:155](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L155)

### G1　手持ちの基準と到達距離

**判定** 修正が必要。

**理由** 待機先頭の骨は表の値を再現できた。AlphaScene の立位カメラ12、カプセル中心2.5、高さ29.3と `PlayerAnimator` の式では体の縮尺は約14.7706ゲーム単位／モデル単位。前方向2は約0.1354モデル単位で、この条件の水平視線では約33 cmに相当しない。モデルの180度の補正と視点後方の配置補正を含む水平・腰回転0の再計算では、肩からアイテムの**原点**まで約0.395（ライター）、0.379（バール）、0.382（瓶）。提案の0.53はその条件で再現せず、握り点はまだ別。実機の見た目や届きやすさはこの計算では確定しない。 [AlphaScene.json:73](../DirectXFrameworkVer2/Json/AlphaScene.json#L73) · [AlphaScene.json:105](../DirectXFrameworkVer2/Json/AlphaScene.json#L105) · [AlphaScene.json:132](../DirectXFrameworkVer2/Json/AlphaScene.json#L132) · [PlayerAnimator.cpp:77](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L77) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175) · [AnimationRedesignProposal.md:870](AnimationRedesignProposal.md#L870)

**修正** Idle の時刻、肩・肘・手首のノード、AlphaScene の縮尺、視線・腰の角度、アイテムの `HeldPosition` と握り点を記録する。表の寸法はモデル単位として示し、ゲーム単位からの換算を明示する。「手前・下」は測定で確かめる候補に留め、左手、しゃがみ、見上げ、G6 の近接面まで通して決める。 [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) · [CameraComponent.h:32](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h#L32) · [LighterPrefab.prefab.json:64](../DirectXFrameworkVer2/Json/Prefabs/LighterPrefab.prefab.json#L64) · [CrowbarPrefab.prefab.json:63](../DirectXFrameworkVer2/Json/Prefabs/CrowbarPrefab.prefab.json#L63) · [BottlePrefab.prefab.json:66](../DirectXFrameworkVer2/Json/Prefabs/BottlePrefab.prefab.json#L66)

### G2　左手ライター

**判定** 修正が必要。

**理由** L と十字キー上の割り当て、旧のスロット復元・満杯・無効時の扱いを記載した。「左手専用」と「2個目はスロット」の両立は、現行の `UseSelectedItem` が選択品をそのまま使い、スロット選択品を右手に表示するため、自動では成立しない。 [InputAction.cpp:278](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L278) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:268](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L268) · [AnimationRedesignProposal.md:895](AnimationRedesignProposal.md#L895)

**修正** 左手専用を優先するなら、2個目は取得しないか、使用・右手表示しない予備として扱う。旧データからは参照が解決できるようになってから最初の有効なライター1件を移し、既に左手 UUID がある場合の優先と同一 UUID の除去を決める。能力上の空きと右手の空きを分け、両手が同フレームで使われる入力もテストする。 [PlayerInventory.cpp:32](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L32) · [PlayerInventory.cpp:72](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L72) · [PlayerInventory.cpp:383](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L383) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38)

### G3　HandMotion と目標の唯一の書き手

**判定** 修正が必要。

**理由** 書き手を Inventory に限定する結論は適切。今の瓶は `Use` 後に飛び、ライターにはモデル切替があるので「持ち物も動きません」は誤り。足りないのは使用前後の腕と物の連動。Prefab の定義に進行を含める仕様と、計算だけの値という記述が食い違う。 [PlayerInventory.cpp:155](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L155) · [BottleItem.cpp:424](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L424) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) · [AnimationRedesignProposal.md:928](AnimationRedesignProposal.md#L928)

**修正** 重点4の相対目標と実行状態に分ける。カメラ基準の一つの動作を先に実装し、ドアは後から専用の操作受理・取消の接続を足す。扉の動作を項目名 `HandMotion` の都合でアイテム Prefab へ寄せない。 [DoorBehaviour.cpp:187](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L187) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [AnimationRedesignProposal.md:1320](AnimationRedesignProposal.md#L1320)

### G4　手首のねじれ

前回のまま。前腕への分配は長手方向のねじれとして扱い、手首位置と追従骨を比較する。 [AnimationRedesignReview_v3.md:378](AnimationRedesignReview_v3.md#L378)

### G5　指の握り

前回のまま。 [AnimationRedesignReview_v3.md:384](AnimationRedesignReview_v3.md#L384)

### G6　近接面と一人称画像

前回のまま。1.0はゲーム単位で、約16 cmを使うなら換算条件を併記する。 [AnimationRedesignReview_v3.md:390](AnimationRedesignReview_v3.md#L390) · [CameraComponent.h:32](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h#L32) · [PlayerAnimator.cpp:77](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L77)

### G7　ライター差し替えと握り点

**判定** 同意。

**理由** 既存のモデル差し替え・子ライトの切替を維持し、両モデルの握り基準をそろえる方針に同意する。書き出しを変える場合は握り点だけでなく既存のライト・火の位置も比較する。モデル固有の補正を採る場合はモデル切替後、同じ姿勢確定でその補正を使う。 [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) · [LighterPrefab.prefab.json:109](../DirectXFrameworkVer2/Json/Prefabs/LighterPrefab.prefab.json#L109) · [LighterFlameTests.cpp:1](../tests/LighterFlameTests.cpp#L1)

### H1　プレビューと版の公開

**判定** 修正が必要。

**理由** System の CPU 処理を使う8aは妥当。先行④の旧 Inspector は現在、共有のイベント表に直接書く。8b まで旧の書込みを維持すると、再生開始時に版を固定する契約が破れる。また「次の再生で新 Rig」とすると常時ループのキャラは長期間更新されない。連続再生用の切替条件が必要。 [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94) · [SkeletalMeshRenderer.cpp:797](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L797) · [AnimationClip.h:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L41) · [AnimationRedesignProposal.md:1022](AnimationRedesignProposal.md#L1022)

**修正** 先行①から攻撃のメタデータは開始時の不変の版を握る。旧画面も編集コピーに変更し、検証と保存が成功した時だけ公開する。Rig はモデル世代に関連付け、ループ中への反映は再生切替や再読込といった明示された境界にする。8a は独立再生と点・帯の表示、8b は既存 UI の移動から始める。 [ResourceManager.cpp:115](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L115) · [AnimationEvent.cpp:71](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L71) · [AnimationRedesignProposal.md:1317](AnimationRedesignProposal.md#L1317)

### I1　保存データと接続

**判定** 修正が必要。

**理由** `GameObject` が型ごとに即ロードするという指摘は一致する。手書きで保存するのはモデルとアニメーションのキー、PlaybackSpeed 等は登録プロパティ、Enable は外側。旧 Renderer が無効で新 Animator が有効、逆の組合せと、旧形式から作った Animator の保存時期が未定。Prefab 更新は部品のうち Transform 系の値を引き継ぐほか、ルートの名前と Active も保持する。 [SkeletalMeshRenderer.cpp:130](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L130) · [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [GameObject.cpp:597](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L597) · [GameObject.cpp:613](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L613) · [PrefabUtility.cpp:234](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L234) · [AnimationRedesignProposal.md:1041](AnimationRedesignProposal.md#L1041)

**修正** 描画 Enable と再生 Enable の対照表を置く。旧 Renderer 単独は現行の挙動を維持し、明示 Animator の無効は旧値で上書きしない。暗黙作成するなら永続データの所有者と保存時にどちらを正とするかを決め、同じ JSON を読み直して増殖しないようにする。全要素読込後に設定を接続し、Scene 内 UUID と GPU に触る処理は適切なスレッドで行う。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [ComponentSerializationTests.cpp:66](../tests/ComponentSerializationTests.cpp#L66) · [SceneBuilder.cpp:125](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L125) · [PrefabTests.cpp:473](../tests/PrefabTests.cpp#L473)

### I2　読み込みスレッド

**判定** 修正が必要。

**理由** キャッシュのロックは検索・挿入に加え消去も守る。公開後のイベント配列までは守らない。ワーカーはシーンの LoadComponent を実行するため、現行 Renderer の GPU デバイスによる資源作成と、メイン専用の即時コンテキストを区別する必要がある。 [SceneBuilder.cpp:125](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L125) · [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) · [ResourceManager.cpp:49](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L49) · [AnimationClip.h:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L41) · [VertexBuffer.h:19](../DirectXFrameworkVer2/Source/System/Mesh/VertexBuffer.h#L19) · [Renderer.h:207](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L207)

**修正** 新版を完全に作ってから同期して公開し、読取り側は参照をコピーして旧版の寿命を確保する。保存に失敗しても実行中の版は維持する。メタデータの公開はキーの再結合を必要とせず、骨格またはチャンネル配列の変更だけが `ClipBinding` を無効にする。ワーカーでは UUID を保存し、対象シーンへの解決は公開・開始後にする。 [ResourceManager.cpp:115](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L115) · [AnimationEvent.cpp:71](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L71) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21)

### I3　Release の経路

**判定** 同意。

**理由** Debugger のコンパイルと初期化の差、Release のタイトルからの起動、Assimp のリンク方式が正しく整理された。先行の Hitbox と段階4のファクトリーも通常経路に含め、Release で最初の攻撃を通す。 [Application.cpp:47](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L47) · [Application.cpp:73](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L73) · [Game.cpp:22](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L22) · [DirectXFrameworkVer2.vcxproj:319](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L319) · [AssimpParse.cpp:7](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L7)

## 3章　直した後の構造

### 3.1　クラスと依存関係

**判定** 修正が必要。

**理由** 図に `System → Component` の矢印はなく、`Animator → IPoseModifier` と `LimbIK → HumanoidRig` も循環ではない。ただし 1205行の「Start で生ポインタを持ち、使う前に有効か確認」は、削除後に `IsEnabled()` を呼ぶ時点で危険。さらに図の `StateAttack → Animator`、`EnemyAttack → Animator`、`WeaponHitbox → Animator` は、同じ攻撃に対して再生の参照を3か所に広げている。 [AnimationRedesignProposal.md:1162](AnimationRedesignProposal.md#L1162) · [AnimationRedesignProposal.md:1188](AnimationRedesignProposal.md#L1188) · [AnimationRedesignProposal.md:1203](AnimationRedesignProposal.md#L1203) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.h:177](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L177)

**修正** 攻撃用のゲーム側の入口を一つ置く。先行は Renderer、移行後は Animator から通過範囲とサンプル値を取り、Hitbox はカプセルと対象だけを受け取る。StateAttack は攻撃の開始と結果だけ、EnemyAttack は重なり結果とダメージを扱う。EnemyAnimator の既存クリップ設定をその入口から使い、EnemyVision は既存の頭方向問い合わせを維持できる。取得先は必要時に同じ GameObject の部品一覧から解決し、複数なら役割で選ぶ。長く保持する場合は生存を確認できるハンドルが必要。ポインタ引数や参照の型は前方宣言し、値型とインターフェースの定義だけ細いヘッダーに置き、完全型は `.cpp` で読む。`605bf6af` が Renderer や SceneManager を共通ヘッダーから外した方針に合う。 [Component.h:8](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L8) · [GameObject.h:13](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L13) · [GameObject.cpp:15](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L15) · [EnemyAnimator.cpp:266](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L266) · [EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100) · [IAnimationEventReceiver.h:4](../DirectXFrameworkVer2/Source/Component/Common/IAnimationEventReceiver.h#L4)

```mermaid
flowchart LR
    State[StateAttack] --> Entry[攻撃のゲーム側入口]
    Config[EnemyAnimator の設定] -. キー・速度・フェード .-> Entry
    Entry --> Playback["先行 Renderer 内の再生 / 分離後 Animator"]
    Entry --> Hitbox[WeaponHitbox]
    Entry --> Attack[EnemyAttack]
    Draw[SkeletalMeshRenderer] -. 完成姿勢の参照 .-> Playback
    Scene[シーン更新末尾の接続] -. 骨格・変換を値で渡し評価 .-> Playback
    Playback --> Eval[System の姿勢評価]
    Playback --> Modifier[IPoseModifier]
    Limb[LimbIK / LookAtIK] --> Modifier
    Limb --> Rig[HumanoidRig とソルバー]
    Inventory[PlayerInventory] -. 相対目標 .-> Limb
    Preview[AnimationPreviewPanel] --> Eval
```

### 3.2　1フレームと更新ステップの順

**判定** 修正が必要。

**理由** 図のように「ゲーム側が全員指示してから攻撃を調べる」一括フェーズは現行にない。AI は40、EnemyAnimator は50、アニメーション時刻は0。フレームを分けると、同じオブジェクトの中でこの順を複数回繰り返す。完了や違う再生への指示が区間の消費に先行すると、最後の一撃を落とす。完成姿勢の作成も、図には最初に呼ぶ箇所がない。 [GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241) · [EnemyAIController.h:26](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h#L26) · [EnemyAnimator.h:89](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L89) · [AnimationRedesignProposal.md:1223](AnimationRedesignProposal.md#L1223)

**修正** 通常ケースの順を書き換える。①順0で一つのステップを進め、点イベントと番号付き区間を確定。②順40の Attack 中は、有効な区間を処理してから完了で退出。新規入場は再生を開始するだけで、最初の通過は次のステップ。取消を優先する場合は古い結果を破棄。③順50は攻撃の再生を上書きせず、必要な IK 目標を更新。④全オブジェクトの更新後に相対目標を解決して姿勢を完成させ、描画は結果を読む。旧の点イベントの順を変える工程は別変更とする。`TimeScale=2` と描画無しで同じケースを検証する。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [EnemyAnimator.cpp:78](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L78) · [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [Game.cpp:155](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L155)

### 3.3　System・ゲーム・エディターの境界

**判定** 同意。新規パネルの境界として採用できる。

**理由** 8a は `AnimationBlender`、CPU 評価、パネル専用描画ヘルパーで構成できる。GameObject 上の Animator や Renderer を組む必要はない。既存 Debugger は Inspector のために具体的なゲーム部品を既に知るので、「エディター全体が System にしか依存しない」は範囲を新規パネルに絞る。`HandMotion` の System 側は相対キーの評価だけとし、基準の UUID、アイテム、ゲーム処理は Component 側に残す。 [AnimationRedesignProposal.md:1245](AnimationRedesignProposal.md#L1245) · [Debugger.cpp:346](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L346) · [Debugger.cpp:538](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L538) · [GameObjectReference.cpp:21](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp#L21) · [Application.cpp:73](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L73)

## 4章　移行の安全性

**判定** 修正が必要。

**理由** 0→先行の順と①〜④に分割する方針は実行できる。各変更の動作を分けるには、①②の時点で既存の攻撃が変わらないこと、③の切替が再生の途中で変わらないことをゲートにする必要がある。また、提案に攻撃 `.events.json` をどの変更で同梱するかが明記されていない。③で候補を有効にするために区間データが必要だが、編集 UI は④。 [AnimationRedesignProposal.md:1308](AnimationRedesignProposal.md#L1308) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [AnimationEvent.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L29) · [SkeletalMeshTests.cpp:674](../tests/SkeletalMeshTests.cpp#L674)

**修正** 次のゲートを置く。すべての段階で Debug/Release x64 と、現在のビルドに対応するテストランナーを使う。旧テストの比較と、新経路を通すテストを分ける。 [DirectXFrameworkVer2.vcxproj:124](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L124) · [DirectXFrameworkVer2.vcxproj:141](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L141) · [TestCommon.ps1:33](../tests/TestCommon.ps1#L33)

| 変更 | ビルド可能に保つ境界 | 合格条件 |
|---|---|---|
| 0 | 旧のテストとシーンをそのまま使う。 | 旧攻撃の値・命中・家具・終了、姿勢と点イベント、既知失敗を記録する。 [StateAttack.cpp:37](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L37) · [BreakableTableBehaviourTests.cpp:247](../tests/BreakableTableBehaviourTests.cpp#L247) |
| ① Duration・番号・交差 | 追加した API をゲームの既存呼び出しへ接続せず、点イベントと `Play/CrossFade` の旧入口を維持する。 | 旧5ファイル、同名再生の別番号、空／不正 Duration、シーク・停止・ループ、重み、中断、最終交差と2ステップ連続を通す。 [AnimationBlender.cpp:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L10) · [AnimationBlender.cpp:246](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L246) · [SkeletalMeshTests.cpp:567](../tests/SkeletalMeshTests.cpp#L567) |
| ② CPU の骨評価 | 現 Renderer とテストだけから使う。GPU 更新・描画は既存どおり。 | 描画無しのクリップ先頭・終端、モデル交換、ルートとモデル回転補正、フェード有無を現在の描画結果と比較。腕プレビューと首の指定を消費しない。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) |
| ③ Hitbox と新旧の接続 | デフォルト旧方式のまま追加し、攻撃に入る時に方式を固定する。試験用の区間を数値で作れば④を待たずに通せる。実ゲームで新方式を既定にする変更には有効な区間データを添える。 | 同じ振りで旧時刻と新区間が重なり、サンプルを複数またいでも体力は1だけ減る。方式を途中で切り替えても、当該振りの方式は不変。旧方式も新方式も同じ入口から起動を検証し、新方式で区間欠落した時の動作を固定する。壁、外れ、停止、描画なし、家具が消えた場合も確認する。 [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [EnemyAttack.cpp:131](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L131) · [PlayerHealth.cpp:33](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp#L33) |
| ④ 数字欄と帯 | 判定実装と分け、旧 Inspector で編集用コピーを扱う。 | 秒・tick の往復、帯の右端、同時刻の点イベント、シークで無命中、保存後の次の再生にだけ反映。 [AnimationEventEditor.cpp:30](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L30) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94) · [AnimationEventEditor.cpp:312](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L312) |
| 4 → 5 | 先行の契約を Renderer から Animator へ移し、旧の終了時計を比較した後に置換する。 | 旧／新経路の速度、番号、同じステップの命中→完了、速度0と欠落。アプリの実経路でも点イベント順と姿勢を比較する。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [AnimationBlender.cpp:295](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L295) · [EnemyAttackTests.cpp:38](../tests/EnemyAttackTests.cpp#L38) |
| 6以降 | IK、Peek のマーカー、Peek の終了同期、8a と8b、手持ちと使用動作を独立させる。 | 旧 API 直接テストに加え、Prefab と左右の新規部品・旧保存値・初回描画無しの新経路も通す。 [LimbIKTests.cpp:380](../tests/LimbIKTests.cpp#L380) · [EnemyPeekTests.cpp:208](../tests/EnemyPeekTests.cpp#L208) · [ComponentSerializationTests.cpp:66](../tests/ComponentSerializationTests.cpp#L66) · [PlayerBodyTests.cpp:121](../tests/PlayerBodyTests.cpp#L121) |

### 4.1　依存図

**判定** 修正が必要。

**理由** 0→先行、2が4の前提ではない、8aと9は並行可能という整理は妥当。7の「印」だけは旧点イベントでできるが、実再生の終了は番号の完了・取消が必要。5で完了連携を実装するなら、P→7だけでは足りない。8b に HandMotion の編集まで含むのに10からの矢印がなく、表では8b が10より前。アセット削除は2の完了に加えて採用品の確定が必要。 [AnimationRedesignProposal.md:1314](AnimationRedesignProposal.md#L1314) · [AnimationRedesignProposal.md:1316](AnimationRedesignProposal.md#L1316) · [AnimationRedesignProposal.md:1318](AnimationRedesignProposal.md#L1318) · [AnimationRedesignProposal.md:1328](AnimationRedesignProposal.md#L1328) · [PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59)

**修正** 7を「印の読込」と「実再生の終了」に分け、後者に5の完了／中断 API から矢印を足す。共通完了 API を①で実装するなら、①→7と書ける。8b はイベント・Rig・カーブの編集へ絞り、手の編集は10の後にする。アセット削除には採用アセットの確定を明示する。 [AnimationRedesignProposal.md:1355](AnimationRedesignProposal.md#L1355) · [AnimationRedesignProposal.md:1359](AnimationRedesignProposal.md#L1359) · [AnimationRedesignProposal.md:1360](AnimationRedesignProposal.md#L1360)

### 4.2　コード量

**判定** 修正が必要。

**理由** 第4版の表の合計は本体3,550〜5,900、テスト2,610〜4,280で計算は合う。前回の幅は小さな初期版が前提。第4版の再生取消、旧 Inspector を含むメタデータ固定、8aと8b、Peek の完了、Inventory の保存と実行、左右役割の重複検証を全部入れると、特に先行と8をそのまま見積もるのは厳しい。既存の Blender 573行や Inventory 410行は再利用できるが、旧経路との接続や検証も必要。前回の「約12,000行」は `6,300 + 5,750` で概ね説明でき、移動行を加えたと断定できない。第3版の段階ごとの実合計は5,800行だった。 [AnimationRedesignProposal.md:1364](AnimationRedesignProposal.md#L1364) · [AnimationRedesignProposal.md:1371](AnimationRedesignProposal.md#L1371) · [AnimationRedesignReview_v3.md:492](AnimationRedesignReview_v3.md#L492) · [AnimationBlender.cpp:429](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L429) · [AnimationBlender.h:144](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L144) · [AnimationEventEditor.cpp:415](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L415) · [PlayerInventory.cpp:410](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L410)

**修正** 下表を実装前の純増の目安にする。先行は非ループ攻撃、区間1本、指定したプレイヤー、簡易 UI まで。親階層の有効状態まで追跡する汎用通知、任意の過去時刻のブレンド参照、手の汎用エディターはこの幅の外。フェード中の区間も完全に描画と一致させる場合は、先行の上限に別枠を見込む。 [AnimationBlender.cpp:29](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L29) · [GameObject.cpp:111](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L111) · [AnimationRedesignProposal.md:1369](AnimationRedesignProposal.md#L1369)

| 段階 | 本体の純増 | テストの純増 | 主な追加 |
|---|---:|---:|---|
| 0 | 0 | 250〜400 | 基準。 |
| 先行 | 750〜1,150 | 450〜700 | 再生 ID、区間の版と失効、CPU サンプル、方式切替、数字と帯。 |
| 1 | 250〜450 | 250〜400 | 前回の骨格抽出・バインディング。 |
| 2 | 250〜400 | 150〜250 | 前回のフォルダ・旧キー互換。 |
| 3 | 400〜650 | 250〜400 | 役割・名前変換と簡易 Inspector。 |
| 4 | 400〜700 | 350〜550 | 既存の再生移設、旧形式、更新末尾の接続。 |
| 5 | 300〜500 | 230〜400 | カーブ・シーク・完了と中断。 |
| 6 | 230〜400 | 200〜330 | 役割で左右を区別し重複を検証。 |
| 7 | 160〜280 | 140〜230 | 4点の読み取りと Peek 終了。 |
| 8a | 450〜700 | 150〜250 | 描画先・姿勢評価・シーク・帯。 |
| 8b | 250〜500 | 100〜220 | 既存編集の移設、Rig とカーブの編集。 |
| 9 | 450〜750 | 300〜450 | 左手の保存と移行、両手の相対目標、握り位置。 |
| 10 | 300〜500 | 180〜300 | 1種類の使用動作と一度だけの使用。 |
| 11 | 0 | 0 | アセットの整理。 |
| 合計 | 4,190〜6,980 | 3,000〜4,880 | 移動行を含めない。 |

## 5章　おすすめの案

### 緩急のファイル形式

**判定** 同意。

**理由** 同一 `.events.json` に任意の `TimeCurve` を置くと、イベントとカーブを同じ版で配れる。現行の Load は Events 配列を必須とするため、カーブのみを許す場合は空配列か欠落のどちらを正規形にするか決める。Save はルートを作り直すのでイベントのみ編集してもカーブが残ることを往復テストで確認する。 [AnimationEvent.cpp:43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L43) · [AnimationEvent.cpp:71](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L71) · [AnimationRedesignProposal.md:1406](AnimationRedesignProposal.md#L1406)

### 攻撃区間の名前

**判定** 同意。

**理由** 先行は `Hitbox` の1種類、段階3で固定番号へ対応付ける方針でよい。旧文字列を読める状態で `Name`、`Duration` を保存し、攻撃処理に文字列の探索を散らさない。 [AnimationEvent.cpp:53](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L53) · [AnimationEvent.h:24](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L24) · [AnimationRedesignProposal.md:1407](AnimationRedesignProposal.md#L1407) · [AGENTS.md:252](../AGENTS.md#L252)

### HandMotion の置き場所

**判定** 同意。

**理由** 最初のアイテムの Prefab に定義を置くので足りる。基準の enum は固定番号。対象のオブジェクト参照・進行・使用済みは実行中に決まるため、定義のデータとは分ける。 [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [ItemComponent.h:31](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L31) · [AnimationRedesignProposal.md:1408](AnimationRedesignProposal.md#L1408) · [AGENTS.md:252](../AGENTS.md#L252)

### 上半身のクリップ

**判定** 同意。

**理由** 今の全身ブレンドのままでは、部分クリップの未指定ノードにバインド値が使われる。必要になったときに骨マスクと合成順を決め、IK が最後に読む姿勢をそろえる。 [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [AnimationRedesignProposal.md:1409](AnimationRedesignProposal.md#L1409)

### ノブ基準のドア

**判定** 同意。参照の解決時点は重点4のとおり。

**理由** ドアは既に角度を決めてワールド回転を書き込む。ノブの位置を相対基準にする案なら、IK の結果でドアを制御する必要がない。長押し開始・終了と施錠・接触・操作対象切替の所有者を保つ。 [DoorBehaviour.cpp:187](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L187) · [DoorBehaviour.cpp:217](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L217) · [DoorBehaviour.cpp:382](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L382) · [AnimationRedesignProposal.md:1410](AnimationRedesignProposal.md#L1410)

### 家具の破壊

**判定** 同意。

**理由** 当面は旧レイで狙った壊せる物を個別に確認するのが小さい。同じアクション番号で家具とプレイヤーの双方を攻撃させない。区間へ移すのは計算方式と別の変更で比較する。 [StateAttack.cpp:50](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L50) · [EnemyAttack.cpp:116](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L116) · [Physics.cpp:354](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L354) · [AnimationRedesignProposal.md:1411](AnimationRedesignProposal.md#L1411)

## 読みやすさと規約

**判定** 修正が必要。

**理由** 「再生番号」「完成した姿勢」を別に説明した点は読みやすくなった。一方、説明・図・移行表で異なる挙動を示す箇所は実装判断を誤らせる。 [AnimationRedesignProposal.md:485](AnimationRedesignProposal.md#L485) · [AnimationRedesignProposal.md:601](AnimationRedesignProposal.md#L601) · [AnimationRedesignProposal.md:1209](AnimationRedesignProposal.md#L1209)

**修正**

- E3 の「そのフレームは有効」を「その更新ステップ内で、区間に重なった秒だけを調べる」にする。図では番号付きで「再生中」「最終ステップ・完了」「中断」を例示し、秒と tick、ゲームの更新回数を分ける。長い更新で開始／終了イベント方式が必ず両方を見逃すという記述は削り、旧方式では両方を通知しても間に判定を挟めない設計例へ置き換える。 [AnimationRedesignProposal.md:680](AnimationRedesignProposal.md#L680) · [AnimationRedesignProposal.md:690](AnimationRedesignProposal.md#L690) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312)
- D4 の区間通知、E1 と E2 の家具の時期、G3 の Prefab 上の進行状態、8b の手の動きの編集の順を修正する。C5 の「プレイヤーの使う動き」は G3 では HandMotion の値評価が初期案なので、クリップとして再生する使い方の例と分ける。 [AnimationRedesignProposal.md:499](AnimationRedesignProposal.md#L499) · [AnimationRedesignProposal.md:597](AnimationRedesignProposal.md#L597) · [AnimationRedesignProposal.md:633](AnimationRedesignProposal.md#L633) · [AnimationRedesignProposal.md:659](AnimationRedesignProposal.md#L659) · [AnimationRedesignProposal.md:935](AnimationRedesignProposal.md#L935) · [AnimationRedesignProposal.md:1318](AnimationRedesignProposal.md#L1318)
- F1 の表と D3 の「強さ1＝ぴったり」は下の説明にそろえ「最大。到達範囲まで」にする。腕・顔の順は既存互換として説明し、F1 の指示元は現行では `EnemyAnimator` が `EnemyPeekPlanner` の差を使うと書く。 [AnimationRedesignProposal.md:555](AnimationRedesignProposal.md#L555) · [AnimationRedesignProposal.md:782](AnimationRedesignProposal.md#L782) · [AnimationRedesignProposal.md:793](AnimationRedesignProposal.md#L793) · [EnemyAnimator.cpp:174](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L174) · [SkeletalMeshRenderer.cpp:427](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L427)
- 再生番号の例は `PlaybackID` / `mPlaybackID` とし、未設定は `std::optional`。列挙型は Pascal・固定値、表示は `EnumUtility` と `RegisterEnumProperty`、既存 JSON キーは保持。新規・大幅変更関数には規約の例外を除き日本語 Doxygen を付け、時間の半開区間、変換順、補間、分割上限などは目的と理由をコメントする。既存の説明は処理とともに移す。 [AnimationRedesignProposal.md:510](AnimationRedesignProposal.md#L510) · [AGENTS.md:22](../AGENTS.md#L22) · [AGENTS.md:56](../AGENTS.md#L56) · [AGENTS.md:154](../AGENTS.md#L154) · [AGENTS.md:252](../AGENTS.md#L252) · [AGENTS.md:296](../AGENTS.md#L296)

## 提案に無い問題

### 対象の移動と敵側の更新分割

**判定** 修正が必要。

**理由** Warden のステップ間で鉈だけの位置をいくつ評価しても、現行物理問い合わせはそのときの相手の Transform を読む。Scene はオブジェクト単位で更新し、敵の `TimeScale` は敵自身のステップを分ける。プレイヤーと敵が同じ時間刻みで進んでいるとは限らず、描画を待たなくても、相手の横切りと床や扉の遮蔽が更新順に影響され得る。 [Scene.cpp:181](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L181) · [GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241) · [EnemyAIController.cpp:158](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp#L158) · [PhysicsQuery.cpp:43](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp#L43)

**修正** 先行は「その敵更新で見える相手と遮蔽の状態を使う」近似と明記し、シーン配置順を逆にしたケース、TimeScale 2、横移動と開く扉を検証する。近似の差がゲーム上無視できない場合にだけ、共通のシミュレーション境界で相手の前後の姿勢も合わせて取り扱う。 [Physics.cpp:69](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L69) · [Physics.cpp:297](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp#L297) · [DoorBehaviour.cpp:382](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L382)

### 自動で物をしまう処理とバールでの封鎖解除

**判定** 修正が必要。

**理由** 現行の `DoorBarricade` は「選択中かつ `IsHeld()` のバール」を必要とする。ノブ用に手を空ける処理を、封鎖解除より前に所持状態へ反映すると、既存の長押し操作が成立しなくなる。 [DoorBarricade.cpp:129](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp#L129) · [DoorBarricade.cpp:296](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp#L296) · [ItemComponent.cpp:174](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L174) · [AnimationRedesignProposal.md:953](AnimationRedesignProposal.md#L953)

**修正** バールでの解除とノブの開閉は別の操作として開始する。解除中には所持の意味を保ち、開閉の受理後に別の手を選ぶか表示をしまう。対象を持たなくても有効な瓶投げでは、視線上のドア消失などを取消条件に含めない。 [DoorBehaviour.cpp:187](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp#L187) · [DoorBarricade.cpp:296](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp#L296) · [PlayerInventory.cpp:137](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L137) · [BottleItem.cpp:424](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp#L424)

### 再生中の波及処理で次の再生へ切り替わる場合

**判定** 修正が必要。

**理由** 点イベントは Renderer の順0から同期で通知され、イベント情報には生成元クリップの生ポインタがある。通知先が後で同じオブジェクトの再生を切り替えられる設計にすると、未配信の点イベント、同じステップの区間、切替後の新番号が混ざりやすい。既存の通知中の議論は部品の追加・削除に限られている。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285) · [AnimationEvent.h:34](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L34) · [AnimationBlender.cpp:331](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L331) · [AnimationRedesignProposal.md:597](AnimationRedesignProposal.md#L597)

**修正** 先行では点イベントのコールバックから再生を直接切り替えず、安全な境界へ予約する。再生指示を即時に受ける設計へ広げるときは、現在配信中の結果をどこまで届けるか決め、区間の再生番号と世代を再確認して処理する。後で使う結果はクリップの生ポインタの寿命に依存させない。 [AnimationBlender.cpp:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L10) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303)
