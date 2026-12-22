# コメントの用語・表現の調査結果

調査日：2026-12-09（作業ツリー、未コミットの変更を含む）

> **対応状況（2026-12-09）**：この調査の推奨に沿って、0〜3章の箇所を修正した（約190ファイル）。以下の章は修正前の状態の記録。
> * 修正後に同じ規則で照合し直した結果、残っているのは次の自然な使い方だけ
>   * 「帯」：起床演出の独白の背景、アニメーションイベントエディターのタイムラインの区間、AreaAwareness のドアの帯、VHS の横帯など
>   * 「板」：ドアのバリケードの板、まな板、天板（描画用の板は「板ポリゴン」「ビルボード」に直した）
>   * 「案内」：起床演出の「操作案内」
>   * 「完成」：シーンの構築結果など、Final の直訳ではない使い方
> * 「確認専用値」は、各コンポーネントが実際に登録している内容に合わせて書き直した
> * 変更した文字列リテラルは Inspector の表示名とログだけで、JSON のキーは変えていない

* 対象：`DirectXFrameworkVer2/Source`・`DirectXFrameworkVer2/Shader`・`tests`の .h／.cpp／.hlsl／.hlsli（536ファイル。`ThirdParty`と`imgui`は除く）
* 日本語を含むコメントは14,193行、日本語を含む文字列リテラル（Inspectorの表示・ログ）は879行
* 調べ方
  * 全行を、用語集（`docs/Glossary.md`）と調査中に見つけた言い換えの規則で照合した（2章・3章）
  * `Component/Animation`と`System/Animation`は全コメントを読んだ。それ以外のフォルダは無作為に選んだ約220行を読んだ（0章・1章）
* 照合は既知のパターンしか拾えない。規則に無い不自然な文は、3章で読んだ範囲のほかにも残っている可能性がある
* 読んだ範囲では、アニメーション以外のフォルダのコメントはおおむね自然だった。造語が集中しているのは、アニメーション（`Animator`・`LimbIK`・`LookAtIK`・`AnimationBlender`・`SkeletalMeshRenderer`）とパーティクル

---

## 0. 読んで見つけた主な例（書き直し案つき）

| 場所 | 今の表現 | 書き直し案 | 問題 |
|---|---|---|---|
| [LimbIK.cpp:275](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L275) | "今の頼み: %s / …"（Inspectorの表示） | "現在のIKリクエスト: %s / …" | Request の直訳 |
| [LimbIK.cpp:69](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L69) | "… の頼みが重なりました。"（警告ログ） | "… のIKリクエストが重複しています。" | 同上 |
| [LimbIK.cpp:171](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L171) | ねじれ骨を使うモデルで割り当て先が見つからないと、前腕だけ動いて皮が裂ける。 | ツイストボーンを持つモデルで対応するボーンが見つからないと、前腕だけが回転してスキンが破綻する。 | 骨・皮・割り当て先 |
| [LimbIK.cpp:51](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L51) | 目標を指定したコンポーネントの名前と識別値を控え、… | リクエスト元コンポーネントの名前とIDを記録し、… | 識別値・控える |
| [LimbIK.h:93](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L93) | 最後に仕上げた手首。切り替えの開始点に使う | 前回の最終ポーズでの手首。リクエスト切り替え時の補間開始点に使う | 仕上げる |
| [LimbIK.h:96](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L96) 〜98 | Inspector の試し値を適用するか／試し表示の手首のずれ | Inspector のプレビュー値を適用するか／プレビュー用の手首オフセット | 試し値 |
| [Animator.h:22](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L22) | 再生中のクリップから完成した骨の姿勢を求めるコンポーネント | 再生中のクリップをブレンドし、IKなどの補正を適用した最終ポーズを計算するコンポーネント | 完成した骨の姿勢 |
| [Animator.h:141](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L141) | 現在の時刻と補正から姿勢を完成させる | 現在の再生時刻でポーズを計算し、補正を適用して最終ポーズを確定する | 姿勢を完成させる |
| [Animator.cpp:198](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L198) | 評価済みの骨は姿勢を評価した時点の位置に戻せるようにする。 | 計算済みのボーンを、ポーズを計算した時点の配置へ戻せるようにする。 | 評価・骨 |
| [Animator.cpp:257](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L257) | 次の後更新で新しい姿勢を計算する | 次の`LateUpdateRuntime()`で新しいポーズを計算する | 後更新（造語） |
| [IPoseModifier.h:28](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L28) | 評価中の骨の姿勢へ、このコンポーネントが受け持つ補正を掛ける | 計算中のポーズに、このコンポーネントの補正を適用する | 評価・骨・受け持つ |
| [AnimationBlender.h:10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L10) | 再生時刻と重みを管理し、混ぜ合わせた姿勢を求める | 再生時刻とウェイトを管理し、ブレンドしたポーズを計算する | 重み・混ぜ合わせる |
| [Animator.cpp:319](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L319) | 通過したイベントを同じ GameObject の受け取り側へ通知する | 通過したイベントを、同じ GameObject のリスナーへ通知する | 受け取り側 |
| [ParticleEmitter.h:69](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L69) | 粒を出す位置 | パーティクルの発生位置 | 粒 |
| [WeaponSparkEmitter.cpp:39](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L39) | カメラを向いた板の下半分が床に隠れて… | ビルボードの下半分が床にめり込んで… | 板 |
| [CrouchTutorialTrigger.h:60](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L60) | 監視するカバー・プレイヤー・案内の帯を… | 監視するカバー・プレイヤー・操作ガイドのバナーを… | 案内の帯 |
| [Renderer.cpp:730](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L730) | 描画先のキャンパスと… | レンダーターゲットと… | 誤字（キャンバス） |
| [ModelPixelShader.hlsl:84](../DirectXFrameworkVer2/Shader/ModelPixelShader.hlsl#L84) | アンビエントライト適応 | アンビエントライトを適用する | 誤字（適用） |
| [Transform.cpp:16](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp#L16) | プロパティの恩恵を受けれていないため、…渡せる用 | プロパティの仕組みを使えていないため、…渡せるようにする | ら抜き・口語 |

---

## 1. 内容が実装と合っていないコメント

用語の問題とは別に、コメントの内容が実装と食い違っている箇所がある。

* 「設定値と確認専用値を登録し、InspectorとJSONで定義を共有する」というコンストラクタのコメントが30箇所にある。しかし、cppに書かれた16ファイル（`CapsuleCollider.cpp`、`BoxCollider.cpp`、`MeshCollider.cpp`、`Collider.cpp`、`FirstPersonCamera.cpp`、`SceneCameraController.cpp`、`LightComponent.cpp`、`MeshRenderer.cpp`、`EnemyAttack.cpp`、`EnemyMover.cpp`、`HealingItem.cpp`、`NavMeshAgent.cpp`、`PlayerDetector.cpp`、`PlayerInventory.cpp`、`Image.cpp`、`UIText.cpp`）では、`PropertyFlags::Debug`や`ReadOnly`を指定したプロパティを登録していない。同じ文をコピーしたもので、そのコンポーネントが実際に登録している内容に合わせて書き直す必要がある。
* 例：[CapsuleCollider.cpp:14](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L14) は、半径・高さ・中心を登録しているだけ。

---

## 2. 用語の問題（機械的な照合）

規則に一致した行は 1241 行（重複を除く）。各規則の該当箇所は「3. 該当箇所」にある。

| 表現 | 件数 | 推奨 | 理由 |
|---|---|---|---|
| 骨（ボーン） | 141 | ボーン（ねじれ骨→ツイストボーン、骨対応表→ボーンマッピング） | スケルトンの関節ノードは実務では「ボーン」。ソース内でも「ボーン」と混在している |
| 姿勢（ポーズ） | 265 | ポーズ（姿勢行列→ボーン行列、完成した姿勢→最終ポーズ） | ボーン全体のトランスフォームの組は「ポーズ」。プレイヤーのしゃがみ姿勢などは対象外 |
| 完成した・完成させる | 26 | 最終ポーズ／ビルド済みのNavMesh など | Final を直訳した表現 |
| 評価（アニメーション） | 79 | ポーズを計算する／サンプリングする | 「骨を評価する」は Evaluate の直訳。日本語の実務では「計算」「サンプリング」 |
| 混ぜる（ブレンド） | 19 | ブレンドする | クリップやポーズの合成は「ブレンド」 |
| 重み（ウェイト） | 42 | ウェイト | ブレンドの効き具合は「ウェイト」 |
| 皮が裂ける | 3 | スキンが破綻する／メッシュが裂ける | スキニングされたメッシュは「スキン」 |
| 仕上げ（LimbIK） | 3 | 最終ポーズを計算する／最終的な手首 | 何を仕上げるのか伝わらない |
| 対応表（ボーンマッピング） | 69 | ボーンマッピング（HumanoidRig） | 用語集の呼び方にそろえる |
| 頼み（リクエスト） | 2 | IKリクエスト | Request の直訳 |
| 拡大率（スケール） | 9 | スケール | Transform のスケール成分は「スケール」 |
| 識別値 | 8 | ID | 造語 |
| 試し値・試し表示 | 3 | プレビュー用の値 | Inspector のプレビュー機能の値 |
| 控える | 7 | 記録する／保存しておく | 口語的で、技術文書では使わない |
| 持ち主 | 6 | 所有者／オーナー | 口語的。他の箇所では「所有者」を使っている |
| 後更新 | 29 | LateUpdateRuntime()（関数名） | 造語。関数名で書くと実装と結び付く |
| 登録名 | 33 | クリップのキー／クリップ名 | 何の名前か伝わらない |
| 受け取り側 | 14 | リスナー／イベントの受信側 | イベントの受け手は「リスナー」 |
| 粒（パーティクル） | 192 | パーティクル | パーティクルを和語に言い換えている |
| 板（ビルボード） | 41 | ビルボード／板ポリゴン／クアッド | 描画用の四角形ポリゴン。ドアの板（バリケード）は対象外 |
| 帯 | 73 | バナー（UI）／リボン（軌跡）／クアッド（太線） | UI・描画の形を指す場合は何の形か伝わらない。VHSの横帯のような自然な使い方は残してよい（要判断） |
| 案内（UI） | 170 | 操作ガイド／ヒント／プロンプト | UI要素を指す場合は「ヒント」「プロンプト」。「操作案内」のような自然な使い方は残してよい（要判断） |
| 部品（コンポーネント） | 67 | コンポーネント／UI要素 | Component を和語に言い換えている |
| 一式（テストのフィクスチャ） | 42 | フィクスチャ／テスト用オブジェクト | テストの準備物は「フィクスチャ」 |
| 確認専用値 | 30 | 表示専用のプロパティ（PropertyFlags::Debug／ReadOnly） | 造語。多くのファイルでは該当するプロパティを登録しておらず、内容も実装と合っていない（1章） |
| 用途指定 | 18 | フラグ（PropertyFlags） | 造語 |
| 利用者 | 15 | ユーザー | 実務では「ユーザー」 |
| 画素 | 57 | ピクセル | 他の箇所の「ピクセル」とそろえる |
| キャンパス（誤字） | 2 | キャンバス／レンダーターゲット | 誤字 |

---

## 3. 該当箇所

種別：コメントは「c」、文字列リテラル（画面表示・ログ）は「s」。

### 骨（ボーン）（141件）


**Component/Animation/LimbIK.cpp**

- [19](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L19) c: @brief 腕の関節とねじれ骨に対応する役割
- [25](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L25) c: 前腕のねじれ骨の役割
- [29](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L29) c: @brief IK の計算と Inspector の表示で使う骨を、指定された腕から選ぶ
- [31](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L31) c: @return 左右の指定に応じた上腕・前腕・手・前腕のねじれ骨の役割
- [152](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L152) c: - この腕の最初の部品か確認し、モデルの役割から腕の骨を取得する。必要な骨が無ければ終了する。
- [159](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L159) c: 目標は受け付けたフレームだけで使うため、骨の割り当てを確認する前に受け付け一覧を空にする。
- [171](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L171) c: ねじれ骨を使うモデルで割り当て先が見つからないと、前腕だけ動いて皮が裂ける。
- [262](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L262) c: - 採用した手首の目標の情報、手首の位置補正のプレビュー、モデルの骨の割り当てを表示する。
- [286](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L286) s: "モデルに保存済みの骨対応表がありません。"

**Component/Animation/LimbIK.h**

- [12](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L12) c: @brief 左右どちらか一方の腕を担当し、優先度が最も高い有効な目標に手首が近づくよう腕の骨の姿勢を補正する

**System/Animation/LimbIKSolver.cpp**

- [32](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L32) c: - 肩から順に回して手首を目標へ近づけ、ねじれ骨に前腕の回転を伝える。
- [66](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L66) c: 肩を中心に上腕から先を回し、肘を新しい位置へ動かす。前腕・手・前腕と一緒に動く骨も子孫として一緒に回る。
- [71](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L71) c: forearm_twist.Lのような骨は上腕の子で前腕の子ではないため、前腕の回転が伝わらない。
- [72](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L72) c: 前腕と同じ回転を掛けないと、その骨に付いた前腕の皮がアニメーションの位置に残り、肘のあたりが裂ける。

**System/Animation/LimbIKSolver.h**

- [8](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L8) c: @brief 手首を目標位置に近づけるため、上腕と前腕の回転を求め、手の向きとともにモデルの骨の姿勢へ反映する
- [17](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L17) c: 前腕の回転を伝えるねじれ骨。無い場合は -1
- [22](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L22) c: @param mesh 骨の親子関係を持つモデル
- [24](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L24) c: @param nodePose 補正する骨の姿勢行列
- [25](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L25) c: @param arm 肩・肘・手首・ねじれ骨のノード番号

**Component/Animation/Animator.cpp**

- [85](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L85) c: - モデル差し替え後の初回評価までは、旧モデルの時刻や骨を公開しない
- [103](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L103) c: - 骨の評価結果が未確定なら終了する
- [104](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L104) c: - 骨のルート空間の行列を、指定された配置でワールド空間に移す
- [120](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L120) c: ゲームの更新中は、前回の骨に現在の体の位置と回転を反映する。
- [128](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L128) c: - 指定の骨をワールド空間に移し、体の水平な正面が求まらない場合は終了する
- [129](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L129) c: - バインド姿勢を基準にした骨の正面を現在の姿勢へ移し、方向を単位ベクトルへそろえる
- [191](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L191) c: - 完成した姿勢に通し番号を割り当て、骨のルート空間からワールドへの変換を記録する
- [198](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L198) c: 後から体が回転・移動しても、評価済みの骨は姿勢を評価した時点の位置に戻せるようにする。

**Component/Animation/Animator.h**

- [22](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L22) c: @brief アニメーションの再生を管理し、再生中のクリップから完成した骨の姿勢を求めるコンポーネント
- [117](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L117) c: @return 現在のモデルの保存済み骨対応表。未保存または読み込めなかった場合は nullptr
- [120](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L120) c: @brief 最後に評価した姿勢から、指定した骨のワールド行列を取得する
- [121](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L121) c: @param nodeName 骨の名前
- [124](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L124) c: @return 指定の骨が評価済みなら true
- [129](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L129) c: @brief 最後に評価した骨の位置と、その骨が向く正面を取得する
- [130](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L130) c: @param nodeName 骨の名前
- [134](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L134) c: @return 指定の骨の位置と正面が求まったなら true

**Component/Animation/IPoseModifier.h**

- [14](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L14) c: モデルの保存済みの骨対応表。未設定なら nullptr
- [20](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L20) c: @brief クリップから作った骨の姿勢に、追加の補正を掛けるインターフェイス
- [28](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L28) c: @brief 評価中の骨の姿勢へ、このコンポーネントが受け持つ補正を掛ける

**Component/Animation/LookAtIK.cpp**

- [27](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.cpp#L27) c: - 対象の骨と目標を視線の計算に渡し、評価中の姿勢を更新する。
- [49](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.cpp#L49) s: "LookAtIK: Head の骨を特定できません。\n"

**Component/Animation/LookAtIK.h**

- [12](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.h#L12) c: モデルの骨対応表から首と頭を探し、指定された目標と可動範囲に合わせて回す。

**Component/Common/SkeletalMeshRenderer.cpp**

- [94](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L94) c: - モデルの版を進め、以前の骨とアップロード済み姿勢の対応を破棄する
- [339](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L339) c: 同じ GameObject の別モデル用の行列を渡すと、骨の番号とスキニング行列の対応が崩れる。
- [377](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L377) c: - 表示中のモデルの骨対応表を編集する欄を表示する
- [414](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L414) s: "骨の役割"
- [434](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L434) s: "対応表の読み込みに失敗しました。モデルの骨名から推測した候補を表示しています。"

**Component/Common/SkeletalMeshRenderer.h**

- [24](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L24) c: @brief 骨の姿勢からスケルタルメッシュの頂点を変形し、描画するコンポーネント
- [107](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L107) c: @brief モデルに対応する骨の役割を Inspector で編集し、保存する

**Component/Enemy/EnemyAnimator.cpp**

- [90](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L90) c: - 敵のアニメーション制御と、骨格を評価する Animator が有効かを調べる
- [401](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L401) c: - 接続中のモデルの対応表から、頭の役割に割り当てられた骨名を得る。
- [402](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L402) c: - 骨名が見つかれば、評価済みの姿勢から頭の位置と正面を取得する。

**Component/Enemy/EnemyAnimator.h**

- [125](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L125) c: 視覚が見た目の顔と同じ方向を見るよう、モデルの骨対応表で Head に割り当てられた骨を使う。
- [129](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L129) c: @param useEvaluatedPlacement true なら骨の評価と同じ時点の配置を使う

**Component/Enemy/WeaponHitbox.cpp**

- [15](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.cpp#L15) s: "追従する骨"
- [29](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.cpp#L29) c: - 子の配置を骨への調整として合成し、攻撃専用の箱をワールド空間に移す
- [30](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.cpp#L30) c: - 骨と同じ姿勢に記録されたクリップ時刻で攻撃区間を確認する
- [41](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.cpp#L41) c: 子の配置は骨に対する調整なので、箱から骨へ変換してから骨のワールド行列を掛ける。

**Component/Enemy/WeaponHitbox.h**

- [9](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.h#L9) c: @brief 子のBoxColliderを親モデルの骨に合わせ、評価済みの一姿勢で攻撃を判定する
- [19](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.h#L19) c: @return 刃の形状と評価済みの骨がそろっていれば true

**Component/Enemy/WeaponSparkEmitter.cpp**

- [92](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L92) c: モデルや評価済みの骨が無く、刃の姿勢が取れない間は、移動量の基準も捨てる。
- [160](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L160) c: - モデルと刃の骨が同じなら前回の頂点を使う
- [161](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L161) c: - 変わっていれば、指定した骨に追従する頂点を集め直す
- [180](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L180) c: - 描画するモデルの頂点と、そのモデルを評価した Animator の骨がそろっていなければ終了する

**Component/Enemy/WeaponSparkEmitter.h**

- [31](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L31) c: @param owner 所有するゲームオブジェクト。同じ GameObject にモデルを持つ SkeletalMeshRenderer と骨を評価する Animator が必要

**Component/Player/PlayerAnimator.cpp**

- [207](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L207) c: ここでは+Zを正面として足元を軸に腰のひねりだけを加える。骨の上下動はカメラに返さない。

**System/Animation/HumanoidRig.cpp**

- [17](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L17) c: @brief 1つの骨の役割に対し、モデル内のどのノードを割り当てるかを判断する条件
- [27](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L27) c: この役割のノードを絞り込むため、祖先として最初に探す骨の役割
- [31](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L31) c: 前腕とねじれ骨が上腕の下で兄弟になるモデルに対応するため、ねじれ骨の基準は上腕にする。

**System/Animation/HumanoidRig.h**

- [9](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L9) c: @brief 「頭」「左前腕」など、人型モデルの骨が担当する役割
- [19](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L19) c: @brief 1つの人型モデルについて、骨の役割とモデル内のノード名を対応付ける
- [26](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L26) c: @brief 指定した骨の役割に、この対応表が登録しているノード名を取得する
- [33](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L33) c: @brief 指定した役割と、モデルのノード階層でその骨を表す名前を対応付ける
- [34](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L34) c: @param bone 左前腕など、骨に割り当てる役割。登録済みならこの役割に対応する名前を置き換える
- [35](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L35) c: @param nodeName その骨を表すノードの元の名前（例：forearm.L）。空文字列を渡すと bone の登録を解除する
- [40](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L40) c: @brief この対応表から、指定した骨の役割とノード名の組を取り除く
- [69](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L69) c: @return この対応表に登録した骨の役割とノード名の組
- [73](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L73) c: 骨の役割ごとに登録したモデル内の元のノード名
- [84](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L84) c: @brief モデルを使う Animator と Inspector が共有する骨の対応表と読み込み結果

**System/Animation/LookAtSolver.cpp**

- [89](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L89) c: - 体の水平な正面が定まらなければ終了する。頭の骨の正面をバインド姿勢から求める。
- [145](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L145) c: @brief 首から頭の順に回すため、各骨の番号と、その骨で回す角度の割合をまとめる
- [148](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L148) c: 回転する骨の番号。負の値は骨がないことを表す
- [149](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L149) c: 残りの角度のうち、この骨が回る割合
- [181](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L181) c: - バインド時のノードの逆行列を掛け、骨の軸がモデルごとに異なっても正面を求められるようにする

**System/Animation/LookAtSolver.h**

- [31](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.h#L31) c: @param mesh 骨の階層を持つモデル
- [33](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.h#L33) c: @param nodePose 補正する骨の姿勢行列

**System/Image/ResourceManager.cpp**

- [50](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L50) c: @brief モデルと同じフォルダ内の骨対応表を読み込み、骨の割り当てと、Inspector に表示する読み込み状態・モデル内で特定できなかった骨名を返す

**System/Mesh/Model/PoseRecord.h**

- [20](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L20) c: @brief 骨の姿勢を評価した時点の配置と再生情報
- [24](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L24) c: シークや再生の切り直しをまたいで骨を補間しないための番号

**System/Mesh/Model/SkeletalMesh.h**

- [172](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L172) c: @return モデルと一緒に公開された骨の対応表と読み込み結果
- [175](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L175) c: @brief モデルが共有する骨の対応表と読み込み結果を差し替える
- [176](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L176) c: @param asset 公開する読み取り専用の骨の対応表と読み込み結果
- [215](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L215) c: モデルが共有する読み取り専用の骨の対応表と読み込み結果

**System/Mesh/Model/TwoBoneIK.cpp**

- [88](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp#L88) c: 長さの無い骨は向きを持たず、余弦定理の分母にもなるため解けない。

**System/Mesh/Model/TwoBoneIK.h**

- [21](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.h#L21) c: @brief 肩・肘・手首の2本の骨で、手首を目標へ届かせる回転を求める（Two Bone IK）
- [23](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.h#L23) c: 骨の長さは変えず、肘を曲げる側はアニメーションの肘と同じ側に保つ。
- [24](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.h#L24) c: モデルや骨の名前には依存しない計算だけなので、単体テストで結果を確かめられる。
- [32](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.h#L32) c: @return 骨の長さが無い、目標や手首を置く位置が肩と重なる（割合0で上腕と前腕が同じ長さの場合など）、値が有限でないなどで向きが定まらず、解けなかった場合はfalse

**tests/AnimationBaselineTests.cpp**

- [226](../tests/AnimationBaselineTests.cpp#L226) c: @brief 基準側からFBXの骨を列挙し、描画側で骨の一部が欠けた場合も検出する
- [229](../tests/AnimationBaselineTests.cpp#L229) c: - サブメッシュ間で重複する骨名をまとめ、骨が無ければ失敗にする
- [231](../tests/AnimationBaselineTests.cpp#L231) c: @return 全サブメッシュのスキニング骨の名前
- [250](../tests/AnimationBaselineTests.cpp#L250) c: @brief ループ境界とフェードを通る再生で、描画済みの全骨と実際に届いた点イベントを保存する
- [252](../tests/AnimationBaselineTests.cpp#L252) c: - 対象のモデルとクリップを読み、骨名と再生開始位置をそろえる
- [298](../tests/AnimationBaselineTests.cpp#L298) c: テストのモデル補正は単位行列。描画済みの骨から配置だけを取り除くとモデル空間になる。

**tests/BreakableTableBehaviourTests.cpp**

- [362](../tests/BreakableTableBehaviourTests.cpp#L362) c: 通常の更新順と同じくAIは前回描画した姿勢を使い、最後に更新した骨を描画する。

**tests/EnemyHeadVisionTests.cpp**

- [48](../tests/EnemyHeadVisionTests.cpp#L48) c: - 首の割り当てを外した場合と、頭を特定できない場合の骨の姿勢を比較する。

**tests/HumanoidRigTests.cpp**

- [37](../tests/HumanoidRigTests.cpp#L37) c: @brief 左右とねじれ骨を含め、配布モデルの全役割を照合する
- [134](../tests/HumanoidRigTests.cpp#L134) c: @brief 実際の Inspector 描画関数が、骨の役割とモデルの候補を表示することを確かめる
- [138](../tests/HumanoidRigTests.cpp#L138) c: @details テスト専用の ImGui コンテキストで骨の役割欄を開き、描画した文字列を読む。
- [157](../tests/HumanoidRigTests.cpp#L157) s: "骨の役割"
- [266](../tests/HumanoidRigTests.cpp#L266) c: @brief 配布モデルの骨の推測、対応表の保存、Animator への受け渡しを確かめる

**tests/LimbIKTests.cpp**

- [58](../tests/LimbIKTests.cpp#L58) c: @brief 腕のIKの結果を確かめるために読み取る、描画後の骨の姿勢
- [72](../tests/LimbIKTests.cpp#L72) c: @param animator Wardenの骨を評価する Animator
- [85](../tests/LimbIKTests.cpp#L85) c: @param animator Wardenの骨を評価する Animator
- [86](../tests/LimbIKTests.cpp#L86) c: @return 読み取った姿勢。位置は各骨の付け根（行列の平行移動の成分）
- [159](../tests/LimbIKTests.cpp#L159) c: @brief 一時的な骨対応表を渡し、配布モデルの保存済み対応表を変更せずに姿勢を評価する
- [165](../tests/LimbIKTests.cpp#L165) c: @param rig 今回の評価だけに使う骨の対応表
- [206](../tests/LimbIKTests.cpp#L206) c: @brief 2つのワールド行列で、骨の向きがどれだけ違うかを度で求める
- [208](../tests/LimbIKTests.cpp#L208) c: 行列の1～3行目は骨のローカルのX・Y・Z軸がワールドでどちらを向くかを表す。
- [312](../tests/LimbIKTests.cpp#L312) c: IKは骨を回すだけなので、関節どうしの距離は変わらない。変わっていれば回転の中心を間違えている。
- [320](../tests/LimbIKTests.cpp#L320) c: @brief 手首をずらすと、骨の長さと肩・頭の位置を保ったまま、手首がずらした分だけ動くことを確かめる
- [335](../tests/LimbIKTests.cpp#L335) c: 腕のIKは肩より先だけを回すため、肩と頭は動かない。動いていれば回す骨の範囲を間違えている。
- [372](../tests/LimbIKTests.cpp#L372) c: 「ねじれの骨のワールド行列 × 前腕のワールド行列の逆」は、ねじれの骨を前腕の空間で表した行列になる。
- [381](../tests/LimbIKTests.cpp#L381) c: この比べ方で掛け忘れを本当に見つけられることを確かめるため、ねじれの骨を使わない設定では行列が変わることも確かめる。
- [458](../tests/LimbIKTests.cpp#L458) c: @brief 骨が見つからない設定では、腕をアニメーションのままにすることを確かめる
- [606](../tests/LimbIKTests.cpp#L606) c: - 区間なしで描画・シークし、無効区間の表示でも刃が骨について動くことを確かめる
- [651](../tests/LimbIKTests.cpp#L651) c: Inspectorの編集が、骨を停止したままでも姿勢と当たり判定へ反映される。
- [705](../tests/LimbIKTests.cpp#L705) c: @brief 複数の更新・影・ビューを挟んでも、姿勢を評価した時刻と骨の配置が対で残ることを確かめる
- [707](../tests/LimbIKTests.cpp#L707) c: - 影、本体、二つ目のビューで同じ通し番号と骨を使い、体を動かした後も古い描画位置を保つ

**tests/SkeletalMeshTests.cpp**

- [29](../tests/SkeletalMeshTests.cpp#L29) c: 骨格の単位（cmかmか）で移動成分の大きさが変わっても同じ基準で比べられるよう、

**tests/TwoBoneIKTests.cpp**

- [97](../tests/TwoBoneIKTests.cpp#L97) c: @brief 計算結果の回転を、TwoBoneIKResultの説明どおりの順で元の骨へ掛ける
- [99](../tests/TwoBoneIKTests.cpp#L99) c: 手順3で骨へ掛けるときと同じ掛け方をして、回転だけから肘と手首が正しい位置へ来るかを確かめるために使う。
- [127](../tests/TwoBoneIKTests.cpp#L127) c: @brief 解けた結果の回転を骨へ掛けたとき、骨の長さが保たれ、結果の位置と一致するかを確かめる
- [149](../tests/TwoBoneIKTests.cpp#L149) c: 回転は骨の向きだけを変えるため、掛けた後も上腕と前腕の長さは元のままでなければならない。
- [157](../tests/TwoBoneIKTests.cpp#L157) c: 骨へ掛けるのは位置ではなく回転なので、回転から求めた位置が結果の位置とずれると、表示される腕が目標から外れる。
- [165](../tests/TwoBoneIKTests.cpp#L165) c: 呼び出し側は、失敗しても結果をそのまま骨へ掛けて姿勢が変わらないことを前提にできる必要がある。
- [196](../tests/TwoBoneIKTests.cpp#L196) c: @brief 届く目標なら、骨の長さを保ったまま手首が目標に重なることを確かめる
- [301](../tests/TwoBoneIKTests.cpp#L301) c: @brief 1を超える割合や有限でない割合は1として扱い、骨より長く伸ばさないことを確かめる
- [370](../tests/TwoBoneIKTests.cpp#L370) c: @brief 乱数で作った多数の腕と目標で、解けた結果がいつも骨の長さを保ち、目標へ届くことを確かめる
- [412](../tests/TwoBoneIKTests.cpp#L412) c: 解けないのは骨の長さが無い・一直線に並ぶなどの特殊な配置だけなので、乱数の配置はほぼすべて解ける。
- [450](../tests/TwoBoneIKTests.cpp#L450) c: @brief Two Bone IKの計算結果を、骨へ回転を掛けた位置で検証する

**tests/WeaponHitboxFixture.h**

- [9](../tests/WeaponHitboxFixture.h#L9) c: @brief 配布シーンの骨・位置・箱の設定でテスト用の判定を取り付ける

### 姿勢（ポーズ）（265件）


**Component/Animation/LimbIK.cpp**

- [51](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L51) c: - 目標を指定したコンポーネントの名前と識別値を控え、最後に指定された目標を姿勢の補正に使えるよう保存する。
- [74](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L74) c: 姿勢を補正する前に指定元のコンポーネントが外されても、識別値と名前は使えるようにする。
- [154](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L154) c: - 目標を指定したコンポーネントが替わった場合は、前回補正した手首の姿勢から新しい目標へ補間する。
- [155](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L155) c: - 手首の位置と向きを計算して姿勢に反映し、次回の切り替えに備えて結果を控える。
- [238](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L238) c: プレビューはゲーム側の目標や補間に使う最後の手首の姿勢を保ったまま、今回表示する姿勢だけを補正する。

**Component/Animation/LimbIK.h**

- [12](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L12) c: @brief 左右どちらか一方の腕を担当し、優先度が最も高い有効な目標に手首が近づくよう腕の骨の姿勢を補正する
- [48](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L48) c: @brief 姿勢の補正で使うため、手首の目標と補正の設定を、受け付けたフレーム番号と指定元の情報とともに記録する
- [81](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L81) c: @param request 姿勢の補正に使う目標と補正の強さ
- [89](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L89) c: 目標の指定元が替わるときや、手首をクリップの姿勢に戻すときの補間時間（秒）

**Component/Animation/LimbIKTypes.h**

- [48](../DirectXFrameworkVer2/Source/Component/Animation/LimbIKTypes.h#L48) c: @brief 腕の姿勢を補正するため、手首の目標位置、手の向き、補正の強さなどをまとめる
- [53](../DirectXFrameworkVer2/Source/Component/Animation/LimbIKTypes.h#L53) c: 位置と向きの基準。姿勢を仕上げるときに UUID から解決する

**System/Animation/LimbIKSolver.cpp**

- [44](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L44) c: ワールド空間で求めた回転を後から姿勢行列へ掛けるため、ルート空間へ戻す行列も用意する。
- [46](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L46) c: 各ノードの姿勢行列の平行移動成分は、そのノードの付け根の位置になる。
- [58](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L58) c: 「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直して、姿勢行列へ後から掛ける

**System/Animation/LimbIKSolver.h**

- [8](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L8) c: @brief 手首を目標位置に近づけるため、上腕と前腕の回転を求め、手の向きとともにモデルの骨の姿勢へ反映する
- [24](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L24) c: @param nodePose 補正する骨の姿勢行列

**Component/Animation/Animator.cpp**

- [23](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L23) c: - 再生設定を登録し、モデルが先に追加されている場合は姿勢の入力を受け取る
- [40](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L40) c: - 入力を登録して以前の姿勢を破棄し、次の評価を新しいモデルの姿勢として区別する
- [129](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L129) c: - バインド姿勢を基準にした骨の正面を現在の姿勢へ移し、方向を単位ベクトルへそろえる
- [159](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L159) c: - クリップからルート空間の姿勢を求め、姿勢補正コンポーネントを順に掛ける
- [191](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L191) c: - 完成した姿勢に通し番号を割り当て、骨のルート空間からワールドへの変換を記録する
- [198](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L198) c: 後から体が回転・移動しても、評価済みの骨は姿勢を評価した時点の位置に戻せるようにする。
- [229](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L229) c: - 所有者から有効な姿勢補正を集める。
- [257](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L257) c: - 切り替え前後の姿勢を区別し、次の後更新で新しい姿勢を計算するようにする
- [268](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L268) c: - 切り替え前後の姿勢を区別し、次の後更新で補間結果を反映する
- [279](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L279) c: - シーク前後の姿勢を区別し、次の後更新で指定位置の姿勢を反映する
- [289](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L289) c: - 再生状態を切り替え、最後に描画した姿勢を保ったまま、切り替え前後を区別する
- [304](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L304) c: 空の登録名はクリップ未選択の初期姿勢を表す。
- [378](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L378) c: - 再生設定を編集し、再生と停止が切り替わった場合は姿勢の連続性を区切る
- [411](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L411) s: "(初期姿勢)"
- [431](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L431) c: - 登録名があればそのクリップに切り替え、登録名がない場合も次の後更新で姿勢を更新する

**Component/Animation/Animator.h**

- [11](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L11) c: @brief モデルの差し替えや配置の編集を、次の姿勢評価へ渡すための値
- [17](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L17) c: 姿勢の計算と描画に使うモデル
- [18](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L18) c: 同じモデルの再読み込みも含めて、以前の姿勢を区別する番号
- [22](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L22) c: @brief アニメーションの再生を管理し、再生中のクリップから完成した骨の姿勢を求めるコンポーネント
- [50](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L50) c: @brief 現在の姿勢から、指定したクリップの動きへ滑らかに切り替える
- [102](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L102) c: @brief 姿勢の計算に使うモデルと配置の更新を受け取る
- [109](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L109) c: @return 最後に評価したノードの姿勢行列。対応するモデルや評価結果がなければ nullptr
- [111](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L111) c: @return 最後の姿勢に結び付いた時刻と配置。未評価なら通し番号は 0
- [113](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L113) c: @return 最後の姿勢を評価したときのモデルからワールド空間への変換
- [115](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L115) c: @return 姿勢を評価できるモデルが登録されているなら true
- [120](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L120) c: @brief 最後に評価した姿勢から、指定した骨のワールド行列を取得する
- [123](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L123) c: @param useEvaluatedPlacement true なら姿勢と一緒に記録した配置、false なら現在の体の配置を使う
- [133](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L133) c: @param useEvaluatedPlacement true なら姿勢と一緒に記録した配置、false なら現在の体の配置を使う
- [141](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L141) c: @brief モデルの入力が有効なら、現在の時刻と補正から姿勢を完成させる
- [142](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L142) c: @param deltaTime 姿勢評価に渡された経過時間（秒）
- [143](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L143) c: @param isRuntime Play の後更新で姿勢を評価している場合は true
- [147](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L147) c: @brief 完成した姿勢に対応する再生時刻・攻撃区間・配置を記録する
- [148](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L148) c: @param mesh 姿勢を評価したモデル
- [157](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L157) c: @brief シークや切り替えの前後で姿勢の連続性を区切る
- [160](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L160) c: @brief 同じ GameObject の姿勢補正を、補正順に適用する
- [161](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L161) c: @param context 補正する姿勢と、評価に使うモデルおよび配置
- [166](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L166) c: モデルの持ち主が外れたら失効する姿勢入力
- [167](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L167) c: 完成したノード空間からモデルのルート空間への姿勢行列
- [168](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L168) c: 最後に評価した姿勢に対応する時刻と配置
- [169](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L169) c: モデル差し替えをまたいで増やす姿勢の通し番号
- [171](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L171) c: 最後の姿勢を作ったモデルの版
- [174](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L174) c: クリップを混ぜたローカル姿勢。毎回の確保を避けるため保持する

**Component/Animation/IPoseModifier.h**

- [9](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L9) c: @brief 姿勢補正を掛けるときに Animator が渡すモデルと評価時点の情報
- [12](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L12) c: ノード空間からモデルのルート空間へ変換する姿勢行列
- [13](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L13) c: 姿勢を評価するモデル
- [16](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L16) c: 姿勢評価に渡された経過時間（秒）
- [17](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L17) c: Play の後更新で姿勢を評価している場合は true
- [20](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L20) c: @brief クリップから作った骨の姿勢に、追加の補正を掛けるインターフェイス
- [28](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L28) c: @brief 評価中の骨の姿勢へ、このコンポーネントが受け持つ補正を掛ける
- [29](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L29) c: @param context 補正する姿勢と、対応するモデルおよび配置

**Component/Animation/LookAtIK.cpp**

- [25](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.cpp#L25) c: - ゲームの時間が進む評価では、このフレームの目標を選ぶ。目標が無ければクリップの姿勢に戻す。
- [27](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.cpp#L27) c: - 対象の骨と目標を視線の計算に渡し、評価中の姿勢を更新する。

**Component/Animation/LookAtIK.h**

- [10](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.h#L10) c: @brief 顔を注目先へ向けるため、アニメーションで作った首と頭の姿勢を補正する
- [46](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.h#L46) c: 最後に選んだ目標。Pause 中の姿勢を作り直すときにも使う

**Component/Common/SkeletalMeshRenderer.cpp**

- [94](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L94) c: - モデルの版を進め、以前の骨とアップロード済み姿勢の対応を破棄する
- [217](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L217) c: - 完成した姿勢の番号を読み、頂点バッファに反映済みであれば終了する
- [218](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L218) c: - 完成した姿勢をスキニングし、姿勢がなければモデルの初期頂点に戻す
- [249](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L249) c: - モデルとシェーダーが使える場合だけ、完成した姿勢を描画用の頂点に反映する
- [296](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L296) c: - 影を落とすモデルに描画対象がある場合だけ、完成した姿勢を本体と共有する頂点に反映する
- [308](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L308) c: 最初に描くパスだけが評価済みの姿勢を頂点に反映し、後続のパスでは頂点を使い回す。
- [321](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L321) c: - 有効な Animator が評価を終えていれば、姿勢を作った時点の配置を使う
- [322](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L322) c: - 初期姿勢と停止した姿勢には、この Renderer の後更新で確定した配置を使う
- [391](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L391) c: Inspector は影と本体の間に動くため、次の更新まではモデルと姿勢の組を保持する。

**Component/Common/SkeletalMeshRenderer.h**

- [24](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L24) c: @brief 骨の姿勢からスケルタルメッシュの頂点を変形し、描画するコンポーネント
- [47](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L47) c: @brief このモデルの姿勢入力を同じ GameObject の Animator に渡す
- [53](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L53) c: @param animator 姿勢の評価元
- [91](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L91) c: @brief 完成した姿勢が前回の転送から変わった場合だけ、描画用頂点を更新する
- [95](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L95) c: @return このモデルの姿勢を求める Animator。接続がなければ nullptr
- [97](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L97) c: @brief 正面補正と配置を、次の姿勢評価の入力として渡す
- [118](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L118) c: Animator が付け直され、同じ番号でも別の姿勢になり得る場合に立てる
- [119](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L119) c: 頂点バッファに反映した姿勢の通し番号。0 は初期姿勢
- [121](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L121) c: 姿勢から変形した描画用頂点

**Component/Enemy/EnemyAnimator.cpp**

- [121](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L121) c: - 直前に評価した姿勢の番号を控え、前の振りと区別する
- [149](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L149) c: @brief 今回の振りで評価した攻撃姿勢だけを返す。標的や刃の形状が消えても読める
- [151](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L151) c: - 最後に評価した姿勢の記録からクリップの時刻を読む
- [256](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L256) c: 最初の1回は前のモーションが無く、読み込み直後の姿勢から補間すると不自然なため即座に切り替える。
- [339](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L339) c: 補間率がほぼ0の間は、首の姿勢を書き換えずアニメーションのまま描画させる。
- [402](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L402) c: - 骨名が見つかれば、評価済みの姿勢から頭の位置と正面を取得する。

**Component/Enemy/EnemyAnimator.h**

- [62](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L62) c: @brief 敵に選んだクリップの再生を指示する。初回はすぐに表示し、以降の切り替えでは姿勢を補間する
- [117](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L117) c: @return 今回の振りで最後に評価した攻撃クリップの時刻情報。該当する姿勢がまだなければ nullptr
- [126](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L126) c: 通常更新中は、前のフレームで評価した姿勢になる。
- [130](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L130) c: @return 頭の割り当てや評価済みの姿勢が無い場合は false

**Component/Enemy/WeaponSparkEmitter.cpp**

- [92](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L92) c: モデルや評価済みの骨が無く、刃の姿勢が取れない間は、移動量の基準も捨てる。
- [93](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L93) c: 古い接点を残すと、次に姿勢が取れたフレームでその間の移動をまとめてこすったとみなしてしまう。

**Component/Enemy/WeaponSparkEmitter.h**

- [16](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L16) c: 毎フレーム姿勢行列で移して最も低い頂点を床との接点とみなす。刃の向きや長さを数値で設定せずに済み、
- [89](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L89) c: @return 刃の姿勢を取得できた場合はtrue。床をこすっているかはmIsTouchingFloorへ入れる
- [129](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L129) c: 直近のフレームで刃の姿勢を取得できたか

**Component/Player/PlayerAnimator.cpp**

- [170](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L170) c: 同じ片道クリップを逆向きにも読めるので、天井で立ち上がりを中断しても姿勢が飛ばない。

**Component/Player/PlayerAnimator.h**

- [29](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L29) c: @brief 保存済みのカプセル底面と立位の目線からモデルの縮尺を求め、待機姿勢から再生を始める

**System/Animation/LookAtSolver.cpp**

- [89](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L89) c: - 体の水平な正面が定まらなければ終了する。頭の骨の正面をバインド姿勢から求める。
- [102](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L102) c: 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
- [109](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L109) c: 首を回すと頭の位置と向きも変わるため、各ボーンを回すたびに最新の姿勢から頭の視線を取り直す。
- [173](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L173) c: 姿勢行列へ後から掛けられるよう、ワールド空間の回転を「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直す。

**System/Animation/LookAtSolver.h**

- [19](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.h#L19) c: @brief バインド姿勢を基準に、ノードのローカル空間で体の正面に当たる軸を求める
- [20](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.h#L20) c: @param mesh バインド姿勢を持つモデル
- [33](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.h#L33) c: @param nodePose 補正する骨の姿勢行列

**System/Animation/TimeCurve.h**

- [11](../DirectXFrameworkVer2/Source/System/Animation/TimeCurve.h#L11) c: {0.60f, 0.35f} は「再生時間が60%に達したとき、元のモーションの35%地点の姿勢を表示するということ
- [16](../DirectXFrameworkVer2/Source/System/Animation/TimeCurve.h#L16) c: 表示する姿勢のクリップ内の位置（0〜1）

**System/Debug/AnimationEventEditor.cpp**

- [144](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L144) c: 置きたい瞬間の姿勢を見ながら追加できるよう、現在の再生位置に置く。最も使うSEの再生を既定にする。
- [245](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L245) c: 動かした時刻はフレームの位置へ合わせ、キーのある姿勢とイベントの時刻をそろえやすくする。
- [295](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L295) c: 再生位置を動かしている間は、このフレームで指定した位置へ線を描き、姿勢の更新を待たずに位置が分かるようにする。
- [345](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L345) c: 選んだイベントの瞬間の姿勢を確かめられるよう、再生位置もそのイベントへ移す。

**System/Debug/AnimationEventEditor.h**

- [13](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L13) c: タイムラインで指定された時刻を呼び出し元へ返し、姿勢のプレビューに使えるようにする。

**System/Mesh/Model/AnimationBlender.cpp**

- [43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L43) c: 補間の途中で切り替えても、直前と同じ重みから始まるため姿勢が飛ばない。
- [177](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L177) c: - 位置の割合を秒数に戻して、イベントの判定や姿勢の計算に渡す
- [204](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L204) c: @brief 描画する姿勢を計算するためのクリップ内の秒数を返す
- [208](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L208) c: - クリップの最後の姿勢を読めるよう、終端の指定は終端の秒数のまま渡す
- [209](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L209) c: @return 姿勢を計算するときに参照するクリップ内の秒数
- [240](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L240) c: 終端を指定した場合も、その位置の姿勢を読めるように秒数をそのまま使う。
- [385](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L385) c: 終端を直接指定したときは、再生時刻が進むまで最後の姿勢を保つ。
- [412](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L412) c: 終端にいる間は、その姿勢を保ち、終端のイベントを再通知しない。
- [474](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L474) c: @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
- [475](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L475) c: @param mesh 姿勢を求めるモデル
- [476](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L476) c: @param localPose ノード番号順のローカル姿勢の格納先
- [504](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L504) c: 1つのクリップだけで姿勢が決まる場合は、混ぜる計算による誤差を出さないようそのまま評価する。
- [508](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L508) c: 時刻の折り返しは AdvanceTrack で処理済み。クリップの終端も姿勢を読む位置として使う。
- [514](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L514) c: 1つ目のクリップの姿勢に重みを掛け、そこへ2つ目以降を重み付きで足し込む。

**System/Mesh/Model/AnimationBlender.h**

- [10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L10) c: @brief 複数のアニメーションクリップの再生時刻と重みを管理し、混ぜ合わせた姿勢を求める
- [13](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L13) c: 補間の途中でさらに切り替えた場合も、その時点の各クリップの重みを引き継いで次の補間を始めるため、姿勢が飛ばない。
- [31](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L31) c: @brief 現在の姿勢から指定秒数かけてクリップを切り替える
- [66](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L66) c: 足運びや姿勢の遷移を、時間ではなく移動距離などの外部の進行量に同期させるために使う。
- [77](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L77) c: @return ためで姿勢が静止していても進む、現在のトラックのカーブ適用前の秒数
- [97](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L97) c: @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
- [98](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L98) c: @param mesh 姿勢を求めるモデル
- [99](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L99) c: @param localPose ノード番号順のローカル姿勢の格納先
- [152](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L152) c: 2つ目以降のクリップの姿勢の作業用。毎フレームの確保を避けるため保持する

**System/Mesh/Model/PoseRecord.h**

- [7](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L7) c: @brief 姿勢を計算したときの現在のクリップ。クリップを再読込しても、姿勢を評価した時点の時刻と区間を保持する
- [20](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L20) c: @brief 骨の姿勢を評価した時点の配置と再生情報
- [23](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L23) c: 0はまだ評価されていない姿勢

**System/Mesh/Model/SkeletalMesh.cpp**

- [86](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L86) c: バインド姿勢はモデル読込後に変わらないため、毎フレームの行列分解を省く。
- [298](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L298) c: ボーンの影響を持たない剛体パーツは、そのままでは姿勢に追従せず取り残されるため、
- [496](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L496) c: @brief 指定時刻における全ノードのローカル姿勢を求める
- [501](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L501) c: チャンネルが存在しないノードには、FBXから読み込んだバインド姿勢を使用する。
- [502](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L502) c: そのチャンネルに無い成分（拡大キーが無いなど）も、バインド姿勢の成分で補う。
- [527](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L527) c: 他のクリップの姿勢と混ぜる場合に備え、成分にもバインド姿勢を入れておく。
- [543](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L543) c: @brief 指定した秒数の姿勢を読み取る
- [547](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L547) c: - 決まった時刻で各ノードの姿勢を読み取る
- [548](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L548) c: @param clip 姿勢を読み取るクリップ。nullptr の場合はバインドポーズ
- [549](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L549) c: @param timeSeconds 姿勢を読み取る時刻（秒）
- [550](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L550) c: @param localPose 読み取った姿勢の格納先
- [586](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L586) c: @brief ローカル姿勢から全ノードの姿勢行列を計算する
- [587](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L587) c: @param localPose ノード番号順のローカル姿勢
- [590](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L590) c: ノードは親が子より前に並ぶため、先頭から順に親の姿勢行列を掛ければ一度の走査で全ノードが求まる。
- [661](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L661) c: 子孫の姿勢行列は「子のローカル行列 × … × 起点ノードの行列」で求めてあるため、
- [736](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L736) c: @brief 姿勢行列から各ボーンのスキニング行列を求める
- [737](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L737) c: @param nodeMatrices 全ノードの姿勢行列

**System/Mesh/Model/SkeletalMesh.h**

- [38](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L38) c: @brief 親ノードから見たノードの姿勢（拡大・回転・移動）
- [40](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L40) c: 行列のままでは回転を正しく混ぜられないため、複数のクリップの姿勢を合成できるよう成分ごとに分けて持つ。
- [63](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L63) c: モデルと同じ座標系の変換をかけないと姿勢が合わないため、モデルの読み込みと同じ設定で読み込む。
- [70](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L70) c: @brief 指定時刻の姿勢をCPUスキニングして描画用頂点を生成する
- [86](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L86) c: クリップ内の秒数として扱い、終端を含めて姿勢を読めるようにする
- [90](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L90) c: @brief 指定時刻の全ノードのローカル姿勢を求める
- [92](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L92) c: 複数のクリップを混ぜる場合は、クリップごとにこの姿勢を求めて合成してからBuildModelPoseへ渡す。
- [94](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L94) c: @param timeSeconds 姿勢を読み取る時刻（秒）
- [95](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L95) c: @param localPose ノード番号順のローカル姿勢の格納先。呼び出し側で持ち回すと毎フレームの確保を避けられる
- [106](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L106) c: @brief ローカル姿勢を親から順に掛け合わせ、全ノードの姿勢行列を求める
- [107](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L107) c: @param localPose SampleLocalPoseで求め、必要に応じて合成したローカル姿勢
- [108](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L108) c: @param nodeMatrices ノード番号順の姿勢行列の格納先。値はノード空間からモデルのルート空間への変換
- [116](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L116) c: @brief 指定時刻の全ノードの姿勢行列を求める
- [122](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L122) c: @param nodeMatrices ノード番号順の姿勢行列の格納先。値はノード空間からモデルのルート空間への変換
- [131](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L131) c: @brief 姿勢行列から、各ボーンが頂点を動かすためのスキニング行列を求める
- [132](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L132) c: @param nodeMatrices EvaluatePoseで求め、必要に応じて書き換えた姿勢行列
- [156](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L156) c: @param nodeMatrices 書き換える姿勢行列
- [183](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L183) c: 手に持った鉈のように1つのボーンへ固定された部位の形を、アニメーション中の姿勢行列だけから復元するために使う。
- [184](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L184) c: 集めた位置へ姿勢行列・GetGlobalInverse・描画のワールド行列の順に掛けると、スキニング結果と同じ位置になる。
- [202](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L202) c: @return バインドポーズでのノードの姿勢行列。範囲外の番号では単位行列
- [204](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L204) c: @return 姿勢行列のルート空間から、描画で使うモデル空間への変換行列
- [254](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L254) c: @brief tick単位の時刻で全ノードのローカル姿勢を求める
- [269](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L269) c: 首などの向きの基準にするバインドポーズの姿勢行列

**System/Mesh/Model/TwoBoneIK.cpp**

- [62](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp#L62) c: その円の上で、アニメーションの肘と同じ側にある点を選ぶことで、肘が逆向きに折れずにアニメーションの姿勢に近いまま手首だけが動く。
- [72](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp#L72) c: 解けなかった場合にそのまま使っても姿勢が変わらないよう、回転なし・アニメーションの位置で初期化しておく。

**tests/AnimationBaselineTests.cpp**

- [128](../tests/AnimationBaselineTests.cpp#L128) c: - 追跡状態から横のプレイヤーへ攻撃し、水平に向き直った直後の姿勢を読む
- [195](../tests/AnimationBaselineTests.cpp#L195) c: @brief 成分の並びを固定し、平行移動と回転を含む姿勢全体を比較可能にする
- [253](../tests/AnimationBaselineTests.cpp#L253) c: - 固定入力で更新し、腕と視線の指定を反映した姿勢を描画する
- [254](../tests/AnimationBaselineTests.cpp#L254) c: - 各フレームの姿勢・体の配置・通知を倍率別のファイルに保存する
- [330](../tests/AnimationBaselineTests.cpp#L330) c: @param renderer 評価済みの攻撃姿勢を描く描画先
- [431](../tests/AnimationBaselineTests.cpp#L431) c: @param renderer 攻撃姿勢の描画先
- [492](../tests/AnimationBaselineTests.cpp#L492) c: 大きな相手でも、区間内の姿勢を一度も描かなければ空振りになる。
- [532](../tests/AnimationBaselineTests.cpp#L532) c: - 対象が残る場合と振り上げ中に消える場合を、描画済みの姿勢を使って比較する
- [533](../tests/AnimationBaselineTests.cpp#L533) c: @param renderer 攻撃姿勢の描画先

**tests/AnimationStartupTests.cpp**

- [74](../tests/AnimationStartupTests.cpp#L74) c: - 最初のゲーム画面を描画し、頭の姿勢が評価されたことと最初の攻撃を確認する

**tests/BreakableTableBehaviourTests.cpp**

- [50](../tests/BreakableTableBehaviourTests.cpp#L50) c: @param draw 姿勢を評価する描画先
- [220](../tests/BreakableTableBehaviourTests.cpp#L220) c: この机は無回転で配置しているため、クォータニオンのwから初期姿勢との角度差を確かめる。
- [308](../tests/BreakableTableBehaviourTests.cpp#L308) c: @param draw 攻撃姿勢の描画先
- [362](../tests/BreakableTableBehaviourTests.cpp#L362) c: 通常の更新順と同じくAIは前回描画した姿勢を使い、最後に更新した骨を描画する。

**tests/LimbIKTests.cpp**

- [58](../tests/LimbIKTests.cpp#L58) c: @brief 腕のIKの結果を確かめるために読み取る、描画後の骨の姿勢
- [71](../tests/LimbIKTests.cpp#L71) c: @brief 最後に評価した姿勢から、ノードのワールド行列を読み取る
- [84](../tests/LimbIKTests.cpp#L84) c: @brief 最後に評価した左腕と頭の姿勢を読み取る
- [86](../tests/LimbIKTests.cpp#L86) c: @return 読み取った姿勢。位置は各骨の付け根（行列の平行移動の成分）
- [120](../tests/LimbIKTests.cpp#L120) c: @brief 腕のIKを指定して1回描画し、その姿勢を読み取る
- [122](../tests/LimbIKTests.cpp#L122) c: 腕の指定は後更新で使われるため、時刻の更新と姿勢の評価の間に渡す。
- [127](../tests/LimbIKTests.cpp#L127) c: @return IKを掛けた後の姿勢
- [144](../tests/LimbIKTests.cpp#L144) c: @brief 腕のIKを指定せずに1回描画し、その姿勢を読み取る
- [147](../tests/LimbIKTests.cpp#L147) c: @return アニメーションのままの姿勢
- [159](../tests/LimbIKTests.cpp#L159) c: @brief 一時的な骨対応表を渡し、配布モデルの保存済み対応表を変更せずに姿勢を評価する
- [161](../tests/LimbIKTests.cpp#L161) c: - クリップの姿勢をコピーし、指定された対応表で左腕の補正を掛ける。
- [234](../tests/LimbIKTests.cpp#L234) c: @brief ねじれボーンと前腕がバインド姿勢からどれだけ異なる回転をしたか求める
- [242](../tests/LimbIKTests.cpp#L242) c: バインド時の相対姿勢を打ち消して、頂点の変形に効く回転の差だけを残す。
- [259](../tests/LimbIKTests.cpp#L259) c: @param renderer 姿勢を確定するための描画に使うRenderer
- [260](../tests/LimbIKTests.cpp#L260) c: @param mesh バインド姿勢を読み取るWardenのモデル
- [305](../tests/LimbIKTests.cpp#L305) c: @brief 上腕と前腕の長さが、アニメーションの姿勢と同じかを確かめる
- [306](../tests/LimbIKTests.cpp#L306) c: @param animated アニメーションのままの姿勢
- [307](../tests/LimbIKTests.cpp#L307) c: @param solved IKを掛けた後の姿勢
- [323](../tests/LimbIKTests.cpp#L323) c: @param animated アニメーションのままの姿勢
- [344](../tests/LimbIKTests.cpp#L344) c: @param animated アニメーションのままの姿勢
- [365](../tests/LimbIKTests.cpp#L365) c: @param animated アニメーションのままの姿勢
- [402](../tests/LimbIKTests.cpp#L402) c: @param animated アニメーションのままの姿勢
- [417](../tests/LimbIKTests.cpp#L417) c: @param animated アニメーションのままの姿勢
- [443](../tests/LimbIKTests.cpp#L443) c: @brief 手首をずらす指定が一度の姿勢評価にだけ適用され、次の評価で指定しなければアニメーションの姿勢に戻ることを確かめる
- [448](../tests/LimbIKTests.cpp#L448) c: @param animated アニメーションのままの姿勢
- [463](../tests/LimbIKTests.cpp#L463) c: @param animated アニメーションのままの姿勢
- [492](../tests/LimbIKTests.cpp#L492) c: @param blade この姿勢での刃元と刃先
- [498](../tests/LimbIKTests.cpp#L498) c: 刃の向きが違う姿勢でも全体が見えるよう、同じ方向から刃の長さを基準に撮る。
- [604](../tests/LimbIKTests.cpp#L604) c: @brief 表示だけの鉈と、最初の姿勢・連続した姿勢で行う相手別の判定を実モデルで確かめる
- [607](../tests/LimbIKTests.cpp#L607) c: - テスト用の区間を作り、振りに入る前の姿勢、同じ番号では接触を返さず、シーク後は現在位置だけを調べる
- [651](../tests/LimbIKTests.cpp#L651) c: Inspectorの編集が、骨を停止したままでも姿勢と当たり判定へ反映される。
- [705](../tests/LimbIKTests.cpp#L705) c: @brief 複数の更新・影・ビューを挟んでも、姿勢を評価した時刻と骨の配置が対で残ることを確かめる
- [827](../tests/LimbIKTests.cpp#L827) c: @brief 腕の補正を描画したあとで Animator を外すと、モデルが初期姿勢に戻ることを確かめる
- [831](../tests/LimbIKTests.cpp#L831) c: - Animator を外し、最初に描画した初期姿勢に戻ることを画素で比較する
- [883](../tests/LimbIKTests.cpp#L883) c: - 別のモデルが追加されても最初のモデルの姿勢を使い、最初の Renderer を外すと次のモデルへ接続する
- [907](../tests/LimbIKTests.cpp#L907) c: ギズモが体を動かしても描画中は同じ姿勢と配置を使い、次の編集用後更新で反映する。
- [940](../tests/LimbIKTests.cpp#L940) c: @brief 通常更新が無い状態でモデルを差し替え、次の描画で停止中のクリップの姿勢が反映されることを確かめる
- [942](../tests/LimbIKTests.cpp#L942) c: - 同じクリップを途中で止め、差し替え先のモデルで期待する鉈の姿勢を描画する
- [944](../tests/LimbIKTests.cpp#L944) c: - Edit・Pause用の更新を通して描画し、鉈が同じ再生位置の姿勢にあることを確認する
- [967](../tests/LimbIKTests.cpp#L967) c: 配置は単位行列。バインド姿勢のままでも通る時刻を選んでいないことを同じ座標系で確認する。
- [1021](../tests/LimbIKTests.cpp#L1021) c: 手首を肘へ寄せ、腕の伸び切ったバインド姿勢でも両方の目標が届く範囲に入るようにする。
- [1026](../tests/LimbIKTests.cpp#L1026) c: 手首の目標を指定した後に基準を動かし、姿勢の評価に基準の移動後の位置が使われることを確認する。
- [1130](../tests/LimbIKTests.cpp#L1130) c: ゲーム側の処理で姿勢が変わらないよう、シーンの更新は最初だけにして、描画コンポーネントを直接呼ぶ。
- [1149](../tests/LimbIKTests.cpp#L1149) c: 姿勢は周りの物に左右されないが、家の中の他の処理と関わらないよう、ステージから離れた場所へ移す。
- [1161](../tests/LimbIKTests.cpp#L1161) c: 自動再生を止め、各テストが指定した時刻の姿勢を読み取れるようにする。
- [1172](../tests/LimbIKTests.cpp#L1172) c: 読み込みに失敗するとバインド姿勢のままでもねじれ差がゼロになり得るため、再生位置も確かめる。
- [1176](../tests/LimbIKTests.cpp#L1176) c: この後の腕の到達距離と補正量は、高い壁に手をつく姿勢を基準にしている。
- [1180](../tests/LimbIKTests.cpp#L1180) c: 腕のIKは、左手を壁についている時刻の姿勢で確かめる。
- [1182](../tests/LimbIKTests.cpp#L1182) c: クリップの長さが変わると別の時刻の姿勢になり、手が壁から離れた場面を確かめてしまうため、実際の再生時刻を確かめる。

**tests/SkeletalMeshTests.cpp**

- [100](../tests/SkeletalMeshTests.cpp#L100) c: @brief クリップ無しで求めた姿勢が、読み込み時に保持したバインドポーズと一致することを確かめる
- [155](../tests/SkeletalMeshTests.cpp#L155) c: 2.5秒＝25tickは長さ20tickで折り返して5tickになり、中間と同じ姿勢になる。
- [175](../tests/SkeletalMeshTests.cpp#L175) c: 終端とその直前で姿勢を分け、正確に最後のキーを読んだか確かめる。
- [247](../tests/SkeletalMeshTests.cpp#L247) c: @brief 鉈のボーンへ固定された頂点を姿勢行列から復元した位置が、CPUスキニングの結果と一致することを確かめる
- [327](../tests/SkeletalMeshTests.cpp#L327) c: @brief AnimationBlenderが混ぜた姿勢を親子で掛け合わせ、EvaluatePoseの結果と比べられる姿勢行列にする
- [328](../tests/SkeletalMeshTests.cpp#L328) c: @param mesh 姿勢を求めるモデル
- [330](../tests/SkeletalMeshTests.cpp#L330) c: @return ノード番号順の姿勢行列
- [353](../tests/SkeletalMeshTests.cpp#L353) c: @brief 1つのクリップだけを再生している間は、EvaluatePoseとまったく同じ姿勢になることを確かめる
- [378](../tests/SkeletalMeshTests.cpp#L378) c: @brief クロスフェードの開始時は前のクリップ、中間では半分ずつ、完了後は新しいクリップの姿勢になることを確かめる
- [465](../tests/SkeletalMeshTests.cpp#L465) c: @brief 補間の途中で切り替えても姿勢が飛ばず、重みを引き継いで次の補間が完了することを確かめる
- [978](../tests/SkeletalMeshTests.cpp#L978) c: @brief スケルタルメッシュの姿勢計算・スキニング・部分木の変換を検証する

**tests/TwoBoneIKTests.cpp**

- [165](../tests/TwoBoneIKTests.cpp#L165) c: 呼び出し側は、失敗しても結果をそのまま骨へ掛けて姿勢が変わらないことを前提にできる必要がある。
- [219](../tests/TwoBoneIKTests.cpp#L219) c: @brief 目標が今の手首と同じなら、腕の姿勢を変えないことを確かめる
- [341](../tests/TwoBoneIKTests.cpp#L341) c: @brief 向きが定まらない入力ではfalseを返し、結果がアニメーションの姿勢のままになることを確かめる
- [398](../tests/TwoBoneIKTests.cpp#L398) c: 解けなかった配置では、結果が元の姿勢のままであることだけを確かめ、位置の確認は行わない。

### 完成した・完成させる（26件）


**Component/Animation/Animator.cpp**

- [191](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L191) c: - 完成した姿勢に通し番号を割り当て、骨のルート空間からワールドへの変換を記録する

**Component/Animation/Animator.h**

- [22](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L22) c: @brief アニメーションの再生を管理し、再生中のクリップから完成した骨の姿勢を求めるコンポーネント
- [141](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L141) c: @brief モデルの入力が有効なら、現在の時刻と補正から姿勢を完成させる
- [147](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L147) c: @brief 完成した姿勢に対応する再生時刻・攻撃区間・配置を記録する
- [167](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L167) c: 完成したノード空間からモデルのルート空間への姿勢行列

**Component/Common/SkeletalMeshRenderer.cpp**

- [217](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L217) c: - 完成した姿勢の番号を読み、頂点バッファに反映済みであれば終了する
- [218](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L218) c: - 完成した姿勢をスキニングし、姿勢がなければモデルの初期頂点に戻す
- [249](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L249) c: - モデルとシェーダーが使える場合だけ、完成した姿勢を描画用の頂点に反映する
- [296](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L296) c: - 影を落とすモデルに描画対象がある場合だけ、完成した姿勢を本体と共有する頂点に反映する

**Component/Common/SkeletalMeshRenderer.h**

- [91](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L91) c: @brief 完成した姿勢が前回の転送から変わった場合だけ、描画用頂点を更新する

**Component/Enemy/WeaponHitbox.cpp**

- [28](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.cpp#L28) c: - 有効な形状と親の完成姿勢がそろっていなければ終了する

**Component/Enemy/WeaponHitbox.h**

- [16](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.h#L16) c: @brief 親の完成姿勢に刃の箱を合わせ、攻撃区間内かどうかを取得する
- [23](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponHitbox.h#L23) c: @brief 刃と同じ完成姿勢から、遮蔽判定を始める胸の位置を求める

**Component/Item/LighterFlameRenderer.h**

- [31](../DirectXFrameworkVer2/Source/Component/Item/LighterFlameRenderer.h#L31) c: @brief 配置確認では完成形、Playでは現在の点火伸長率を返す @return 消火中は0、それ以外は0から1

**Component/NavMesh/NavMeshSurface.cpp**

- [236](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L236) c: 完成したNavMeshのデバッグ表示を作る
- [253](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L253) c: @brief Recast入力形状と完成したNavMeshをデバッグ描画する
- [280](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp#L280) c: 完成したNavMeshポリゴンの輪郭を線分として描画する。

**Component/NavMesh/NavMeshSurface.h**

- [88](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.h#L88) c: 完成したDetour NavMeshからデバッグ描画用バッファを生成する

**Scene/Manager/SceneBuilder.h**

- [47](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.h#L47) c: @brief 完成したシーンを受け取る
- [76](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.h#L76) c: 生成中または完成したシーン。ワーカーの動作中はワーカーだけが触る

**System/Image/ResourceManager.cpp**

- [142](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L142) c: キャッシュがモデルを他のスレッドに返す前に、モデルと対応表を同じ組として完成させる。

**System/NavMesh/NavigationSystem.cpp**

- [895](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L895) c: dtNavMesh:Detourがゲーム実行中に使用する、完成したナビめしゅを保持・管理するクラス
- [1291](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L1291) c: DetourはRecastのポリゴン順を保つため、タイル内の添字を完成メッシュの参照へ変換できる。
- [2181](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp#L2181) c: 完成したheader構造体を、ファイルへバイナリ形式で書き込む

**System/NavMesh/NavigationSystem.h**

- [54](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h#L54) c: Detourが経路探索に使用する実行時の完成したナビメッシュデータ
- [76](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h#L76) c: @brief 障害物ごとのポリゴン番号を、完成したNavMeshのポリゴン参照に変換する

### 評価（アニメーション）（79件）


**Component/Animation/LimbIK.h**

- [82](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L82) c: @param clipHand 評価中のクリップでの手首の位置と向き

**Component/Animation/Animator.cpp**

- [40](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L40) c: - 入力を登録して以前の姿勢を破棄し、次の評価を新しいモデルの姿勢として区別する
- [84](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L84) c: - モデルの持ち主が外れた場合は未評価の記録を返す
- [85](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L85) c: - モデル差し替え後の初回評価までは、旧モデルの時刻や骨を公開しない
- [103](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L103) c: - 骨の評価結果が未確定なら終了する
- [115](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L115) c: 攻撃時刻や描画と同じ配置が必要な呼び出し元には、評価時の変換を使う。
- [160](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L160) c: - 評価時の配置とクリップ時刻を記録する
- [198](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L198) c: 後から体が回転・移動しても、評価済みの骨は姿勢を評価した時点の位置に戻せるようにする。

**Component/Animation/Animator.h**

- [11](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L11) c: @brief モデルの差し替えや配置の編集を、次の姿勢評価へ渡すための値
- [109](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L109) c: @return 最後に評価したノードの姿勢行列。対応するモデルや評価結果がなければ nullptr
- [111](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L111) c: @return 最後の姿勢に結び付いた時刻と配置。未評価なら通し番号は 0
- [113](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L113) c: @return 最後の姿勢を評価したときのモデルからワールド空間への変換
- [115](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L115) c: @return 姿勢を評価できるモデルが登録されているなら true
- [120](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L120) c: @brief 最後に評価した姿勢から、指定した骨のワールド行列を取得する
- [124](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L124) c: @return 指定の骨が評価済みなら true
- [129](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L129) c: @brief 最後に評価した骨の位置と、その骨が向く正面を取得する
- [142](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L142) c: @param deltaTime 姿勢評価に渡された経過時間（秒）
- [143](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L143) c: @param isRuntime Play の後更新で姿勢を評価している場合は true
- [148](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L148) c: @param mesh 姿勢を評価したモデル
- [161](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L161) c: @param context 補正する姿勢と、評価に使うモデルおよび配置
- [168](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L168) c: 最後に評価した姿勢に対応する時刻と配置
- [172](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L172) c: 描画パス間で共有する評価時点の配置

**Component/Animation/IPoseModifier.h**

- [9](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L9) c: @brief 姿勢補正を掛けるときに Animator が渡すモデルと評価時点の情報
- [13](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L13) c: 姿勢を評価するモデル
- [16](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L16) c: 姿勢評価に渡された経過時間（秒）
- [17](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L17) c: Play の後更新で姿勢を評価している場合は true
- [28](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L28) c: @brief 評価中の骨の姿勢へ、このコンポーネントが受け持つ補正を掛ける

**Component/Animation/LookAtIK.cpp**

- [25](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.cpp#L25) c: - ゲームの時間が進む評価では、このフレームの目標を選ぶ。目標が無ければクリップの姿勢に戻す。
- [27](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.cpp#L27) c: - 対象の骨と目標を視線の計算に渡し、評価中の姿勢を更新する。

**Component/Common/SkeletalMeshRenderer.cpp**

- [95](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L95) c: - 登録名からモデルを読み込み、Animator が次の後更新から評価できるよう渡す
- [308](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L308) c: 最初に描くパスだけが評価済みの姿勢を頂点に反映し、後続のパスでは頂点を使い回す。
- [321](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L321) c: - 有効な Animator が評価を終えていれば、姿勢を作った時点の配置を使う
- [348](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L348) c: 停止中や未評価のモデルも、描画途中のギズモで影と本体がずれないよう配置を先に確定する。

**Component/Common/SkeletalMeshRenderer.h**

- [48](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L48) c: @param animator モデルを評価する Animator
- [53](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L53) c: @param animator 姿勢の評価元
- [97](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L97) c: @brief 正面補正と配置を、次の姿勢評価の入力として渡す

**Component/Enemy/EnemyAnimator.cpp**

- [90](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L90) c: - 敵のアニメーション制御と、骨格を評価する Animator が有効かを調べる
- [121](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L121) c: - 直前に評価した姿勢の番号を控え、前の振りと区別する
- [149](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L149) c: @brief 今回の振りで評価した攻撃姿勢だけを返す。標的や刃の形状が消えても読める
- [151](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L151) c: - 最後に評価した姿勢の記録からクリップの時刻を読む
- [402](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L402) c: - 骨名が見つかれば、評価済みの姿勢から頭の位置と正面を取得する。

**Component/Enemy/EnemyAnimator.h**

- [117](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L117) c: @return 今回の振りで最後に評価した攻撃クリップの時刻情報。該当する姿勢がまだなければ nullptr
- [126](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L126) c: 通常更新中は、前のフレームで評価した姿勢になる。
- [129](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L129) c: @param useEvaluatedPlacement true なら骨の評価と同じ時点の配置を使う
- [130](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L130) c: @return 頭の割り当てや評価済みの姿勢が無い場合は false

**Component/Enemy/WeaponSparkEmitter.cpp**

- [92](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L92) c: モデルや評価済みの骨が無く、刃の姿勢が取れない間は、移動量の基準も捨てる。
- [180](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L180) c: - 描画するモデルの頂点と、そのモデルを評価した Animator の骨がそろっていなければ終了する

**Component/Enemy/WeaponSparkEmitter.h**

- [31](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L31) c: @param owner 所有するゲームオブジェクト。同じ GameObject にモデルを持つ SkeletalMeshRenderer と骨を評価する Animator が必要

**System/Mesh/Model/AnimationBlender.cpp**

- [54](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L54) c: ほぼ重みの無いクリップは見た目に影響しないため、切り替え時に破棄して評価の負荷を抑える。
- [349](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L349) c: ループ無効時はクリップ終端で停止し、終端を越えた評価を防止する。
- [489](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L489) c: 重みを持つクリップだけを評価する。補間開始直後の新しいクリップは重みが0になる。
- [504](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L504) c: 1つのクリップだけで姿勢が決まる場合は、混ぜる計算による誤差を出さないようそのまま評価する。

**System/Mesh/Model/AnimationBlender.h**

- [21](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L21) c: 同時に混ぜるクリップの最大数。切り替えを連打されても評価の負荷が増え続けないよう制限する

**System/Mesh/Model/PoseRecord.h**

- [7](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L7) c: @brief 姿勢を計算したときの現在のクリップ。クリップを再読込しても、姿勢を評価した時点の時刻と区間を保持する
- [20](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L20) c: @brief 骨の姿勢を評価した時点の配置と再生情報
- [23](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h#L23) c: 0はまだ評価されていない姿勢

**System/Mesh/Model/SkeletalMesh.cpp**

- [426](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L426) c: @param time 評価時刻（tick）
- [458](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L458) c: @param time 評価時刻（tick）
- [477](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L477) c: @param time 評価時刻（tick）
- [497](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L497) c: @param clip 評価するクリップ。nullptrの場合はバインドポーズ
- [498](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L498) c: @param animationTime 評価時刻（tick）
- [622](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L622) c: @param clip 評価するクリップ。nullptrの場合はバインドポーズ
- [623](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L623) c: @param timeSeconds 評価時刻（秒）

**tests/AnimationBaselineTests.cpp**

- [330](../tests/AnimationBaselineTests.cpp#L330) c: @param renderer 評価済みの攻撃姿勢を描く描画先

**tests/AnimationStartupTests.cpp**

- [74](../tests/AnimationStartupTests.cpp#L74) c: - 最初のゲーム画面を描画し、頭の姿勢が評価されたことと最初の攻撃を確認する

**tests/BreakableTableBehaviourTests.cpp**

- [50](../tests/BreakableTableBehaviourTests.cpp#L50) c: @param draw 姿勢を評価する描画先

**tests/LimbIKTests.cpp**

- [71](../tests/LimbIKTests.cpp#L71) c: @brief 最後に評価した姿勢から、ノードのワールド行列を読み取る
- [72](../tests/LimbIKTests.cpp#L72) c: @param animator Wardenの骨を評価する Animator
- [84](../tests/LimbIKTests.cpp#L84) c: @brief 最後に評価した左腕と頭の姿勢を読み取る
- [85](../tests/LimbIKTests.cpp#L85) c: @param animator Wardenの骨を評価する Animator
- [122](../tests/LimbIKTests.cpp#L122) c: 腕の指定は後更新で使われるため、時刻の更新と姿勢の評価の間に渡す。
- [159](../tests/LimbIKTests.cpp#L159) c: @brief 一時的な骨対応表を渡し、配布モデルの保存済み対応表を変更せずに姿勢を評価する
- [165](../tests/LimbIKTests.cpp#L165) c: @param rig 今回の評価だけに使う骨の対応表
- [443](../tests/LimbIKTests.cpp#L443) c: @brief 手首をずらす指定が一度の姿勢評価にだけ適用され、次の評価で指定しなければアニメーションの姿勢に戻ることを確かめる
- [705](../tests/LimbIKTests.cpp#L705) c: @brief 複数の更新・影・ビューを挟んでも、姿勢を評価した時刻と骨の配置が対で残ることを確かめる
- [878](../tests/LimbIKTests.cpp#L878) c: @brief 腕の指定を後更新で一度消費し、Pause では最後に使った指定を再評価することを確かめる
- [882](../tests/LimbIKTests.cpp#L882) c: - Animator の無効中に評価できなかった指定を、次のフレームで使わないことを確認する
- [1026](../tests/LimbIKTests.cpp#L1026) c: 手首の目標を指定した後に基準を動かし、姿勢の評価に基準の移動後の位置が使われることを確認する。

**tests/SkeletalMeshTests.cpp**

- [329](../tests/SkeletalMeshTests.cpp#L329) c: @param blender 評価する再生状態

### 混ぜる（ブレンド）（19件）


**Component/Animation/Animator.cpp**

- [406](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L406) c: どのクリップがどの重みで混ざっているかを表示し、遷移時間の調整に使う。末尾が現在のクリップ。

**Component/Animation/Animator.h**

- [174](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L174) c: クリップを混ぜたローカル姿勢。毎回の確保を避けるため保持する

**Component/Enemy/WeaponSparkEmitter.h**

- [61](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L61) c: @brief 火花を飛ばす向きの軸を、上と引きずる向きの逆を混ぜて求める

**System/Mesh/Model/AnimationBlender.cpp**

- [474](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L474) c: @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
- [478](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L478) c: 位置と拡大は重み付きの平均、回転は符号をそろえた重み付きの和を正規化して混ぜる（正規化線形補間）。
- [504](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L504) c: 1つのクリップだけで姿勢が決まる場合は、混ぜる計算による誤差を出さないようそのまま評価する。

**System/Mesh/Model/AnimationBlender.h**

- [10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L10) c: @brief 複数のアニメーションクリップの再生時刻と重みを管理し、混ぜ合わせた姿勢を求める
- [21](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L21) c: 同時に混ぜるクリップの最大数。切り替えを連打されても評価の負荷が増え続けないよう制限する
- [84](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L84) c: @return 混ぜているクリップの数。末尾が現在のクリップ
- [97](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L97) c: @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める

**System/Mesh/Model/SkeletalMesh.cpp**

- [527](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L527) c: 他のクリップの姿勢と混ぜる場合に備え、成分にもバインド姿勢を入れておく。

**System/Mesh/Model/SkeletalMesh.h**

- [40](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L40) c: 行列のままでは回転を正しく混ぜられないため、複数のクリップの姿勢を合成できるよう成分ごとに分けて持つ。
- [92](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L92) c: 複数のクリップを混ぜる場合は、クリップごとにこの姿勢を求めて合成してからBuildModelPoseへ渡す。

**tests/SkeletalMeshTests.cpp**

- [327](../tests/SkeletalMeshTests.cpp#L327) c: @brief AnimationBlenderが混ぜた姿勢を親子で掛け合わせ、EvaluatePoseの結果と比べられる姿勢行列にする
- [341](../tests/SkeletalMeshTests.cpp#L341) c: @return 混ぜている全クリップの重みの合計
- [421](../tests/SkeletalMeshTests.cpp#L421) c: @brief 混ぜた回転が2つの回転の中間になり、符号が逆の表現でも遠回りしないことを確かめる
- [446](../tests/SkeletalMeshTests.cpp#L446) c: qと-qは同じ回転なので、どちらの表現を混ぜても0°と90°の中間の45°になる必要がある。
- [503](../tests/SkeletalMeshTests.cpp#L503) c: @brief 切り替えを連打しても、混ぜるクリップの数が上限を超えず、重みの合計が1に保たれることを確かめる

**tests/TwoBoneIKTests.cpp**

- [391](../tests/TwoBoneIKTests.cpp#L391) c: 近すぎて折りたたんでも届かない目標と、遠すぎて届かない目標も混ざるよう、腕の長さと同じくらいの範囲から選ぶ。

### 重み（ウェイト）（42件）


**Component/Animation/Animator.cpp**

- [380](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L380) c: - 各トラックのクリップ名・時刻・重み・速度を表示する
- [406](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L406) c: どのクリップがどの重みで混ざっているかを表示し、遷移時間の調整に使う。末尾が現在のクリップ。
- [410](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L410) s: "%s  重み %.2f  時刻 %.2f  速度 x%.2f"

**Component/Animation/Animator.h**

- [88](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L88) c: @brief 再生中の各クリップの時刻と重みを参照する

**Component/Common/IAnimationEventReceiver.h**

- [19](../DirectXFrameworkVer2/Source/Component/Common/IAnimationEventReceiver.h#L19) c: @param info 発火したイベントと、発火したクリップ・重み

**System/Debug/AnimationEventEditor.cpp**

- [478](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L478) s: "クロスフェード中、このクリップの重みが一番大きくなくてもイベントを発火する。"

**System/Mesh/Model/AnimationBlender.cpp**

- [42](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L42) c: 今この瞬間の各クリップの重みを、新しい補間の出発点として固定する。
- [43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L43) c: 補間の途中で切り替えても、直前と同じ重みから始まるため姿勢が飛ばない。
- [54](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L54) c: ほぼ重みの無いクリップは見た目に影響しないため、切り替え時に破棄して評価の負荷を抑える。
- [55](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L55) c: 重みの合計は1なので、少なくとも1つは破棄されずに残る。
- [57](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L57) c: 新しいクリップの枠を空けるため、上限に達していれば重みの最も小さいクリップから破棄する。
- [65](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L65) c: 破棄した分だけ合計が1を下回るため、残ったクリップの重みの比を保ったまま合計を1へ戻す。
- [110](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L110) c: イベントにはこのフレームの重みを添えるため、時刻を進める前に補間を進めておく。
- [117](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L117) c: 通常のイベントは最も重いクリップからだけ発火させる。重みが等しい場合は、後から再生した新しいクリップを優先する。
- [306](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L306) c: @brief 指定番号のクリップの現在の重みを求める
- [308](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L308) c: @return 重み（0～1）。範囲外では0
- [310](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L310) c: 現在のクリップは進行度に応じて0から1へ増え、それ以外のクリップは補間開始時点の重みの比を保ったまま
- [311](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L311) c: 残りを分け合う。そのため補間中のどの時点でも重みの合計は1になる。
- [346](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L346) c: @param weight このクリップの現在の重み。イベントの通知に含める
- [474](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L474) c: @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
- [478](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L478) c: 位置と拡大は重み付きの平均、回転は符号をそろえた重み付きの和を正規化して混ぜる（正規化線形補間）。
- [489](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L489) c: 重みを持つクリップだけを評価する。補間開始直後の新しいクリップは重みが0になる。
- [514](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L514) c: 1つ目のクリップの姿勢に重みを掛け、そこへ2つ目以降を重み付きで足し込む。
- [551](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L551) c: 重み付きで足した回転は単位長でなくなるため、回転として使えるよう単位長へ戻す。

**System/Mesh/Model/AnimationBlender.h**

- [10](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L10) c: @brief 複数のアニメーションクリップの再生時刻と重みを管理し、混ぜ合わせた姿勢を求める
- [12](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L12) c: クロスフェード中は切り替え前のクリップも再生を続け、重みだけを下げていく。
- [13](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L13) c: 補間の途中でさらに切り替えた場合も、その時点の各クリップの重みを引き継いで次の補間を始めるため、姿勢が飛ばない。
- [15](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L15) c: 指定されたクリップの再生位置と、切り替え中の各クリップの重みを管理する。
- [90](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L90) c: @return 指定番号のクリップの現在の重み。全クリップの合計は1になる。範囲外では0
- [97](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L97) c: @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
- [113](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L113) c: 現在のクロスフェードを始めた時点の重み。現在のクリップ以外で使う
- [132](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L132) c: @param weight このクリップの現在の重み。イベントの通知に含める
- [143](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h#L143) c: @param weight このクリップの現在の重み

**System/Mesh/Model/AnimationEvent.h**

- [23](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L23) c: クロスフェード中に重みが最大でないクリップからも発火させるか。攻撃の当たり判定など、鳴らし漏れると困るイベントに使う
- [54](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L54) c: 発火した時点のクリップの重み（0～1）

**System/Mesh/Model/SkeletalMesh.cpp**

- [299](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L299) c: メッシュを所有するノードを仮想ボーンとして追加し、重み1で結び付ける。

**tests/LimbIKTests.cpp**

- [341](../tests/LimbIKTests.cpp#L341) c: @brief 重みに比例して手首が動くことを確かめる
- [352](../tests/LimbIKTests.cpp#L352) c: 呼ぶ側は重みを0から1へ滑らかに変えて手を伸ばすため、途中の重みでは目標も途中の位置になる必要がある。

**tests/SkeletalMeshTests.cpp**

- [341](../tests/SkeletalMeshTests.cpp#L341) c: @return 混ぜている全クリップの重みの合計
- [465](../tests/SkeletalMeshTests.cpp#L465) c: @brief 補間の途中で切り替えても姿勢が飛ばず、重みを引き継いで次の補間が完了することを確かめる
- [503](../tests/SkeletalMeshTests.cpp#L503) c: @brief 切り替えを連打しても、混ぜるクリップの数が上限を超えず、重みの合計が1に保たれることを確かめる
- [582](../tests/SkeletalMeshTests.cpp#L582) c: @param alwaysFire クロスフェード中に重みが最大でなくても発火させるか

### 皮が裂ける（3件）


**Component/Animation/LimbIK.cpp**

- [171](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L171) c: ねじれ骨を使うモデルで割り当て先が見つからないと、前腕だけ動いて皮が裂ける。

**System/Animation/LimbIKSolver.cpp**

- [72](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L72) c: 前腕と同じ回転を掛けないと、その骨に付いた前腕の皮がアニメーションの位置に残り、肘のあたりが裂ける。

**tests/LimbIKTests.cpp**

- [359](../tests/LimbIKTests.cpp#L359) c: @brief forearm_twist.Lが前腕と一緒に回り、前腕の皮が裂けないことを確かめる

### 仕上げ（LimbIK）（3件）


**Component/Animation/LimbIK.h**

- [93](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L93) c: 最後に仕上げた手首。切り替えの開始点に使う

**Component/Animation/LimbIKTypes.h**

- [53](../DirectXFrameworkVer2/Source/Component/Animation/LimbIKTypes.h#L53) c: 位置と向きの基準。姿勢を仕上げるときに UUID から解決する

**System/Animation/LimbIKSolver.h**

- [21](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.h#L21) c: @brief 腕を目標へ伸ばし、手首の向きを仕上げる

### 対応表（ボーンマッピング）（69件）


**Component/Animation/LimbIK.cpp**

- [286](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L286) s: "モデルに保存済みの骨対応表がありません。"

**Component/Animation/Animator.cpp**

- [67](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L67) c: - 現在接続されているモデルから対応表の読み込み結果を取得する。
- [68](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L68) c: - ファイルから読み込めた場合だけ、モデルが共有する対応表を返す。
- [76](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L76) c: Inspector の推測候補がゲーム中の IK などに使われないよう、保存済みの対応表だけを公開する。

**Component/Animation/Animator.h**

- [117](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L117) c: @return 現在のモデルの保存済み骨対応表。未保存または読み込めなかった場合は nullptr

**Component/Animation/IPoseModifier.h**

- [14](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L14) c: モデルの保存済みの骨対応表。未設定なら nullptr

**Component/Animation/LookAtIK.h**

- [12](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.h#L12) c: モデルの骨対応表から首と頭を探し、指定された目標と可動範囲に合わせて回す。

**Component/Common/SkeletalMeshRenderer.cpp**

- [102](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L102) c: 旧モデルの編集中のノード名を、新しいモデルの対応表として保存できないようにする。
- [377](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L377) c: - 表示中のモデルの骨対応表を編集する欄を表示する
- [409](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L409) c: - 役割ごとにモデルのノードを選び、選択結果は編集中の対応表に入れる。
- [410](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L410) c: - Inspector の保存操作を受けて、編集中の対応表をファイルとモデルに反映する。
- [420](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L420) c: 別の Inspector が保存した対応表を、以前の対応表から作った編集内容で上書きしないようにする。
- [421](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L421) s: "このモデルの対応表が別の Inspector で更新されました。"
- [422](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L422) s: "編集を破棄して保存済みの対応表を表示"
- [434](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L434) s: "対応表の読み込みに失敗しました。モデルの骨名から推測した候補を表示しています。"
- [438](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L438) s: "このモデルには保存済みの対応表がありません。推測した候補を表示しています。"
- [459](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L459) c: 保存済みの対応表は複数の Animator が読むため、Inspector は専用のコピーを編集する。
- [475](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L475) s: "対応表を保存"
- [479](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L479) c: 次の Inspector 描画から全インスタンスが共有する保存済みの対応表を表示する。
- [489](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L489) s: "対応表を保存できませんでした。%s"

**Component/Common/SkeletalMeshRenderer.h**

- [135](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L135) c: 編集中の対応表をファイルに保存できなかった場合は true

**Component/Enemy/EnemyAnimator.cpp**

- [401](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L401) c: - 接続中のモデルの対応表から、頭の役割に割り当てられた骨名を得る。

**Component/Enemy/EnemyAnimator.h**

- [125](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L125) c: 視覚が見た目の顔と同じ方向を見るよう、モデルの骨対応表で Head に割り当てられた骨を使う。

**System/Animation/HumanoidRig.cpp**

- [106](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L106) c: 呼び出し元が未割り当てを判別できるよう、対応表に登録がない役割には nullptr を返す。
- [113](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L113) c: 空のノード名は割り当てを解除する指定として扱い、対応表には空の割り当てを残さない。
- [120](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L120) c: 解除した役割が .rig.json に書き出されないよう、対応表から役割とノード名の組を取り除く。
- [126](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L126) c: モデルのパスが未指定なら、対応表のパスも未指定として空文字列を返す。
- [167](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L167) c: 祖先側の役割から順に調べ、担当するノードを一意に特定できた役割を対応表に登録する。
- [188](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L188) c: 対応表はノード名を保存するため、モデル内の別のノードにも同じ名前があれば登録を見送る。
- [197](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L197) c: - 各行の役割番号とノード名を検証し、役割が重複していなければ読み込み用の対応表に登録する。
- [198](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L198) c: - すべての行を読み込んだら、このオブジェクトが保持する対応表を置き換える。
- [210](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L210) c: 途中の行が不正でも使用中の対応表に影響しないよう、ファイルの割り当ては別の対応表に読み込む。
- [234](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L234) c: - この対応表に登録済みの役割番号とノード名を JSON に変換する。
- [250](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L250) c: 書き込み途中の失敗で既存の対応表を失わないよう、保存先と同じフォルダーに一時ファイルを作る。
- [258](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.cpp#L258) c: 一時ファイルを閉じるまでの書き込みが成功した場合だけ、保存先の対応表を差し替える。

**System/Animation/HumanoidRig.h**

- [26](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L26) c: @brief 指定した骨の役割に、この対応表が登録しているノード名を取得する
- [28](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L28) c: @return 対応表が保持するノード名へのポインタ。役割が未登録なら nullptr
- [40](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L40) c: @brief この対応表から、指定した骨の役割とノード名の組を取り除く
- [46](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L46) c: @brief .rig.json に記録された役割とノード名の組で、この対応表を置き換える
- [48](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L48) c: @return 全件を読み込めたら true。失敗したら false を返し、呼び出し前の対応表を保つ
- [52](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L52) c: @brief この対応表に登録されている役割とノード名の組を .rig.json に保存する
- [58](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L58) c: @brief モデルの拡張子を .rig.json に置き換え、対応表のパスを求める
- [66](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L66) c: @return 担当するノードを1つに絞れた役割と、そのノードの元の名前を登録した対応表
- [69](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L69) c: @return この対応表に登録した骨の役割とノード名の組
- [84](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L84) c: @brief モデルを使う Animator と Inspector が共有する骨の対応表と読み込み結果
- [88](../DirectXFrameworkVer2/Source/System/Animation/HumanoidRig.h#L88) c: 対応表ファイルの読み込み結果

**System/Image/ResourceManager.cpp**

- [50](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L50) c: @brief モデルと同じフォルダ内の骨対応表を読み込み、骨の割り当てと、Inspector に表示する読み込み状態・モデル内で特定できなかった骨名を返す
- [142](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L142) c: キャッシュがモデルを他のスレッドに返す前に、モデルと対応表を同じ組として完成させる。
- [151](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L151) c: - 対応表を .rig.json に書き、保存が成功してから新しい値を公開する。
- [167](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp#L167) c: 以前の対応表を参照中の呼び出し元が、その表を最後まで読み取れるように共有ポインタごと差し替える。

**System/Image/ResourceManager.h**

- [42](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.h#L42) c: @brief モデル横の .rig.json に対応表を保存し、同じモデルを使う全インスタンスへ公開する
- [44](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.h#L44) c: @param rig そのモデルのノード名を使った対応表
- [45](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.h#L45) c: @return ファイルへの保存と共有する対応表の更新が成功した場合は true

**System/Mesh/Model/SkeletalMesh.cpp**

- [149](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L149) c: モデルを読み直すと、以前のノード名の対応表は新しいモデルには使えない。
- [679](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L679) c: FindNodeIndex は同名ノードを1つ返すため、対応表の検証ではモデル全体の出現数を確認する。

**System/Mesh/Model/SkeletalMesh.h**

- [172](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L172) c: @return モデルと一緒に公開された骨の対応表と読み込み結果
- [175](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L175) c: @brief モデルが共有する骨の対応表と読み込み結果を差し替える
- [176](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L176) c: @param asset 公開する読み取り専用の骨の対応表と読み込み結果
- [215](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L215) c: モデルが共有する読み取り専用の骨の対応表と読み込み結果

**tests/HumanoidRigTests.cpp**

- [108](../tests/HumanoidRigTests.cpp#L108) c: @brief Warden と Captive の保存済み対応表を、通常の Renderer と Animator の接続を通して確かめる
- [109](../tests/HumanoidRigTests.cpp#L109) c: @param wardenGuess Warden のモデルを調べて得た対応表
- [110](../tests/HumanoidRigTests.cpp#L110) c: @param captiveGuess Captive のモデルを調べて得た対応表
- [175](../tests/HumanoidRigTests.cpp#L175) c: @param directory 配布アセットの代わりに使う一時モデルと対応表の置き場所
- [177](../tests/HumanoidRigTests.cpp#L177) c: - 対応表ファイルのないモデルに2体の Animator を接続し、推測結果がゲームに公開されないことを確かめる。
- [245](../tests/HumanoidRigTests.cpp#L245) s: "対応表の読み込みに失敗しました"
- [266](../tests/HumanoidRigTests.cpp#L266) c: @brief 配布モデルの骨の推測、対応表の保存、Animator への受け渡しを確かめる

**tests/LimbIKTests.cpp**

- [159](../tests/LimbIKTests.cpp#L159) c: @brief 一時的な骨対応表を渡し、配布モデルの保存済み対応表を変更せずに姿勢を評価する
- [161](../tests/LimbIKTests.cpp#L161) c: - クリップの姿勢をコピーし、指定された対応表で左腕の補正を掛ける。
- [165](../tests/LimbIKTests.cpp#L165) c: @param rig 今回の評価だけに使う骨の対応表

### 頼み（リクエスト）（2件）


**Component/Animation/LimbIK.cpp**

- [69](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L69) s: " の頼みが重なりました。\n"
- [275](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L275) s: "今の頼み: %s / %s / %s / %.2f"

### 拡大率（スケール）（9件）


**Component/Animation/LimbIK.cpp**

- [107](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L107) c: - ワールド空間の変換から、手首の位置と拡大率を除いた回転を取り出す。

**System/Animation/LimbIKSolver.cpp**

- [89](../DirectXFrameworkVer2/Source/System/Animation/LimbIKSolver.cpp#L89) c: モデルの拡大率を取り除き、回転だけを目標のワールド回転に合わせる。

**Component/Environment/BreakableTableBehaviour.cpp**

- [49](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L49) c: 破片の動き。速さは机の拡大率が1のときのメートルの感覚で決め、使うときに机の拡大率を掛ける。
- [166](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L166) c: 破片のモデルは元の机と同じ原点・向きで作られているので、机と同じ位置・回転・拡大率を与えれば、壊れる直前の机とぴったり重なる位置に並ぶ
- [179](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L179) c: 机の拡大率を掛けて、机の大きさと動きの大きさを比例させる
- [259](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L259) c: 速さと同じく、重力も机の拡大率に合わせる。机が大きいほど、同じ見た目の速さで落ちるには大きな重力がいる。

**Component/Environment/BreakableTableBehaviour.h**

- [53](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.h#L53) c: 破片の拡大率（机の拡大率と同じ）。床に置く計算と、動きの大きさに使う

**System/Animation/LookAtSolver.cpp**

- [114](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.cpp#L114) c: モデルの拡大率が掛かっていても向きだけを比べられるよう、単位ベクトルにそろえる。

**System/Animation/LookAtSolver.h**

- [24](../DirectXFrameworkVer2/Source/System/Animation/LookAtSolver.h#L24) c: @return ノードのローカル空間での正面方向。拡大率によっては単位ベクトルにならない

### 識別値（8件）


**Component/Animation/LimbIK.cpp**

- [51](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L51) c: - 目標を指定したコンポーネントの名前と識別値を控え、最後に指定された目標を姿勢の補正に使えるよう保存する。
- [74](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L74) c: 姿勢を補正する前に指定元のコンポーネントが外されても、識別値と名前は使えるようにする。

**Component/Animation/LimbIK.h**

- [51](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L51) c: 受け付けた手首の目標と補正の強さ。指定元は識別値と名前で記録する
- [57](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L57) c: @brief 同じ組の競合が続く間の警告を一度に抑えるため、競合したコンポーネントの識別値と最後に競合したフレーム番号を記録する
- [60](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L60) c: 同じ優先度で競合したコンポーネントの識別値のうち、小さい方
- [61](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L61) c: 同じ優先度で競合したコンポーネントの識別値のうち、大きい方

**Component/Animation/LimbIKTypes.h**

- [59](../DirectXFrameworkVer2/Source/Component/Animation/LimbIKTypes.h#L59) c: 目標を指定したコンポーネント。受け付け時に識別値と表示名を記録する

**Scene/Manager/SceneManager.h**

- [19](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.h#L19) c: 既存のAlphaSceneの識別値を維持し、デバッグ用シーンの整理による番号変更を避ける。

### 試し値・試し表示（3件）


**Component/Animation/LimbIK.h**

- [96](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L96) c: Inspector の試し値を適用するか
- [97](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L97) c: 試し表示の手首のずれ
- [98](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.h#L98) c: 試し表示の補正の強さ

### 控える（7件）


**Component/Animation/LimbIK.cpp**

- [51](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L51) c: - 目標を指定したコンポーネントの名前と識別値を控え、最後に指定された目標を姿勢の補正に使えるよう保存する。
- [155](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L155) c: - 手首の位置と向きを計算して姿勢に反映し、次回の切り替えに備えて結果を控える。

**AI/AreaAwarenessMap.cpp**

- [171](../DirectXFrameworkVer2/Source/AI/AreaAwarenessMap.cpp#L171) c: 隣接の並び順で広がり方が偏る。広げる前の値を控えておき、すべての隣接の流量を同じ時点の値から求める。

**AI/AreaAwarenessMap.h**

- [191](../DirectXFrameworkVer2/Source/AI/AreaAwarenessMap.h#L191) c: 存在確率を広げる前の値の控え。全隣接の流量を同じ時点の値から求めるために使い、毎回確保し直さないよう持ち続ける

**Component/Enemy/EnemyAnimator.cpp**

- [121](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L121) c: - 直前に評価した姿勢の番号を控え、前の振りと区別する
- [152](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L152) c: - 振り始めに控えた記録、ループ中、攻撃以外のクリップを除き、今回の振りの時刻情報を返す

**System/Mesh/Model/AnimationBlender.cpp**

- [38](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L38) c: 下で古いクリップを破棄すると末尾が別のクリップになり得るため、引き継ぐ設定を先に控える。

### 持ち主（6件）


**Component/Animation/Animator.cpp**

- [31](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L31) c: モデルの持ち主が先に付いたときも入力を受け取れるよう、追加時に接続する。
- [84](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L84) c: - モデルの持ち主が外れた場合は未評価の記録を返す

**Component/Animation/Animator.h**

- [103](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L103) c: @param source モデルの持ち主が管理する入力。持ち主が外れたら参照を失効させる
- [166](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L166) c: モデルの持ち主が外れたら失効する姿勢入力

**Component/Common/SkeletalMeshRenderer.cpp**

- [161](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L161) c: - モデルの持ち主が外れて接続が空いた場合は、同じ GameObject の Animator へ入力を渡す

**Component/Enemy/EnemyVision.cpp**

- [68](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L68) c: 光の当たり具合はマーカーと同じ子に付いているため、見つけたマーカーの持ち主から取る。

### 後更新（29件）


**Component/Animation/Animator.cpp**

- [257](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L257) c: - 切り替え前後の姿勢を区別し、次の後更新で新しい姿勢を計算するようにする
- [268](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L268) c: - 切り替え前後の姿勢を区別し、次の後更新で補間結果を反映する
- [279](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L279) c: - シーク前後の姿勢を区別し、次の後更新で指定位置の姿勢を反映する
- [431](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L431) c: - 登録名があればそのクリップに切り替え、登録名がない場合も次の後更新で姿勢を更新する

**Component/Animation/Animator.h**

- [143](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L143) c: @param isRuntime Play の後更新で姿勢を評価している場合は true

**Component/Animation/IPoseModifier.h**

- [17](../DirectXFrameworkVer2/Source/Component/Animation/IPoseModifier.h#L17) c: Play の後更新で姿勢を評価している場合は true

**Component/Animation/LookAtIK.h**

- [36](../DirectXFrameworkVer2/Source/Component/Animation/LookAtIK.h#L36) c: @brief 後更新で使う視線の目標を、受け付けたフレーム番号・見る位置・補正の強さで記録する

**Component/Common/SkeletalMeshRenderer.cpp**

- [95](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L95) c: - 登録名からモデルを読み込み、Animator が次の後更新から評価できるよう渡す
- [162](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L162) c: - 新しいモデルの選択が予約されていれば、後更新に間に合うように読み込む
- [322](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L322) c: - 初期姿勢と停止した姿勢には、この Renderer の後更新で確定した配置を使う
- [541](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L541) c: - 描画プロパティを復元し、次の後更新で使う配置を更新する

**Component/Common/SkeletalMeshRenderer.h**

- [120](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L120) c: 後更新で確定した描画の配置

**GameObject/Base/GameObject.h**

- [244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L244) c: @brief シーン全体の通常更新の後、有効なComponentを更新順に後更新する
- [254](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L254) c: @brief シーン全体の編集用更新の後、有効なComponentを更新順に後更新する

**Scene/Base/Scene.cpp**

- [175](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L175) c: - 全GameObjectの編集用更新後に後更新を行い、最後に破棄予定のGameObjectを解放する
- [198](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L198) c: - 全GameObjectの通常更新後に後更新を行い、最後に破棄予定のGameObjectを解放する
- [209](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L209) c: 別のGameObjectの更新結果も使えるよう、通常更新を全員分終えてから後更新する。
- [215](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L215) c: このフレームで破棄予定になったGameObjectは、後更新中に状態を確認できるよう最後に解放する。
- [232](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L232) c: - 全GameObjectを編集用に更新してから、経過時間0で後更新する
- [233](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L233) c: - 後更新まで終えたら破棄予定のGameObjectを解放する

**tests/EditorStateTests.cpp**

- [117](../tests/EditorStateTests.cpp#L117) c: @brief 実際のSceneを使って後更新の順番と経過時間を確認する
- [119](../tests/EditorStateTests.cpp#L119) c: - EditとPauseで、すべての編集用更新の後に後更新が来ることを調べる
- [130](../tests/EditorStateTests.cpp#L130) c: 追加順を逆にして、後更新もComponentの更新順で呼ばれるか確かめる。

**tests/LimbIKTests.cpp**

- [122](../tests/LimbIKTests.cpp#L122) c: 腕の指定は後更新で使われるため、時刻の更新と姿勢の評価の間に渡す。
- [878](../tests/LimbIKTests.cpp#L878) c: @brief 腕の指定を後更新で一度消費し、Pause では最後に使った指定を再評価することを確かめる
- [881](../tests/LimbIKTests.cpp#L881) c: - Pause の後更新で時刻と補正を保持し、編集で変えた配置だけを反映する
- [907](../tests/LimbIKTests.cpp#L907) c: ギズモが体を動かしても描画中は同じ姿勢と配置を使い、次の編集用後更新で反映する。
- [983](../tests/LimbIKTests.cpp#L983) c: - 左右の目標を作り、カメラなどの基準を後更新の位置と向きで解決する。

**tests/PlayerBodyTests.cpp**

- [201](../tests/PlayerBodyTests.cpp#L201) c: 体の配置を決めてから後更新を呼び、そのフレームで描画する姿勢を確定する。

### 登録名（33件）


**Component/Animation/Animator.cpp**

- [256](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L256) c: - 登録名を保存し、クリップの先頭を指定の倍率で再生するよう設定する
- [267](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L267) c: - 切り替え先の登録名を保存し、指定した秒数でクリップ間の補間を始める
- [299](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L299) c: - 登録名が空ならクリップ未選択として nullptr を返す
- [300](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L300) c: - 登録名からファイルのパスを求めて共有クリップを取得し、読み込みに失敗した場合は登録名を出力する
- [304](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L304) c: 空の登録名はクリップ未選択の初期姿勢を表す。
- [420](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L420) c: - シーンで選択したクリップの登録名を保存する
- [431](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L431) c: - 登録名があればそのクリップに切り替え、登録名がない場合も次の後更新で姿勢を更新する

**Component/Animation/Animator.h**

- [45](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L45) c: @param key クリップの登録名
- [51](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L51) c: @param key 切り替え先のクリップの登録名
- [82](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L82) c: @brief 登録名から、複数のキャラクターで共有できるクリップを取得する
- [83](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L83) c: @param key クリップの登録名
- [176](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L176) c: 保存とInspectorで選択したクリップの登録名

**Component/Base/Component.h**

- [14](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L14) c: 保存名とFactoryの登録名を同じ型名から取得する。

**Component/Common/SkeletalMeshRenderer.cpp**

- [95](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L95) c: - 登録名からモデルを読み込み、Animator が次の後更新から評価できるよう渡す
- [529](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L529) c: - モデルの登録名を追加する

**Component/Common/SkeletalMeshRenderer.h**

- [132](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L132) c: 描画中に変更されたモデルの登録名。次回更新で適用する

**Component/Enemy/EnemyAnimator.cpp**

- [57](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L57) c: - 保存されたクリップの登録名や再生速度などを復元する
- [58](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L58) c: - 復元した登録名でクリップをあらかじめ読み込む
- [105](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L105) c: - 速度と登録名が有効なら攻撃クリップを読み、長さが有限で正かを確かめる
- [137](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L137) c: - 再生中のクリップの登録名が攻撃用の登録名と一致するかを返す
- [250](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L250) c: - 再生を開始し、次の更新で同じクリップを選び直さないよう登録名を覚える

**Component/Enemy/EnemyAnimator.h**

- [64](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L64) c: @param key 再生するクリップの登録名
- [119](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L119) c: @return 敵が最後に再生を指示したクリップの登録名

**Component/Enemy/EnemyPeekPlanner.h**

- [29](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.h#L29) c: 再生するクリップの登録名。空の枠は使わない

**System/Asset/AssetPreloadUtility.h**

- [14](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.h#L14) c: @brief 登録名で指定したアニメーションクリップを1つ、共有キャッシュへ読み込む
- [18](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.h#L18) c: @param animationKey 読み込むクリップの登録名
- [23](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.h#L23) c: @brief 登録名で指定したアニメーションクリップを、まとめて共有キャッシュへ読み込む
- [26](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.h#L26) c: @param animationKeys 読み込むクリップの登録名。コンポーネントのメンバを指したまま渡せるよう、ポインタで受け取る

**System/Asset/AssetRegistry.cpp**

- [94](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L94) c: @param name 取得するアセットの登録名
- [191](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L191) c: @param name 取得するモデルの登録名

**tests/AnimationBaselineTests.cpp**

- [228](../tests/AnimationBaselineTests.cpp#L228) c: - 描画に使う登録名から元のFBXを開く
- [230](../tests/AnimationBaselineTests.cpp#L230) c: @param model メッシュの登録名

**tests/PlayerBodyTests.cpp**

- [128](../tests/PlayerBodyTests.cpp#L128) c: 各入力変更後に本番と同じ順に更新し、再生コンポーネントに設定されたクリップの登録名を検査する。

### 受け取り側（14件）


**Component/Animation/Animator.cpp**

- [319](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L319) c: - 通過したイベントを同じ GameObject の受け取り側へ通知する
- [338](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L338) c: - 通過したイベントがなければ、受け取り側を探さずに終了する
- [339](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L339) c: - 所有者からコンポーネントの更新順に受け取り側を集め、イベントごとにその順で通知する
- [346](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L346) c: 受け取り側のポインタを保持すると、Componentが削除されたときに無効なポインタが残るため、発火したフレームごとに探し直す。

**Component/Animation/Animator.h**

- [164](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L164) c: @brief 今回の再生更新で通過したイベントを同じ GameObject の受け取り側へ通知する

**Component/Common/SkeletalMeshRenderer.cpp**

- [199](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L199) c: 受け取り側へは通知せず、SEだけを位置に関係なく直接鳴らす。

**System/Debug/AnimationEventEditor.cpp**

- [420](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L420) c: 受け取り側が名前で処理を選ぶため、よく使う名前はボタンで入れて綴りの誤りを防ぐ。

**System/Mesh/Model/AnimationBlender.cpp**

- [465](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L465) c: 一覧は時刻順とは限らないため、1フレームで複数のイベントを通過したときも受け取り側が時刻順に処理できるよう並べ直す。

**System/Mesh/Model/AnimationEvent.h**

- [13](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L13) c: 足音などのイベントでは、再生が指定時刻を通過すると、Animatorが同じGameObjectの受け取り側へ通知する。
- [14](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L14) c: UnityのAnimationEventに合わせてイベント名と文字列・小数・整数の引数を持ち、引数の意味はイベント名ごとに受け取り側が決める。
- [19](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L19) c: 受け取り側が処理を選ぶための名前（"PlaySE"など）
- [41](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L41) c: 足が床に着いた瞬間を表すイベントの名前。鳴らす音は、移動状態などを知っている受け取り側（EnemyMoverなど）が決める
- [44](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L44) c: 振り下ろした刃物が相手に当たった瞬間を表すイベントの名前。斬った相手は受け取り側（EnemyAttackのChop Target）が決める
- [48](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L48) c: @brief 再生中に通過したイベントを、どのクリップから発火したかと一緒に受け取り側へ渡す情報

### 粒（パーティクル）（192件）


**DirectXFrameworkVer2/Shader/ParticleSoftPixelShader.hlsl**

- [6](../DirectXFrameworkVer2/Shader/ParticleSoftPixelShader.hlsl#L6) c: @return 乗算済みアルファの色。合成はONE / INV_SRC_ALPHAで、加算の粒はalphaが0になる

**DirectXFrameworkVer2/Shader/ParticleStreakPixelShader.hlsl**

- [6](../DirectXFrameworkVer2/Shader/ParticleStreakPixelShader.hlsl#L6) c: @return 乗算済みアルファの色。合成はONE / INV_SRC_ALPHAで、加算の粒はalphaが0になる

**DirectXFrameworkVer2/Shader/ParticleTexturePixelShader.hlsl**

- [9](../DirectXFrameworkVer2/Shader/ParticleTexturePixelShader.hlsl#L9) c: @return 乗算済みアルファの色。合成はONE / INV_SRC_ALPHAで、加算の粒はalphaが0になる

**DirectXFrameworkVer2/Shader/PostProcess/PostProcessPixelShader.hlsl**

- [149](../DirectXFrameworkVer2/Shader/PostProcess/PostProcessPixelShader.hlsl#L149) c: ぼかしの後に重ねるため、ノイズの粒はぼけずに残り、映像の質感を保てる。

**DirectXFrameworkVer2/Shader/PostProcess/VHS.hlsli**

- [95](../DirectXFrameworkVer2/Shader/PostProcess/VHS.hlsli#L95) c: ピクセル位置と時間フレームを乱数の種にし、静止画ではなく時間とともに変わる粒状ノイズにする。

**DirectXFrameworkVer2/Shader/PostProcess/VisionBlur.hlsli**

- [47](../DirectXFrameworkVer2/Shader/PostProcess/VisionBlur.hlsli#L47) c: 隣のピクセルと並びをずらしてそのずれを細かい粒に分散させ、VHSのノイズになじませる。

**DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl**

- [12](../DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl#L12) c: @brief 画面の粒と更新フレームから砂嵐を決定し、同じ時刻の再描画では模様を変えない
- [13](../DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl#L13) c: @param cell 画面上の粒の位置
- [39](../DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl#L39) c: 粒の切り替えと走査線を別周期にし、単に静止画像が移動している印象を避ける。

**DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl**

- [54](../DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl#L54) c: 画素ごとに円盤を回し、同じ模様の繰り返しを磨りガラスの細かな粒へ置き換える。

**Component/Common/BloodEmitter.cpp**

- [16](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.cpp#L16) c: 1回の攻撃で出す粒の数の上限。Inspectorの誤入力で一度に大量の粒を作らないようにする。

**Component/Common/BloodEmitter.h**

- [27](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.h#L27) c: 粒の動きと見た目は名前で選ぶParticleEffect（BloodSplatter・BloodSpurt・BloodMist）に任せる。見た目はParticleSceneで調整して保存する。
- [46](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.h#L46) c: 粒は使い捨ての発生元（ParticleEmitter::SpawnBurst）に持たせるため、出るのは次のフレームになる。
- [129](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.h#L129) c: 1回の攻撃で出す血しぶきの粒の数
- [131](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.h#L131) c: 1回の攻撃で出す血の霧の粒の数

**Component/Common/ParticleEmitter.cpp**

- [20](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L20) c: 処理落ちやEdit中のギズモ操作で大きく動いたフレームでも、粒が塊で大量に出ないよう、1フレームに出す数の上限とする。
- [22](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L22) c: 同時に存在できる粒の数の上限。Inspectorの誤入力で巨大な領域を確保しないようにする。
- [26](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L26) c: 発生元からこの距離より下の床は、粒が届く前に寿命が尽きるとみなして探さない。
- [68](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L68) c: 使い捨ての発生元は、粒が残っている間に消すと飛んでいる途中の粒まで消えるため、全て消えてから破棄する。
- [83](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L83) c: Pause中もここが呼ばれるが、ゲームの時間が止まっているので粒も止めたままにする。
- [125](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L125) c: @brief 発生元の移動と粒子の寿命を進め、経過時間がなければ発生の端数も保持する
- [127](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L127) c: @param allowEmission 新しい粒の発生を許すか
- [136](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L136) c: 新しい粒より先に既存の粒を動かし、出たフレームの粒が1フレーム分進んだ位置から始まらないようにする。
- [193](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L193) c: 床の高さはまとめて出す粒で共通にし、粒ごとにレイを飛ばさずに済ませる。
- [201](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L201) c: このフレームに発生元が通った線分上へ散らし、速く動く発生元やフレームレートが低い場合でも粒が1点から塊で出ないようにする。
- [205](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L205) c: 全方向の円錐から向きを選び、半径は体積で一様になるよう乱数の3乗根を掛けて、球の中心に粒が集まらないようにする。
- [228](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L228) c: 始点の高さを床にすると、粒が落ち始めた瞬間に空中の面で止まるため、包んでいるColliderを外してその下の床を探し直す。
- [229](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L229) c: 流しの上で落ちた粒は流しの中へ隠れ、流しの外まで飛んだ粒は部屋の床に残る。
- [258](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L258) c: 名前に使えない文字が入っていて設定を取得できない場合は、待っても粒は出ないため終わったものとして扱う。
- [267](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L267) c: 止めてあるか、時間・移動距離・一定間隔のどれでも新しく出さない設定なら、これ以上粒は増えない。
- [297](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp#L297) c: 作った直後に出すと、加わる前に呼ばれるStartRuntimeが粒を捨ててしまうため、出すのはPlayに任せる。

**Component/Common/ParticleEmitter.h**

- [13](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L13) c: 粒の動きと見た目は名前で選ぶParticleEffect（assets/Data/Particle）に任せ、このComponentは
- [16](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L16) c: PreviewInEditを有効にするとEdit中も粒を出し続け、Playせずに見た目を調整できる。
- [30](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L30) c: @brief Edit中のプレビューの粒を捨て、PlayOnStartなら発生を始める
- [33](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L33) c: @brief 前回のプレビューやPlayの粒と発生の記録を捨てる
- [35](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L35) c: @brief PreviewInEditが有効な間だけ、Edit中も粒を出して動かす。Pause中はゲームの時間に合わせて止める
- [43](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L43) c: @brief 時間と移動距離による発生を始め、Burst Countの粒をまとめて出す
- [45](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L45) c: @brief 新しい粒の発生を止める。出ている粒は寿命まで残す
- [50](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L50) c: @brief 今の位置と向きから指定数の粒をまとめて出す。Playしていなくても出す
- [51](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L51) c: @param count 出す粒の数
- [55](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L55) c: @brief 出ている粒をすべて消す
- [60](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L60) c: @brief 使う設定を名前で変える。次の更新で読み込み、出ている粒の見た目も新しい設定になる
- [64](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L64) c: @brief 指定した位置から粒を1回まとめて出し、全て消えたら自分ごと消える使い捨ての発生元を作る
- [66](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L66) c: 割れた瓶のように、粒を出したいGameObject自体がすぐ消える場面で使う。発生元に粒を持たせると一緒に消えてしまうため、
- [67](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L67) c: 粒だけを持つ別のGameObjectを作る。Play中に作ったGameObjectは次のシーンの更新で加わるため、粒が出るのは次のフレームになる。
- [69](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L69) c: @param position 粒を出す位置（ワールド座標）
- [70](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L70) c: @param direction 粒を飛ばす向きの軸（ワールド空間）。設定のSpread Angleでばらつく
- [71](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L71) c: @param count まとめて出す粒の数
- [86](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L86) c: @brief 設定名が変わっていればParticleEffectLibraryから取得し直し、粒の上限数も設定値へ合わせる
- [90](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L90) c: @brief 粒を動かし、許可されていれば時間・移動距離・一定間隔の分だけ新しい粒を出す
- [92](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L92) c: @param allowEmission 新しい粒を出してよいか。止めている間も出ている粒は動かす
- [97](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L97) c: @brief 指定数の粒を、このフレームの移動線分上と発生範囲の中へ散らして出す
- [98](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L98) c: @param count 出す粒の数
- [101](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L101) c: @param velocity 発生元の速度。Inherit Velocityを掛けて粒へ引き継ぐ
- [112](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L112) c: @brief 粒と発生の記録を捨て、次のフレームを最初のフレームとして扱う
- [116](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L116) c: @brief もう新しい粒を出さず、出した粒も全て消えたかを調べる
- [117](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L117) c: @return 一度以上粒を出し、全て消え、これ以上出す設定も無い場合はtrue。設定を読み込めない場合も、粒を出せないためtrue
- [124](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L124) c: Edit中も粒を出し続けるか。見た目の調整用で、ゲーム本編の発生元では無効にする
- [125](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L125) c: 1秒あたりに出す粒の平均数
- [126](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L126) c: 発生元が1単位動くごとに出す粒の平均数
- [127](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L127) c: Play時と一定間隔ごとにまとめて出す粒の数
- [130](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L130) c: 粒を飛ばす向きの軸（ローカル空間）。Transformの回転に合わせて向きを変える
- [131](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L131) c: 発生元の速度を粒へ引き継ぐ割合。負の値にすると進む向きと逆へ流れる
- [132](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L132) c: 同時に存在できる粒の数
- [133](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L133) c: Play中、粒を出し終えて全て消えたらGameObjectごと破棄するか。使い捨ての発生元で使う
- [135](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L135) c: 粒を出すのは作った次のフレームで、その間に相手が消えても無効なポインタを使わないよう、UUIDで持つ。
- [144](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L144) c: 時間と移動距離から求めた、まだ出していない粒の端数
- [148](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L148) c: 一度でも粒を出したか。出す前に「全て消えた」と判断して破棄しないために使う
- [149](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L149) c: Inspectorで確認する、現在存在する粒の数

**Component/Enemy/WeaponSparkEmitter.cpp**

- [85](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L85) c: 新しい粒より先に既存の粒を動かし、出たフレームの粒が1フレーム分進んだ位置から始まらないようにする。

**Component/Enemy/WeaponSparkEmitter.h**

- [21](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L21) c: このComponentが決めるのは「いつ・どこから・どの向きへ」だけで、粒の動きと見た目は
- [35](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L35) c: @brief 前回のPlayの粒と接点の記録を捨て、刃の頂点を読み込み直す

**Component/Environment/CurtainRenderer.cpp**

- [258](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp#L258) c: 粒子ごとに一度だけ布の向きの変化を求め、同じ粒子を共有する頂点で使い回す。

**Component/Environment/CurtainRenderer.h**

- [18](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.h#L18) c: モデルの頂点から粒子を作り、計算結果を毎フレーム動的頂点バッファへ書き込む。
- [49](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.h#L49) c: @brief モデルを読み込み、粒子と描画資源を作る。モデルが変わった場合は作り直す
- [55](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.h#L55) c: @brief 粒子の位置と向きを、表裏の頂点へ書き込んでGPUへ送る
- [66](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.h#L66) c: 粒子1個の質量。重いほど風に押されにくい

**Component/Environment/WindowGlassRenderer.h**

- [31](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L31) c: 読み取り位置を画素ごとに回転させる強さ。0で回転せず、大きいほど細かな粒が目立つ。

**Component/Item/BottleItem.h**

- [117](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.h#L117) c: 瓶のGameObjectは割れた直後に破棄されるため、粒は瓶に持たせず、使い捨ての発生元を別に作って出す。

**Scene/ParticleScene.h**

- [8](../DirectXFrameworkVer2/Source/Scene/ParticleScene.h#L8) c: ParticleEmitterはEdit中も粒を出し続けるため、Inspectorで値を変えながらその場で見た目を確かめられる。

**System/Physics/ClothSimulation.cpp**

- [19](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L19) c: 1つの粒子につながるバネの最大数。格子の内側の粒子で縦横と斜めが8本、1つ飛ばしが4本になる。
- [39](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L39) c: モデルは面の角ごとに頂点が分かれているので、同じ位置の頂点を1つの粒子にまとめる。
- [72](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L72) c: 各段の粒子数がそろっていなければ格子にならず、隣の粒子を決められない。
- [106](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L106) c: @brief 2つの粒子の間へ、初期形状の距離を自然長とするバネを張る
- [129](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L129) c: 1つ飛ばしのバネで折れ曲がりを抑える。粒子が少ない布では、これが無いと格子の線で鋭く折れる。
- [207](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L207) c: 左右の粒子の差を使うので、1列おきのひだの凹凸を飛び越えて布全体の向きが得られる。
- [222](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L222) c: 粒子につながるバネの硬さの合計が、布の最も速い振動の角振動数を決める。
- [298](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp#L298) c: 2つの粒子が重なると向きが定まらず、0で割ってしまう。

**System/Physics/ClothSimulation.h**

- [6](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L6) c: @brief 粒子とバネで布の動きを計算する（質点バネモデル）
- [9](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L9) c: 最も高い段の粒子をレールに固定された点として動かさない。
- [20](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L20) c: 粒子1個の質量
- [39](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L39) c: 一端の粒子番号（mParticlesの添字）
- [40](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L40) c: もう一端の粒子番号（mParticlesの添字）
- [46](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L46) c: @brief 同じ位置の頂点を1つの粒子にまとめ、格子状に並べてバネを作る
- [48](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L48) c: @param vertexToParticle 各頂点が対応する粒子番号の出力先
- [52](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L52) c: @brief 全粒子をモデルの形へ戻し、速度と経過時間を消す
- [74](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L74) c: @brief 隣の粒子から、ひだの凹凸をならした布全体の向きを求める
- [75](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L75) c: @param particleIndex 粒子番号
- [81](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L81) c: @param particleIndex 粒子番号
- [95](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L95) c: @brief 1刻み分の力を求めて粒子を動かす
- [100](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L100) c: @brief 粒子ごとの重力・空気抵抗・風を合力へ加える @param settings 布と風の調整値
- [102](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L102) c: @brief 全てのバネの力を両端の粒子の合力へ加える @param settings 布の調整値
- [107](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L107) c: 上の段から、各段をXの小さい順に並べた粒子
- [111](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h#L111) c: 1段あたりの粒子数

**System/Render/Particle/ParticleEffect.cpp**

- [15](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.cpp#L15) c: 終盤の消え方の指数がこれより小さいと、発生直後から一気に暗くなり粒がほとんど見えなくなるため下限とする。
- [17](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.cpp#L17) c: 寿命が0に近い粒は1フレームも描かれずに消えるため、編集中に0へ寄せても見える長さを残す。

**System/Render/Particle/ParticleEffect.h**

- [6](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L6) c: @brief 粒の板をどの向きに張るか
- [10](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L10) c: 速度の向きへ伸びる板。火花のように速く飛ぶ粒の軌跡に使う
- [13](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L13) c: @brief 粒の色を画面へどう重ねるか
- [16](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L16) c: 背景へ足し込む。光る粒に使い、前後の並べ替えが要らない
- [21](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L21) c: @brief 1粒のパーティクルの発生時の値の範囲・動き方・見た目をまとめた設定
- [23](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L23) c: どこから・いつ出すかは持たず、出た後の1粒がどう振る舞いどう見えるかだけを表す。
- [29](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L29) c: 発生時の値。粒ごとに範囲内から乱数で選ぶ
- [39](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L39) c: Billboardの回転速度の下限（度/秒）。向きは粒ごとに乱数で決める
- [53](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L53) c: 画像を横に何列のタイルへ分けるか。粒ごとにランダムなタイルを使い、破片の形などをばらつかせる
- [55](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L55) c: Streakで速度に掛けて尾の長さにする秒数。速い粒ほど長い線になる
- [59](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L59) c: 寿命のうち、不透明度を0から上げていく割合。大きな粒が突然現れて見えないようにする
- [90](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L90) c: @brief 粒ごとに選べる画像のタイルの数を返す

**System/Render/Particle/ParticleEffectEditor.h**

- [7](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectEditor.h#L7) c: 設定はParticleEffectLibraryで共有しているため、ここで値を変えると同じ設定を使う全ての粒へその場で反映される。

**System/Render/Particle/ParticleEffectLibrary.h**

- [14](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.h#L14) c: テスト用シーンなどでInspectorから値を変えると、同じ設定を使う全ての粒へその場で反映され、

**System/Render/Particle/ParticleSystem.cpp**

- [21](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L21) c: 読み込み直後などで経過時間が極端に長いフレームでも、粒が一度に遠くまで飛んで軌道が崩れないよう、1回に進める時間の上限とする。
- [145](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L145) c: 上限まで先に確保し、粒が増えるたびに配列を確保し直さないようにする。
- [158](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L158) c: 向きの指定が無い場合も粒を出せるよう、上向きを軸にする。
- [177](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L177) c: 回転の向きを粒ごとに左右へ振り分け、全ての破片が同じ向きに回る不自然さを避ける。
- [181](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L181) c: 破片のように1枚の画像へ複数の形を並べた設定では、粒ごとに違うタイルを使い、同じ形が並んで見えないようにする。
- [219](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L219) c: 入れ替えてきた末尾の粒もまだ更新していないため、添字を進めずに同じ位置をもう一度処理する。
- [275](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L275) c: カメラと重なった粒は向きを決められず、画面いっぱいに広がって見えるだけなので描かない。
- [285](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L285) c: 画面の右と上を回転角だけ回した軸で板を張り、画面と平行なまま粒ごとに傾ける。
- [303](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L303) c: 尾は速度と逆向きに伸ばし、直前にいた位置をなぞる線にして、速く飛ぶ粒の軌跡に見せる。
- [313](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L313) c: 止まりかけた粒は進行方向が無いため、画面の上方向へ伸ばして点として見せる。
- [316](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L316) c: 遅い粒でも線の太さより短くならないようにし、潰れた板ではなく点に見せる。
- [323](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L323) c: カメラへ向かって真っすぐ飛ぶ粒は外積が消えるため、画面の横方向へ幅を取る。長さは視線方向に潰れて点に見える。
- [389](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L389) c: 板の大きさを軸の長さで決めるため、カメラに拡大縮小が入っていても粒の大きさが変わらないよう単位ベクトルにそろえる。
- [400](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L400) c: 半透明は手前の粒が奥の粒を隠すため、カメラから遠い順に描く。加算は足す順番で結果が変わらないので並べ替えない。
- [440](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L440) c: 粒の数は毎フレーム変わるため、作り直しが続かないよう余裕を持って確保する。

**System/Render/Particle/ParticleSystem.h**

- [16](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L16) c: @brief 1種類のパーティクル設定に従って粒をCPUで動かし、1回の描画でまとめて描く
- [18](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L18) c: 一度に存在する粒は多くても数百個なので、ComputeShaderは使わずCPUで更新する。
- [19](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L19) c: 粒ごとに描画命令を出すと数百回の描画になるため、板の頂点を毎フレームCPUで作り、
- [22](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L22) c: 設定はParticleEffectLibraryと共有しているため、Inspectorでの編集は生きている粒の見た目にもその場で反映される。
- [27](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L27) c: @brief 床が無いことを表す床の高さ。どの粒もこれより下へは落ちないため跳ね返らない
- [30](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L30) c: @brief 1粒の状態
- [41](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L41) c: 画像をタイルに分けた設定で、この粒が使うタイルの番号（左上から右へ数える）
- [45](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L45) c: @brief 同時に存在できる粒の数を決めて、更新中に配列を確保し直さないよう領域を確保する
- [46](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L46) c: @param capacity 同時に存在できる粒の数
- [51](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L51) c: @brief 使う設定を変える。生きている粒は消さず、以降の動きと見た目に新しい設定を使う
- [52](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L52) c: @param effect 設定。nullptrの間は粒を出さず、更新・描画もしない
- [58](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L58) c: @brief 同時に存在できる粒の数を変える
- [61](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L61) c: @param capacity 同時に存在できる粒の数
- [67](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L67) c: @brief 設定の範囲から乱数で選んだ向き・速さ・寿命・大きさで1粒発生させる
- [81](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L81) c: @brief 状態をすべて指定して1粒発生させる
- [83](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L83) c: 上限に達している場合は発生させない。古い粒を消して入れ替えると、尾を引いている途中の線が突然消えて目立つため。
- [84](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L84) c: @param particle 発生させる粒。ageは通常0を指定する
- [90](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L90) c: @brief 全ての粒を経過時間だけ動かし、寿命を過ぎたものを消す
- [95](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L95) c: @brief 全ての粒を消す
- [101](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L101) c: @brief 全ての粒を描画する
- [104](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L104) c: AlphaBlendの設定では、このシステムの粒どうしだけを奥から順に並べ替えて描く。
- [110](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L110) c: @brief 1粒を、カメラの方を向いた板の三角形2枚として頂点列へ追加する
- [115](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L115) c: @param particle 描く粒
- [121](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L121) c: 画像をタイルに分けた設定では、そのUVを粒のvariantのタイルの範囲へ縮めて移す
- [154](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L154) c: 生きている粒。消すときは末尾と入れ替えて詰め、確保し直さない
- [157](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L157) c: AlphaBlendで奥から描くための粒の添字。毎フレームの確保を避けるため保持する

**tests/BreakableTableBehaviourTests.cpp**

- [290](../tests/BreakableTableBehaviourTests.cpp#L290) c: 長い1フレームは粒のシミュレーションで切り詰められるため、通常のフレーム刻みで寿命まで進める。

**tests/CurtainTests.cpp**

- [234](../tests/CurtainTests.cpp#L234) c: @brief 実際のカーテンのモデルで粒子と表裏の頂点が作られ、設定が保存されることを検証する

**tests/ParticleTests.cpp**

- [66](../tests/ParticleTests.cpp#L66) c: @brief 位置・速度・寿命・床の高さを指定した粒を作る
- [193](../tests/ParticleTests.cpp#L193) c: 寿命の短い粒が前後にあっても、残る粒は詰めた後も正しく更新される。
- [211](../tests/ParticleTests.cpp#L211) c: 床と跳ね返らない設定や、床が無い粒はそのまま落ちる。
- [221](../tests/ParticleTests.cpp#L221) c: 処理落ちの長いフレームでも0.1秒分しか進めず、寿命1秒の粒が一度に消えたり遠くへ飛んだりしない。
- [229](../tests/ParticleTests.cpp#L229) c: 上限に達したら新しい粒は出さず、上限を下げたら超えた分を捨てる。
- [236](../tests/ParticleTests.cpp#L236) c: 寿命0の粒は1フレームも見えないため、空きがあっても出さない。
- [327](../tests/ParticleTests.cpp#L327) c: 上へ速さ40で飛ぶ粒は、0.025秒分の長さ1だけ下へ尾を引き、幅は画面の横方向へ0.1になる。
- [342](../tests/ParticleTests.cpp#L342) c: カメラへ真っすぐ飛ぶ粒や止まった粒でも、NaNを出さずに板を作る。
- [391](../tests/ParticleTests.cpp#L391) c: @brief 画像をタイルに分ける設定の保存と補正、粒ごとのタイルの選び方、UVの移し方を確かめる
- [429](../tests/ParticleTests.cpp#L429) c: 発生させた粒はタイルの範囲の番号を持ち、同じ形ばかりにならない。
- [445](../tests/ParticleTests.cpp#L445) c: @brief 床で跳ねた粒は、床に沿った速さと同じ割合で回転も弱まり、空中では弱まらないことを確かめる
- [457](../tests/ParticleTests.cpp#L457) c: 跳ね返りの摩擦は0.5なので、床に当たった粒の回転は半分になる。
- [462](../tests/ParticleTests.cpp#L462) c: @brief 時間ゼロの更新で、次の粒の発生に必要な端数と発生済みの粒の寿命を保持する
- [556](../tests/ParticleTests.cpp#L556) c: 割れたフレームに作った発生元は、次の更新でシーンへ加わって粒を出す。
- [592](../tests/ParticleTests.cpp#L592) c: @brief 粒が一人称の視界にどれだけ映り、どれだけカメラのすぐ前を横切ったか
- [595](../tests/ParticleTests.cpp#L595) c: 4フレーム以上、視界に映った粒の割合
- [596](../tests/ParticleTests.cpp#L596) c: カメラから1単位以内まで近づいた粒の割合。多いと太い線が画面を覆う
- [600](../tests/ParticleTests.cpp#L600) c: @brief 粒を寿命の短い分だけ動かし、指定したカメラの視界への映り方を数える
- [602](../tests/ParticleTests.cpp#L602) c: 粒は消えると並びが詰まり番号で追えなくなるため、最も短い寿命の間だけ数える。
- [606](../tests/ParticleTests.cpp#L606) c: @return 視界に映った粒とカメラのすぐ前を横切った粒の割合
- [736](../tests/ParticleTests.cpp#L736) c: 当たったフレームに作った発生元は、次の更新でシーンへ加わって粒を出す。
- [754](../tests/ParticleTests.cpp#L754) c: 視点へ向けて飛ばすが、太い線で画面が埋まらないよう、カメラのすぐ前まで来る粒は一部にとどめる。
- [818](../tests/ParticleTests.cpp#L818) c: イベントのフレームに作った発生元は、次の更新でシーンへ加わって粒を出す。
- [899](../tests/ParticleTests.cpp#L899) c: 発生したフレームでは既存の粒を先に進めるので、経過時間0の粒だけを記録する。
- [966](../tests/ParticleTests.cpp#L966) c: アニメーションも移動も止めると刃先が動かないため、新しい粒は出ず、残りも寿命の上限0.55秒を過ぎて消える。
- [972](../tests/ParticleTests.cpp#L972) c: 床の上10単位へ浮かせて歩くと、刃が床に届かないため粒は出ない。
- [983](../tests/ParticleTests.cpp#L983) c: @brief ParticleSceneがEdit中から粒を出し、Play中は往復する敵の鉈から火花が出ることを確かめる
- [1012](../tests/ParticleTests.cpp#L1012) c: Edit中もPreviewInEditの発生元は粒を出し続ける。煙は1.5秒ごとに12粒まとめて出し、時間による発生は無い。

**tests/WindowGlassTests.cpp**

- [358](../tests/WindowGlassTests.cpp#L358) c: 粒状感を入れても平均の明るさは保たれ、色がずれない。

### 板（ビルボード）（41件）


**DirectXFrameworkVer2/Shader/ParticleSoftPixelShader.hlsl**

- [4](../DirectXFrameworkVer2/Shader/ParticleSoftPixelShader.hlsl#L4) c: @brief カメラを向いた板を、中心ほど濃く縁で消える丸として塗る
- [10](../DirectXFrameworkVer2/Shader/ParticleSoftPixelShader.hlsl#L10) c: 板の中心からの距離を、縁の中点で1になるよう測る。四隅は1を超えるため、丸の外として塗らない。

**DirectXFrameworkVer2/Shader/ParticleStreakPixelShader.hlsl**

- [4](../DirectXFrameworkVer2/Shader/ParticleStreakPixelShader.hlsl#L4) c: @brief 速度の向きへ伸びた板を、芯が明るく縁と尾へ向けて消える光の線として塗る
- [10](../DirectXFrameworkVer2/Shader/ParticleStreakPixelShader.hlsl#L10) c: 幅の中心で1、縁で0になる値を2乗し、四角い板の輪郭を見せずに細い光の芯だけを残す。

**DirectXFrameworkVer2/Shader/ParticleTexturePixelShader.hlsl**

- [7](../DirectXFrameworkVer2/Shader/ParticleTexturePixelShader.hlsl#L7) c: @brief 板へスプライトの画像を貼り、頂点色で色と不透明度を付ける

**Component/Enemy/WeaponSparkEmitter.cpp**

- [39](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L39) c: 床に置いたままだと、カメラを向いた板の下半分が床に隠れて最も明るい中心も縁に来てしまうため、中心が床の少し上に見えるよう浮かせる。

**Component/Environment/WindowGlassRenderer.cpp**

- [108](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.cpp#L108) c: 中心を原点とする一辺1の板にしておき、Transformで位置・向き・大きさを与える。

**Component/Environment/WindowGlassRenderer.h**

- [11](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L11) c: @brief ガラス風の板を描画
- [13](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L13) c: Transformの位置と回転が板の中心と向き、X・Yスケールが板の幅と高さになる。
- [14](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L14) c: 板には当たり判定が無いので、窓を塞ぐには同じオブジェクトにBoxColliderを付ける。
- [42](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L42) c: @param owner 窓の板の位置と大きさを持つGameObject
- [61](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L61) c: @brief 板が視錐台の完全に外にあるか判定し、不要なシーンカラーのコピーを避ける
- [62](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L62) c: @param paneWorld 板のワールド行列
- [73](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L73) c: @brief シェーダーと板の描画資源を一度だけ作る

**System/Render/Particle/ParticleEffect.h**

- [6](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L6) c: @brief 粒の板をどの向きに張るか
- [9](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L9) c: 常にカメラの方を向く板。煙・光のにじみ・破片などに使う
- [10](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L10) c: 速度の向きへ伸びる板。火花のように速く飛ぶ粒の軌跡に使う
- [35](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L35) c: 板の幅の下限（ワールド単位）。Billboardでは直径、Streakでは線の太さ
- [36](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h#L36) c: 板の幅の上限（ワールド単位）

**System/Render/Particle/ParticleSystem.cpp**

- [75](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L75) c: @param uv 板の中での位置
- [76](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L76) c: @return 板の頂点
- [88](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L88) c: @brief 4隅を指定した板を三角形2枚として頂点列へ追加する
- [106](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L106) c: @brief 板全体を表す0～1のUVを、画像をタイルに分けたうちの1枚の範囲へ縮めて移す
- [109](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L109) c: @param uvs 板の4隅のUV。変換結果で上書きする
- [285](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L285) c: 画面の右と上を回転角だけ回した軸で板を張り、画面と平行なまま粒ごとに傾ける。
- [316](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L316) c: 遅い粒でも線の太さより短くならないようにし、潰れた板ではなく点に見せる。
- [319](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L319) c: 進行方向と視線の両方に垂直な向きへ幅を取ると、どの角度から見ても板の面がカメラの方を向く。
- [389](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp#L389) c: 板の大きさを軸の長さで決めるため、カメラに拡大縮小が入っていても粒の大きさが変わらないよう単位ベクトルにそろえる。

**System/Render/Particle/ParticleSystem.h**

- [19](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L19) c: 粒ごとに描画命令を出すと数百回の描画になるため、板の頂点を毎フレームCPUで作り、
- [37](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L37) c: 発生時の板の幅。寿命に応じた倍率は描画時に掛ける
- [38](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L38) c: Billboardの板の回転角（ラジアン）
- [39](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L39) c: Billboardの板の回転速度（ラジアン/秒）
- [105](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L105) c: @param renderer 描画中ウィンドウのRenderer。保持しているビュー行列から板の向きを決める
- [110](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h#L110) c: @brief 1粒を、カメラの方を向いた板の三角形2枚として頂点列へ追加する

**tests/ParticleTests.cpp**

- [281](../tests/ParticleTests.cpp#L281) c: @brief カメラを向いた板・速度へ伸びる板の頂点と、乗算済みの頂点色を確かめる
- [318](../tests/ParticleTests.cpp#L318) c: 90度回した板は、UVの右方向が画面の上を向く。
- [342](../tests/ParticleTests.cpp#L342) c: カメラへ真っすぐ飛ぶ粒や止まった粒でも、NaNを出さずに板を作る。

**tests/WindowGlassTests.cpp**

- [104](../tests/WindowGlassTests.cpp#L104) c: @brief 視錐台の外の板でだけシーンカラーのコピーを省くことを検証する
- [115](../tests/WindowGlassTests.cpp#L115) c: 四隅がすべて画面外でも、板が画面全体を覆う場合は描画が必要になる。
- [261](../tests/WindowGlassTests.cpp#L261) c: 板の厚みは1なので、中心から半分だけ手前で当たる。
- [416](../tests/WindowGlassTests.cpp#L416) c: 視錐台の外の板は描画せず、背景を変えない。

### 帯（73件）


**DirectXFrameworkVer2/Shader/PostProcess/VHS.hlsli**

- [34](../DirectXFrameworkVer2/Shader/PostProcess/VHS.hlsli#L34) c: まれに現れる横帯を加えることで、一定周期の波形だけでは出ないテープの乱れを表現する。

**DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl**

- [29](../DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl#L29) c: @brief 砂嵐と流れる明帯を画面UV内に描き、室内照明に左右されず発光して見せる

**DirectXFrameworkVer2/Shader/ThickLineGeometryShader.hlsl**

- [1](../DirectXFrameworkVer2/Shader/ThickLineGeometryShader.hlsl#L1) c: 線を、画面上で決まったピクセル幅の帯へ広げる
- [55](../DirectXFrameworkVer2/Shader/ThickLineGeometryShader.hlsl#L55) c: 画面上の向きはwで割って求めるため、カメラの後ろの頂点（wが0以下になりうる）が混ざると向きが反転して帯が崩れる。

**AI/AreaAwarenessGridBuilder.cpp**

- [18](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.cpp#L18) c: ドアの細い帯へ吸着したノードや、凹んだ角の周りのように、少し曲がれば通れる隣接は拾い、
- [21](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.cpp#L21) c: そうなると、ドアの帯がずれた場所でつながりが途切れ、その先の部屋にノードが広がらなくなる。
- [85](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.cpp#L85) c: ドアの帯がノード同士を結ぶ直線から少しずれている場合などは、直進できなくても短い経路で通れる。
- [141](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.cpp#L141) c: 格子の中心がNavMesh上にあるかだけで判定すると、壁から削られて細くなったドアの帯が格子の端をかすめる場合に取りこぼし、
- [142](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.cpp#L142) c: 部屋同士がつながらなくなる。格子の範囲内で中心に最も近い点へ吸着させ、帯の上にもノードを置けるようにする。

**Component/GameFlow/CrouchTutorialTrigger.h**

- [14](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L14) c: そのため、このComponentはカバーとは別のGameObject（案内の帯と同じUIオブジェクトなど）に置き、
- [50](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L50) c: 帯のオブジェクトが未設定なら自身のActionHintBannerを使う。
- [60](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L60) c: @brief 監視するカバー・プレイヤー・案内の帯を、現在のシーンから取得する

**Component/GameFlow/GameClearManager.cpp**

- [33](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L33) c: 案内の帯はデバイスが変わっても同じ枠に画像を出すため、横長のEnterに合わせて、Aも同じ縦横比の画像を使う。
- [70](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L70) c: 案内の帯は自身のStartRuntimeで非表示から始まるため、ここでは表示先を取得するだけでよい。

**Component/GameFlow/MoveTutorialTrigger.h**

- [12](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L12) c: ActionHintBannerは1つにつき1つの操作しか表示できないため、歩き用と走り用の帯を別々に参照し、
- [53](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L53) c: @brief 監視する起床演出と2つの案内の帯を、現在のシーンから取得する

**Component/GameFlow/WakeUpCutscene.cpp**

- [453](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.cpp#L453) c: 帯の濃さは画像側で決めているため、色はシーンの設定を残して不透明度だけを文字に合わせる。
- [486](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.cpp#L486) c: 文字が出始める前に帯を敷いておき、1文字目から背景に埋もれずに読めるようにする。

**Component/GameFlow/WakeUpCutscene.h**

- [71](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.h#L71) c: 独白の裏に敷く帯のImage。明るい背景でも文字を読めるようにする。未設定なら文字だけを出す
- [133](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.h#L133) c: @brief 独白の文字と裏の帯を同じ不透明度にそろえ、帯だけが残ったり先に消えたりしないようにする

**Component/Item/BottleItem.h**

- [44](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.h#L44) c: 手元側の帯の幅。カメラからの距離に対する比率
- [45](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.h#L45) c: 着弾点側の帯の幅。カメラからの距離に対する比率
- [54](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.h#L54) c: 予測線の点列を帯と着弾点の光として描く

**Component/UI/ActionHintBanner.cpp**

- [161](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.cpp#L161) c: 指定先が消えた場合は別の帯へ乗り換えず、未設定の場合だけ代わりのオブジェクトで補う。

**Component/UI/ActionHintBanner.h**

- [14](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L14) c: @brief 画面上部の帯に、現在の操作デバイスに対応するキー画像と操作名を並べて表示する操作案内
- [33](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L33) c: @param label 帯に表示する操作名（UTF-8）
- [51](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L51) c: 帯を描くImageのオブジェクト
- [88](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L88) c: @brief 1つの操作の案内に必要な設定（出す帯・操作名・キー画像）をまとめたもの
- [90](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L90) c: 案内を出すタイミングはTriggerごとに違うが、何をどの帯に出すかの持ち方は同じになる。
- [96](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L96) c: 帯に表示する操作名（UTF-8）
- [106](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L106) c: @brief この案内の内容で帯のフェードインを始める。表示先が無ければ何もしない
- [108](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L108) c: @brief 帯をフェードアウトさせる。表示先が無ければ何もしない

**Component/UI/ItemPickupPrompt.cpp**

- [184](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp#L184) c: スイッチなど名前の無い対象では、空の帯が出ないよう名前と帯をまとめて隠す。

**Component/UI/ItemPickupPrompt.h**

- [79](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L79) c: 名前と帯も出すか。スイッチなど名前の無い対象ではキーと矢印だけを出す
- [91](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L91) c: 名前と帯は、表示する場合でも対象に名前がある時（mShowName）だけ出す。

**Interact/IInteractionMarker.h**

- [52](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L52) c: @return 表示する名前。空の場合は名前と帯を出さず、キーと矢印だけを出す

**System/Debug/AnimationEventEditor.cpp**

- [192](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L192) c: - 秒を横位置に換算し、区間の帯、点の印、現在の再生位置を重ねる
- [284](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L284) c: 右端は判定が終わる秒。開始が同じ点のひし形を隠さないよう、帯は上段だけに描く。

**System/Render/TrajectoryRibbonRenderer.cpp**

- [12](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp#L12) c: 帯の断面の頂点。外側を透明にして内側へ向けて濃くすることで、細い帯でも縁がギザつかない。
- [20](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp#L20) c: 手元で帯の端が手に持ったアイテムのモデルへ急に現れて見えないよう、全長に対するこの割合で徐々に濃くする。
- [201](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp#L201) c: 前後の点を結んだ向きを接線とし、点の所で帯の向きが急に折れないようにする。
- [209](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp#L209) c: 接線と視線の両方に垂直な向きへ広げることで、どの角度から見ても帯の面をカメラへ向ける。
- [215](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp#L215) c: 視線と接線の位置関係が入れ替わると外積の符号が反転して帯がねじれるため、前の点の向きへそろえる。
- [228](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp#L228) c: 向きが定まる点が現れるまでは、断面を作れないため帯を始めない。

**System/Render/TrajectoryRibbonRenderer.h**

- [9](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L9) c: @brief 投擲の予測線を、カメラの方を向いた帯と着弾点の光として描画する
- [12](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L12) c: 帯の幅と光の大きさはカメラからの距離に比例させ、遠近によらず画面上の太さを保つ。
- [21](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L21) c: 帯と光の色。alphaを不透明度として使う
- [22](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L22) c: 始点側の帯の幅。カメラからの距離に対する比率
- [23](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L23) c: 終点側の帯の幅。カメラからの距離に対する比率
- [29](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L29) c: @param renderer 描画中ウィンドウのRenderer。保持しているビュー行列から帯と光の向きを決める
- [31](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L31) c: @param hasImpactPoint 最後の点が着弾点の場合はtrue。trueなら着弾点に光を描き、falseなら帯の終端を徐々に消す
- [41](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L41) c: @brief 軌道の点列から、カメラの方を向いた帯の三角形リストを作る
- [46](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h#L46) c: @param color 帯の色。alphaを不透明度として使う

**tests/BottleThrowTests.cpp**

- [147](../tests/BottleThrowTests.cpp#L147) c: @brief 帯の断面の幅・向き・不透明度と、着弾点の光の形を確認する
- [203](../tests/BottleThrowTests.cpp#L203) c: カメラから一直線に離れる軌道では帯を広げる向きが定まらないが、不正な値を出さない。
- [927](../tests/BottleThrowTests.cpp#L927) c: 真っ暗な画面でも帯と光の明るさが保たれ、光源が無くても視認できることを確認する。

**tests/CrouchTutorialTests.cpp**

- [100](../tests/CrouchTutorialTests.cpp#L100) c: @brief 案内の部品が表示されているかと、帯・文字の不透明度を確認する

**tests/EntranceExitClearTests.cpp**

- [246](../tests/EntranceExitClearTests.cpp#L246) c: 案内の帯にはキー画像と操作名が出る。テストではInputSystemを初期化しないため、既定のゲームパッドの画像になる。

**tests/ItemPickupPromptTests.cpp**

- [207](../tests/ItemPickupPromptTests.cpp#L207) c: 電気のスイッチにも案内を出すが、名前を持たないためキーと矢印だけにし、空の帯は出さない。

**tests/MoveTutorialTests.cpp**

- [40](../tests/MoveTutorialTests.cpp#L40) c: @brief 1つの操作の案内を構成する帯の部品
- [60](../tests/MoveTutorialTests.cpp#L60) c: @brief 実際のゲームループと同じく、案内の判定と2つの帯の表示を1フレーム分進める
- [87](../tests/MoveTutorialTests.cpp#L87) c: @brief AlphaSceneの帯の部品をUUIDの接頭辞から取得する
- [89](../tests/MoveTutorialTests.cpp#L89) c: @param prefix 帯のUUIDの接頭辞（walkまたはdash）
- [90](../tests/MoveTutorialTests.cpp#L90) c: @return 取得した帯の部品
- [104](../tests/MoveTutorialTests.cpp#L104) c: @brief AlphaSceneの歩き・走りの案内がHUDの下にあり、起床演出と2つの帯を指していることを確認して読み込む
- [150](../tests/MoveTutorialTests.cpp#L150) c: 同時に表示しても読めるよう、2つの帯（高さ56）は重ならない間隔で縦に並べる。

**tests/NavMeshAgentPathDebugTests.cpp**

- [160](../tests/NavMeshAgentPathDebugTests.cpp#L160) c: 帯の縁が画素の中心に重なるかどうかで、ラスタライズの結果は1画素ずれることがあるため、前後1画素を許す。

**tests/SkeletalMeshTests.cpp**

- [874](../tests/SkeletalMeshTests.cpp#L874) c: @brief 同じ時刻に置いた帯と点を、エディターの実際のマウス入力で別々に扱えることを確かめる
- [876](../tests/SkeletalMeshTests.cpp#L876) c: - 上段の帯を押してシークし、点と区間の時刻が保存されたままか調べる

**tests/ThickLineShaderTests.cpp**

- [230](../tests/ThickLineShaderTests.cpp#L230) c: 帯の縁が画素の中心に重なるかどうかで、ラスタライズの結果は1画素ずれることがあるため、前後1画素を許す。
- [245](../tests/ThickLineShaderTests.cpp#L245) c: 端点の順番を逆にしても帯の頂点の並びが画面上で時計回りのままになり、裏面カリングで消えない。
- [265](../tests/ThickLineShaderTests.cpp#L265) c: 切らずに広げると、後ろの端点はwが負のため画面の右外へ裏返って映り、そこから求めた帯の向きと幅が狂う。

**tests/WakeUpCutsceneTests.cpp**

- [268](../tests/WakeUpCutsceneTests.cpp#L268) c: 独白の裏の帯。不透明のまま保存されていても、独白を出すまでは消えていることを確かめる。

### 案内（UI）（170件）


**Component/Environment/DoorBarricade.cpp**

- [33](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp#L33) s: "案内に表示する名前"

**Component/Environment/DoorBarricade.h**

- [57](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.h#L57) c: 案内に表示する対象名（UTF-8）

**Component/Environment/VentCoverBehaviour.cpp**

- [22](../DirectXFrameworkVer2/Source/Component/Environment/VentCoverBehaviour.cpp#L22) s: "案内に表示する名前"
- [124](../DirectXFrameworkVer2/Source/Component/Environment/VentCoverBehaviour.cpp#L124) c: 調査レイは無効なComponentにも通知を送るため、無効化したカバーは外せず案内も出さないようここで止める。

**Component/Environment/VentCoverBehaviour.h**

- [17](../DirectXFrameworkVer2/Source/Component/Environment/VentCoverBehaviour.h#L17) c: @brief 外すまでの時間・必要な工具・案内名をComponentのProperty一覧へ登録する
- [47](../DirectXFrameworkVer2/Source/Component/Environment/VentCoverBehaviour.h#L47) c: 案内に表示する対象名（UTF-8）

**Component/GameFlow/CrouchTutorialTrigger.cpp**

- [21](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp#L21) s: "案内バナーオブジェクト"
- [50](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp#L50) c: カバーが外れて初めてダクトへ入れるようになるため、外れた時点を案内の起点にする。
- [63](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp#L63) c: 待っている間にしゃがみ終えていれば、しゃがむ操作は分かっているため案内せずに終える。
- [64](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp#L64) c: 外れた瞬間ではなく表示直前に判定し、しゃがみかけの途中だった場合も案内を出さないようにする。
- [80](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp#L80) c: しゃがまずに別の場所へ向かった場合も、案内が画面に残り続けて視界を遮らないよう時間で打ち切る。
- [90](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp#L90) c: 待っている間に立ち上がっても案内は役目を終えているので、再表示はしない。

**Component/GameFlow/CrouchTutorialTrigger.h**

- [11](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L11) c: @brief ダクト入口のカバーが外れた後、しゃがまないと通れないことと、しゃがむ操作を案内する
- [14](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L14) c: そのため、このComponentはカバーとは別のGameObject（案内の帯と同じUIオブジェクトなど）に置き、
- [16](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L16) c: リトライ時はシーンを読み直して最初から判定し直すため、プレイのたびに案内を出す。
- [25](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L25) c: @brief 監視対象・表示の時間・案内の文言と画像をComponentのProperty一覧へ登録する
- [40](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L40) c: 案内を表示し、しゃがむのを待っている
- [42](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L42) c: 案内を終えた。同じプレイ中は再び出さない
- [47](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L47) c: カバーが外れてから案内を出すまでの秒数
- [48](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L48) c: しゃがみきってから案内を消し始めるまでの秒数
- [49](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L49) c: しゃがまない場合に案内を出し続ける最大秒数
- [51](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L51) c: キー画像はInputActionのAction::Squatの割り当てを案内するため、割り当てを変えた場合は画像も合わせる
- [60](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h#L60) c: @brief 監視するカバー・プレイヤー・案内の帯を、現在のシーンから取得する

**Component/GameFlow/GameClearManager.cpp**

- [33](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L33) c: 案内の帯はデバイスが変わっても同じ枠に画像を出すため、横長のEnterに合わせて、Aも同じ縦横比の画像を使う。
- [37](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L37) s: "戻る案内バナーオブジェクト"
- [38](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L38) s: "戻る案内のテキスト"
- [70](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L70) c: 案内の帯は自身のStartRuntimeで非表示から始まるため、ここでは表示先を取得するだけでよい。
- [266](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp#L266) c: 黒い画面で何を押せば進めるか分からないまま止まらないよう、クリアの文字と同時に戻る操作のキーを案内する。

**Component/GameFlow/GameClearManager.h**

- [33](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.h#L33) c: クリアの文字と一緒に出す、タイトルへ戻るために押すキーの案内。操作中のデバイスに合わせてキー画像を切り替える

**Component/GameFlow/MoveTutorialTrigger.cpp**

- [20](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp#L20) s: "歩く案内バナーオブジェクト"
- [21](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp#L21) s: "走る案内バナーオブジェクト"
- [23](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp#L23) s: "歩く案内のテキスト"
- [24](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp#L24) s: "走る案内のテキスト"
- [53](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp#L53) c: 起床演出と独白の間は案内したキーを押しても動けないため、操作が返るまで出さない。
- [66](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp#L66) c: 片方だけが先に消えると、残った案内だけが必要な操作のように見えてしまうため。

**Component/GameFlow/MoveTutorialTrigger.h**

- [10](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L10) c: @brief 起床演出が終わって操作できるようになった時に、歩きと走りの操作を同時に案内する
- [14](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L14) c: 操作したかどうかでは消さず、片方だけが先に消えて画面の案内がばらつかないようにしている。
- [15](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L15) c: 起床演出が無い・無効な場合は操作を止める区間が無いため、Play開始と同時に案内する。
- [24](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L24) c: @brief 監視対象・表示の時間・案内の文言と画像をComponentのProperty一覧へ登録する
- [38](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L38) c: 両方の案内を表示し、表示時間が過ぎるのを待っている
- [39](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L39) c: 両方の案内を消した。同じプレイ中は再び出さない
- [42](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L42) c: 操作が返るのを待つWakeUpCutsceneのオブジェクト。未設定ならすぐに案内する
- [43](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L43) c: キー画像はInputActionのAction::Move・Action::Dash・Action::StartDashの割り当てを案内するため、割り当てを変えた場合は画像も合わせる
- [46](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L46) c: 案内を出してから消し始めるまでの秒数
- [53](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h#L53) c: @brief 監視する起床演出と2つの案内の帯を、現在のシーンから取得する

**Component/GameFlow/WakeUpCutscene.h**

- [62](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.h#L62) c: @return 起き上がりか独白の途中で、プレイヤーの操作を止めている間はtrue。操作案内はこれがfalseになってから出す

**Component/Gimmick/LightSwitch.cpp**

- [30](../DirectXFrameworkVer2/Source/Component/Gimmick/LightSwitch.cpp#L30) c: 壁の向きによらずマーカーと案内が常に真上へ出るよう、オフセットはワールド空間で加える。

**Component/Gimmick/LightSwitch.h**

- [15](../DirectXFrameworkVer2/Source/Component/Gimmick/LightSwitch.h#L15) c: アイテムと同じく近くで向いている時は白い円を、照準を合わせた時はキーと矢印の案内を出す（名前は出さない）。
- [39](../DirectXFrameworkVer2/Source/Component/Gimmick/LightSwitch.h#L39) c: @brief 押せる間だけ、白い円とキーの案内を出す
- [48](../DirectXFrameworkVer2/Source/Component/Gimmick/LightSwitch.h#L48) c: @brief マーカーと案内を出すワールド座標を返す

**Component/Item/ItemComponent.h**

- [84](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L84) c: @brief 取得できる間だけ、白い円とキー・名前の案内を出す
- [86](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L86) c: 取得処理はItemComponentのEnableを条件にしないため、案内もEnableを見ずに取得の可否だけで決める。
- [102](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L102) c: @brief 案内にはアイテムの表示名を添える

**Component/Player/PlayerDetector.h**

- [44](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.h#L44) c: 取得案内やマーカーもこの結果を使うため、補正で選んだ対象にも案内が表示される。
- [72](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.h#L72) c: @brief 白い円と調べる操作の案内を出す設定を、対象のComponentから探す
- [76](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.h#L76) c: @return 見つかったインターフェース。対象がnullptr、または案内を出さない対象の場合はnullptr

**Component/UI/ActionHintBanner.cpp**

- [46](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.cpp#L46) c: 案内しているキーが反応しない操作の割り当て中は、見た目だけ隠す。
- [47](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.cpp#L47) c: 状態とフェードはそのまま進め、案内する割り当てへ戻った時に案内の続きを出せるようにする。

**Component/UI/ActionHintBanner.h**

- [14](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L14) c: @brief 画面上部の帯に、現在の操作デバイスに対応するキー画像と操作名を並べて表示する操作案内
- [17](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L17) c: フェードと表示内容だけを扱う。案内の種類が増えても、表示の部品と見た目はこのComponentを使い回せる。
- [32](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L32) c: @brief 案内の内容を差し替え、現在の不透明度からフェードインを始める
- [38](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L38) c: @brief 表示中の案内を、現在の不透明度からフェードアウトさせる
- [40](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L40) c: フェード中も含めて案内を出している状態か
- [56](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L56) c: この操作の割り当て中だけ案内を見せる。別の割り当て中は案内しているキーを押しても反応しないため、見た目だけ隠す。
- [57](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L57) c: ゲーム中の操作案内はPlayer、クリア後のタイトルへ戻る案内のようにUI操作のキーを示す場合はUIにする。
- [88](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L88) c: @brief 1つの操作の案内に必要な設定（出す帯・操作名・キー画像）をまとめたもの
- [90](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L90) c: 案内を出すタイミングはTriggerごとに違うが、何をどの帯に出すかの持ち方は同じになる。
- [91](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L91) c: しゃがみ・歩き・走りなど案内の種類が増えても各Triggerで同じ変数を並べ直さずに済むよう、ここで共有する。
- [95](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L95) c: 案内を出すActionHintBannerのオブジェクト
- [106](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L106) c: @brief この案内の内容で帯のフェードインを始める。表示先が無ければ何もしない

**Component/UI/ControlGuide.h**

- [16](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.h#L16) c: 一覧の内容はInputAction::Initの割り当てを案内するものなので、割り当てを変えた時はこちらの文言も合わせる。

**Component/UI/DeviceKeyIcon.h**

- [11](../DirectXFrameworkVer2/Source/Component/UI/DeviceKeyIcon.h#L11) c: 取得プロンプトや長押しの案内など、押すキーを画像で示すUIで共通に使う。

**Component/UI/HoldProgressPrompt.cpp**

- [54](../DirectXFrameworkVer2/Source/Component/UI/HoldProgressPrompt.cpp#L54) c: 案内を出している間にキーボードとゲームパッドを持ち替えても、押すべきキーの画像がすぐ追従するよう毎回確認する。

**Component/UI/HoldProgressPrompt.h**

- [48](../DirectXFrameworkVer2/Source/Component/UI/HoldProgressPrompt.h#L48) c: 案内を表示しているか
- [53](../DirectXFrameworkVer2/Source/Component/UI/HoldProgressPrompt.h#L53) c: @return 案内を表示できる対象。無ければnullptr

**Component/UI/ItemPickupMarker.cpp**

- [54](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.cpp#L54) c: 取得案内へ引き継ぐ対象は、調べる操作で実際に拾われる対象と同じものにする。
- [55](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.cpp#L55) c: 照準の補正や射程・遮蔽の条件もPlayerDetectorと共通になり、案内が出ているのに拾えない状態を防ぐ。
- [73](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.cpp#L73) c: アイテムやスイッチなど、白い円を出す対象だけを扱う。案内を出してよいかの条件は対象の種類ごとに違うため、
- [81](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.cpp#L81) c: 今すぐ調べられる対象は、表示距離や角度の外でも取得案内へ引き継ぐ対象として記録する。

**Component/UI/ItemPickupMarker.h**

- [17](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.h#L17) c: そのうち調べる操作で今すぐ調べられる対象は、同じ位置にItemPickupPromptが案内を出すため、白い円を描かない。
- [34](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.h#L34) c: 今すぐ調べられる対象か。trueなら取得案内が表示を引き継ぐため、白い円は描かない
- [49](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.h#L49) c: PlayerDetectorが調べる対象に選んでいるものは、距離・角度に関係なく取得案内へ引き継ぐ対象として記録する。

**Component/UI/ItemPickupPrompt.cpp**

- [54](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp#L54) c: 白い丸のマーカーと同じ位置を指すことで、近づいて調べられる状態になった時に丸から案内へ切り替わって見えるようにする。
- [69](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp#L69) c: 案内を出す対象が無い場合は、UpdateRuntimeで非表示にしてある。
- [173](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp#L173) c: 案内を出せる条件は対象ごとに違うため、対象側の判定に任せる。

**Component/UI/ItemPickupPrompt.h**

- [20](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L20) c: 表示はスクリーン空間のUIで行い、描画のたびにアイテムの位置を画面へ投影して案内全体を移動する。
- [34](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L34) c: @brief 取得対象のアイテムの位置を描画中ウィンドウのカメラで画面へ投影し、案内全体をそこへ移動する
- [76](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L76) c: 案内を出す対象のマーカー位置。対象はDrawUIまでに破棄され得るため、ポインタではなく座標だけを保持する
- [78](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L78) c: このフレームに案内を出す対象があるか
- [84](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L84) c: @brief 調べる操作と同じ対象から、今案内を出してよいアイテムやスイッチだけを選ぶ
- [85](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L85) c: @return 案内を出す対象。対象が無ければnullptr

**Interact/IHoldProgressTarget.h**

- [8](../DirectXFrameworkVer2/Source/Interact/IHoldProgressTarget.h#L8) c: @brief 長押しで進めるギミックが、残量の案内UIへ表示内容を伝えるインターフェース
- [10](../DirectXFrameworkVer2/Source/Interact/IHoldProgressTarget.h#L10) c: 案内UIを特定のギミックへ依存させず、ドア以外の長押しギミックでも同じUIを使えるようにする。
- [20](../DirectXFrameworkVer2/Source/Interact/IHoldProgressTarget.h#L20) c: @return 進められる場合はtrue。falseの間は案内を表示しない
- [31](../DirectXFrameworkVer2/Source/Interact/IHoldProgressTarget.h#L31) c: @brief 案内に表示する対象名を返す

**Interact/IInteractionMarker.h**

- [7](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L7) c: @brief 白い円のマーカーと、調べる操作の案内（キー・矢印・名前）を出す対象が実装するインターフェース
- [9](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L9) c: 表示するかの判定と描画は、プレイヤー側のItemPickupMarker（白い円）とItemPickupPrompt（案内）が行う。
- [10](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L10) c: 対象の種類ごとに案内を出せる条件や置き方が違うため、対象側は「今案内してよいか」と
- [19](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L19) c: @brief 調べる操作を今受け付けられ、案内を出してよい状態かを返す
- [21](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L21) c: 白い円と案内はどちらもこの判定に従う。実際に調べたときの処理と食い違わないように実装する。
- [22](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L22) c: @return 案内を出してよい場合はtrue
- [28](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L28) c: @return 出す場合はtrue。falseでも、照準を合わせた時の案内は出す
- [39](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L39) c: @brief 白い円と案内を出すワールド座標を返す
- [40](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L40) c: @return 案内の矢印が指す位置
- [51](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h#L51) c: @brief 案内に添える名前を返す

**System/Input/InputAction.cpp**

- [131](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L131) c: しゃがみ操作の案内（CrouchTutorialTrigger）のキー画像はこの割り当てを案内するため、変更時は画像も合わせる。
- [152](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L152) c: 取得プロンプトと長押しの案内（HoldProgressPrompt）のキー画像はこの割り当てを案内するため、変更時は画像も合わせる。

**tests/CrouchTutorialTests.cpp**

- [42](../tests/CrouchTutorialTests.cpp#L42) c: @brief 検証に使う案内の部品一式
- [55](../tests/CrouchTutorialTests.cpp#L55) c: @brief 実際のゲームループと同じく、案内の判定と表示を1フレーム分進める
- [56](../tests/CrouchTutorialTests.cpp#L56) c: @param fixture 更新する案内の部品一式
- [89](../tests/CrouchTutorialTests.cpp#L89) c: @brief リトライと同じく、案内とカバーを初期状態からやり直す
- [90](../tests/CrouchTutorialTests.cpp#L90) c: @param fixture やり直す案内の部品一式
- [100](../tests/CrouchTutorialTests.cpp#L100) c: @brief 案内の部品が表示されているかと、帯・文字の不透明度を確認する
- [101](../tests/CrouchTutorialTests.cpp#L101) c: @param fixture 確認する案内の部品一式
- [118](../tests/CrouchTutorialTests.cpp#L118) c: @brief AlphaSceneの案内の設定が、入口側のカバーとHUDのCanvasを指していることを確認し、案内の部品を読み込む
- [141](../tests/CrouchTutorialTests.cpp#L141) c: 出口側はダクトの中からしゃがんだまま外すため、入口側だけで案内する。
- [159](../tests/CrouchTutorialTests.cpp#L159) c: @brief カバーが外れてから案内が出て、しゃがむと消え、同じプレイ中は再び出ないことを確認する
- [160](../tests/CrouchTutorialTests.cpp#L160) c: @param fixture 検証する案内の部品一式
- [188](../tests/CrouchTutorialTests.cpp#L188) c: UI操作中は案内したキーが効かないため見た目だけ隠し、戻れば再び見せる。
- [210](../tests/CrouchTutorialTests.cpp#L210) c: 案内を終えた後は、立ち上がっても同じプレイ中は出さない。
- [218](../tests/CrouchTutorialTests.cpp#L218) c: @brief リトライ後にも案内が出て、しゃがまなくても最大表示時間で消えることを確認する
- [219](../tests/CrouchTutorialTests.cpp#L219) c: @param fixture 検証する案内の部品一式
- [238](../tests/CrouchTutorialTests.cpp#L238) c: @brief カバーが外れた時点ですでにしゃがんでいれば、案内を出さないことを確認する
- [239](../tests/CrouchTutorialTests.cpp#L239) c: @param fixture 検証する案内の部品一式
- [269](../tests/CrouchTutorialTests.cpp#L269) c: @brief ダクト入口のカバーを外した後のしゃがみ操作の案内を、AlphaSceneの設定で検証する
- [290](../tests/CrouchTutorialTests.cpp#L290) c: AlphaSceneと同じUUIDのプレイヤーと入口のカバーを置き、案内の参照先として解決させる。

**tests/DoorBarricadeTests.cpp**

- [63](../tests/DoorBarricadeTests.cpp#L63) c: @brief 検証に使う案内UI一式
- [75](../tests/DoorBarricadeTests.cpp#L75) c: @brief 同梱プレハブから案内UIを作り、Play開始状態にする
- [77](../tests/DoorBarricadeTests.cpp#L77) c: @return 作成した案内UI一式
- [288](../tests/DoorBarricadeTests.cpp#L288) c: @brief 視線判定と案内UIを1フレーム更新し、案内が表示されたかを返す
- [323](../tests/DoorBarricadeTests.cpp#L323) c: バールを拾うと手に持つ状態になる。視線がドアにある間だけ案内を出す。
- [336](../tests/DoorBarricadeTests.cpp#L336) c: 持ち替えると所持していても進まず、案内も消える。
- [344](../tests/DoorBarricadeTests.cpp#L344) c: 視線を外すと案内は消え、終了通知が来なくても進まない。
- [394](../tests/DoorBarricadeTests.cpp#L394) c: 指定時間に達すると最後の板が外れ、ドアが解放されて案内も消える。
- [440](../tests/DoorBarricadeTests.cpp#L440) c: UI操作中は調査キーが効かないため、案内を出さない。
- [448](../tests/DoorBarricadeTests.cpp#L448) c: 案内UIの範囲外の値を受けても輪の割合は0～1に収める。
- [651](../tests/DoorBarricadeTests.cpp#L651) c: @brief 本番のパス順でドアと案内を描き、残量に応じて輪が欠けることを画素で検証する
- [740](../tests/DoorBarricadeTests.cpp#L740) c: すべて外れると案内は描かれない。
- [847](../tests/DoorBarricadeTests.cpp#L847) c: 本物のバールを拾って手に持つと、案内が出る。

**tests/EntranceExitClearTests.cpp**

- [56](../tests/EntranceExitClearTests.cpp#L56) c: タイトルへ戻るキーの案内
- [159](../tests/EntranceExitClearTests.cpp#L159) c: @brief 本番のパス順でクリア画面を1フレーム描き、文字と案内の配置を目で確かめるための画像へ保存する
- [189](../tests/EntranceExitClearTests.cpp#L189) c: @brief 板が残っている間は外へ出られず、全部外すとドアを押して外へ出られ、暗転してクリア表示とタイトルへ戻るキーの案内が出ることを確かめる
- [237](../tests/EntranceExitClearTests.cpp#L237) c: 暗転し終えると、クリアの文字と、タイトルへ戻るために押すキーの案内が出る。
- [246](../tests/EntranceExitClearTests.cpp#L246) c: 案内の帯にはキー画像と操作名が出る。テストではInputSystemを初期化しないため、既定のゲームパッドの画像になる。

**tests/ItemPickupMarkerTests.cpp**

- [61](../tests/ItemPickupMarkerTests.cpp#L61) c: 直前の判定で、取得案内へ表示を引き継いだ（今すぐ拾える）マーカーの数を返す。
- [74](../tests/ItemPickupMarkerTests.cpp#L74) c: 照準を合わせていて今すぐ拾えるアイテムは、白い円を描かず取得案内へ表示を引き継ぐ。
- [108](../tests/ItemPickupMarkerTests.cpp#L108) c: 表示距離の外でも、今すぐ拾える対象は取得案内へ引き継ぎ、拾えるのに何も表示されない状態にしない。
- [172](../tests/ItemPickupMarkerTests.cpp#L172) c: 取得案内へ引き継ぐのは、調べる操作で実際に拾われる1つだけにする。

**tests/ItemPickupPromptTests.cpp**

- [29](../tests/ItemPickupPromptTests.cpp#L29) c: @brief 実際の調査レイとシーン設定を使い、UIの親子構成、取得距離、遮蔽と取得案内の表示条件を検証する
- [139](../tests/ItemPickupPromptTests.cpp#L139) c: シーンに保存された拡張後の距離で、検出結果と取得案内の表示が一致することを確かめる。
- [157](../tests/ItemPickupPromptTests.cpp#L157) c: リーチを伸ばしても、途中の壁を越えて取得できる案内を出してはならない。
- [207](../tests/ItemPickupPromptTests.cpp#L207) c: 電気のスイッチにも案内を出すが、名前を持たないためキーと矢印だけにし、空の帯は出さない。
- [218](../tests/ItemPickupPromptTests.cpp#L218) c: 押しても反応しない無効なスイッチには、押せるように見える案内を出さない。
- [223](../tests/ItemPickupPromptTests.cpp#L223) c: 案内表示だけでなく、拡張したリーチの先でも検出対象を実際に取得できることを確かめる。
- [240](../tests/ItemPickupPromptTests.cpp#L240) c: 案内はアイテムの位置へ追従させるため、ワールド座標を親の中心基準のUI座標へ正しく変換できることを確かめる。

**tests/MoveTutorialTests.cpp**

- [40](../tests/MoveTutorialTests.cpp#L40) c: @brief 1つの操作の案内を構成する帯の部品
- [49](../tests/MoveTutorialTests.cpp#L49) c: @brief 検証に使う案内の部品一式
- [60](../tests/MoveTutorialTests.cpp#L60) c: @brief 実際のゲームループと同じく、案内の判定と2つの帯の表示を1フレーム分進める
- [61](../tests/MoveTutorialTests.cpp#L61) c: @param fixture 更新する案内の部品一式
- [104](../tests/MoveTutorialTests.cpp#L104) c: @brief AlphaSceneの歩き・走りの案内がHUDの下にあり、起床演出と2つの帯を指していることを確認して読み込む
- [155](../tests/MoveTutorialTests.cpp#L155) c: @brief 操作を止めている間は案内を出さず、操作が返ったフレームで歩きと走りを同時に出すことを確認する
- [156](../tests/MoveTutorialTests.cpp#L156) c: @param fixture 検証する案内の部品一式
- [181](../tests/MoveTutorialTests.cpp#L181) c: @brief 歩いても走っても案内は消えず、表示時間（8秒）が過ぎた時に両方が同時に消えることを確認する
- [182](../tests/MoveTutorialTests.cpp#L182) c: @param fixture 検証する案内の部品一式
- [186](../tests/MoveTutorialTests.cpp#L186) c: 歩きと走りを両方行っても、どちらの案内も時間が来るまでは残す。
- [207](../tests/MoveTutorialTests.cpp#L207) c: 案内を終えた後は、同じプレイ中は出さない。
- [213](../tests/MoveTutorialTests.cpp#L213) c: @brief リトライ後にも案内が出て、再び表示時間で両方消えることを確認する
- [214](../tests/MoveTutorialTests.cpp#L214) c: @param fixture 検証する案内の部品一式
- [245](../tests/MoveTutorialTests.cpp#L245) c: @brief 起床演出の後に出す歩き・走りの操作の案内を、AlphaSceneの設定で検証する
- [266](../tests/MoveTutorialTests.cpp#L266) c: AlphaSceneと同じUUIDのプレイヤーと起床演出を置き、案内の参照先として解決させる。

### 部品（コンポーネント）（67件）


**Component/Animation/LimbIK.cpp**

- [82](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L82) c: - 所有者のコンポーネントを並び順に調べ、指定の腕に一致した最初の部品を返す。
- [152](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L152) c: - この腕の最初の部品か確認し、モデルの役割から腕の骨を取得する。必要な骨が無ければ終了する。
- [261](../DirectXFrameworkVer2/Source/Component/Animation/LimbIK.cpp#L261) c: - 腕の保存設定を表示し、同じ腕の部品が重複している場合は警告する。

**Component/Animation/AnimationEventSound.cpp**

- [17](../DirectXFrameworkVer2/Source/Component/Animation/AnimationEventSound.cpp#L17) c: - 有効な先頭の音声部品だけが PlaySE の通知を受け付ける
- [23](../DirectXFrameworkVer2/Source/Component/Animation/AnimationEventSound.cpp#L23) c: 先頭が無効でも後続に肩代わりさせず、先頭を削除した場合は残った部品で鳴らす。

**Component/Animation/AnimationEventSound.h**

- [14](../DirectXFrameworkVer2/Source/Component/Animation/AnimationEventSound.h#L14) c: @brief 同じ GameObject に複数ある場合は先頭の部品だけが音を鳴らす

**Component/Animation/Animator.cpp**

- [22](../DirectXFrameworkVer2/Source/Component/Animation/Animator.cpp#L22) c: - 同じ GameObject で後から更新される部品がそのフレームの再生状態を参照できるよう、更新順を 0 にする

**Component/Animation/Animator.h**

- [33](../DirectXFrameworkVer2/Source/Component/Animation/Animator.h#L33) c: @brief 同じ GameObject で更新順が 0 より大きい部品には、その更新が始まる前に再生イベントが届く

**Component/Enemy/EnemyAnimator.cpp**

- [74](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L74) c: - 候補のクリップを準備し、AI・移動・描画・覗き込みの部品を取得する

**Component/UI/ActionHintBanner.cpp**

- [136](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.cpp#L136) c: 不透明度0でも有効なままだと描画処理が走り続けるため、見えない間は部品ごと無効にする。

**Component/UI/ActionHintBanner.h**

- [17](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L17) c: フェードと表示内容だけを扱う。案内の種類が増えても、表示の部品と見た目はこのComponentを使い回せる。
- [73](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L73) c: @brief 表示部品を取得し、フェードの基準にするシーン上の色を記録する
- [81](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h#L81) c: @brief 不透明度を各部品へ反映し、見えない間は描画部品ごと無効にする

**Component/UI/ControlGuide.h**

- [25](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.h#L25) c: @brief 表示部品を取得し、操作名の列を書き込む。キーの列は最初のUpdateで決める
- [40](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.h#L40) c: 前回反映した表示状態。毎フレーム同じ値を設定し直さないよう、変わった時だけ部品へ反映する。
- [44](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.h#L44) c: @brief 参照先のオブジェクトから表示部品を取得する
- [47](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.h#L47) c: @brief 一覧を構成する部品の有効状態をまとめて切り替える

**Component/UI/DeviceKeyIcon.h**

- [28](../DirectXFrameworkVer2/Source/Component/UI/DeviceKeyIcon.h#L28) c: 表示先が差し替わった場合は、同じ画像キーでも新しい部品へ設定し直す必要があるため、反映先も記録する

**Component/UI/HoldProgressPrompt.h**

- [57](../DirectXFrameworkVer2/Source/Component/UI/HoldProgressPrompt.h#L57) c: @brief 制御用オブジェクトの更新を続けたまま、描画部品だけを表示・非表示にする

**Component/UI/ItemPickupPrompt.cpp**

- [100](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp#L100) c: SceneViewのカメラからは対象が背後にあることもあるため、そのウィンドウでは部品を隠す。
- [153](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp#L153) c: 表示先が差し替わった場合は、DeviceKeyIconが同じ画像キーでも新しい部品へ設定し直す。

**Component/UI/ItemPickupPrompt.h**

- [36](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L36) c: 親のDrawUIは子より先に呼ばれるため、ここで決めた位置で子の部品が描画される。
- [81](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L81) c: @brief 破棄済みの部品を使わないよう、現在のシーンから参照を取り直す
- [89](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h#L89) c: @brief 制御用オブジェクトの更新を続けたまま、描画部品だけを表示・非表示にする

**Component/UI/LoadingScreenController.h**

- [75](../DirectXFrameworkVer2/Source/Component/UI/LoadingScreenController.h#L75) c: @brief UUIDで保存された参照先を実際のUI部品へ解決する。欠けている部品は更新を飛ばす

**Component/UI/PauseMenu.cpp**

- [19](../DirectXFrameworkVer2/Source/Component/UI/PauseMenu.cpp#L19) c: @brief ポーズ画面の各部品をシーン上で差し替えられるように参照を登録する

**Component/UI/Title/TitleMenuController.cpp**

- [32](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.cpp#L32) c: @brief 登録済みUUIDを実際のUI部品へ解決し、存在するボタンだけに操作を設定する

**tests/AnimationBaselineTests.cpp**

- [622](../tests/AnimationBaselineTests.cpp#L622) c: - 編集用と同じシーン読み込みで保存結果を再読込し、登録された部品の値を調べる
- [625](../tests/AnimationBaselineTests.cpp#L625) c: @param saved 初回の保存結果。比較用に確認済みの部品だけを取り除く
- [655](../tests/AnimationBaselineTests.cpp#L655) c: @brief 配布データの再生設定を、部品の読み込み順を逆にしても復元できることを確かめる
- [658](../tests/AnimationBaselineTests.cpp#L658) c: - 保存された2部品を両方の並び順で読み直し、クリップと保存値を比較する

**tests/CrouchTutorialTests.cpp**

- [42](../tests/CrouchTutorialTests.cpp#L42) c: @brief 検証に使う案内の部品一式
- [56](../tests/CrouchTutorialTests.cpp#L56) c: @param fixture 更新する案内の部品一式
- [90](../tests/CrouchTutorialTests.cpp#L90) c: @param fixture やり直す案内の部品一式
- [100](../tests/CrouchTutorialTests.cpp#L100) c: @brief 案内の部品が表示されているかと、帯・文字の不透明度を確認する
- [101](../tests/CrouchTutorialTests.cpp#L101) c: @param fixture 確認する案内の部品一式
- [102](../tests/CrouchTutorialTests.cpp#L102) c: @param opacity 期待する不透明度。0なら部品がすべて無効になっていること
- [118](../tests/CrouchTutorialTests.cpp#L118) c: @brief AlphaSceneの案内の設定が、入口側のカバーとHUDのCanvasを指していることを確認し、案内の部品を読み込む
- [160](../tests/CrouchTutorialTests.cpp#L160) c: @param fixture 検証する案内の部品一式
- [219](../tests/CrouchTutorialTests.cpp#L219) c: @param fixture 検証する案内の部品一式
- [239](../tests/CrouchTutorialTests.cpp#L239) c: @param fixture 検証する案内の部品一式
- [317](../tests/CrouchTutorialTests.cpp#L317) c: Edit中は配置を確認できるよう、部品を表示したままにする。

**tests/DoorBarricadeTests.cpp**

- [814](../tests/DoorBarricadeTests.cpp#L814) c: プレイヤーの本物の設定のまま、廊下から玄関の正面へ立たせる。敵などを動かさないよう必要な部品だけ開始する。

**tests/EnemyCookingTests.cpp**

- [80](../tests/EnemyCookingTests.cpp#L80) c: @brief 調理クリップの同じイベントを通過させ、部品の有無・重複・無効化で鳴る回数を確認する
- [82](../tests/EnemyCookingTests.cpp#L82) c: - 音声部品を持たないモデルで再生し、通知だけでは音が出ないことを調べる
- [83](../tests/EnemyCookingTests.cpp#L83) c: - 音声部品の前後で通知順を記録し、重複・無効化・削除時に鳴る回数と発生元を調べる
- [107](../tests/EnemyCookingTests.cpp#L107) c: 同じ更新順なら追加順が効き、後から付けても小さい更新順の部品には先に届く。
- [146](../tests/EnemyCookingTests.cpp#L146) c: 調理音のイベントをAIの更新前に進める再生部品

**tests/EnemyPeekTests.cpp**

- [116](../tests/EnemyPeekTests.cpp#L116) c: @brief テストで作る捜索ステートと、その動作に要るAIの部品
- [125](../tests/EnemyPeekTests.cpp#L125) c: @brief 最後に見た位置を探す捜索（存在確率を使わない）を動かすための部品を用意する
- [127](../tests/EnemyPeekTests.cpp#L127) c: @param rig 用意する部品の格納先。ステートが部品を指すため、呼び出し側が持つ

**tests/EntranceExitClearTests.cpp**

- [44](../tests/EntranceExitClearTests.cpp#L44) c: @brief 検証に使うAlphaSceneの部品一式
- [94](../tests/EntranceExitClearTests.cpp#L94) c: @brief 本物のAlphaSceneを読み込み、玄関の正面に立たせたプレイヤーと関係する部品だけを開始する
- [146](../tests/EntranceExitClearTests.cpp#L146) c: 廊下から玄関の正面へ、屋外の方を向いて立たせる。敵などを動かさないよう必要な部品だけ開始する。

**tests/ItemPickupPromptTests.cpp**

- [112](../tests/ItemPickupPromptTests.cpp#L112) c: 親の移動量だけ各部品が追従することを確認し、矩形計算の浮動小数点誤差だけ許容する。

**tests/LimbIKTests.cpp**

- [1106](../tests/LimbIKTests.cpp#L1106) c: - Prefab の更新後も、保存した番号から左右の部品を探し直せることを確かめる。

**tests/MoveTutorialTests.cpp**

- [40](../tests/MoveTutorialTests.cpp#L40) c: @brief 1つの操作の案内を構成する帯の部品
- [49](../tests/MoveTutorialTests.cpp#L49) c: @brief 検証に使う案内の部品一式
- [61](../tests/MoveTutorialTests.cpp#L61) c: @param fixture 更新する案内の部品一式
- [87](../tests/MoveTutorialTests.cpp#L87) c: @brief AlphaSceneの帯の部品をUUIDの接頭辞から取得する
- [90](../tests/MoveTutorialTests.cpp#L90) c: @return 取得した帯の部品
- [156](../tests/MoveTutorialTests.cpp#L156) c: @param fixture 検証する案内の部品一式
- [182](../tests/MoveTutorialTests.cpp#L182) c: @param fixture 検証する案内の部品一式
- [214](../tests/MoveTutorialTests.cpp#L214) c: @param fixture 検証する案内の部品一式

**tests/PeekPlanTests.cpp**

- [92](../tests/PeekPlanTests.cpp#L92) c: @param fixture Wardenの部品
- [220](../tests/PeekPlanTests.cpp#L220) c: @param fixture Wardenの部品
- [258](../tests/PeekPlanTests.cpp#L258) c: @return テストで使う部品

### 一式（テストのフィクスチャ）（42件）


**tests/BottleThrowTests.cpp**

- [264](../tests/BottleThrowTests.cpp#L264) c: @return 作成した部屋の参照一式
- [298](../tests/BottleThrowTests.cpp#L298) c: @param room 部屋の参照一式
- [335](../tests/BottleThrowTests.cpp#L335) c: @param room 部屋の参照一式

**tests/CrouchTutorialTests.cpp**

- [42](../tests/CrouchTutorialTests.cpp#L42) c: @brief 検証に使う案内の部品一式
- [56](../tests/CrouchTutorialTests.cpp#L56) c: @param fixture 更新する案内の部品一式
- [90](../tests/CrouchTutorialTests.cpp#L90) c: @param fixture やり直す案内の部品一式
- [101](../tests/CrouchTutorialTests.cpp#L101) c: @param fixture 確認する案内の部品一式
- [160](../tests/CrouchTutorialTests.cpp#L160) c: @param fixture 検証する案内の部品一式
- [219](../tests/CrouchTutorialTests.cpp#L219) c: @param fixture 検証する案内の部品一式
- [239](../tests/CrouchTutorialTests.cpp#L239) c: @param fixture 検証する案内の部品一式

**tests/DoorBarricadeTests.cpp**

- [46](../tests/DoorBarricadeTests.cpp#L46) c: @brief 検証に使うプレイヤー一式
- [55](../tests/DoorBarricadeTests.cpp#L55) c: @brief 検証に使うドア一式
- [63](../tests/DoorBarricadeTests.cpp#L63) c: @brief 検証に使う案内UI一式
- [77](../tests/DoorBarricadeTests.cpp#L77) c: @return 作成した案内UI一式
- [112](../tests/DoorBarricadeTests.cpp#L112) c: @return 作成したプレイヤー一式
- [132](../tests/DoorBarricadeTests.cpp#L132) c: @return 作成したドア一式

**tests/DoorPushTests.cpp**

- [35](../tests/DoorPushTests.cpp#L35) c: @brief 検証に使うドアと周りのGameObject一式
- [52](../tests/DoorPushTests.cpp#L52) c: @param fixture 検証対象一式
- [65](../tests/DoorPushTests.cpp#L65) c: @param fixture 検証対象一式

**tests/EnemyCookingTests.cpp**

- [138](../tests/EnemyCookingTests.cpp#L138) c: @brief 検証に使う敵のComponent一式

**tests/EntranceExitClearTests.cpp**

- [44](../tests/EntranceExitClearTests.cpp#L44) c: @brief 検証に使うAlphaSceneの部品一式
- [65](../tests/EntranceExitClearTests.cpp#L65) c: @param fixture 検証対象一式
- [95](../tests/EntranceExitClearTests.cpp#L95) c: @return 検証対象一式

**tests/LighterFlameTests.cpp**

- [52](../tests/LighterFlameTests.cpp#L52) c: @brief 炎の子をライトより先に作り、子の走査順に依存しない実コンポーネントを組む @return 生成したライター一式

**tests/MoveTutorialTests.cpp**

- [49](../tests/MoveTutorialTests.cpp#L49) c: @brief 検証に使う案内の部品一式
- [61](../tests/MoveTutorialTests.cpp#L61) c: @param fixture 更新する案内の部品一式
- [156](../tests/MoveTutorialTests.cpp#L156) c: @param fixture 検証する案内の部品一式
- [182](../tests/MoveTutorialTests.cpp#L182) c: @param fixture 検証する案内の部品一式
- [214](../tests/MoveTutorialTests.cpp#L214) c: @param fixture 検証する案内の部品一式

**tests/PatrolRouteTests.cpp**

- [38](../tests/PatrolRouteTests.cpp#L38) c: @brief 検証に使う敵のComponent一式
- [115](../tests/PatrolRouteTests.cpp#L115) c: @return 作成した敵のComponent一式

**tests/PlayerMarkerPostureTests.cpp**

- [69](../tests/PlayerMarkerPostureTests.cpp#L69) c: @brief 合成シーンで使うプレイヤー・マーカー・敵・家具の一式
- [86](../tests/PlayerMarkerPostureTests.cpp#L86) c: @param fixture 更新する一式
- [99](../tests/PlayerMarkerPostureTests.cpp#L99) c: @param fixture 確認する一式
- [122](../tests/PlayerMarkerPostureTests.cpp#L122) c: @param fixture 確認する一式
- [136](../tests/PlayerMarkerPostureTests.cpp#L136) c: @param fixture 更新する一式
- [172](../tests/PlayerMarkerPostureTests.cpp#L172) c: @param fixture 更新する一式
- [187](../tests/PlayerMarkerPostureTests.cpp#L187) c: @return 作成した一式

**tests/VentCoverBehaviourTests.cpp**

- [37](../tests/VentCoverBehaviourTests.cpp#L37) c: @brief 検証に使うプレイヤー一式
- [46](../tests/VentCoverBehaviourTests.cpp#L46) c: @brief 検証に使うカバー一式
- [59](../tests/VentCoverBehaviourTests.cpp#L59) c: @return 作成したプレイヤー一式
- [79](../tests/VentCoverBehaviourTests.cpp#L79) c: @return 作成したカバー一式

### 確認専用値（30件）


**Component/Camera/FirstPersonCamera.cpp**

- [13](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L13) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Camera/SceneCameraController.cpp**

- [18](../DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.cpp#L18) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/Collider/BoxCollider.cpp**

- [14](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp#L14) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/Collider/CapsuleCollider.cpp**

- [14](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp#L14) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/Collider/Collider.cpp**

- [7](../DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.cpp#L7) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/Collider/MeshCollider.cpp**

- [245](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp#L245) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/LightComponent.cpp**

- [16](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp#L16) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/MeshRenderer.cpp**

- [14](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L14) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Common/ParticleEmitter.h**

- [24](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h#L24) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Enemy/EnemyAIController.cpp**

- [23](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp#L23) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
- [33](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp#L33) c: 切り替えの効果を直下のCan See Player / Heard Soundで確かめられるよう、確認専用値より先に登録する。

**Component/Enemy/EnemyAreaAwareness.cpp**

- [81](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAreaAwareness.cpp#L81) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Enemy/EnemyAttack.cpp**

- [39](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L39) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Enemy/EnemyMover.cpp**

- [23](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp#L23) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Enemy/EnemyVision.cpp**

- [28](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L28) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Enemy/WeaponSparkEmitter.h**

- [30](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h#L30) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Item/HealingItem.cpp**

- [8](../DirectXFrameworkVer2/Source/Component/Item/HealingItem.cpp#L8) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Item/LighterFlameRenderer.h**

- [22](../DirectXFrameworkVer2/Source/Component/Item/LighterFlameRenderer.h#L22) c: @brief 炎の調整項目と確認専用値を登録する @param owner 所有者 @param updateOrder 更新順序

**Component/NavMesh/NavMeshAgent.cpp**

- [10](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp#L10) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Player/PlayerDamageVignette.cpp**

- [46](../DirectXFrameworkVer2/Source/Component/Player/PlayerDamageVignette.cpp#L46) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Player/PlayerDetector.cpp**

- [60](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.cpp#L60) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Player/PlayerHealth.cpp**

- [9](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp#L9) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Player/PlayerInventory.cpp**

- [17](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L17) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Player/PlayerLightExposure.cpp**

- [9](../DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.cpp#L9) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/Player/PlayerMover.cpp**

- [21](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp#L21) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/TitleRotateStageBehaviour.cpp**

- [15](../DirectXFrameworkVer2/Source/Component/TitleRotateStageBehaviour.cpp#L15) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/UI/Button.cpp**

- [38](../DirectXFrameworkVer2/Source/Component/UI/Button.cpp#L38) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/UI/Image.cpp**

- [27](../DirectXFrameworkVer2/Source/Component/UI/Image.cpp#L27) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/UI/RectTransform.cpp**

- [8](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp#L8) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

**Component/UI/UIText.cpp**

- [61](../DirectXFrameworkVer2/Source/Component/UI/UIText.cpp#L61) c: @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する

### 用途指定（18件）


**Component/Base/Component.h**

- [55](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L55) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [69](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L69) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [110](../DirectXFrameworkVer2/Source/Component/Base/Component.h#L110) c: @param flags Inspector表示・永続化・読み取り専用の用途指定

**Component/Property/PropertyRegistry.cpp**

- [117](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L117) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [243](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L243) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [277](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L277) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [308](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L308) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [347](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L347) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [375](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L375) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [528](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L528) c: @param flags Inspector表示・永続化・読み取り専用の用途指定

**Component/Property/PropertyRegistry.h**

- [46](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L46) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [65](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L65) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [74](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L74) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [83](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L83) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [92](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L92) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [104](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L104) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [115](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L115) c: @param flags Inspector表示・永続化・読み取り専用の用途指定
- [161](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h#L161) c: @param flags Inspector表示・永続化・読み取り専用の用途指定

### 利用者（15件）


**Component/Property/PropertyRegistry.cpp**

- [143](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp#L143) c: 表示だけではRuntime値を補正せず、利用者が編集したときだけ制約を適用する。

**System/Debug/AnimationEventEditor.cpp**

- [96](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L96) c: @param requestedTime 利用者が指定した再生時刻（秒）の格納先
- [97](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L97) c: @return 利用者が再生時刻を指定した場合はtrue

**System/Debug/AnimationEventEditor.h**

- [23](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L23) c: @param requestedTime 利用者が指定した再生時刻（秒）の格納先
- [24](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L24) c: @return 利用者が再生時刻を指定した場合はtrue
- [52](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L52) c: @param requestedTime 利用者が指定した再生時刻の格納先
- [53](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L53) c: @return 利用者が再生時刻を指定した場合はtrue
- [61](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L61) c: @param requestedTime 利用者が指定した再生時刻の格納先
- [62](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L62) c: @return 利用者が再生時刻を指定した場合はtrue
- [70](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L70) c: @param requestedTime 利用者が指定した再生時刻の格納先
- [71](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h#L71) c: @return 利用者が再生時刻を指定した場合はtrue

**System/Render/Particle/ParticleEffectEditor.cpp**

- [57](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectEditor.cpp#L57) c: 別名で保存した後は新しい設定を編集できるよう、この利用者の参照先も切り替える。

**System/Render/Particle/ParticleEffectLibrary.cpp**

- [71](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.cpp#L71) c: 既に誰かが使っている名前へ上書き保存した場合も、取得済みの利用者が新しい値を見るよう中身を書き換える。

**System/Render/Particle/ParticleEffectLibrary.h**

- [13](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.h#L13) c: 同じ名前の設定は1つのインスタンスを全ての利用者で共有する。
- [52](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.h#L52) c: 共有中のインスタンスの値を書き換えるため、取得済みの利用者にもそのまま反映される。

### 画素（57件）


**DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl**

- [27](../DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl#L27) c: 窓が画面を大きく占めるときの負荷を抑えるため、画素ごとに三角関数で求めず表にしておく。
- [54](../DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl#L54) c: 画素ごとに円盤を回し、同じ模様の繰り返しを磨りガラスの細かな粒へ置き換える。

**Component/Environment/WindowGlassRenderer.h**

- [31](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h#L31) c: 読み取り位置を画素ごとに回転させる強さ。0で回転せず、大きいほど細かな粒が目立つ。

**Component/Player/PlayerDamageVignette.cpp**

- [21](../DirectXFrameworkVer2/Source/Component/Player/PlayerDamageVignette.cpp#L21) c: シェーダーは境界の幅に最小値を設けているため、幅0でも中央の画素まで確実に色が付くよう余裕を持たせる。

**System/Image/Texture.h**

- [19](../DirectXFrameworkVer2/Source/System/Image/Texture.h#L19) c: @brief デコード済みのRGBA画素からテクスチャとSRVを生成する
- [20](../DirectXFrameworkVer2/Source/System/Image/Texture.h#L20) c: @param pixels mWidth×mHeight分のRGBA画素。生成後の解放は呼び出し側が行う

**System/Render/Shadow/ShadowRenderer.cpp**

- [171](../DirectXFrameworkVer2/Source/System/Render/Shadow/ShadowRenderer.cpp#L171) c: Shadow Passごとに全画素を未遮蔽の深度へ戻す。

**tests/CurtainTests.cpp**

- [300](../tests/CurtainTests.cpp#L300) c: @brief 描画結果を0から1の明るさの配列として読み戻す @param source 読み戻すテクスチャ @return 画素ごとの明るさ
- [316](../tests/CurtainTests.cpp#L316) c: @brief 表からも裏からも布が見え、裏面が裏側のライトで照らされることを実際の画素で検証する
- [368](../tests/CurtainTests.cpp#L368) c: @brief 実際のAlphaSceneのキッチンの窓の両側に吊り、揺れと影を画像と画素で検証する

**tests/DamageVignetteTests.cpp**

- [47](../tests/DamageVignetteTests.cpp#L47) c: @brief 読み戻した1画素のRGB
- [132](../tests/DamageVignetteTests.cpp#L132) c: VHSのノイズで1画素ごとに値が揺れるため、周囲の平均で比べる。

**tests/DoorBarricadeTests.cpp**

- [571](../tests/DoorBarricadeTests.cpp#L571) c: @brief 描画結果のうち白に近い画素の位置
- [578](../tests/DoorBarricadeTests.cpp#L578) c: @brief 指定の画素が白に近いかを返す @param x 列 @param y 行 @return 白に近い場合はtrue
- [585](../tests/DoorBarricadeTests.cpp#L585) c: @brief 指定範囲の白に近い画素を数える
- [588](../tests/DoorBarricadeTests.cpp#L588) c: @return 白に近い画素の数
- [604](../tests/DoorBarricadeTests.cpp#L604) c: @brief 中心から指定の方向へ進み、最初に白い画素が現れるまでの距離を求める
- [626](../tests/DoorBarricadeTests.cpp#L626) c: @brief 描画結果を読み戻し、白に近い画素を求める
- [628](../tests/DoorBarricadeTests.cpp#L628) c: @return 白に近い画素の位置
- [642](../tests/DoorBarricadeTests.cpp#L642) c: 描画先の形式によらず比べられるよう、BGRAの3成分がどれも十分明るい画素を白とする。
- [651](../tests/DoorBarricadeTests.cpp#L651) c: @brief 本番のパス順でドアと案内を描き、残量に応じて輪が欠けることを画素で検証する
- [695](../tests/DoorBarricadeTests.cpp#L695) c: @brief 本番のパス順で1フレーム描き、画像へ保存して白に近い画素を返す

**tests/HeldItemUnlitTests.cpp**

- [41](../tests/HeldItemUnlitTests.cpp#L41) c: @brief 本番のパス順でシーンを1フレーム描いて保存し、各画素の明るさを返す
- [115](../tests/HeldItemUnlitTests.cpp#L115) c: 環境光を調整しても判定が崩れにくいよう、見た目で分かる程度の差がある画素だけを数える。

**tests/LimbIKTests.cpp**

- [829](../tests/LimbIKTests.cpp#L829) c: - Animator が付く前のモデルを描画し、画素を記録する
- [831](../tests/LimbIKTests.cpp#L831) c: - Animator を外し、最初に描画した初期姿勢に戻ることを画素で比較する

**tests/NavMeshAgentPathDebugTests.cpp**

- [34](../tests/NavMeshAgentPathDebugTests.cpp#L34) c: @brief 読み戻した画像で、経路線が塗った画素を数える
- [41](../tests/NavMeshAgentPathDebugTests.cpp#L41) c: @brief 黒で消した背景の上に赤で描くため、赤成分が半分を超えた画素を経路線が塗った画素とみなす
- [47](../tests/NavMeshAgentPathDebugTests.cpp#L47) c: @brief 指定した列で塗られた画素の数を返す。画面を横切る経路線の太さを測るのに使う
- [154](../tests/NavMeshAgentPathDebugTests.cpp#L154) c: @param measured 塗られた画素の数
- [160](../tests/NavMeshAgentPathDebugTests.cpp#L160) c: 帯の縁が画素の中心に重なるかどうかで、ラスタライズの結果は1画素ずれることがあるため、前後1画素を許す。
- [176](../tests/NavMeshAgentPathDebugTests.cpp#L176) c: 経路の端点（x=±3）は画面の中央から左右へ約66画素の位置に映るため、その内側の列で太さを測る。
- [185](../tests/NavMeshAgentPathDebugTests.cpp#L185) c: 1ピクセルの線のままだと、太さを変えても塗られる画素の数は変わらない。

**tests/RenderTestSupport.h**

- [33](../tests/RenderTestSupport.h#L33) c: @brief 描画結果をCPUへ読み戻し、画素の行を上から順に処理する

**tests/SceneLoaderTests.cpp**

- [426](../tests/SceneLoaderTests.cpp#L426) c: @brief GPUから読み戻した描画結果。上から順に並んだRGBA8の画素を持つ
- [440](../tests/SceneLoaderTests.cpp#L440) c: @brief 矩形内の明るい画素を数え、文字が実際に描かれたかを調べる
- [443](../tests/SceneLoaderTests.cpp#L443) c: @return 明るい画素の数
- [460](../tests/SceneLoaderTests.cpp#L460) c: @brief ロード画面をGPUで描画し、バー・炎・文字が想定の位置に見えることを画素で確認する

**tests/SkeletalMeshTests.cpp**

- [919](../tests/SkeletalMeshTests.cpp#L919) c: マウス座標はピクセルに丸められる。1画素程度の丸めを許して同じ時刻を選んだことを確かめる。

**tests/TextRendererSmokeTest.cpp**

- [14](../tests/TextRendererSmokeTest.cpp#L14) c: GPUの描画結果を読み戻し、文字の画素と透明背景、乗算済みアルファを確認する。

**tests/TextureMipSmokeTest.cpp**

- [14](../tests/TextureMipSmokeTest.cpp#L14) c: @brief 本番のSetGPUで設定したSRVを取得し、最小ミップの画素まで確認する

**tests/ThickLineShaderTests.cpp**

- [23](../tests/ThickLineShaderTests.cpp#L23) c: @brief 読み戻した画像で、線が塗られた画素を数えるための白黒の判定を持つ
- [30](../tests/ThickLineShaderTests.cpp#L30) c: @brief 黒で消した背景の上に白で描くため、赤成分が半分を超えた画素を線が塗った画素とみなす
- [36](../tests/ThickLineShaderTests.cpp#L36) c: @brief 指定した列で塗られた画素の数を返す。横向きの線の太さを測るのに使う
- [47](../tests/ThickLineShaderTests.cpp#L47) c: @brief 指定した行で塗られた画素の数を返す。縦向きの線の太さを測るのに使う
- [58](../tests/ThickLineShaderTests.cpp#L58) c: @brief 指定した範囲の列に、塗られた画素が1つでもあるかを返す
- [105](../tests/ThickLineShaderTests.cpp#L105) c: @brief 本番のデバッグ描画と同じ状態で、太線や三角形を描いて画素を読み戻す
- [224](../tests/ThickLineShaderTests.cpp#L224) c: @param measured 塗られた画素の数
- [230](../tests/ThickLineShaderTests.cpp#L230) c: 帯の縁が画素の中心に重なるかどうかで、ラスタライズの結果は1画素ずれることがあるため、前後1画素を許す。

**tests/UITextTypewriterTests.cpp**

- [127](../tests/UITextTypewriterTests.cpp#L127) c: @brief 実際のUI描画結果を画像と画素列へ取り出し、文字送りが描画にも反映されることを調べる
- [131](../tests/UITextTypewriterTests.cpp#L131) c: @return 描画された画素列

**tests/WakeUpCutsceneTests.cpp**

- [169](../tests/WakeUpCutsceneTests.cpp#L169) c: 半径は1080p換算で渡すため、小さな検証用画像でも実画素で14ピクセルになるよう換算する。

**tests/WindowGlassTests.cpp**

- [45](../tests/WindowGlassTests.cpp#L45) c: @brief 読み戻した画像の1画素を0から1で取り出す
- [293](../tests/WindowGlassTests.cpp#L293) c: @brief 本番のRendererで透明度・色・ぼかし・ライト・深度・GPU状態を実際の画素で検証する
- [305](../tests/WindowGlassTests.cpp#L305) c: カメラの視野全体を覆い、どの画素もガラス越しの色になるようにする。
- [483](../tests/WindowGlassTests.cpp#L483) c: @brief 実際のAlphaSceneを読み込み、窓越しの敵・廊下の壁の影・窓の当たり判定を画像と画素で検証する
- [545](../tests/WindowGlassTests.cpp#L545) c: @brief 画面中央の範囲の、明るさの差の合計と隣接画素の最大差を求める

### キャンパス（誤字）（2件）


**System/Render/Renderer.cpp**

- [730](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L730) c: 描画先のキャンパスと使用する深度バッファを指定する
- [780](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp#L780) c: 描画先キャンパスを塗りつぶし

