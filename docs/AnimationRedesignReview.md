# アニメーション周りの設計見直し案のレビュー

対象は [AnimationRedesignProposal.md](AnimationRedesignProposal.md)。基準と確認時点の `HEAD` は同じ `f37ff4ca4684afc58491662c38a91e1942e7e02e`。提案書は作業ツリーの版を読み、ソースへのリンクはこの `HEAD` の行を指す。アセット件数は基準コミットと、既存の未追跡 NPC データを含む作業ツリーをそれぞれ集計した。VS2022 x64 / C++20 で一時プログラムを実行し、エンジンと同じ Assimp 5.2.5・インポートフラグで代表 FBX のメッシュ、クリップ、ノード名を確認した。エンジン本体の Debug・Release ビルド、既存のテストスイート、画面上の動作確認は未実施。 [SkeletalMesh.cpp:23](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L23)

## 2章の事実確認

### 問題1　SkeletalMesh の責務

**判定** 修正が必要。

**理由** シェーダーに渡す形状の元データ、骨格、姿勢計算、クリップ読み込みを保持するという記述と API の参照行は一致する。`Load` と `LoadAnimation` は同じ Assimp フラグを使う別の入口で、後者はアニメーションがあることを確認して先頭の1本を読む。前者はインポート失敗・ルート欠落でも早期終了する。Assimp で `Warden_Walk_v26.fbx` はメッシュ0・クリップ1だったため、インポートには成功しても `Load` の末尾では頂点が空になる。登録済みのキーで読み込みに失敗すると `SetModel` は165行の汎用ログを出し、未登録キーは154行からログなしで戻る。 [SkeletalMesh.h:54](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L54) · [SkeletalMesh.h:63](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L63) · [SkeletalMesh.h:87](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L87) · [SkeletalMesh.h:98](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L98) · [SkeletalMesh.h:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L146) · [SkeletalMesh.cpp:161](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L161) · [SkeletalMesh.cpp:355](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L355) · [SkeletalMesh.cpp:363](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L363) · [ResourceManager.cpp:97](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L97) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148)

**修正** 「両入口で FBX をインポートできる。モデルとしての成功には頂点が必要」と書き、キー未登録、解析失敗、描画可能なメッシュなしを診断で区別する。 [SkeletalMesh.cpp:161](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L161) · [SkeletalMesh.cpp:355](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L355) · [SkeletalMeshRenderer.cpp:153](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L153)

### 問題2　姿勢評価時の名前検索とバインド姿勢

**判定** 修正が必要。

**理由** 515行で、クリップを評価するたびにスキン用ボーン以外も含む全階層ノードを名前検索する。未一致のノードは、そのクリップで評価した**ローカル姿勢**がバインド姿勢になる。たとえば子の名前だけが不一致でも、親に移動キーがあれば `local * parent` により子のモデル空間での位置も動く。別トラックの姿勢とのブレンドや、後段の IK でも最終姿勢は変わる。一致したチャンネルに個別のキーがない場合は、その成分のバインド値を使う。ロードできたクリップに対し、骨格との不一致を警告する処理はない。 [SkeletalMesh.cpp:501](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501) · [SkeletalMesh.cpp:532](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L532) · [SkeletalMesh.cpp:577](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L577) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [SkeletalMeshRenderer.cpp:225](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L225) · [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342)

**修正** 「各クリップ評価で、一致しないノードはローカルのバインド姿勢にフォールバックする。最終姿勢には親の動き・他トラック・IK も反映される」とする。 [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522) · [SkeletalMesh.cpp:583](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L583) · [SkeletalMeshRenderer.cpp:355](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L355)

### 問題3　モデルとクリップの一覧

**判定** 同意。

**理由** 登録対象の拡張子と143行は一致する。Inspector の718・728行から始まる両セレクターは、同じ `GetModelMap()` を使う。実体の描画用・再生用の区別はローダー側にある。 [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [SkeletalMeshRenderer.cpp:714](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L714) · [SkeletalMeshRenderer.cpp:225](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L225)

### 問題4　SkeletalMeshRenderer の役割

**判定** 同意。

**理由** 表の9分類と参照行は実装に対応する。左上腕・前腕・手・ねじれ骨の既定名は Warden 用で、設定1件を後の `SetLimbIK` が上書きし、次のスキニングで消費する。オフセットはアニメーションで得た手の位置からのワールド空間の差で、手の向きはアニメーションの向きが維持される。現行 API で片腕を指定する運用の説明として一致する。 [SkeletalMeshRenderer.h:32](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L32) · [SkeletalMeshRenderer.h:46](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L46) · [SkeletalMeshRenderer.h:162](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L162) · [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:373](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L373) · [SkeletalMeshRenderer.cpp:412](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L412) · [LimbIKTests.cpp:333](../tests/LimbIKTests.cpp#L333) · [SkeletalMeshRenderer.cpp:797](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L797)

### 問題5　クリップ名と先読み

**判定** 同意。

**理由** プレイヤーに6キー、敵に5キーがあり、覗き込みは High・Low の別枠で既定のキーが入るのは High。3部品がそれぞれ先読みを実施し、JSON 読み込み後の値でも準備する。提案書はプレイヤーと敵の呼び出し行を示している。覗き込みの先読みにも根拠を付けられる。 [PlayerAnimator.h:49](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L49) · [PlayerAnimator.cpp:65](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L65) · [EnemyAnimator.h:30](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L30) · [EnemyAnimator.cpp:52](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L52) · [EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38) · [EnemyPeekPlanner.cpp:57](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L57)

### 問題6　骨名の参照

**判定** 同意。

**理由** 頭の問い合わせは名前で行列を引き、正面方向を得る際にも同じ名前を引き直す。刃は `prop_cleaver` を既定とし、火花の刃位置評価が必要なときに名前で行列を引く。刃の頂点群を集める別の問い合わせもあり、番号で参照する設計へ移す際の対象になる。 [EnemyAnimator.cpp:266](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L266) · [EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100) · [SkeletalMeshRenderer.cpp:572](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L572) · [SkeletalMeshRenderer.cpp:599](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L599) · [WeaponSparkEmitter.h:107](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L107) · [WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177) · [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190)

### 問題7　覗き込みの時刻と攻撃時間

**判定** 修正が必要。

**理由** v40 の既定値は0.55・1.35・3.93・4.65秒で一致する。基準コミットのファイル一覧と作業ツリーの両方で、`Warden_Ledge_Peek_v40` と `Warden_Low_Peek_v41` に隣接する `.events.json` は存在しない。両 FBX は Assimp で4.8秒だが、Low 枠のキーは空で時刻も設定されていない。テストで v41 を直接再生する経路はある。High の4時刻はコードの既定値に加えてシーンにも保存され、上書きできる。攻撃の2.5秒も保存可能な値で、命中の `HitTiming` は別にある。 [EnemyPeekPlanner.h:27](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.h#L27) · [EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38) · [EnemyPeekPlanner.cpp:50](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L50) · [AlphaScene.json:836](../DirectXFrameworkVer2/Json/AlphaScene.json#L836) · [AlphaScene.json:848](../DirectXFrameworkVer2/Json/AlphaScene.json#L848) · [LimbIKTests.cpp:441](../tests/LimbIKTests.cpp#L441) · [AnimationEvent.cpp:20](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L20) · [EnemyAttack.h:21](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h#L21) · [EnemyAttack.cpp:49](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L49) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45)

**修正** v40 は既定値と既存シーンの上書きを区別する。v41 は4時刻の移植元が無いため、動きを確認して測定し、採用までは Low を空のまま扱う。攻撃はクリップ尺、命中時刻、ステートの終了時刻を明記し、移行条件は3.6に記載する。 [AlphaScene.json:836](../DirectXFrameworkVer2/Json/AlphaScene.json#L836) · [AlphaScene.json:848](../DirectXFrameworkVer2/Json/AlphaScene.json#L848) · [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61)

### 問題8　イベント名と既存ファイル

**判定** 修正が必要。

**理由** `assets/Model` 内の5ファイルと3種類の名前は一致する。内訳は `Footstep` 8件、`Chop` 4件、`PlaySE` 4件。未知の**イベント名**はロード・配信され、現行の受け取り側で一致せずに実質無視される。`PlaySE` として認識され、SE 名の方が未知ならランタイムでは別の警告が出る。 [Warden_Walk_v26.events.json:5](../DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/Warden_Walk_v26.events.json#L5) · [Warden_LongStride_v26.events.json:5](../DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/Warden_LongStride_v26.events.json#L5) · [Warden_DragWalk_v30.events.json:5](../DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/Warden_DragWalk_v30.events.json#L5) · [Warden_DragStride_v30.events.json:5](../DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/Warden_DragStride_v30.events.json#L5) · [Warden_Kitchen_Work_Loop_v26.events.json:5](../DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/Warden_Kitchen_Work_Loop_v26.events.json#L5) · [AnimationEvent.cpp:52](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L52) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303) · [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316) · [EnemyMover.cpp:181](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp#L181) · [EnemyAttack.cpp:155](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L155)

**修正** 「現行の受け取り側は未知のイベント名を処理しない。音の引数の検証は別」とする。受け取り側を追加できるため、未知の保存済み名前の扱いも移行仕様に含める。 [IAnimationEventReceiver.h:12](../DirectXFrameworkVer2/Source/Component/Common/IAnimationEventReceiver.h#L12) · [SkeletalMeshRenderer.cpp:309](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L309)

### 問題9　一時停止と外部位相

**判定** 同意。

**理由** 148・154・163行は該当する。姿勢切り替えはしゃがみ量、移動中の歩調は移動距離から位相を設定する。現在トラックの時刻を飛ばす操作ではイベントを発火せず、そのトラックを停止中でもフェード自体は進む。これらは API を移す際の互換条件になる。 [PlayerAnimator.cpp:127](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L127) · [PlayerAnimator.cpp:148](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L148) · [PlayerAnimator.cpp:154](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L154) · [PlayerAnimator.cpp:163](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L163) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146)

### 問題10　アセットの件数と利用調査

**判定** 修正が必要。

**理由** `assets/Model` 配下の `.fbx`・`.obj` を対象に、`Json/*.json`・`Json/Prefabs/*.json`・`Source` と `tests` のコード（C/C++ と PowerShell）・`assets/Model` 外の `assets` 内の JSON で、拡張子を除く名前が二重引用符つきで出現するかを大文字小文字も含めて照合した。提案中の418・269・1005・72は、既存の未追跡 NPC プレハブとアセットを含めると再現した。NPC の FBX 3件中、プレハブでメッシュと HuddleShiver の2件に一致し、AnkleDrag は一致しない。16は、直下のフォルダごとに配下をまとめた場合の件数。ファイルが直接入るフォルダで集計すると双方19件。机の破片が `_009` を使うことも確認した。 [AnimationRedesignProposal.md:172](AnimationRedesignProposal.md#L172) · [CivilianWomanPrefab.prefab.json:7](../DirectXFrameworkVer2/Json/Prefabs/CivilianWomanPrefab.prefab.json#L7) · [BreakableTableBehaviour.cpp:28](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L28)

| 範囲 | FBX / OBJ | 名前の一致なし | 一致なしの容量 | Model 配下の全ファイル | 全体の容量 | BLEND / PY |
|---|---:|---:|---:|---:|---:|---:|
| `f37ff4ca` 管理下 | 297 / 118 | 268 / 415 | 87,063,078 B（83.03 MiB） | 999 | 595,414,184 B（567.83 MiB） | 71 / 74 |
| 確認時の作業ツリー | 300 / 118 | 269 / 418 | 87,348,162 B（83.30 MiB） | 1,005 | 605,355,362 B（577.31 MiB） | 72 / 74 |

**修正** 表に集計時点と範囲を添え、「参照されていない」を「指定範囲に引用付きの名前が見つからない」に改める。キーの動的選択、拡張子込みのパス、外部テクスチャや制作データからの参照、Inspector からの選択を別途確認して削除候補を決める。アセット整理はレジストリ分割の前提から外す。 [AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18) · [AssetRegistry.cpp:65](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L65) · [SkeletalMesh.cpp:221](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L221) · [LighterItem.cpp:20](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L20)

## 3章の設計

### 3.1 Skeleton の分離

**判定** 修正が必要。

**理由** 階層ノードのインデックスとスキンのウェイト用インデックスは別で、メッシュごとのオフセット行列と仮想ボーンもある。ノードに付く剛体部分も現行ローダーが扱う。ノードの有無ではアセット種別を判定できず、Assimp のメッシュと有効なアニメーションの条件は独立している。レジストリは起動時の拡張子スキャンなので、全 FBX のフルインポートを追加すると初回起動に解析コストが乗る。 [SkeletalMesh.cpp:169](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L169) · [SkeletalMesh.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L269) · [SkeletalMesh.cpp:309](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L309) · [SkeletalMesh.cpp:350](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L350) · [SkeletalMesh.cpp:363](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L363) · [SkeletalMesh.cpp:719](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L719) · [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [ResourceManager.cpp:36](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L36)

**修正** `Skeleton` は親子順・名前索引・ローカルとモデル空間のバインド姿勢・ルート補正を持つ。`SkeletalMesh` は GPU に渡す形状・材質と、ウェイト用のパレット番号からノード番号および逆バインド補正への対応を持つ。姿勢評価は `System/Animation` の純粋な処理に置く。モデル・クリップの候補一覧には両方に載る FBX と未判定を許し、初回ロード時のメタデータか明示したアセット種別を再利用する。既存キーの解決は段階的に互換を保つ。 [SkeletalMesh.cpp:173](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L173) · [SkeletalMesh.cpp:561](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L561) · [SkeletalMesh.cpp:713](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L713) · [ResourceManager.cpp:97](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L97) · [AssetRegistry.cpp:194](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L194)

### 3.2 ClipBinding

**判定** 修正が必要。

**理由** 骨格・クリップの組ごとに索引を作る分離は妥当。提案には「各チャンネルからノードへ」と「ノードからチャンネルへ」の両方向がある。現行の評価順は後者。Assimp で確認した `Warden_Mesh_v30` は145ノードあり、`Warden_Walk_v26` は85チャンネル全てが一致する。モデル全ノードを分母にすると58.6％で、v40・v41も86/145（59.3％）。`Captive_Idle_v01` は Captive に32/35、一方、確認した Warden クリップと Captive の一致は0だった。同名だけでは親子構造、バインド時の軸やスケールの同一性を保証できない。 [AnimationRedesignProposal.md:194](AnimationRedesignProposal.md#L194) · [AnimationRedesignProposal.md:289](AnimationRedesignProposal.md#L289) · [SkeletalMesh.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L80) · [SkeletalMesh.cpp:381](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L381) · [SkeletalMesh.cpp:501](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501)

**修正** 評価用はノード番号からチャンネルへの疎な対応とし、部分クリップも許す。診断には一致チャンネル数と割合、主要な変形ノードへの対応、重複名などを出す。トラックが生きている間はバインディングがクリップの寿命を保持し、モデル差し替え時に全アクティブトラックを結び直す。まず現行の再生結果を比較できる単位で保持し、全インスタンスでの共有が必要になった時点でキャッシュを追加する。Inspector の初期表示としきい値は8章に記載する。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522) · [AnimationBlender.cpp:351](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L351) · [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24)

### 3.3 HumanoidRig

**判定** 修正が必要。

**理由** 役割の割り当てをモデル単位にする方針は妥当。現行モデルのインポート結果で、Warden の `forearm_twist.L` と両モデルの左腕・首・頭について提案の名前が確認できた。名前の類似だけでは左右の取り違え、重複名、異なる枝の選択が起き得る。現行では前腕の追従骨を明示したのに解決できない場合は IK 全体を見送り、解決できても前腕の子孫なら追加回転を避ける。役割表だけでは骨格間のアニメーションをリターゲットできない。 [SkeletalMesh.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L80) · [SkeletalMeshRenderer.cpp:387](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L387) · [SkeletalMeshRenderer.cpp:395](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L395) · [SkeletalMeshRenderer.cpp:471](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L471)

**修正** 左右の印を除去前に認識し、親子関係、候補の一意性、腕・首など使用機能ごとの必須骨を検証する。推測は初期候補とし、曖昧なら未割り当てにして Inspector から確定する。追従骨の明示指定が壊れた場合と、追従骨が不要なモデルを区別する。`HumanBone` の `enum class` と Pascal 名は規約に沿う。番号保存には固定値を割り当て、`EnumUtility` と `RegisterEnumProperty` で表示し、欠損を `std::optional` で扱う。初回は腕・首・頭と追従骨を実装対象とし、脚・指は必要な時点で追加できる。 [AnimationRedesignProposal.md:300](AnimationRedesignProposal.md#L300) · [SkeletalMeshRenderer.cpp:395](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L395) · [AGENTS.md:252](../AGENTS.md#L252)

### 3.4 BoneReference

**判定** 修正が必要。

**理由** 保存された名前を骨格の入れ替え時に再解決する境界は妥当。現行ではモデル変更時に古い行列を破棄する。インデックスを再利用するときはモデル変更に加え、名前の編集、参照側の再ロード、解決失敗も考慮が必要。刃の火花は行列だけでなくメッシュ中の頂点も使う。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMesh.cpp:640](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L640) · [WeaponSparkEmitter.cpp:160](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L160) · [WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177) · [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190)

**修正** 骨名を保存し、骨格ごとの識別子と解決済みノード番号は実行時だけ持つ。名前や骨格が変わったら未解決に戻し、使用時に現在の骨格との一致を検証する。`System` の型には名前の解決だけを置き、Inspector の候補一覧・表示をエディター側に置く。頭の正面方向と刃のメッシュ上の点を得る入口も番号対応にする。 [SkeletalMeshRenderer.cpp:585](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L585) · [SkeletalMesh.cpp:650](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L650) · [WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177)

### 3.5 Animator

**判定** 修正が必要。

**理由** 再生状態を `Animator` に集約する方向は妥当。現在の `SkeletalMeshRenderer` は更新順0で時刻を進めてイベントを送り、`PlayerAnimator` は既定5、`EnemyAnimator` は50で切替・位相・IK を指示する。4章の図は指示と時刻更新の順が逆で、初回イベント、フェード、覗き込みの重み、移動と足音のタイミングが変わり得る。既存のフェード中はトラックごとに再生状態を保持し、外部位相指定はシーク扱い。プレイヤー・敵・Peek の枠と再生速度の保存先も異なる。 [AnimationRedesignProposal.md:388](AnimationRedesignProposal.md#L388) · [GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146) · [SkeletalMeshRenderer.h:62](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L62) · [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [PlayerAnimator.h:21](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L21) · [EnemyAnimator.h:89](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L89) · [EnemyAnimator.cpp:144](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L144) · [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146)

**修正** まず現行順のまま Blender の呼び出しと通知を移し、旧 Renderer API を委譲させる。自動再生と外部位相は現在トラックの時刻更新方法として定義し、位相シークによる無発火、秒で進むフェード、各トラックの速度とループを保持する。ゲーム側が枠と既存 JSON キーを所有し、値の一覧を共通の先読み処理に渡す。先読みは既存どおり JSON 読み込み後にも行い、エディターで変更したキーは次の切替前に解決する。実行順自体を変える作業はイベントの順を比較できる段階で行う。 [PlayerAnimator.cpp:53](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L53) · [EnemyAnimator.cpp:52](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L52) · [EnemyPeekPlanner.cpp:65](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L65) · [AnimationBlender.cpp:102](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L102) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AssetPreloadUtility.cpp:5](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.cpp#L5)

### 3.6 イベント

**判定** 修正が必要。

**理由** 型付きイベントと音処理の分離は妥当。現行はイベントごとに組み込み音を先に空間音として出し、その後同じオブジェクトの受け取り側へ通知する。Edit の試聴は位置なしの SE で、ゲーム側へ通知しない。既存のファイルは `Name` が文字列で、共通テストにも任意名の `Later` を保存して復元する検証がある。Warden の攻撃クリップ尺は実測2.5秒だが、再生はクリップ別速度と全体速度の積で進み、`StateAttack` は独立の経過秒で命中と終了を決める。Peek の4時刻は重み計算で参照する境界で、現在のイベント通知成否に依存しない。 [AnimationEvent.cpp:52](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L52) · [SkeletalMeshTests.cpp:674](../tests/SkeletalMeshTests.cpp#L674) · [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303) · [AnimationBlender.cpp:128](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L128) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61) · [EnemyPeekPlanner.cpp:267](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L267)

**修正** 組み込みの固定番号を定義し、既存の `Name` キーから旧文字列と新しい数値の両方を読む。既知名は型付きで扱い、未知の旧名は元の値を保持して編集時に診断する。SE の名前、他の引数、`AlwaysFire`、同時刻の順序を往復テストで確かめる。`AnimationEventSound` は旧データでも過不足なく一度だけ発音する移行経路を持ち、既存の音源・位置・配信順を維持する。Peek は4個の目印を秒・個数・順序で検証してクリップから参照し、欠落時は旧設定へフォールバックする。v41 は測定し採用するまで枠を空にする。攻撃はまず既存の `AttackDuration` と `HitTiming` を保持し、完了を再生に連動させる場合は速度、停止、フェード中断、欠落時の終了、終了と命中の順を別の変更で定義する。 [AnimationEvent.cpp:71](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L71) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [SkeletalMeshRenderer.cpp:316](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316) · [EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38) · [EnemyAttack.cpp:49](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L49) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45)

### 3.7 IK 部品と姿勢評価

**判定** 修正が必要。

**理由** 複数の IK を構成できる方針は妥当。現行の順序は腕から顔で、腕・顔の指定は次のスキニング1回分だけ。部品の走査順は更新順と保存順の影響を受け、同じ型を複数付けるには Prefab で左右の設定と参照が復元されることも確かめる必要がある。提案の `ModifyPose(Pose, Skeleton)` の引数だけでは、現行のワールド変換、モデル固有の正面補正、右手・左手のターゲット変換を表せない。現行の覗き込みは、プラン側で現在の手首を問い合わせず「計画した掌位置とクリップ上の接触基準点の差」を求め、描画直前に当フレームの手首へ加える。4章末尾の手首が1フレーム遅れるという説明は、実際に前回姿勢を外部へ返す骨問い合わせとは分けて訂正したい。 [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:412](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L412) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695) · [EnemyPeekPlanner.cpp:297](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L297) · [GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146) · [PrefabUtility.cpp:242](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L242) · [AnimationRedesignProposal.md:403](AnimationRedesignProposal.md#L403)

**修正** 初回は `Animator` を使う部品側の姿勢評価で、ブレンド済み姿勢に腕・顔の順で適用し、レンダラーは確定姿勢からスキニングする。順序は明示し、同順位は安定した順とする。適用入口には編集対象の姿勢、骨格、ルートとワールド間の変換、解決済みの目標を渡す。目標を収集した後、最初の描画パスの前に姿勢を一度だけ確定する。Warden のオフセット、ねじれ骨、手の向き、ワンショット指定をまず維持し、プレイヤーの絶対目標や手の向きは後から加える。ソルバーを `System`、所有者や `GameObject` 参照を `Component` に置き、5章の矢印には依存方向 `Component → System` を明記する。既存の日本語コメントを移し、追加・大幅変更する関数の日本語 Doxygen と座標変換・回転・補正理由を実装時に補う。 [SkeletalMeshRenderer.cpp:355](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L355) · [SkeletalMeshRenderer.cpp:432](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L432) · [SkeletalMeshRenderer.cpp:461](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461) · [SkeletalMeshRenderer.cpp:671](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L671) · [AnimationRedesignProposal.md:449](AnimationRedesignProposal.md#L449) · [AGENTS.md:22](../AGENTS.md#L22) · [AGENTS.md:56](../AGENTS.md#L56) · [AGENTS.md:154](../AGENTS.md#L154) · [AGENTS.md:185](../AGENTS.md#L185)

### 3.8 アニメーションプレビュー

**判定** 修正が必要。

**理由** 独立した ImGui パネルは目的に合う。提案にある2ウィンドウと ImGui ホストは Debug の構成。既存のプレビューは Edit・Pause での選択・シークと位置なしの試聴、Play でのクロスフェード付き切替を持つ。イベント編集は共有テーブルを即時に書き換えるので、別パネルに移すだけでは実行中の全個体にも反映される。 [Application.cpp:25](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L25) · [Application.cpp:47](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L47) · [Application.cpp:73](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L73) · [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:733](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L733) · [SkeletalMeshRenderer.cpp:797](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L797) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94) · [ResourceManager.cpp:112](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L112)

**修正** パネルは専用の再生状態と姿勢、カメラ、描画先を持ち、UI 側で試聴・一時停止・シークを制御する。既存の Inspector でシーン実体を試す用途を残すか明文化し、代替が使える段階で整理する。イベントと Rig は編集中のコピーを持ち、保存時に検証したデータを公開する。まずモデル表示・再生・シークまでをつなぎ、イベント編集、役割編集、IK 操作を順に移す。実行中のゲームイベントや AI に影響を与えずに動作することを Edit・Pause・Play それぞれで確かめる。 [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:811](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L811) · [AnimationEventEditor.cpp:115](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L115) · [RenderPipeline.cpp:204](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L204) · [Debugger.cpp:283](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L283)

## 6章の移行順

**判定** 修正が必要。

**理由** 段階3で枠の所有や先読みまで `Animator` に持たせる場合、その部品の追加は段階5にある。段階5では、さらに部品分離とゲーム挙動の変更が重なる。現行の `SkeletalMeshTests` にはバインド姿勢・補間・クロスフェード・イベントの検証があるが、同じ新しいサンプラーを使う二経路の一致だけでは旧姿勢との一致を保証できない。`LimbIKTests` と `EnemyHeadVisionTests` は描画や旧 Renderer API を直接呼ぶ。旧 API の委譲が通っても、新しい部品の登録・保存・ターゲット解決まで確認できるとは限らない。`ComponentSerializationTests` の登録型全件の検証は型・件数・Enable が中心で、実データの fixture は TitleScene。旧 AlphaScene や Prefab の非既定のアニメーション値を検証する入口が必要。 [AnimationRedesignProposal.md:452](AnimationRedesignProposal.md#L452) · [SkeletalMeshTests.cpp:73](../tests/SkeletalMeshTests.cpp#L73) · [SkeletalMeshTests.cpp:313](../tests/SkeletalMeshTests.cpp#L313) · [SkeletalMeshTests.cpp:769](../tests/SkeletalMeshTests.cpp#L769) · [LimbIKTests.cpp:95](../tests/LimbIKTests.cpp#L95) · [EnemyHeadVisionTests.cpp:94](../tests/EnemyHeadVisionTests.cpp#L94) · [ComponentSerializationTests.cpp:66](../tests/ComponentSerializationTests.cpp#L66) · [ComponentSerializationTests.cpp:93](../tests/ComponentSerializationTests.cpp#L93)

**修正** 次の順で進める。各段階でプロジェクトと該当ランナーをビルド可能に保ち、関係する旧データを実際に通す。段階を分ける際は `.vcxproj`、`.filters`、ファクトリー登録、テスト側のインクルード・リンクを更新と同時にそろえる。既知失敗には基準のコマンド、構成、アサーションを記録し、作業後も同じ失敗か比較する。既存ランナーは直前の Debug x64 のリンクログを使うため、古いオブジェクトを拾わないよう、比較ごとに対応するビルドを使う。 [DirectXFrameworkVer2.vcxproj:338](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L338) · [DirectXFrameworkVer2.vcxproj.filters:370](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj.filters#L370) · [ComponentFactory.cpp:83](../DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp#L83) · [TestCommon.ps1:33](../tests/TestCommon.ps1#L33) · [AnimationRedesignProposal.md:471](AnimationRedesignProposal.md#L471)

| 段階 | 変更 | この段階で確かめること |
|---|---|---|
| 0 | `f37ff4ca` の基準を採取する。アセット調査はここから並行し、削除は最後の独立変更にする。 | Debug と Release x64 の起動・シーン経路、旧シーンと Prefab、姿勢行列、イベントの順と時刻を記録する。 [Game.cpp:22](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L22) · [SceneManager.cpp:177](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L177) |
| 1 | `Skeleton` を抽出し旧 API を残す。次の小変更で `ClipBinding` を導入する。 | `SkeletalMeshTests` と `LimbIKTests` に加え、旧・新の数値を比較する。未一致の子と動く親、欠けた TRS キー、部分・不一致・未設定のクリップ、フェード中のモデル差し替え、ウェイトなしの部位と影頂点を含める。 [SkeletalMeshTests.cpp:73](../tests/SkeletalMeshTests.cpp#L73) · [SkeletalMeshTests.cpp:118](../tests/SkeletalMeshTests.cpp#L118) · [SkeletalMesh.cpp:309](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L309) · [SkeletalMesh.cpp:501](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501) · [LimbIKTests.cpp:395](../tests/LimbIKTests.cpp#L395) |
| 2 | モデル・クリップの候補表示だけを分ける。ゲーム側の枠は既存 JSON キーを保つ内部変更として行う。 | 旧シーンのキーが同じアセットに解決され、専用一覧から漏れた既存値も表示・再生できること。両用途の FBX、静的メッシュ、Peek の先読みを確認する。 [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [MeshRenderer.cpp:215](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L215) · [SkeletalMeshRenderer.cpp:714](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L714) · [EnemyPeekPlanner.cpp:57](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L57) |
| 3 | `HumanoidRig`・`BoneReference` を導入する。イベントの両形式読み込みと Inspector の型付き入力は別変更で行う。 | Warden/Captive の期待ノードへの割り当て、曖昧名とモデル変更時の再解決、旧5ファイルと未知名・数値形式の往復を検証する。 [SkeletalMesh.cpp:640](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L640) · [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshTests.cpp:674](../tests/SkeletalMeshTests.cpp#L674) · [SkeletalMeshTests.cpp:708](../tests/SkeletalMeshTests.cpp#L708) |
| 4 | 互換の入口を置き、`Animator`、イベント音、姿勢評価を順に移す。 | Renderer 単体の旧データと新部品の両方で、開始・速度・ループ・シーク・フェード・通知順・音源が一致すること。非既定値と Enable を持つ旧シーン／Prefab のロード・保存・再ロードと Play → Stop の復元を検証する。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [SceneManager.cpp:218](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L218) · [EditorStateTests.cpp:159](../tests/EditorStateTests.cpp#L159) |
| 5 | Warden を `LimbIK`・`LookAtIK` に移す。 | `LimbIKTests`・`EnemyPeekTests`・`EnemyHeadVisionTests` を新部品経由でも通し、腕と顔の適用順、1回限りの指定、未解決時のフォールバック、頭方向・火花、影と複数ビューの共通姿勢を確認する。 [LimbIKTests.cpp:333](../tests/LimbIKTests.cpp#L333) · [LimbIKTests.cpp:380](../tests/LimbIKTests.cpp#L380) · [EnemyPeekTests.cpp:208](../tests/EnemyPeekTests.cpp#L208) · [EnemyHeadVisionTests.cpp:112](../tests/EnemyHeadVisionTests.cpp#L112) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680) |
| 6 | 覗き込みの目印を移す。攻撃完了をクリップに連動させる仕様変更は別に行う。 | v40 の接触重み・既存上書き・目印欠落・空の Low 枠を検証する。攻撃は速度変更、命中、テーブル破壊、復帰と中断を固定した期待値で確認する。 [EnemyPeekTests.cpp:168](../tests/EnemyPeekTests.cpp#L168) · [PeekPlanTests.cpp:184](../tests/PeekPlanTests.cpp#L184) · [StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [BreakableTableBehaviourTests.cpp:127](../tests/BreakableTableBehaviourTests.cpp#L127) |
| 7 | プレビューを追加し、既存操作を順に移す。 | Edit・Pause・Play、複数ビュー、リサイズ、色／深度の復元、シークと試聴、編集保存を確認する。Release の初回起動でもゲームが再生できることを確認する。 [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [RenderPipeline.cpp:204](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L204) · [Renderer.cpp:525](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L525) · [Game.cpp:22](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L22) |
| 8 | プレイヤーの左右の手・アイテム運用を移す。指はこの段階の結果を見て扱う。 | 到達範囲とポーズ、左手の点火・消火と右手スロットの独立、何も持たない場合の腕、投げる・落とすときの Transform、影と一人称表示を確認する。アセット削除は候補の利用確認とユーザー確認後に専用の変更として検証する。 [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:268](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L268) · [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [PlayerBodyTests.cpp:121](../tests/PlayerBodyTests.cpp#L121) |

## 8章の未決事項

### 8.1 .rig.json の形式

**判定** 修正が必要。

**理由** 固定された役割番号とノード名で基本用途は満たせる。ランタイムのノード番号は読み込み順に決まり、再エクスポートで変わり得る。同名がある場合は現行の索引で後のノードが優先されるので、名前だけで間違った骨へ割り当てない診断が要る。 [SkeletalMesh.cpp:80](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L80) · [SkeletalMesh.cpp:640](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L640) · [AGENTS.md:252](../AGENTS.md#L252)

**修正** モデルの横に `Version` と割り当ての配列を置き、各要素は整数の `Role` と文字列の `NodeName` とする。未設定は要素の欠落で表す。未知の役割、重複役割、曖昧な名前を診断し、既存ノード名で解決できない場合にだけ階層パスの形式を追加する。 [AnimationRedesignProposal.md:323](AnimationRedesignProposal.md#L323) · [SkeletalMesh.cpp:90](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L90) · [AGENTS.md:252](../AGENTS.md#L252)

### 8.2 ClipBinding の一致しきい値

**判定** 修正が必要。

**理由** 全ノード比率は Warden の正常な候補でも約59％。全チャンネル比率は補助ノードに偏ったクリップを区別できず、正しい部分アニメーションの有用性も比率では判断できない。 [SkeletalMesh.cpp:381](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L381) · [SkeletalMesh.cpp:508](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L508) · [SkeletalMesh.cpp:522](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L522)

**修正** 初期は固定の合否しきい値を設けず、一致数と主要ノードの一致を確認できる一覧にする。0件は警告し、選択済みの値と全候補表示を残す。厳密な互換が必要な用途では、明示したリグ識別子や重要な変形ノードの対応を使う。 [AnimationRedesignProposal.md:289](AnimationRedesignProposal.md#L289) · [SkeletalMeshRenderer.cpp:726](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L726)

### 8.3 プレビューの描画先

**判定** 修正が必要。

**理由** 現在の画面外テクスチャはウィンドウの描画パスで使い、ポスト処理・UI の前後で描画先を切り替える。即時コンテキストは共用なので、既存の描画先を上書きするとシーン側の画面や描画状態に干渉する。 [Renderer.cpp:525](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L525) · [Renderer.cpp:732](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L732) · [Renderer.cpp:1143](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L1143) · [Renderer.h:207](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L207)

**修正** 既存デバイスと描画コードを利用し、パネル専用の RTV・DSV・表示用 SRV を持つ小さいパスを設ける。メインスレッドで ImGui 描画前に評価し、描画先・ビューポート・カメラ定数など変更した状態を明示的に引き継ぎ直す。表示前に RTV を外し、次の描画で SRV を解除し、リサイズとデバイス終了で解放する。 [RenderPipeline.cpp:204](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L204) · [RenderPipeline.cpp:272](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L272) · [Debugger.cpp:283](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L283) · [Application.cpp:170](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L170)

### 8.4 緩急カーブ

**判定** 修正が必要。

**理由** 現在のタイムラインは秒で、フェードは実時間、自動再生は速度を適用、外部位相指定はイベントを起こさないシークである。この3つを同じ進行式へ入れると、歩調・クリップイベント・フェードが互いに影響する。 [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationEvent.h:16](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L16)

**修正** 初回の分離からは外す。追加時は 0〜1 の入力進捗を 0〜1 の出力位相へ変換する単調な折れ線から始め、両端を固定し、既定を等速とする。イベントはカーブ適用後に通過したクリップ秒で評価する。フェードの時計と外部シークの契約を保持し、プレビューパネルで編集と確認ができるようにする。 [AnimationBlender.cpp:106](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L106) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312) · [AnimationEventEditor.cpp:108](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L108)

### 8.5 制作用ファイル

**判定** 同意。

**理由** `.blend` や `.py` は現行レジストリの登録拡張子から既に外れている。制作元を履歴付きで保持し、配布時や閲覧時に分かりやすくする目的なら、制作物を管理下の制作専用ディレクトリへ移す案を勧める。モデル制作の手順は元モデルを残すよう定めている。移動時はエクスポートスクリプトの相対パスやテクスチャ参照を確認する。 [AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [AGENTS.md:6](../DirectXFrameworkVer2/assets/Model/AGENTS.md#L6) · [AssimpParse.cpp:171](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L171)

## 提案に無い問題

### シーン・Prefab の旧形式と複数部品

**判定** 修正が必要。

**理由** 7章には JSON キーを保つ方針がある。実装では `GameObject` が配列の各要素を型名から生成してすぐロードするため、`Animator` の有無は読み込み中の順序で変わる。現行の `SkeletalMeshRenderer` にまとまった `ModelPass`、`AnimationPass`、`Playing`、`Loop`、`PlaybackSpeed` と `Enable` は、キー名を残すだけでは部品分割後の保存場所や意味を保てない。AlphaScene の Warden は再生値やモデル補正、影用材質を同時に持つ。ParticleScene には Renderer が初期クリップを持つ例がある。Prefab の更新は新しい内容からインスタンスを再作成し、既存ルートから引き継ぐ部品データは Transform 系に限る。複数の `LimbIK` を作成できても、手・設定・目標への参照が復元されるかは別に確認が要る。 [AnimationRedesignProposal.md:469](AnimationRedesignProposal.md#L469) · [GameObject.cpp:613](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L613) · [SkeletalMeshRenderer.cpp:130](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L130) · [SkeletalMeshRenderer.cpp:829](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L829) · [AlphaScene.json:654](../DirectXFrameworkVer2/Json/AlphaScene.json#L654) · [ParticleScene.json:192](../DirectXFrameworkVer2/Json/ParticleScene.json#L192) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [PrefabUtility.cpp:273](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L273)

**修正** 旧 Renderer 単体の再生を成立させ、新形式に明示された Animator があればそれを優先する。旧値の引き継ぎは全コンポーネントのデータを読める境界で決め、配列の順による二重生成や二重更新を避ける。無効状態、空のキー、影の設定、値が欠ける旧データも使ってラウンドトリップを検証する。左右の IK は `GetComponent<LimbIK>()` 任せにせず役割で選び、Prefab 内の左右の目標 UUID、複数インスタンス、更新時の再作成と参照再解決を確かめる。 [GameObject.h:174](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L174) · [GameObject.cpp:630](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L630) · [ComponentSerializationTests.cpp:66](../tests/ComponentSerializationTests.cpp#L66) · [PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230) · [PrefabTests.cpp:473](../tests/PrefabTests.cpp#L473)

### ワーカーでのロードと共有データの公開

**判定** 修正が必要。

**理由** `SceneBuilder` は `std::jthread` でシーン JSON とコンポーネントを読み、ロード画面はメインスレッドで動く。`ResourceManager` の mutex はキャッシュマップの検索と挿入を守る。インポートはロック外で行い、同時に同じパスを読んだ場合は先に登録されたインスタンスが共有される。保護の範囲は公開後のイベント配列まで及ばず、`shared_ptr<const AnimationClip>` からでも共有の `AnimationEventTable` は編集可能。現在の処理から直ちにデータ競合があるとは断定できないが、ワーカー側で新たにイベントを読み取る設計にすると、メインスレッドでの編集と重なる可能性がある。 [SceneBuilder.cpp:33](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L33) · [SceneBuilder.cpp:125](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L125) · [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) · [ResourceManager.cpp:112](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L112) · [AnimationClip.h:41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h#L41) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94)

**修正** `Skeleton`・`ClipBinding`・クリップのキーデータは完成後に不変の共有データとして公開し、索引が指すクリップの寿命を保持する。共有キャッシュが必要なら既存と同じロック範囲を維持し、編集したメタデータは保存時に検証済みスナップショットを差し替える。エディターや D3D11 の即時コンテキストを使う処理はメイン側へ置く。同一アセットの同時ロード、ロード中断やモデル変更、既存の終了順を検証する。 [ResourceManager.cpp:24](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L24) · [SceneBuilder.cpp:47](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L47) · [Renderer.h:207](../DirectXFrameworkVer2/Source/System/Render/Renderer.h#L207) · [Application.cpp:165](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L165)

### Release 専用の初期化とリンク

**判定** 修正が必要。

**理由** Debug は AlphaScene のロードとエディターを使う。Release は GameView のみで Title から始まり、初期状態は Play。タイトルからロード画面を通って AlphaScene へ遷移する。Assimp のリンク方法も Debug DLL と Release 静的ライブラリで異なる。Debugger の初期化やプレビューパネルから再生部品の準備を行う設計では、この Release 経路で準備されない。 [Game.cpp:22](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L22) · [Application.cpp:47](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L47) · [SceneManager.h:73](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.h#L73) · [SceneManager.cpp:177](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp#L177) · [TitleMenuController.cpp:139](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.cpp#L139) · [AssimpParse.cpp:7](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L7)

**修正** ファクトリー登録、旧データの再生開始、Rig とイベントのロードはゲーム側から完結させる。Debug と Release x64 でビルドし、Release では起動からタイトル、ロード、AlphaScene 初回の描画と再生まで通す。Assimp 呼び出しを別ファイルに移すたびに、各構成のリンクと配布時の起動も確認する。 [Application.cpp:28](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L28) · [TitleMenuController.cpp:139](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.cpp#L139) · [DirectXFrameworkVer2.vcxproj:128](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L128) · [DirectXFrameworkVer2.vcxproj:147](../DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj#L147) · [AssimpParse.cpp:7](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L7)

### モデル差し替えと描画に依存する骨問い合わせ

**判定** 修正が必要。

**理由** `SetModel` は前のノード姿勢を破棄し、新モデルのバインド頂点を一度 GPU に転送する。`SetModel` 自体は再評価フラグを立てないので、Edit・Pause で直前の評価が済んでおり、アニメーションの再設定やプレビュー更新も無ければ、新モデルの現在時刻の姿勢が作られない。描画で生成する `mNodePose` を頭方向と刃の位置にも使い、最初の描画までは取得できず、その後もアニメーションは前回結果になる。移行時に問い合わせを評価直前へ移すと、AI と火花のタイミングが変わる。 [SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148) · [SkeletalMeshRenderer.cpp:219](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L219) · [SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565) · [SkeletalMeshRenderer.cpp:622](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L622) · [SkeletalMeshRenderer.cpp:680](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L680) · [EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100) · [WeaponSparkEmitter.cpp:190](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L190)

**修正** モデル、時刻、IK 入力の変更で姿勢キャッシュの無効化を明示する。移行時は「更新中に参照できる前回確定姿勢」と「今回の影・本体用の確定姿勢」をどこで更新するか定義し、初回・描画なし・複数ビュー・モデル変更を検証する。同じフレームの姿勢が必要なゲーム処理は、意図する更新タイミングを決めて個別に切り替える。 [SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245) · [SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342) · [SkeletalMeshRenderer.cpp:579](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L579) · [SkeletalMeshRenderer.h:306](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L306)

### イベント受け取り側の寿命と有効状態

**判定** 修正が必要。

**理由** 現在は発火時にコンポーネントのスナップショットから生ポインタを取り、イベントをまとめて配信する。受信者の `Enable` をここでは確認せず、通常更新では確認する。削除はコンポーネントを即座に取り除くため、新しい受信者が通知中に削除を行う場合、後続の呼び出しの参照が残り得る。Blender の時刻ソートはトラックと通過区間ごとの追加分に対して行う。フェード中に別トラックから出るイベントを含め、全体を時刻で並べ替えると順序が変わり得る。 [SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76) · [GameObject.cpp:167](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L167) · [GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244) · [AnimationBlender.cpp:128](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L128) · [AnimationBlender.cpp:312](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L312)

**修正** `AnimationEventSound` へ移す時点で、通知順、有効状態、通知中に許される変更を定義する。最初は現行の順を維持し、通知中に追加・削除できる仕様にするなら、有効な受信者を呼び出し直前に確認できる仕組みを用意する。無効部品、複数イベント、同時刻、フェード中の `AlwaysFire`、削除・再生切替をテストする。 [SkeletalMeshRenderer.h:73](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L73) · [AnimationEvent.h:12](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L12) · [SkeletalMeshTests.cpp:618](../tests/SkeletalMeshTests.cpp#L618) · [GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76)

### プレイヤーの持ち物と手の座標の所有者

**判定** 修正が必要。

**理由** 現在の所持品は選択スロットに応じて基準オブジェクトの子にされ、保持中のスケールへ変わる。使用も選択スロット経由で、ライターが独自にモデルとライトを切り替える。プレイヤーの描画位置には体専用の配置補正も入る。持ち物が手の姿勢へ追従し、同時に同じ持ち物が IK の目標になる構成では、どちらの位置を先に確定するかが決まらない。 [PlayerInventory.cpp:66](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L66) · [PlayerInventory.cpp:119](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L119) · [PlayerInventory.cpp:268](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L268) · [ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167) · [ItemComponent.cpp:212](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L212) · [LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38) · [PlayerAnimator.cpp:175](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L175) · [SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695)

**修正** 既存のカメラ基準を元に左右の目標を独立させ、手と持ち物のどちらが基準になるかを用途ごとに決める。カメラ側の目標へ手を合わせる場合は、持ち物側の握り位置・向きを目標と一緒に解決する。手を基準に配置する場合は IK 評価後の姿勢から持ち物を配置する。アイテム側には実寸と落下時の復元を持たせ、左手の専用入力はスロットの選択から独立させる。モデルの回転補正・体の描画補正を含めた到達範囲で検証する。 [PlayerInventory.cpp:192](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L192) · [PlayerInventory.cpp:268](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L268) · [ItemComponent.cpp:185](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L185) · [ItemComponent.cpp:212](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L212) · [SkeletalMeshRenderer.cpp:412](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L412) · [PlayerBodyTests.cpp:121](../tests/PlayerBodyTests.cpp#L121)
