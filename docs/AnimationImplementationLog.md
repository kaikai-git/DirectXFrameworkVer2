# アニメーション改修の実装記録

## 0　基準採取前に停止（2026-12-06）

- 対象は `dev` の `6f14298b`。仕様書11.1では個別倍率2で1フレームを2回に分けるが、現行の `GameObject::UpdateRuntime` は2倍の経過時間で1回だけ更新する。個別倍率0では通常更新を呼ばない。
- ゲーム内ポーズは Play のまま非スケール更新を続け、通常更新を止める。エディターの Pause は別経路の `Scene::UpdateEditorPaused` に入る。
- 11.2で求めるフレームごとのイベント・命中・攻撃終了の期待値に関わるため、採取前に確認する。推奨は全体倍率1に固定し、現行の個別倍率1・2で基準を採ること。旧サブステップを必要とする場合は基準を採る前に方針を決める。
- Debug・Release のビルド、テスト2回、起動確認、基準データの採取は未実施。実装・JSON変更・コミットはなく、A-1は未着手。

## 0　現行 HEAD の基準を2回記録

- `dev` の `6f14298b` で採取。ユーザー指定により全体倍率1、個別倍率1・2、フレーム内の通常更新は1回。コミットは作成しない。
- テストのみ追加。Wardenの85骨とCaptiveの31骨を各12フレーム描画し、全骨のモデル空間行列、体のワールド行列、IK後の頭と両手首、クリップ時刻、点イベントの通知順を採った。4シーンと一般女性Prefabの保存結果は作業用ファイルで比較し、ゲームのJSONは変更していない。
- プレイヤーへの命中・机の破壊は、振り始めから個別倍率1で65フレーム、倍率2で32フレーム。追跡復帰はそれぞれ151・76フレーム。攻撃試験は60 fpsで、攻撃開始距離も記録した。
- Debug・Release x64のビルドと、両構成の本体オブジェクトをリンクした起動試験が成功。Debugでは編集用AlphaSceneからタイトルを開いてPlayへ入り、Releaseでは初期タイトルから開始。タイトルからロードを経てAlphaSceneを描画し、初回の敵の頭の行列を取得できた。Release初回はC1902、再試行時は古いオブジェクトの未解決参照があり、VS2022の同じ出力先でReleaseを再構築して解消した。
- 既存ランナー58本を2回、各回46成功・12失敗。テスト名・失敗項目・終了コードが一致。古時計の0xC0000005は両回とも `Renderer::CreateVertexShader` の `Renderer.cpp:830`。全項目と実行コマンドは [AnimationBaselineRuns.json](../tests/AnimationBaselineRuns.json)、実行ログは `x64/AnimationImplementation/6f14298b/run1`・`run2` に保存した。
- 追加した `AnimationBaselineTests`（`EventLog`・`AttackDriver` と採取関数）、`AnimationStartupTests`、各ランナー、期待値をプロジェクトに登録。`TestCommon.ps1` にRelease構成を追加。11ファイルすべての2回の採取値と [AnimationBaseline.zip](../tests/AnimationBaseline.zip) がバイト単位で一致し、通常の比較ランナーも成功した。


## A-1　モデルを替えた直後の描画を直す（全テストの照合途中）

- ユーザー指定により未ステージ・未コミット。種類は不具合修正。ゲーム側の変更は `SkeletalMeshRenderer.cpp`・`.h`。既存の `SetModel` で旧姿勢を消すときにスキンの再計算を予約し、Edit・Pause中でも次の描画で新モデルに現在のクリップ姿勢を反映する。ゲームのクラス・関数の追加削除、ゲームJSONの変更はない。
- `tests/LimbIKTests.cpp` に `TestModelReplacement` を追加。再生位置を40%に固定してCaptiveからWardenに替え、初回描画の鉈の行列を参照と比較する。修正前は初回描画の項目で失敗、修正後は成功。目視確認はEditまたはエディターのPauseで、モデルを替えた瞬間の姿勢を見る。
- VS2022 のDebug・Release x64はビルド成功。タイトルからAlphaSceneの初回描画まで両構成で成功し、姿勢・イベント・攻撃・保存データ全11ファイルはフェーズ0と一致した。
- 既存58本のうち31本で結果を記録。古時計の例外位置もフェーズ0と同じ `Renderer.cpp:830`。ライター試験で基準と同じ初期ライトの失敗を確認した時点で、Escapeにより画面操作を停止した。ライターの終了コードと残りを含む全58本の最終照合は未確認。実行ログは `x64/AnimationImplementation/A-1`。
- 基準ランナーには前回の出力で今回の欠落を見落とさないよう採取先のJSONを片付ける処理を追加した。この追記後の再実行は未確認。A-1のビルド時は作業ツリーに今回の対象外の変更も存在した。

### A-1　残りの照合完了

既存58本を完走し、46成功・12失敗。ライターを含め失敗名・項目・終了コードがすべてフェーズ0と一致した。前回の採取出力を片付けてから比較ランナーも再実行し、11ファイルすべて一致した。記録は `x64/AnimationImplementation/A-1`。

## A-2　イベントの長さとHitbox区間を検証する

- 種類は「足す」。未ステージ・未コミット。`AnimationEvent.h/.cpp` に `duration`・`AnimationTimeRange`・`RebuildHitboxRange` を追加し、読み込み時と編集時に区間を検証する。`ResourceManager.cpp` から読み込み済みクリップの長さを渡す。壊れた行だけを除き、重複したHitboxは無効にする。
- `AnimationBlender.h/.cpp` は点だけを通知し、ループ再生中のHitboxは警告する。`AnimationEventEditor.cpp` は検証後も有効な行だけを編集する。既存イベントの遊び・見た目とゲームJSONに変更はない。
- `SkeletalMeshTests.cpp` に不正な型・範囲・重複・長さ0の検証、既存5本を作業用コピーで読み→保存→読みして点通知の時刻・名前・引数・順序を比較するテストを追加。すべて成功した。
- Debug・Release x64の本体ビルドとタイトルからAlphaScene初回描画が成功。既存58本は46成功・12失敗で、失敗名・項目・終了コードまでフェーズ0と一致し、追加の基準11ファイルも一致した。実行記録は `x64/AnimationImplementation/A-2`。

## A-3　描いた姿勢とクリップ時刻を一緒に記録する

- 種類は「足す」。未ステージ・未コミット。`PoseRecord.h` に `PoseRecord`・`PosedClipTime` を追加し、プロジェクトに登録。`SkeletalMeshRenderer.h/.cpp` の `RecordPose` と `TryGetPosedNodeWorldMatrix` で、骨と同じ評価時点の再生情報と配置を読めるようにした。
- `AnimationClip.h`・`SkeletalMesh.cpp` で登録キーを保持し、`AnimationBlender.h/.cpp` で各トラックのループと自然終了を記録する。シーク・再生の切り直し・モデル差し替えで連続性を切る。ゲームJSONと見た目は同じ。
- `LimbIKTests.cpp` で影→本体→別ビューの評価が1回であること、未描画・無効化・モデル差し替えの通し番号、記録後に変えた体の位置とイベント区間、フェード元と現在トラック、自然終了とシークを確認。確認用の別アプリは不要。
- Debug・Release x64ビルドと両構成の起動試験が成功。既存58本は46成功・12失敗で失敗名・項目・終了コードが基準と一致、11ファイルも一致。実行記録は `x64/AnimationImplementation/A-3`。
- 実行中に通常のDebugリンクログが更新され、2本が旧 `Debug/Verified` のオブジェクトでリンクされた。歩き・走り案内は `PlayerMover::LoadComponent` の仮想呼び出しでアクセス違反。メッシュ深度も旧リンクだった。元の結果を保存し、PlayerMover.cppの更新日時を更新してVS2022で両構成をビルドし直し、両テストを通常のDebugオブジェクトで再実行した。再実行は両方成功。証拠は `A-3/relinked`。

## A-4　イベント編集に開始・終了フレームと区間の帯を足す

- 種類は「足す（エディター）」。未ステージ・未コミット。`AnimationEventEditor.h/.cpp` の `SecondsToTick`・`TickToSeconds` で編集欄とドラッグの換算を共通にした。ゲームのJSONの変更はなし。
- イベント編集では開始と終了を整数tickで入力できる。上段には終了を含まない帯が出る。同じ時刻に点があっても、上段を押すとシークし、下段では点だけを動かせる。
- `SkeletalMeshTests.cpp` に24・29.97・60 tick/秒の往復、保存後の終了tick、ImGuiへのマウス入力によるシークと点のドラッグを追加。
- Debug・Release x64のビルドと起動に成功。既存58本は46成功・12失敗。失敗名・項目・終了コードはフェーズ0と同じ。基準の11ファイルも一致。結果は `x64/AnimationImplementation/A-4`。
- 1回目の敵デバッグ操作テストは `Application.obj` の再生成と重なり、リンクでLNK1181。元のエラーを保存し、生成が終わったオブジェクトで再実行して成功した。再実行は `A-4/relinked`。

### A-5の比較で許す差（実装前の記録）

AlphaScene・NPCTestScene・DebugSceneの各Warden（Enemy、Warden_Mesh_v30）に有効な `WeaponHitbox` を1個追加する。骨は `prop_cleaver`、ワールド半径は0.5。刃元 (0.07990062, 0.30861498, 0.06583857)、刃先 (0.06927485, 1.07455986, 0.06076688) は、ゲームが取り込むFBXの刃（Long sharpened edge.001）の両断面の中心を骨のローカル座標へ移した値。3シーンは同じ値を使う。
各シーンで読み込み・保存・再読み込みした値を検証し、追加1件を含む保存結果を別に残す。フェーズ0との比較用コピーから、そのWardenの確認済みの1件だけを除く。残りのシリアライズ、姿勢・移動・攻撃、既存テストの失敗項目・終了コードは完全一致を求める。

## A-5　Wardenの鉈に表示用の判定カプセルを足す

- 種類は「足す＋データ」。未ステージ・未コミット。`WeaponHitbox.h/.cpp` の `TryGetDisplayBlade`・`DrawDebug` は描いた姿勢を読む。`ResetSwingSample`・`SweepAgainst` は振りの履歴を管理する。`System/Animation/WeaponSweep.h/.cpp` に、刃の両端をワールド座標へ移す計算と、有効な区間だけを分けて調べる計算を置いた。4ファイルをプロジェクトとフィルターに追加し、コンポーネントをファクトリーに登録。
- `EnemyAIContext.h`・`EnemyAIController.cpp`・`StateChase.cpp`・`StateAttack.cpp` を変更。攻撃用の部品は所有者から使う時点で取得する。攻撃中は鉈を調べ、その結果は表示だけに使う。プレイヤーへのダメージと家具を壊す時刻は従来どおり。
- AlphaScene・NPCTestScene・DebugSceneのWardenに各1個追加。ゲームデータでは区間がまだ無いため、AIのデバッグ描画で灰色のカプセルが鉈に追従する。A-6のイベントデータは追加していない。
- `LimbIKTests.cpp` に回転・平行移動・区間の通過・境界・上限・不正な半径と、実モデルのシーク、振りの初回、連続した姿勢で箱とカプセルに当てるテストを追加。`AnimationBaselineTests.cpp` では3シーンを読み→保存→再読込し、追加の値と個数を検証した。`BreakableTableBehaviourTests.cpp` ではテストの所有者指定を新しい参照方法に合わせた。
- Debug・Release x64のビルドと起動に成功。既存58本は46成功・12失敗で、失敗名・項目・終了コードも基準と一致。事前に記録した3件を除くと11ファイルすべてがフェーズ0と一致した。追加を含む3シーンの保存結果は `x64/AnimationBaselineTests/serialization`、実行記録は `x64/AnimationImplementation/A-5`。
- Wardenの実際の縮尺で2つの姿勢を描画し、横に構えた鉈と振り上げた鉈のどちらも灰色のカプセルが刃に沿うことを画像で確認した。色変更前の画像は `x64/AnimationImplementation/A-5/color/warden-early-before.png` と `warden-raised-before.png`。エディターではAIデバッグ表示を有効にし、攻撃クリップをシークすると刃元から刃先までの位置を確認できる。
- A-5開始時の `dev` は別作業の `fbeb2a0f`。フェーズ0の `6f14298b` と比べ、フレーム待機やウィンドウの実装に変更があるが、Timeの倍率・通常更新・Pauseの経路は同じ。アニメーションの変更はこのコミットに含まれない。

### A-5　区間外の鉈を赤系に変更（リンク待ち）

ユーザー指定で `WeaponHitbox::DrawDebug` の区間外を明るい赤、区間内を純赤、接触した標本を緑に設定した。`LimbIKTests.cpp` の確認文も更新。判定の処理とゲームJSONは同じ。変更前のA-5は既存58本とフェーズ0の差が0件だった。

変更後のDebug x64はコンパイル後、起動中の本体を上書きできずLNK1168で停止。ゲームを閉じた後、Debug・Release x64のビルドと表示色の実描画確認から再開する。コミットは作成していない。

### A-5　色変更の検証完了

VS2022のDebug・Release x64で再リンク、両構成で起動し、11ファイルの基準比較と実モデルのテストに成功した。変更前後の2枚の描画を比較し、構えで415画素、振り上げで575画素が灰色から指定の赤系に変わった。ほかの画素に差はなかった。

### A-6の区間選定と比較の基準

A-4のタイムラインを各tickへシークし、A-5のカプセルと実モデルの150姿勢を計測した。52 tickでためが終わり、53 tickから刃が前へ出て、72 tickで床近くの振り下ろしが収まる。区間は60 tick/秒の [53, 73) とする。許す差は攻撃クリップのイベントJSONに追加する1区間と、その間のカプセルの色。点イベント・ダメージ・家具の破壊・復帰時刻・11ファイルの比較は従来どおり。計測と描画は `x64/AnimationImplementation/A-6/review`。

## A-6　Wardenの振り下ろしに鉈の有効区間を設定

- 種類はデータ。攻撃クリップの `Warden_Player_Overhead_v26.events.json` を追加し、プロジェクトとフィルターに登録した。実モデルで刃が前へ進んでから床近くに降りるまでの [53, 73) tick が有効。エディターの帯と赤いカプセルで確認できる。ダメージと家具の破壊はこの段階では従来の時刻で発生する。
- `LimbIKTests.cpp` に `TestWardenAttackRange` を追加。52・53・64・72・73 tickの表示、配布JSONを読み→保存→読みした区間の完全一致を検証した。測定した150姿勢と画像は `x64/AnimationImplementation/A-6/review` に保存。
- VS2022でDebug・Release x64のビルドと起動に成功。基準の11ファイルは一致し、既存58本は46成功・12失敗。失敗の名前・項目・終了コードも基準と同じ。共有作業中に `SceneManager.h` のコメントが閉じず起動テストのビルドが失敗したため、欠けていた終了記号を補って再実行した。最初のログも保存。未ステージ・未コミット。

### A-7で比較する項目

攻撃開始時だけ水平に即座に向き直り、振りの間は体の向きを保つ。正面に立つ固定入力では、攻撃開始距離・従来の命中・家具の破壊・追跡への復帰時刻を含むフェーズ0の11ファイルと既存58本が同じ結果になることを確認する。

## A-7　攻撃開始時の向き直りを実装（既存テストの照合途中）

- 未ステージ・未コミット。EnemyMover.h/.cpp の FaceDirectionImmediately で追跡の旋回予約を取り消し、StateAttack.cpp の EnterState で選択済みの相手へ水平に向き直る。今回のゲームJSON変更はなし。
- AnimationBaselineTests.cpp の TestAttackFacing で、横の相手に即座に向く、振りの間は向きを保つ、空振り後に追跡へ戻り次の攻撃で向き直ることを確認した。
- VS2022のDebug・Release x64のビルドと両構成の起動に成功。倍率1・2の基準11ファイルも一致。既存58本中、終了コードを記録できたのは 32 本。ライターテストで基準と同じ初期ライトの失敗が出た後、ユーザーのEscapeで画面操作が停止した。ライターテストの終了コードと全体の最終照合は未確認。実行ログは x64/AnimationImplementation/A-7。
- 次はA-7の残りを照合する。A-8の攻撃開始距離20、A-9の追跡復帰と咆哮FBXの縮尺検査はユーザー確認済み。A-8・A-9は未適用。

## A-7　攻撃に入った瞬間に向いて、振っている間は向きを固定

- 遊びが変わる項目。未ステージ・未コミット。`StateAttack::EnterState` が家具の選択位置またはプレイヤーの現在位置を使い、`EnemyMover::FaceDirectionImmediately` が追跡中の旋回予約を取り消して水平に向き直る。歩行中の旋回と攻撃中の命中方式は従来どおり。ゲームJSONに変更なし。
- `AnimationBaselineTests.cpp` の `TestAttackFacing` で、追跡方向から右への即時旋回、段差、振りの最中にプレイヤーが背後へ離れたときの向き、空振り後に追跡へ戻って別方向に振る場合を確認。
- VS2022でDebug・Release x64のビルドと起動に成功。倍率1・2の基準11ファイルは一致。既存58本は46成功・12失敗、失敗名・項目・終了コードともフェーズ0と同じ。記録は `x64/AnimationImplementation/A-7`。

### A-8で比較する項目

3シーンのWardenの `AttackRange` は指定どおり20、胸の高さ `ChestHeight` は実モデルのバインド姿勢から146モデル単位。従来の11.4では正面の静止プレイヤーと鉈に最短4.44の隙間があり、20で振り下ろしが触れる。密着時は空振りを許す。家具の選択用光線も20に伸びる。
固定入力で近づける基準試験ではプレイヤーが距離13の初回フレームに攻撃圏に入り、その位置で止まるため空振りになる。攻撃の滞在時間、机の破壊時刻、姿勢と点イベントは基準どおりとする。3シーンの該当設定以外の保存データは基準どおり。

## A-8　鉈が触れたプレイヤーに一振り一度だけダメージを与える

- 遊びが変わる項目。未ステージ・未コミット。`StateAttack.cpp` から武器の接触を順に渡し、`EnemyAttack::BeginSwing`・`CanApplyWeaponContact`・`TryApplyWeaponHit` が遮蔽、生存、一振り一度を確認する。円柱で命中を決める `TryHit` を削除した。ダメージを受けた後の出血は従来どおり。
- `WeaponHitbox.h/.cpp` に `TryGetPosedChest` と、攻撃区間がない場合の振りごとの警告を追加。`EnemyAttack.h/.cpp` に胸の高さ146モデル単位を保存。AlphaScene・NPCTestScene・DebugSceneで `AttackRange` は指定どおり20、`ChestHeight` は146。読み→保存→読みで一致した。家具の選択光線も20。家具が壊れる時刻はこの段階ではフェーズ0と同じ。
- `LimbIKTests.cpp`・`ParticleTests.cpp`・`AnimationBaselineTests.cpp`・対応する基準比較ランナーを更新。倍率1・2で正面は一振り一度、背後・壁越し・未描画・モデル差し替え直後は0回。区間を一度に通り越しても命中し、描画後に敵が動いても胸の始点がずれない。実シーンの出血は正面と見上げの両方で視界に入った。距離13の固定入力では最初のフレームに振り始めて空振り、滞在時間は基準どおり。
- VS2022でDebug・Release x64のビルドと起動に成功。既存58本は46成功・12失敗、失敗名・項目・終了コードはフェーズ0と一致。最初の基準比較でWindows PowerShell 5.1が同じ距離を13と13.0に書き分けたため、基準ファイルの距離値をその型のまま使って再比較し、11ファイルで予定した差だけであることを確認。記録は `x64/AnimationImplementation/A-8`。

### A-9で比較する項目

家具を選ぶときの光線と攻撃の滞在時間を保ち、鉈が机に届いた時にだけ破壊する。3シーンのWardenから `HitTiming` を削除する。基準の等倍の机はわずか3.2の位置にあり、刃がそこを通らず空振りになる。配布寸法の床の机に届く場合、壁で一部または全部が隠れる場合、振りの途中で机が消える場合を別途実測する。既存の机テストは、指定に従い攻撃後の追跡復帰を検証し、専用の咆哮FBXの縮尺検査も残す。

## A-9　鉈が届いた家具を壊す（全体照合の途中）

- A-1〜A-9のゲーム側の実装が完了。未ステージ・未コミット。StateAttack.h/.cppでは振りの開始時に対象の種類を確定し、EnemyAttack.h/.cppのTryApplyWeaponBreakが胸から見通せる接触点で一度だけ家具を壊す。TryBreakTarget・GetHitTiming・HitTimingの編集・保存を削除。EnemyAIContext.hとStateChase.cppの説明も更新した。
- AlphaScene・NPCTestScene・DebugSceneのWardenで読み→保存→再読込を確認。攻撃開始距離20、胸の高さ146、WeaponHitbox各1個で、削除したHitTimingは保存結果にも無い。
- BreakableTableBehaviourTests.cpp、AnimationBaselineTests.cpp、RunAnimationBaselineTests.ps1を更新。台所で振り下ろしに合わせて床の机が壊れ、経路が開き、攻撃後は追跡へ戻った。咆哮FBXの縮尺検査も成功。同じ更新の最初の接触だけが遮られる場合は後の接触で壊れる。振り上げ中に机を消した場合はプレイヤーが刃の前に入ってもダメージはない。追加試験の初回は時間0ではAIが動かなかったため通常フレームへ変更し、机とプレイヤーが重なる配置も修正した。基準比較が通る前のログも保存した。
- VS2022のDebug・Release x64のビルドと両構成の起動に成功。倍率1・2の基準11ファイルは事前に記録した差だけ。元からコンパイル不能だった机テストは成功に変わった。既存58本のうち 32 本の終了コードを記録した時点で、既知のライター試験の画面操作がEscapeで停止。ライターの失敗項目は基準と同じで、全58本の最終照合は未完了。実行記録は x64/AnimationImplementation/A-9。人が操作した場合の手触りは未評価。

## A-3　姿勢と一緒に記録するクリップを現在の1件に絞る

- PoseRecord は現在のクリップを1件保持し、クリップがない姿勢では空にする。フェード中は切り替え先の時刻・重み・区間を記録する。WeaponHitbox はその値を直接読む。姿勢を混ぜる描画処理は従来どおり。
- フェード途中の重みと、切り替え先の時刻が記録されることを LimbIKTests で確認。仕様書にも選択した方式を反映した。今回の作業でコミット操作は行っていない。
- VS2022 Debug・Release x64 成功。Debug の関連オブジェクトを再生成して再実行し、TestPoseRecord・鉈の連続判定を通過。続く A-6 の「Shipped downswing ticks」で失敗（終了コード1）。配布JSONの終了78と既存テストの終了73が一致しないため、判断待ちで停止。全テストの基準比較は未実施。実行記録は x64/AnimationImplementation/A-3-current。

## フェーズAの残りのソース変更を dev にプッシュ

- A-1 ad5daf2c　モデル差し替え後の初回描画を更新。
- A-2 ff23ce88　イベント区間をクリップ長で検証し、点イベントだけを通知。
- A-3 37c45170　描画姿勢に現在のクリップの時刻と配置を記録。
- A-5 c6c39f8f　鉈の軌跡と接触を調べる部品を追加。
- A-7 c737f40a　振り始めに選んだ相手へ一度だけ向き直る。
- A-8・A-9 524eeafb　共通の接触処理からプレイヤーへのダメージと家具の破壊を適用。
- 作業ツリーの実装を機能別に整理して origin/dev に送信。今回はビルド・テストを再実行していない。直前の検証結果と A-6 の終了フレームの不一致は前節に記載。

## フェーズB　緩急カーブと攻撃の終了

- B-1 `daa1ce23`　単調な折れ線 `TimeCurve` の評価・逆評価・入力検証を追加。平坦区間にシークすると左端から再開する。
- B-2 `c0b9dec8`　イベントJSONからカーブを読み、姿勢と点イベントの両方に反映。イベント編集後もカーブを保存する。カーブ適用前の再生時刻を描画姿勢に記録する。
- B-3 `d4e7a9c7`　3シーンから `AttackDuration` を削除。刃の接触を調べてから、今回の攻撃クリップの自然終了で追跡に戻す。終了の確認は標的や当たり判定の形状と独立しているため、再生を指示する `EnemyAnimator` が描画済みの攻撃姿勢を返す。姿勢が進まない場合の待ちは既定0.5秒。
- B-4 `3e5421fa`　Wardenの攻撃に仮のキー (0.6, 0.35) を設定。60 Hz・速度1で刃の赤表示は開始1.50513秒、終了1.76154秒の間の15フレーム。振り全体の長さは同じ。カーブ有無で自然終了のフレームを揃え、シークした位置の点イベントを再開直後に繰り返さないこともテストした。
- Debug・Release x64のビルドと、各構成のタイトルからAlphaSceneの初回描画に成功。アニメーション基準比較、正面・背後・壁越し、机の破壊と追跡復帰、プレイヤー・調理の出血を確認。振り開始フレーム0の基準ケースで追跡復帰は倍率1で152フレーム、倍率2で76フレーム。
- B-3からB-4の作業中に基準の58本を実行し、47成功・11失敗。失敗したテスト名はすべてフェーズ0の失敗一覧にも含まれる。机のテストは現在成功。DebugSceneの失敗箇所は個数の期待値8で、B開始前・今回とも配布は9個。LighterFlameは基準と同じ失敗を出した後に終了せず、このテストプロセスだけ停止した。通し実行のログは `x64/AnimationImplementation/B-3`。緩急の影響を受ける攻撃・家具・姿勢のテストは最終カーブでも実行した。
- 手動確認は、振りかぶりの待ち時間と、振り下ろしを見て避けられるか。仮の緩急は攻撃クリップの `.events.json` で調整できる。

## C-2 アニメーションの再生を Animator に移す

- コミット `700cc438`（dev、ローカル）。種類は「移す＋データ」。新しい `Animator` がクリップ、時刻、速度、ループ、クロスフェードを管理する。`UpdateRuntime` は更新順0でAIより先に進み、`UpdateEditor` はプレビュー再生時に進む。`SkeletalMeshRenderer` の再生関数は Animator を呼ぶ。描画直前に同じトラックから姿勢と `PoseRecord` を作る。
- 実装と登録は Animator.h/.cpp、SkeletalMeshRenderer.h/.cpp、ComponentFactory.cpp、VSプロジェクトとフィルター。テストは AnimationBaseline、BreakableTableBehaviour、EditorState、EnemyCooking、EnemyHeadVision、EnemyPeek、LimbIK、Particle、PlayerBody と基準比較ランナーを更新した。
- AlphaScene・NPCTestScene の各2体、DebugScene・ParticleScene・CivilianWomanPrefab の各1体が対象。`AnimationPass`・`Playing`・`Loop`・`PlaybackSpeed` のキーと値を維持して保存先を移した。5ファイルを読み込み→保存→再読込し、部品の両方の並び順、Play→Stopでの設定復元、Prefab更新後の参照とクリップ復元を確認。
- VS2022 Debug・Release x64 のビルドと、両構成のタイトル→AlphaScene初回描画に成功。全体倍率1・個別倍率1と2で移行前の `cdd0e8dd` と比較し、姿勢・点イベント・攻撃の6ファイルはバイト単位で一致。保存データ5件は7体分の設定の移動だけ。調理音、敵の覗き込みの手首、Renderer無効・モデルなしでの停止、Animatorを外した後の初期姿勢も確認。
- フェーズ0の既存58本は47成功・11失敗。10本の失敗は名前・項目・終了コードまでフェーズ0と一致（古時計は Renderer.cpp 830行、ライターは初期消灯の項目で終了3）。既知の差は、A-9で机テストが成功になったことと、DebugSceneの最初の失敗が床の高さからオブジェクト数（期待8、配布9）へ変わっていること。テストごとの照合は `x64/AnimationImplementation/C-2/comparison.json`。追加の基準比較とDebug・Releaseの起動も成功。
- 遊び・見た目の変更は意図していない。Inspectorでクリップ・再生速度・ループを変更する場所が Animator に移った。実機での手動の見た目・音の試聴は未確認。

## C-3 イベント通知を Animator に移し、効果音を AnimationEventSound で鳴らす

- コミット `40a585de`（dev、ローカル）。種類は「移す＋データ」。`Animator::DispatchAnimationEvents` が、再生中に通過した点イベントを所有者のコンポーネント順に通知する。イベントがない更新では受け取り側の走査を省く。
- `AnimationEventSound` を追加。PlaySE の音名・発生元・ワールド位置を従来どおり使う。重複は Play 開始時に警告し、先頭が有効な場合だけ鳴らす。Renderer の `ApplyPlaybackEvents` と `EmitEventSound` を削除し、描画の更新予約と Inspector の位置なし試聴を残した。
- VSプロジェクト・フィルター・型登録・イベント関連ヘッダーを更新。配布 JSON の変更は AlphaScene と NPCTestScene の Warden に有効な音声部品を1件ずつ追加した箇所だけ。どちらも読み込み→保存→再読込で一致し、Play→Stop で音声部品の設定が戻ることを確認。
- 最終実装を VS2022 の Debug・Release x64 でビルドし、両構成でタイトルから AlphaScene の初回描画まで成功。全体倍率1・個別倍率1と2の姿勢・イベント・攻撃の6件は C-2 の記録とバイト単位で一致。残る保存データ5件も2体への部品追加だけが差分。
- 調理クリップの音が1ループ4回、従来の時刻・発生元で鳴ること、受信順、部品なし・無効時の消音、重複の警告1回と二重再生防止、削除後の再生、試聴時にゲーム側へ通知しないことをテストした。手動での聴き比べは未実施。試遊での確認箇所は Warden の包丁の音と Inspector の試聴。
- 既存58本は47成功・11失敗。全58本の結果・失敗項目・終了コードは C-2 と一致。フェーズ0との差は従来の机テストの成功と DebugScene の失敗項目（オブジェクト数）の2件。ライターは既知の失敗後にテストのアサート画面で中止を選び、終了3を確認。全項目の照合結果は `x64/AnimationImplementation/C-3/comparison.json`。

## C-4a 実装前の確認（Animator がない場合の腕の IK）

- 基準は dev の 40a585de。現行の Inspector は Animator を外しても腕の IK の確認欄を表示し、次の描画で初期姿勢の腕に補正を掛ける。仕様書の組み合わせ表では Renderer 単独はバインド姿勢で描く一方、C-4a は挙動を変えずに移す指定のため判断待ち。
- 推奨は Animator がある場合だけ腕の IK をプレビューし、Renderer 単独はモデル本来の初期姿勢で描くこと。もう一案は C-4a で単独プレビューを維持し、C-4b で切り替えること。コード・JSON の変更、ビルド、テスト、コミットは行っていない。

- 方針1で決定。Animator がない場合の腕のプレビューだけを終了し、初期姿勢に戻す。Animator があるモデルは記録済みの姿勢・点イベント・攻撃・保存データを C-3 とバイト単位で照合する。

## C-4a 姿勢の評価と腕のIK・顔向けを Animator へ移す

- コミットは dev の 91eca82b。種類は「移す」。Animator に EvaluatePose、ApplyLimbIK、ApplyLookAt と各指定を移した。姿勢を評価するのは最初に必要となる描画の直前で、Renderer が評価結果を頂点バッファと PoseRecord に反映する。
- Animator と SkeletalMeshRenderer の h・cpp、および EnemyAnimator.h と StateAttack.cpp を更新。腕と顔の設定を AnimationIKSettings.h へ移し、VS プロジェクトとフィルターに加えた。追加・削除したクラスと配布 JSON の変更はなし。
- Animator 付きのモデルでは、腕の IK を掛けてから顔を向け、従来の「腕のIKの確認」を使える。方針1に従い、Renderer 単独では初期姿勢で描く。クリップ未選択の Animator を外した場合も手首が初期姿勢に戻ることを LimbIKTests に加えた。
- VS2022 の Debug・Release x64 でビルド成功。両構成ともタイトルから AlphaScene の初回描画まで確認。腕の IK、敵の視線、覗き込みのテストに成功。全体倍率1・個別倍率1と2で、姿勢・点イベント・攻撃・保存データの11件が C-3 の記録とバイト単位で一致した。
- 既存58本は47成功・11失敗。全58本の結果、失敗項目、終了コードが C-3 と一致した。フェーズ0との差は従来の机テストの成功と DebugScene の失敗項目（オブジェクト数）の2件。古時計のアクセス違反は Renderer.cpp の830行、ライターは基準と同じ項目で失敗し、ダイアログを中止して終了3を確認。照合結果は x64/AnimationImplementation/C-4a/comparison.json。
- Inspector の手動確認箇所は「腕のIKの確認」と、Animator を外した場合の初期姿勢。E-1 で顔向けを LookAtIK、E-2 で腕を LimbIK に移し、Animator が IPoseModifier を順に適用する。

## C-4b 実装前の確認（ポーズ中の姿勢とプレビュー）

- dev の 91eca82b を確認。個別倍率を経過時間に掛けて通常更新を1回呼ぶ現行方式は、フェーズ0で決めた基準を C-4b と C-5 に引き継ぐ。
- 仕様書11.5の C-4b ではエディターの Pause で再生時間を進めずに姿勢を作る。現行は通常再生を停止する一方、イベント編集の「プレビューを再生」がオンの場合、Scene::UpdateEditorPaused から UpdateEditor へ渡す実時間でプレビューを進める。LateUpdateEditor に渡す値は0秒。
- ゲーム内ポーズと全体倍率0では、現行の Game は Scene::UpdateRuntime を呼ばないため、LateUpdateRuntime も呼ばれない。推奨は最後の完成姿勢を表示し、編集はゲーム時間が再開したときの LateUpdate に反映すること。停止中も次の描画に編集を反映する場合は、経過時間0で姿勢を作る経路を追加する判断が必要。
- エディターの Pause では明示的なプレビューを維持することを推奨。Pause中の自動再生をすべて止める場合は、手動で再生位置を指定して確認する。実装とコミットは方針の確認後に行う。

- C-4b の比較は C-4a の11件とフェーズ0の記録を用い、通常の姿勢・イベント・攻撃・保存値はバイト単位で比較する。変更点は、描画無効でも発火・接触すること、同じフレームの影・本体・敵視点が完成姿勢を使うこと、Inspector の変更が次回の後更新で反映されること。エディターの Pause は0秒で姿勢を作り、明示的なプレビューだけを実時間で進める。ゲーム内ポーズと全体倍率0では最後の姿勢を表示する。

## C-4b 完成した姿勢を LateUpdate で作る

- コミット acaa7907。種類は「移す」。姿勢の評価、攻撃区間を含む PoseRecord の記録を Animator の LateUpdateRuntime と LateUpdateEditor に移した。Renderer は完成した骨と配置から描画用の頂点を更新し、影と本体で同じ結果を使う。
- Animator、SkeletalMeshRenderer、EnemyAnimator、EnemyVision、WeaponHitbox、GameTime、PoseRecord、RenderPipeline と既存テスト8本を更新。モデルと配置の受け渡しに AnimationPoseSource を追加。配布 JSON の変更はなし。
- WeaponHitbox が Animator を直接読み、描画を無効にしても鉈の判定と再生イベントが動く。敵視点には評価時点の配置を使う。IK の指定はそのフレームの最後の1件を使い、使えなかった指定は翌フレームに持ち越さない。
- エディターの Pause では最後の IK 指定で姿勢を作り直す。イベント編集の「プレビューを再生」は試聴用。ゲーム内ポーズと全体倍率0では最後に完成した姿勢を表示する。試遊では Pause 中の腕と顔、影と本体、SceneView の敵視点を確認できる。Inspector の手動確認は未実施。
- VS2022 の Debug・Release x64 は両方ビルド成功。両構成でタイトルから AlphaScene の初回描画まで確認。全体倍率1・個別倍率1と2で、姿勢・点イベント・攻撃・保存データ11件が C-4a とバイト単位で一致した。
- 既存58本は47成功・11失敗。全58本の結果、失敗項目、終了コードは C-4a と一致。古時計は Renderer.cpp の830行でアクセス違反、ライターは初期消灯の項目で終了3。照合結果は x64/AnimationImplementation/C-4b/comparison.json。
- 依頼により C-4a と C-4b を origin/dev にプッシュした。追記された Animator.cpp のコメントは手元の差分に残した。

## C-5 ゲーム側から Animator を直接呼ぶ

- コミットは dev の f7aef420。origin/dev へプッシュ済み。種類は「消す」。EnemyAnimator と PlayerAnimator は再生を Animator に直接指示し、頭・腕・鉈などの骨の姿勢も Animator から読む。WeaponSparkEmitter はモデルの頂点を Renderer から、評価済みの骨の行列を Animator から取得する。プレイヤーの見た目の配置は Renderer に渡す。
- Animator.h、SkeletalMeshRenderer、EnemyAnimator、EnemyVision、WeaponSparkEmitter、PlayerAnimator、AnimationEventEditor.h、AnimationBlender.h とテスト9本を更新。Animator に GetAnimationTime を追加し、Renderer の再生・時刻・骨・PoseRecord の中継とコンストラクタの初期クリップ引数を削除した。Renderer の cpp は583行から447行、h は257行から145行になった。配布 JSON とクラスの追加・削除はなし。
- Inspector のイベント編集と腕の確認は同じ欄で使える。AlphaScene の移動・しゃがみ、SceneView の敵視点、Warden の引きずり歩きが試遊での確認箇所。Inspector の手動確認は未実施。
- VS2022 の Debug・Release x64 は両方ビルド成功。両構成でタイトルからロードと AlphaScene の初回描画を通り、同じ台所の机が Warden の初回攻撃で壊れることを確認した。
- 全体倍率1・個別倍率1と2で、姿勢・点イベント・攻撃・保存データ11件が C-4b とバイト単位で一致。引きずり歩きは乱数の種を固定し、60フレームに発生した火花64個の発生フレームと座標が C-4b と一致した。視線と手首の姿勢を確認し、Animator を外すと初期姿勢の描画に戻ることも画素比較で確かめた。
- 既存58本は47成功・11失敗。テスト名・失敗項目・終了コードは全件 C-4b と一致した。フェーズ0との差は、従来どおり机テストの成功と DebugScene の失敗項目の2件。古時計は Renderer.cpp の830行でアクセス違反、ライターは基準と同じ項目で終了3。照合結果は x64/AnimationImplementation/C-5/comparison.json と spark-comparison.json。
- Animator.cpp の追記コメントと実装ログはローカルの差分に残している。

## D-1 人型モデルの骨の役割を推測・保存する

- origin/dev の a4b5f796。「足す」。System/Animation に HumanBone と HumanoidRig を追加し、SkeletalMesh からノード名を取得できるようにした。骨の左右・部位名と親子関係から一意な候補だけを選び、割り当てた役割をモデル横の .rig.json に読み書きする。ゲームからの利用と配布用の対応表は D-2。
- VS2022 Debug・Release x64 で本体ビルドと専用テストが成功。Warden の15役割、Captive の13役割と左右のねじれ骨が未割り当てであること、別の枝の候補・曖昧な手・保存と再読み込み・破損時の割り当て保持を確認。
- 両構成でタイトルから AlphaScene へ入り、Warden の初回攻撃で机が壊れることを確認。姿勢・点イベント・攻撃・保存データの基準11件は一致。
- 既存58本中47本成功。失敗を報告した11本は C-5 の既知のテスト。ライターは既知の初期消灯の失敗を出した後に150秒で打ち切り、終了コードは比較できなかった。残り10本はランナーが失敗で終了。起動・既存テストのログは x64/AnimationImplementation/D-1。

## D-2 モデルの骨対応表を読み込み、Inspector で編集する

- コミット 8287377d を origin/dev にプッシュした。ResourceManager はモデルと対応表を一緒に読み込み、Animator は接続中のモデルの保存済み対応表を参照する。Inspector は「骨の役割」でノード名を選び、保存に成功したときに同じモデルを使う全インスタンスへ更新を反映する。
- Warden の15役割と Captive の13役割を、それぞれのモデル横の .rig.json に登録した。推測候補、ファイルを読み込めない状態、モデル内で特定できなかった役割を Inspector が表示する。
- VS2022 の Debug・Release x64 で本体ビルド、D-2 専用テスト、Warden の初回攻撃までの起動試験が成功。専用テストでは配布データ、モデルの差し替え、Inspector の表示、保存と再読み込み、保存失敗時の旧データ保持を確認した。既存のアニメーション基準11件も一致。

## E-1 実装前の確認（NPCTestScene の保存基準）

- dev の c0cf5b87 で、E-1 のコード変更前に Debug x64 のアニメーション基準比較を実行した。採取は成功し、比較は NPCTestScene.json の315行目で終了コード1。ログは x64/AnimationImplementation/E-1/baseline-before.log。
- c0cf5b87 で SceneCamera_A の位置と向きが変わり、TablePrefab と覗き込み用の2点が削除されている。C-5 の記録11件のうち、NPCTestScene の保存結果だけが異なり、姿勢・点イベント・攻撃を含む残り10件はバイト単位で一致した。
- おすすめは現行の NPCTestScene を維持し、このシーンの保存結果に限って実装前の採取値を基準にすること。E-1 の実装とコミットは確認後に行う。

## E-1 顔向けを LookAtIK に移す

- dev の a0a59451。「移す（作り直し）」＋シーン設定。IPoseModifier・LookAtIK と System の LookAtSolver を追加し、Animator の SetLookAt・ApplyLookAt と旧設定を削除した。Animator は既存の腕の補正後に姿勢補正を順に掛ける。EnemyAnimator は頭の骨を HumanoidRig の Head から引く。
- Animator、EnemyAnimator、ComponentFactory、VS のプロジェクトとフィルター、テスト3ファイルと基準アーカイブを更新。AlphaScene・NPCTestScene の Warden は首の分担と最大角を同じキーで LookAtIK へ移し、DebugScene は旧既定値で追加した。
- VS2022 の Debug・Release x64 はビルド成功。頭の視野境界、Pause 中の姿勢、目標が途切れたときの復帰、首の割り当てが無い場合、三つのシーンの保存・再読み込みをテストした。頭の高さと向きの実測値はフェーズ0の2回と一致した。
- 姿勢・点イベント・攻撃の記録は一致。NPCTestScene の保存結果だけは合意どおり E-1 着手前の採取値を使い、移した顔向け設定以外が一致した。フェーズ0のアーカイブ11件は元の内容を保持している。
- 既存テストは47成功・11失敗。失敗名・項目・終了コードは C-5 と一致。フェーズ0との差は従来の机テストの成功と DebugScene の失敗項目の2件。ログは x64/AnimationImplementation/E-1。試遊では通常の Warden の顔向けと Pause 中の敵視点を確認できる。

## E-2 腕の補正を LimbIK に移す

- dev の 20ceaf12。「移す（作り直し）」＋シーン設定。腕1本ずつの LimbIK と LimbIKRequest、System の LimbIKSolver を追加した。Animator の SetLimbIK・ApplyLimbIK と仮の設定を削除し、SkeletalMeshRenderer の腕プレビューを LimbIK の Inspector に移した。
- EnemyAnimator、型登録、Inspector の腕別見出し、Visual Studio のプロジェクトとフィルター、基準テストを更新した。AlphaScene・NPCTestScene の Warden に左腕の LimbIK を追加した。以降は腕の補正を顔向けの前に掛け、覗き込みは従来の重みで家具へ手を合わせる。
- VS2022 の Debug・Release x64 は成功。左右の腕、優先度、補間と復帰、同じ優先度の警告、基準の移動と破棄、Pause、Prefab 更新、シーンの保存と再読み込みを検証した。覗き込みの手首補正量・接触時の位置・長さはフェーズ0の2回と一致した。
- E-1 の記録11件のうち、姿勢・点イベント・攻撃を含む9件はバイト単位で一致した。残りの2シーンは左腕の設定追加だけが異なる。NPCTestScene の既存の配置は E-1 で合意した採取値で照合した。
- 既存58本は47成功・11失敗。失敗の名前・項目・終了コードは E-1 と一致。フェーズ0との差は従来の机テストの成功と DebugScene の失敗項目の2件。記録は x64/AnimationImplementation/E-2 に保存した。
- 試遊では Warden が覗き込み先に左手をつくタイミングと、LimbIK の Inspector での腕プレビューを確認できる。F-0 はライター・バール・瓶の手の位置と向き、グリップポイント、肘の曲がり方の確認で止まる。

## E-2 確認後の変更をプッシュ

- origin/dev に deaa3a36（D-2 骨対応表の公開関数と friend の規約）、016997e6（E-1 顔向けの説明と首の Inspector 表示）、c6dbdf6b（E-2 腕の IK と型のコメント規約）の順にプッシュした。
- LimbIK は担当する腕を Inspector の見出しで示す。クラスと構造体のコメントには、手首の目標を選ぶ流れと各値の意味を記載した。
- VS2022 の Debug・Release x64 が成功。LimbIK、AnimationBaseline、HumanoidRig、EnemyPeek、ComponentSerialization、Prefab、TwoBoneIK の7本が成功。姿勢・攻撃・シーン保存の比較データ11件は前回の E-2 と完全に一致した。今回のログは x64/AnimationImplementation/E-2 の push- から始まるファイルに記録した。

## F-0 一人称での持ち方を確認

- c6dbdf6b を基準に、Captive の待機・しゃがみ待機に既存の腕 IK を適用した。縦45°・16:9・ニアクリップ1と現行の体の配置補正を使い、Blender 4.5 でオフライン描画した。
- ライター（右手・左手）、バール、瓶の PNG と、肘・手の向き・Grip の側面図を x64/AnimationImplementation/F-0/PNG に出力した。手の目標と Grip の候補値は x64/AnimationImplementation/F-0/F-0-preview.md に記載した。
- 正面・しゃがみ・見上げ20°・見下ろし20°の16条件で手が目標に届き、持ち物と指先側の頂点は画面内だった。指は現行の待機クリップの姿勢。確認の対象は手の位置・向き、肘、グリップポイント、画面の占有量。
- バールは両シーンと Prefab の設置サイズが20、保存済み WorldScale が10。ItemComponent が起動時に設置サイズを WorldScale に記録するため、20を本編の画像に使った。同じ手の姿勢で10の場合も比較用に描画した。設置時の見た目を引き継ぐ20をおすすめとして、ユーザー確認で止めた。

## F-0 ライターの持ち方を調整

- 『バイオハザード レクイエム』の一人称で本体を立てる持ち方を参考に、ライターを持つ手を下げた。本体のヨー・ロールは0°、奥への傾きは右手18°・左手24°。設置時の縮尺50で描画した。
- 右手（閉）と左手（開）の各4条件で、既存の腕 IK が手首の目標に届き、ライターと指先が画面内に収まった。ライターの PNG、比較と側面図、候補値を x64/AnimationImplementation/F-0 に更新した。

## F-0 ライターの傾きを再調整

- ライター本体の奥への傾きを右手18°から12°、左手24°から20°へ調整した。ヨーとロールは0°。開いた左手は蓋が画面内に収まるよう、手の目標位置も微調整した。
- 左右とも立位・しゃがみ・見上げ・見下ろしの4条件で、腕 IK が手の目標に届き、ライターと指先は画面内に収まった。F-0 の PNG、グリップポイントの側面図、候補値を更新した。

## F-0 ライターをほぼ垂直にする

- ライター本体は右手（閉）で垂直、左手（開）で奥へ6°・左右に2°傾けた。左手は水平に6°回し、蓋が画面内に収まるようグリップポイントを本体の手前側の縁に寄せた。
- 左右とも立位・しゃがみ・見上げ・見下ろしの全8条件で手が目標に届き、ライターと指先が画面内に収まった。設置時の大きさで PNG と候補値を更新し、F-0 の確認で止めた。

## F-1 持ち物にグリップポイントを追加する

- コミット 366dd16a ／ 足す＋データ。ItemComponent.h・cpp にグリップポイントの参照 GripPointUUID と、その位置・向きを持ち物のローカル座標で返す TryGetGripToItemMatrix を追加した。F-2 で手に持ち物を合わせるときに使う。
- LighterPrefab・CrowbarPrefab・BottlePrefab と AlphaScene・NPCTestScene の持ち物に、合計11個の Grip を追加した。配置済みの持ち物は Prefab の更新でも自分の Grip の UUID を引き継げるよう、PrefabInstance の対応表も補った。ライターは F-2 で使う右手用の値を採用した。回転は再読み込みで変動しない単精度のクォータニオンとして保存した。
- VS2022 の Debug・Release x64 のビルドと初回描画が成功した。Release では外部ライブラリのデバッグ情報に関する LNK4099 が出た。PrefabTests・LimbIKTests・LighterFlameTests・RunAnimationBaselineTests.ps1 を更新し、各 Prefab の複製・更新、JSON 5ファイルの保存と再読み込み、時計の分針を持ったときに腕の IK リクエストが出ないことを確認した。
- フェーズ0の記録と個別倍率1・2のアニメーション・攻撃・保存結果を照合した。既存58本は47成功・11失敗で、名前・失敗項目・終了コードが E-2 と一致した。フェーズ0との差は、机のテストの成功と DebugScene の失敗項目がオブジェクト数になった既知の2件。古時計のアクセス違反は Renderer::CreateVertexShader の同じ呼び出しで、現行行番号は837。ライターは既知の初期消灯の失敗で終了3。EditorPickingTests も成功した。
- Edit ではライター・バール・瓶を選び、Inspector の「グリップポイント」が Hierarchy の直下の Grip を指すことを確認できる。手に合わせる処理は F-2。ビルドとテストの記録は x64/AnimationImplementation/F-1。

## F-2 右手の最終ポーズに持ち物を合わせる

- コミット 18255d5d ／ 変える＋データ。LimbIK に手先を設定する EffectorPosition・EffectorRotation と、最終ポーズから手先のワールド行列を返す TryGetEffectorWorldMatrix を追加した。手のボーンのスケールを反映して手先の目標を手首の目標へ換算し、カメラ基準の回転はローカル回転の後に基準の回転を掛ける。
- PlayerInventory の UpdateHandRequests が選択中の持ち物から右腕の目標を渡し、PlaceHeldItems が Animator の LateUpdate 後に Grip を合わせる。届く範囲を超えても、持ち物は描画される手について行く。手の最終ポーズを取得できない場合はカメラ基準の手先の目標に置く。Pause でも入力やクリップの時間を進めずに配置を更新できる。
- AlphaScene・NPCTestScene の Player に左右の LimbIK を設定し、ライター・バール・瓶の配置済みデータと3種の Prefab に F-0 の右手の位置・回転を入れた。HeldScale はライター50、バール20、瓶0.05。バールの20は設置時のワールドの大きさにそろえた値で、既存の HeldScale 上限10を見直して実寸を読み込めるようにした。
- VS2022 の Debug・Release x64 のビルドと初回描画が成功した。LimbIKTests で実シーンのライターの実寸・カメラを動かしたフレームの追従・届かない目標・Pause の Grip 編集・最終ポーズ未取得時の配置と、瓶の投擲直後のサイズを検証した。PrefabTests と RunAnimationBaselineTests.ps1 で保存・再読み込みと個別倍率1・2の基準照合を確認した。
- 既存58本は47成功・11失敗で、失敗名・項目・終了コードが F-1 と一致した。フェーズ0との差は、机テストが成功するようになったことと、DebugScene の失敗項目がオブジェクト数になったことの2件。EditorPickingTests も成功した。実測記録は x64/AnimationImplementation/F-2。
- 試遊ではライター・バール・瓶を持ち替え、立位やしゃがみで急に見上げ・見下ろしをしたときの追従、肘と手首の見え方、カメラ近接面での欠けを確認してほしい。Pause では Hierarchy の Grip をギズモで動かして、持ち物の位置・向きが追従するかを確認できる。

### 試遊後の調整

- AlphaScene・NPCTestScene と3種の Prefab で、持ち物を握る位置と向き、右手の目標を合わせ直した。瓶は掌に隠れていたため、手に対する大きさを戻し、親指と人差し指の間に寄せた。ライターとバールも画面の右下でほぼ垂直に構える。設置・手持ち・投げた直後の倍率をそろえ、設置面に合わせて置く高さを補正した。
- 実モデルを投影した比較画像は `x64/AnimationImplementation/F-2/hand-fit/`。既存の F-2 テスト実行ファイルで Prefab の保存・再読み込みと、シーン保存・アニメーションのフェーズ0比較に成功した。追加した画面内の大きさ・向きのテストは構文確認済み。本体の再ビルドは起動中の GameView により Debug のリンクが LNK1168 で止まったため、追加テストの実行とゲーム画面での確認は未完了。

## F-3 ライターを左手専用にする

- コミット 6831e0de ／ 変える＋データ。PlayerInventory・LighterItem・InputAction の h と cpp、Mapping.h、ControlGuide.cpp を変更した。クラスの追加・削除はなし。
- PlayerInventory はライターを左手の専用枠に入れ、右手のスロットとは別に LighterUUID で保存する。右手が満杯でも拾え、2個目はワールドに残る。無効化・破棄されたライターは左手から外す。左右の入力を1フレームに1回ずつ読み、Animator の最終ポーズに合わせて両手の持ち物を置く。
- L キー・ゲームパッドの十字キー上に ToggleLighter を登録し、操作ガイドに追加した。AlphaScene・NPCTestScene と LighterPrefab で左手用の HeldPosition・HeldRotation と Grip を設定した。両シーンの LighterUUID は空で開始する。AlphaScene では操作ガイドの表示領域も1行広げた。
- VS2022 の Debug・Release x64 ビルドと初回描画が成功した。LimbIKTests とランナー、DoorBarricadeTests、VentCoverBehaviourTests、RunAnimationBaselineTests.ps1 を更新した。左右の所持・同時操作・配置、ポーズ時の入力、無効化後の再取得、バールのドア・通気口での選択、保存と再読み込みを確認した。
- フェーズ0の姿勢・点イベント・攻撃・保存は個別倍率1・2とも仕様で許した差の範囲で一致した。既存58本は47成功・11失敗で、失敗名・項目・終了コードが F-2 と一致した。古時計のアクセス違反は同じ Renderer::CreateVertexShader で現行行番号は841。EditorPickingTests と HumanoidRigTests も成功した。記録は x64/AnimationImplementation/F-3。
- 実メッシュを投影し、両シーンの立位・しゃがみと上下20度の視点で、ライターが右手のバール・瓶と重ならないことを確認した。点火前後で蓋は動き、ライター本体の位置は一致した。試遊では左手で点火したまま右手のバールと瓶を持ち替え、L キーと十字キー上の両方で点火・消火を確認してほしい。

### 試遊後に両手を画面の下隅へ調整

- AlphaScene・NPCTestScene とライター・バール・瓶の Prefab で、HeldPosition を下・外・奥へ調整した。持ち物のスケールと Grip は同じ設定を使う。
- 立位としゃがみで、正面と上下20度の姿勢を実モデルで確認した。正面の投影で両手と持ち物が占める面積は、瓶を持つと約17%から約10%、バールを持つと約14%から約9%に減った。立位で20度見上げた条件では、瓶の底が画面高の約2%だけ下へはみ出した。
- LimbIKTests・PrefabTests・RunAnimationBaselineTests が成功。開閉したライターと右手の持ち物が正面で画面内に収まり、設定を保存・再読み込みできることを確認した。比較画像・テストログは x64/AnimationImplementation/F-3 に保存。配置とテストの変更は作業ツリーに残した。

## F-5 HeldScale の削除（事前確認で保留）

- 瓶の FPS 改善の6ファイルをローカルの stash 11ab1188 に退避し、退避前後の差分が一致することを確認した。
- AlphaScene・NPCTestScene と該当する4つの Prefab の計14件を確認した。ライター・バール・瓶の11件は手持ちと設置時のワールドスケールが一致した。時計の分針は両シーンと Prefab の3件で、設置時が約25、手持ち時が約5。JSON の WorldScale は5だが、Play 開始時に ItemComponent が設置時の Transform.Scale を取り直す。
- 仕様書の F-5 は大きさの一致を確認してから HeldScale を削除する。分針の設置サイズ25を維持し、手に持ったときの位置を調整して画面表示を確認する案を推奨する。設置と手持ちを5にそろえる案もある。サイズが決まるまで F-5 のコード・JSON 編集、ビルド、テスト、コミットは保留する。

### F-5 設置時と手持ち時の大きさを別々に設定する

- 2026-12-10 に F-5 を欠番と決定。Edit の Inspector で設置時の大きさは `Transform` の「サイズ」、手持ち時は `ItemComponent` の「手持ち時のサイズ」で調整する。
- 既存の設定で両方を調整できるため、仕様書と変更一覧に決定を反映した。

## F-6 Captive の指の関節（事前確認）

- 指定の Blender 4.5.13 をバックグラウンドで起動し、Captive_v01.blend と FBX を確認した。現行の骨は31本。左右とも指1本につき骨は1本で、中間と先端の節はない。
- Captive_Mesh_v01.fbx は体1,795頂点と頭987頂点。指の重みは体メッシュにあり、両メッシュ全2,782頂点で骨の重みの合計は1（最大誤差約1.4×10⁻⁷）。Captive_Lower_v01.fbx はしゃがみへの移行クリップで、メッシュを持たない。F-6 で再出力する FBX は Captive_Mesh_v01.fbx の1本。
- 指の重みを持つ392頂点のうち26頂点は、既に4本の骨から影響を受ける。エンジンでは1頂点あたり4本までなので、関節追加後は FBX とエンジン取り込み後の重みを照合する。
- 事前確認のみ実施。関節追加後は51本の骨、既存31本の名前と付け根、既存クリップでの姿勢、頂点数と重みの合計を照合し、一人称とエディターで手の見た目を確認する。

## F-6 Captive の指に関節を追加する

- コミット e10eb220 の F-6 部分 ／ データ（モデル）。AddFingerJoints.py を追加し、Visual Studio のプロジェクトとフィルターに登録した。Captive_v01.blend と Captive_Mesh_v01.fbx を Blender 4.5.13 で保存・書き出しした。クラスと JSON の変更は0件。テストに TestCaptiveFingerJoints と Get-VerifiedCaptiveBaselinePose を追加した。
- 左右の全指を各3節にし、骨を31本から51本にした。52頂点で隣り合う節のウェイトを重ね、全20関節で補間を確認した。変更した頂点はエンジンの上限4本に収め、手などのウェイトと元の指ごとの合計を保った。
- Blender の頂点は2,782（体1,795・頭987）、Assimp 読み込み後は3,261（体2,164・頭1,097）で前後一致。頂点位置、法線、UV、テクスチャ参照も一致した。既存6クリップの315サンプルで既存ノードの姿勢行列が一致し、スキニング後の頂点位置差は最大約7.26×10⁻⁷モデル単位。取り込み後のウェイト合計と1の最大差は約1.48×10⁻⁷。
- VS2022 の Debug・Release x64 ビルドと初回描画に成功した。外部ライブラリの PDB に関する既知の LNK4099 が出た。SkeletalMeshTests、LimbIKTests、PrefabTests、HumanoidRigTests、EditorPickingTests に成功した。RunAnimationBaselineTests は追加20本の存在を検証してから既存の姿勢を比べ、個別倍率1・2とも合格した。
- 既存58本は47成功・11失敗。F-3 と失敗のテスト名・項目・終了コードまで一致した。フェーズ0との差は、机のテストが成功したことと DebugScene の失敗項目がオブジェクト数になったことの既知2件。古時計のアクセス違反は Renderer::CreateVertexShader の同じ箇所。記録は x64/AnimationImplementation/F-6。
- 試遊では一人称でライター・バール・瓶を持ち替え、エディターでも Player のモデルを見て、指の形や既存の腕の動きが崩れていないことを確かめる。F-6 の停止点。

## F-7 持ち物に合わせてプレイヤーの指を曲げる

- コミット c4637cb8 ／ 変える＋データ。FingerCurl を追加し、SubmitGripCurl・ModifyPose・Find で左右の指のローカル回転を補正する。ItemComponent の GetGripCurl から PlayerInventory の RequestFingerCurl が手ごとの強さを渡す。腕の IK の後、顔の IK の前に掛ける。
- HumanoidRig に指の役割15〜44を追加し、Captive_Mesh_v01.rig.json を更新した。AlphaScene・NPCTestScene の Player に左右の FingerCurl を追加。両シーンに置いてあるライター・バール・瓶と、LighterPrefab・CrowbarPrefab・BottlePrefab の GripCurl を調整した。
- AlphaScene の一人称カメラで比較し、ライター0.48、バール0.80、瓶0.48を採用した。人差し指の付け根は順に26.4度、44.0度、26.4度曲がり、手首とアイテムの位置は比較前後で一致した。持ち替えは0.15秒でブレンドし、手が空くとクリップの指に戻る。比較画像と測定は x64/AnimationImplementation/F-7/hand-check。
- VS2022 の Debug・Release x64 のビルドと初回描画は成功した。外部ライブラリの PDB に関する既知の LNK4099 が出た。LimbIKTests は指の3節、同一フレーム内の再評価、Pause、腕と顔の IK、左右の持ち替えを検証した。最初の実行では指先の移動に腕用の許容値を使っていたため、指の長さを基準に直して再実行した。
- HumanoidRigTests・PrefabTests・RunAnimationBaselineTests を通過。シーンと Prefab、ボーンマッピングを読み込み・保存・再読み込みして値を確認し、倍率1・2で基準と比較した。既存58本は47成功・11失敗で、失敗のテスト名・項目・終了コードが F-6 と一致。フェーズ0との差は机の成功と DebugScene の失敗項目の既知2件。古時計が停止した関数も Renderer::CreateVertexShader で一致した。記録は x64/AnimationImplementation/F-7/final。
- 試遊では左手にライターを持ち、右手でバールと瓶を持ち替えて、指の曲がり方と持ち替え時のブレンドを見る。手が空くと指がクリップのポーズへ戻ることも確認する。Player の FingerCurl には一時的に強さを試すスライダーがある。F-7 の停止点。

## G-1 手先のモーションを補間する

- コミット 1adb7760 ／ 足す。HandMotion.h・cpp、HandMotionTests.cpp、RunHandMotionTests.ps1 を追加し、Visual Studio のプロジェクトとフィルターに登録した。HandMotionSpace、HandMotionKey、HandMotionDefinition と TryEvaluate、GetDuration、HasCrossedUseTime を追加した。JSON 変更0件。
- TimeCurve を適用した時刻で、カメラから見た手先の位置を線形補間し、向きを単位クォータニオンで球面線形補間する。使用時刻をフレーム間でまたいだときに検出し、開始0秒、最終キー、カーブの平坦区間でも1回だけ通知できる。
- VS2022 の Debug・Release x64 ビルドと、両構成の初回描画・Warden の初回攻撃に成功した。外部ライブラリの PDB に関する既知の LNK4099 が出た。追加テストで位置と回転、カーブ、時刻の通過、不正なキーや数値を検証した。
- フェーズ0からの既存58本は47成功・11失敗で、F-7 のテスト名・失敗項目・終了コードと一致した。フェーズ0の個別倍率1・2との差は、机のテストが成功したことと DebugScene の失敗項目がオブジェクト数になったことの既知2件。古時計のアクセス違反は Renderer::CreateVertexShader の841行で一致した。ライターのテストは既知の失敗を出力し、終了処理中に表示されたアサーションを「中止」で閉じた後、記録どおり終了コード3を返した。
- 現行の作業ツリーで G-1 の前後を個別に比較したテスト4本も一致した。追加の既存失敗は、指の役割の Inspector 表示と AlphaScene の Player の Unlit 保存値。個別倍率1・2を含む姿勢・イベント・攻撃・シーン保存の出力11件はバイト単位で一致した。記録は x64/AnimationImplementation/G-1。
- ゲームへの接続と瓶を振りかぶって投げる動きの試遊は G-2 で行う。

## G-2 瓶を投げる手のモーション

- G-2 ／ 変える＋データ。BottleItem に ThrowMotion の読み書きと Inspector のキー・緩急編集を追加し、BottlePrefab と AlphaScene・NPCTestScene の瓶4本へ定義を設定した。0.48秒で右手を振りかぶり、使用時刻の姿勢から投げる。
- PlayerInventory は定義とアイテムの UUID を再生開始時に保持する。Use 優先度で右腕へ目標を渡し、LateUpdateRuntime で最終ポーズへ瓶を置いてから Use を一度だけ呼ぶ。同一フレームの重複更新と再入力で再生をやり直さず、飛行は次の通常更新から始まる。持ち替え・瓶の破棄・演出による右腕の使用で取り消し、演出中も瓶は最終ポーズの手について行く。Pause では経過時間を保持する。
- HandMotion に GetUseElapsed を追加した。大きなフレーム時間で使用時刻を飛び越えた場合も、逆引きした使用ポーズで待ってから投げる。手持ち配置と予測は ItemComponent の同じ Grip 変換を使う。正面・上下20度で腕が届くキーへ調整し、予測位置と実際の放出位置の差は最大約0.000103ゲーム単位だった。
- VS2022 の Debug・Release x64 ビルドと、両構成の Title → LoadingScene → AlphaScene 初回描画 → Warden 初回攻撃の確認に成功した。起動中の本体とのリンク競合を避け、検証用の出力先 x64/G2Check と x64/G2CheckRelease を使用した。外部ライブラリの PDB に関する既知の LNK4099 が出た。
- HandMotionTests・LimbIKTests・PrefabTests・EditorStateTests に成功した。LimbIKTests は使用の重複、同一フレームの更新、Pause・再開、3つの取り消し、左手の点火との同時操作、使用位置と次フレームの飛行を検証した。一人称の手持ち・振りかぶり・放出の画像も確認した。
- BottleThrowTests は基準記録 AnimationBaselineRuns.json と同じ「Spawn room must have a floor and a ceiling」で失敗した。AnimationBaselineTests は採取に成功し、比較ランナーは AlphaScene の EnemyAnimator.PlayerAttackAnimation1 の配布設定確認で停止した。既存の敵攻撃変更のリバートにより、現行 EnemyAnimator がこの保存キーを出力しないため。G-2 の変更で敵の攻撃設定は編集していない。
- 検証ログと比較画像は x64/AnimationImplementation/G-2 に保存した。試遊では瓶を選んで使い、左手のライターと同時に使う、途中で持ち替える、Pause・再開する場合も確認する。投げる速さ・手の軌道は BottleItem の Inspector で調整できる。G-2 の停止点。

### G-2 追加調整　瓶の構え操作

- 瓶は右クリックまたは LT を押している間だけ構える。構え中に左クリック・RT・X の使用入力で投げる。入力アクション AimItem とゲームパッドのトリガー押下・押し始め・解除判定を追加し、操作ガイドにも反映した。
- 構え中だけ予測線を表示し、瓶の手先は既存の ThrowMotion の使用直前のキーまで進めて保持する。使用時はその経過から再生を続ける。構え解除では予測線をすぐ消し、使用前の投擲を取り消して手を下ろす。持ち替え時は非選択の瓶の構え状態も戻す。
- G-2 はユーザーの指示でコミットを解除し、作業ツリーの変更として保持する。検証ログと一人称の構え画像は x64/AimCheck に保存する。
- 構えの追加調整では Debug・Release x64 のビルド、LimbIKTests の構えなし・長押し・解除・構え済み投擲・Pause・従来の取り消し条件、EditorStateTests が成功した。BottleThrowTests は基準と同じ開始地点の床・天井確認で停止した。検証用の出力先は x64/AimCheck と x64/AimCheckRelease。

## H-1 モデルとアニメーションクリップの一覧・読み込みを分ける

- AssetRegistry は Mesh をモデル、Animation をクリップの一覧へ登録し、移行中は Model のキーで両方の一覧を補う。同名ファイルがある場合は使うパスと除外するパスをログに出す。Animator の選択・再生と、覗き込みを含む先読みはクリップの一覧を使う。
- スケルタルモデルの読み込みに失敗した場合は、キー未登録・ファイルの解析失敗・描画用メッシュの欠落を区別し、ログと Inspector に表示する。
- 変更前後の一覧を比較し、既存の442キーがモデルとクリップの両方で従来と同じファイルへ解決されることを確認した。Debug・Release x64 のビルドと両構成の初回描画、AssetRegistryTests、EnemyPeekTests、PrefabTests、PlayerBodyTests、BreakableTableBehaviourTests、LimbIKTests が通過した。
- AnimationBaselineTests の採取は成功し、比較は G-2 の記録と同じ AlphaScene の PlayerAttackAnimation1 で停止した。SkeletalMeshTests は既存の GetHitboxRange の呼び出しが現在の宣言と合わず、コンパイルで停止した。

## H-2〜H-8 モデルとクリップをフォルダ別に移す

- Warden、BagMan、Captive、CivilianWoman、ステージと背景、家具と調度品、小物と共通モデルの順で移した。各工程で AssetRegistry の全442キーについて種類ごとの参照先を確認し、シーン6件と Prefab 36件の JSON は変更していない。
- Assimp でファイルの中身を調べ、モデル407件を `assets/Mesh`、クリップ35件を `assets/Animation` に配置した。メッシュも含む `Warden_Cross_Roar_v37.fbx` はクリップとして使うため、付属の画像と一緒に Animation に置いた。
- 元のフォルダ階層を維持し、OBJ 118件の MTL 参照とテクスチャの相対パスを確認した。`.events.json` 11件はクリップ、`.rig.json` 4件はモデルと同じフォルダへ移した。全442件と付属ファイルの SHA-256 は移動前後で一致した。
- Visual Studio のプロジェクト、直接パスを指定するテスト、制作スクリプトの参照先を更新した。制作ファイルを専用フォルダへ分離する作業は J-2 で行う。

## H-最後 旧 Model の走査を削除する

- AssetRegistry は Mesh と Animation を独立して走査する。旧 Model から両方の一覧を補う処理と、移行中にフォルダがなくても警告を出さない引数を削除した。フォルダ名をログ用に重ねて渡す引数も削除した。
- AssetRegistryTests でモデル一覧の全ファイルにメッシュがあること、クリップ一覧の全キーが Animator で読み込めること、旧 Model のファイルが登録されないことを検証する。
- Debug・Release x64 のビルドと、両構成でタイトルから AlphaScene の初回描画を経て Warden が攻撃するまでのテストが通過した。AssetRegistryTests、OutlineSmokeTest、EnemyPeekTests、PrefabTests、SceneLoaderTests、NPCTestSceneTests、PlayerBodyTests、BreakableTableBehaviourTests、LimbIKTests も通過した。
- AnimationBaselineTests で移動直前と移動後に採取した保存データ・ポーズ・攻撃の記録11件はバイト単位で一致した。フェーズ0の配布済み基準は変更していない。
- 旧 Model を使った場合も HumanoidRigTests は Inspector の指の候補表示、TelevisionTests は NaN を渡したときの画面演出時間の検証で停止した。テレビのテストは移動前後とも現行の Television.prefab.json を指定した。SkeletalMeshTests は H-1 と同じ GetHitboxRange の引数の不一致でコンパイルできない。
- Blender 2.93.4 で覗き込みの v40 の検証に成功した。v41 は移動前後とも140フレーム目の apron_L.01 で行列要素の最大誤差が約0.000503となり、許容値0.0001を超えた。
