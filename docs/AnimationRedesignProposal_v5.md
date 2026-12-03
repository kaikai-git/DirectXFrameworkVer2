# アニメーション周りの設計見直し案

アニメーションに関わる仕組み（`SkeletalMeshRenderer`・`SkeletalMesh`・`AnimationBlender`・`AnimationEventEditor` などを中心に、`.h` と `.cpp` を合わせて約6,600行）について、次の3つを1つにまとめた文書です。
- 今の仕様と設計
- 問題点
- それぞれをどう直すか

書き方は「今こうなっている → だから困る → こう直す」です。
この文書は提案だけで、ここに書いた変更はまだ行っていません。

- 基準のコミット：`f37ff4ca`
- 行番号はすべてこのコミット時点のもの
- パスは `DirectXFrameworkVer2/Source/` からの相対パス（アセットとテストは別途明記）
- 図は Mermaid

## 改訂履歴

- 第1版：Claude が調査し、ユーザーと相談して作成
- 第2版：Codex のレビュー（[AnimationRedesignReview.md](AnimationRedesignReview.md)）を反映。1フレームの流れを今の更新順に直し、移行の順番を入れ替えた
- 第3版：その後の相談で決まったことを反映し、全体を「問題 → 直し方」の形に組み替えた
  - モデルとクリップの一覧は、フォルダ分け（`assets/Mesh` と `assets/Animation`）で分ける
  - 敵の攻撃の当たり判定を、鉈の骨に沿ったカプセルに変える。作り直しを待たずに先に作る
  - 攻撃の命中と終了を、クリップ（イベントと再生の終わり）に合わせる
  - 緩急カーブはクリップの横のファイルに書く。攻撃で使うため、`Animator` の分離の直後へ前倒しした
  - プレイヤーの「使う動き」（振る・投げる・ドアを開ける）は、基準付きのキーと緩急で作ることに決めた
  - 肘の向きの目安（ポールベクトル）と、手首のねじれの対策を加えた
- 第4版：Codex の第3版レビュー（[AnimationRedesignReview_v3.md](AnimationRedesignReview_v3.md)）を反映
  - 完成した姿勢（クリップ → IK まで）を作って持つのは `Animator` に決め、`SkeletalMeshRenderer` は読んで描くだけにした（C1・3章）
  - 攻撃の当たり判定のために、「クリップの◯秒目の骨の位置」を描画せずに求める入口を作る（E1）
  - 攻撃のように1回だけ流すクリップは、始めた瞬間に1回だけ「最初から再生」を頼む入口を作り、再生ごとに番号を配る（C5）
  - 区間イベントを「番号が有効で、今回進んだ範囲が区間に重なるときだけ効く」形に直し、最初の版を小さくした（E3）
  - プレビューはゲームのコンポーネントではなく、`System` の姿勢の計算を使う（H1）。手の目標を `LimbIK` に渡すのは `PlayerInventory` だけにした（G3）
  - 事実の誤り（B2・B4・D3・E1・G1・A3）を直し、4章の順番・依存図・行数を差し替えた
  - 提案に無かった問題（物理の問い合わせが1件だけ返す・パスを直接書くテスト・ライターのモデル差し替え）を足した
- 第5版：Codex の第4版レビュー（[AnimationRedesignReview_v4.md](AnimationRedesignReview_v4.md)）と、その後に決めた6つを反映
  - 攻撃の再生は、ゲーム側の「攻撃の入口」1つから頼む。攻撃に入ったステップでは区間を返さず、次のステップから返す（C5・E1・3章）
  - 区間の問い合わせは「有効か」ではなく「重なった秒の範囲」を返す。最後まで振り切ったときは、最後の区間を処理してから完了にする（E2・E3）
  - 鉈の位置は、攻撃へのフェードが終わった後の区間だけで求める。クリップの終わりで先頭へ折り返さないようにする（E1）
  - 手の目標は「どの基準から見た位置か」で渡し、全部の GameObject の更新が終わった後でワールド座標に直す（G3）
  - 最初に作る使う動きは瓶を投げる。ドアを開ける動きは後回し。2個目のライターは拾えない（G2・G3）
  - 新しい鉈の判定はスイッチで切り替え、最初は今の判定を既定にする（E1・4章）
  - 3章のクラス図を「再生元を見るのは攻撃の入口だけ」の形に直し、1フレームの流れを「Warden の1ステップ」の順番で描き直した（3.1・3.2）
  - 4章で、先行を①〜④の変更ごとに確かめることを分け、覗き込みを 7a（印）と 7b（終わり）に分けた。8b から手の動きの編集を外した。行数を前回のレビューの値に差し替えた（4章・4.1・4.2）
  - 第4版の誤り（G1 の測った値・G6 の近接面・F1 の順番の理由・4.2 の行数の説明・C5 の例・E1 のレイヤー・D4 の区間の通知）を直した

## 0. きっかけと、決まったこと

きっかけは「プレイヤーが持っている物が宙に浮いているので、左手でライター、右手でバールなどを持たせたい」という要望です。そのために腕の IK を汎用化しようとして、アニメーション周り全体の使いにくさが見えてきました。

ユーザーが挙げた困りごと：

1. ボーンを名前で入れないといけない（腕の IK は Warden が `upper_arm.L`、プレイヤーが `UpperArm.L`）
2. クリップを名前で入れないといけない
3. `SkeletalMeshRenderer` が、描画だけでなくアニメーションイベントや腕の IK の確認まで担っていて煩雑
4. 動きはシーンビューで見るしかなく、UI が重なって見にくい。専用の場所が欲しい
5. `assets/Model` にモデルとアニメーションが多すぎて、選ぶのに手間がかかる。不要なアセットは消したい

やりたいこと：

| 対象 | やりたいこと |
|---|---|
| 敵（Warden） | クリップを大きく編集する必要はない。攻撃の緩急と再生速度は変えたい。プレイヤーの方を見る、家具に手をつくといった動きをさせたい |
| プレイヤー | 宙に浮いている持ち物を、手で持っているように見せたい。アイテムを使うときに、使っているような動きをさせたい（今後はドアを開ける動きも） |

決まったこと：

| 項目 | 決定 |
|---|---|
| 汎用化の方向 | 骨の役割の対応表（Unity の Humanoid のようなもの）と、IK をコンポーネントとして付けられる形の両方 |
| 対応表の保存場所 | モデルの横のファイル（`Captive_Mesh_v01.rig.json`） |
| モデルとクリップの一覧 | フォルダで分ける：`assets/Mesh/〈名前〉/` と `assets/Animation/〈キャラ〉/` |
| 敵の攻撃の当たり判定 | 鉈の骨に沿ったカプセル。クリップの上に置いた「攻撃判定の区間」の間だけ有効で、区間はフレーム単位で自由に決める（最初の版は数字の欄とタイムラインの帯の表示、帯のドラッグは後から）。作り直しを待たずに先に作る |
| 攻撃の命中と終了 | クリップに合わせる（命中は区間、終了は再生の終わり） |
| 攻撃判定の区間を置ける範囲 | 攻撃へのフェード（AlphaScene では0.1秒）が終わった後だけ。フェード中は鉈の位置が走りと攻撃の中間になるため |
| 新しい鉈の判定への切り替え | スイッチで切り替えられるようにし、最初は今の判定（64/60秒の1瞬・円柱）を既定にする。遊んで確かめてから、新しい判定を既定にする変更を別に行う |
| 連続攻撃（攻撃から攻撃へ直接つなぐ） | 今は作らない |
| 完成した姿勢の持ち主 | `Animator`。クリップの姿勢に IK を掛けた最終の姿勢を作って持つ。`SkeletalMeshRenderer` は読んで描くだけ |
| 1回だけ流すクリップ（攻撃など） | 始めた瞬間に1回だけ「最初から再生」を頼む。頼むたびに再生番号を配り、1回ごとに区別する（Unreal の Montage と同じ考え方） |
| 手の目標を決める所 | `PlayerInventory` だけ。`HandMotion` は位置を計算して返すだけで、`LimbIK` に直接書かない |
| 緩急カーブの保存場所 | クリップの横のファイル（どこで再生しても同じ緩急になる）。おすすめは `.events.json` に一緒に入れる形（5章） |
| ライター | 拾ったら左手専用。スロット選択から外し、点火・消火はゲームパッドの十字キーの上とキーボードの L キー。左手にライターがあるとき、2個目のライターは拾えない |
| 右手 | スロットで選んだアイテム。何も持っていなければ IK を切り、アニメーションの腕に戻す |
| 持ち物の大きさ | 実寸で持つ |
| 持ち物と手の基準 | 持ち物をカメラ基準に置き、手を持ち物の握る点へ合わせる（歩いても画面の中のライターの火が揺れないように） |
| 腕の IK の形 | `LimbIK` コンポーネントを腕1本につき1つ付ける（Unity の Animation Rigging と同じ形） |
| 使う動き（振る・投げる・ドアを開ける） | 基準付きのキーと緩急で作る（`HandMotion`）。足りない細かい動きが出たときだけクリップを考える |
| 最初に作る使う動き | 瓶を投げる（投げる瞬間に手から離すタイミング合わせを、最初に確かめる） |
| ドアを開ける動き | 後回し。ノブを回すときの右手の持ち物の扱いも、そのときに決める |
| 指の握り | 後回し。腕の IK と持つ位置を作って見た目を見てから決める |

## 1. 今の仕様と設計

### 1.1 コンポーネントとファイルの関係

矢印は「呼ぶ側 → 呼ばれる側」です（データの流れではありません）。

```mermaid
flowchart LR
    subgraph Asset["アセット"]
        Registry["AssetRegistry<br/>assets/Model 以下を1つの一覧に"]
        RM["ResourceManager<br/>メッシュとクリップのキャッシュ"]
        Preload["AssetPreloadUtility"]
    end

    subgraph Core["System/Mesh/Model"]
        SM["SkeletalMesh（786行）<br/>頂点・材質・テクスチャ<br/>＋骨の木・バインドポーズ<br/>＋クリップの読み込み<br/>＋姿勢の計算・スキニング"]
        Clip["AnimationClip<br/>骨の名前 → キー"]
        Blender["AnimationBlender<br/>再生・クロスフェード・イベント収集"]
        Event["AnimationEventTable<br/>.events.json"]
        IK["TwoBoneIK"]
    end

    subgraph Comp["コンポーネント"]
        SMR["SkeletalMeshRenderer（.h 307行＋.cpp 848行）<br/>描画・再生の操作・イベント通知<br/>イベント音・イベント編集GUI<br/>顔向け・腕のIK・IK確認GUI<br/>骨の位置の問い合わせ"]
        EEditor["AnimationEventEditor"]
    end

    subgraph Game["ゲーム側"]
        PA["PlayerAnimator<br/>クリップ名6本"]
        EA["EnemyAnimator<br/>クリップ名5本・首と頭の骨の名前"]
        EPP["EnemyPeekPlanner<br/>クリップ名・手の時刻4つ"]
        SA["StateAttack<br/>自前の秒数・HitTiming"]
        EAt["EnemyAttack<br/>円柱の判定・Chop を受け取る"]
        EM["EnemyMover<br/>Footstep"]
        WS["WeaponSparkEmitter<br/>prop_cleaver"]
        Inv["PlayerInventory・ItemComponent<br/>持ち物をカメラの子に"]
    end

    SMR -- "キーからパスを引く" --> Registry
    SMR -- "パスで読む" --> RM
    Preload --> Registry
    Preload --> RM
    RM --> SM
    RM --> Clip --> Event
    SMR --> SM
    SMR --> Blender --> Clip
    SMR --> IK
    SMR --> EEditor --> Event
    PA -- "Pause・SetAnimationPhase" --> SMR
    EA -- "SetAnimation・SetLookAt・SetLimbIK" --> SMR
    EA --> EPP
    WS -- "骨の名前で問い合わせ" --> SMR
    SA -- "IsTargetInRange・TryBreakTarget" --> EAt
    SMR -- "OnAnimationEvent（Chop）" --> EAt
    SMR -- "OnAnimationEvent（Footstep）" --> EM
    PA & EA & EPP --> Preload
```

### 1.2 1フレームの順番

コンポーネントは更新順の小さい方から動きます（[GameObject.h:146](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h#L146)）。

| 更新順 | コンポーネント | すること |
|---|---|---|
| 0 | `SkeletalMeshRenderer` | 時間を進め、通過したイベントを通知する（[SkeletalMeshRenderer.cpp:245](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L245)） |
| 5 | `PlayerAnimator` | 次に再生するクリップ・位相を指示する |
| 50 | `EnemyAnimator` | 次に再生するクリップ・顔向け・腕の IK を指示する |
| 描画の直前 | `SkeletalMeshRenderer` | 姿勢を作り、腕の IK → 顔向けの順に掛けてスキニングする（[SkeletalMeshRenderer.cpp:342](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L342)） |

更新順0では時間を進めるだけで、姿勢は作りません。姿勢を作るのは、全部の更新が終わった後の描画の直前です。更新の途中で AI が体の向きを変えても、首の向きが描画とずれないようにするためです（[SkeletalMeshRenderer.cpp:251](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L251)）。

そのため、更新の途中でゲームの処理が骨の位置を聞くと、**1つ前のフレームで描いたときの姿勢**が返ります（[SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565)）。体の位置と向きは今のフレームの値を使うので、古いのはアニメーションの動きの分だけです。一度も描かれていなければ、答えはありません。

### 1.3 敵の攻撃

- **攻撃を始める条件**：`StateChase` で、`EnemyAttack::IsTargetInRange` が真になったとき（[StateChase.cpp:70](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L70)）。
- **当たったかの判定**：`StateAttack` が攻撃に入ってから自前の秒数を数え、`HitTiming`（64/60秒）を過ぎた1瞬だけ同じ `IsTargetInRange` を調べる（[StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45)）。
- **判定の形**：足元を中心に、水平の距離が `AttackRange` 以内で、足元の高さの差が `AttackHeightRange`（15）以内。向きは見ていない（[EnemyAttack.cpp:66](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L66)）。`AttackRange` はコードの既定値が 3.0 で、AlphaScene の Warden には 11.4 が保存されている（[AlphaScene.json:777](../DirectXFrameworkVer2/Json/AlphaScene.json#L777)）。
- **物を壊す攻撃**：プレイヤーとの間に壊せる物があれば、追跡の状態でそれを狙いに決め（[StateChase.cpp:66](../DirectXFrameworkVer2/Source/AI/StateChase.cpp#L66)）、攻撃の瞬間に光線（レイ）で届くか調べ直して壊す（`TryBreakTarget`）。
- **攻撃の終了**：同じ秒数が `AttackDuration`（2.5秒）を過ぎたら追跡へ戻る（[StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61)）。
- **クリップの `Chop` イベント**：机などに血を付けることにだけ使っている（[EnemyAttack.cpp:153](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L153)）。
- **判定の表示**：無い。

### 1.4 プレイヤーの持ち物

- 選んだスロットのアイテムだけを、カメラの子にして表示する（[ItemComponent.cpp:167](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp#L167)）。
- 位置はカメラから見て `HeldPosition`（既定 (0.6, −0.45, 2.0)。前へ 2.0 ゲーム単位は約13.5 cm。値はアイテムの Prefab ごとに違う。G1）（[ItemComponent.h:31](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h#L31)）。
- 大きさは `HeldScale`。コードの既定値は 0.25 で、実際の値はプレハブごとに違う。置いたときの大きさ（`WorldScale`）との比は、ライター 10/50・バール 2/10 で1/5、瓶 0.0025/0.05 で1/20。
- 体（Captive）は視点の少し後ろに置いた全身モデルで、腕は待機・歩きのクリップのまま体の横にある。手と持ち物は関係していない。
- ライターも、ほかのアイテムと同じくスロットで選ぶ（[PlayerInventory.h:24](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.h#L24)）。

### 1.5 骨の構成（Assimp と Blender で確認）

| | Warden | プレイヤー（Captive） |
|---|---|---|
| 左腕 | `upper_arm.L` → `forearm.L` → `hand.L`、ねじれの骨 `forearm_twist.L`（`upper_arm.L` の子） | `Clavicle.L` → `UpperArm.L` → `Forearm.L` → `Hand.L`、ねじれの骨なし |
| 首・頭 | `neck` / `head` | `Neck` / `Head` |
| 指 | — | 5本とも骨1本ずつ（関節なし） |
| その他 | 鉈の骨 `prop_cleaver` | — |

## 2. 問題と直し方

### A. アセットと選択

#### A1. モデルとクリップが同じ一覧に入っている

**今**
`AssetRegistry` は `assets/Model` 以下の `.obj` `.fbx` `.x` を1つの一覧に入れています。Inspector の「スケルタルモデル」と「アニメーション」は、どちらもこの一覧から選びます。
[AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143) · [SkeletalMeshRenderer.cpp:718](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L718) · [SkeletalMeshRenderer.cpp:728](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L728)

**困ること**
- 選択肢が418件あり、選ぶのに手間がかかる。
- クリップをモデルの欄に選んでもエラーにならず、何も描かれないだけになる。

**直し方**
フォルダで分けます。
- `assets/Mesh/〈名前〉/`：メッシュとそのテクスチャ。静的な家具も、キャラのメッシュもここに入れる。
- `assets/Animation/〈キャラ〉/`：クリップと、その横の `.events.json`・緩急のファイル。
- `AssetRegistry` は、それぞれのフォルダを走査して、モデルの一覧とクリップの一覧を別々に作る。
- **保存済みのシーンは、キーの上では壊れない。** 一覧のキーは拡張子を除いたファイル名だけで、フォルダを含まないため。
- ただし、今の一覧は**同じ名前が2つあると先に見つけた方を使う**（[AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18)）。移す途中で `assets/Model` と新しいフォルダを両方走査すると、どちらが使われるかが走査の順しだいになる。そこで、新しいフォルダを優先し、`assets/Model` は「まだ移していない物」だけに使い、同じ名前が両方にあれば警告する。移す前に、旧シーンのすべてのキーが同じファイルに解決されることを一覧で比べる。
- テクスチャはモデルと同じフォルダから探すので、メッシュと一緒に移す（[MeshRenderer.cpp:228](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L228)）。
- **フォルダの深さが変わると切れる参照がある。**
  - OBJ の中に `mtllib ../mansion_v04.mtl` のように1つ上のフォルダを指す書き方がある（`assets/Model/Mansion_Horror_v04/doors/COL_Door_BathroomHall_v04.obj` の2行目）。
  - テストにパスを直接書いている所がある（[OutlineSmokeTest.cpp:42](../tests/OutlineSmokeTest.cpp#L42) の `assets/Model/Locker/lockerbody.obj`）。
  - FBX・OBJ・MTL・画像は、参照し合う単位でまとめて移す。移すたびに古いパスを検索し、テストや制作スクリプトも一緒に直す。
- メッシュとアニメーションの両方を持つ FBX があれば、`Mesh/` に置き、同じファイルをクリップの一覧にも出す例外にする。そのファイルの `.events.json` なども同じフォルダに置く。移すときに1本ずつ確かめる。

#### A2. 間違って選んでも、原因が分からない

**今**
`SkeletalMesh::Load` は、頂点があるときだけ成功を返します（[SkeletalMesh.cpp:355](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L355)）。
- 一時テストで、クリップ（`Warden_Walk_v26.fbx`、メッシュ0・クリップ1）をモデルとして読ませたところ、`SetModel` は `Skeletal model not found` を出して何も描かずに続いた（[SkeletalMeshRenderer.cpp:165](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L165)）。
- キーが一覧に無いときは、ログも出さない（[154行](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L154)）。

**困ること**
- 「キーが無い」「解析できない」「メッシュが入っていない」の区別がつかない。
- 間違ったキーのまま、シーンに保存される。

**直し方**
- 3つを分けたメッセージを出す。Inspector にも表示する。
- A1 で選択肢が分かれれば、そもそも選べなくなる。

#### A3. 使われていないアセットが多い

**今**
`assets/Model` の FBX / OBJ は、作業ツリー（コミットしていない NPC を含む）で418件、基準のコミット `f37ff4ca` で415件です。そのうち作業ツリーで269件（基準で268件、約83 MiB）は、シーン・プレハブ・コード・テスト・JSON のどこにも、引用符付きの名前が見つかりません（Codex の集計）。
- これは「名前で検索して見つからなかった」**調査の候補**で、本当に使われていない件数ではない。
- 全体は作業ツリーで約577 MiB（基準で約568 MiB）で、`.blend` 72件・`.py` 74件などの制作用ファイルも含む。
- 机の破片は `_009` を使用し、`_007`・`_008` は見つからない（[BreakableTableBehaviour.cpp:28](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp#L28)）。

**困ること**
選択肢が多く、どれが今使っている物か分かりにくい。

**直し方**
- 削除の候補一覧を作り、別の方法でも使われていないか確かめる（名前を組み立てて選ぶ所、拡張子付きのパス、テクスチャや制作データからの参照、Inspector から選んで保存したもの）。
- フォルダ分け（A1）が終わった後に、同じ方法で一覧を取り直す。
- ユーザーが確認してから、**最後の独立した変更として**消す。git で管理しているファイルは戻せるが、コミットしていないファイルは戻せないので、消す前にコミットするか対象から外す。
- `.blend`・`.py` などの制作用ファイルは、一覧の対象外の制作専用フォルダへ移す。書き出しスクリプトの相対パスとテクスチャの参照を確かめる。`assets/Model/AGENTS.md` の「元のモデルを残す」決まりは守る。

### B. 骨とクリップの当てはめ

#### B1. `SkeletalMesh` が形・骨・クリップの読み込みを兼ねている

**今**
`SkeletalMesh` は次のものを1つのクラスで持っています。
- 頂点・材質・テクスチャ
- 骨の木とバインドポーズ
- 姿勢の計算（`SampleLocalPose`・`BuildModelPose`・`TransformNodeSubtree`）
- クリップの読み込み（`static LoadAnimation`）

[SkeletalMesh.h:54](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L54) · [SkeletalMesh.h:63](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L63) · [SkeletalMesh.h:87](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L87) · [SkeletalMesh.h:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h#L146)

**困ること**
- 骨だけを扱いたい処理（IK・役割の対応表・プレビュー）も、メッシュごと持ち回ることになる。
- クリップの読み込みがメッシュのクラスにあり、責務が見えにくい。

**直し方**
骨を `Skeleton` に取り出します。
- **`Skeleton`**：親子の順、名前の索引、ローカルとモデル空間のバインド姿勢、ルートの補正
- **`SkeletalMesh`**：GPU に渡す形と材質、ウェイト用の番号からノード番号・逆バインド行列への対応。骨の木の番号とウェイト用の番号は別物なので、分けたまま持つ。仮想の骨や、ノードに付いた硬い部品も今のまま扱う（[SkeletalMesh.cpp:269](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L269)・[309行](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L309)）
- **姿勢の計算**：`System/Animation` の、状態を持たない処理にする
- **クリップの読み込み**：`AnimationClipLoader` に移す

最初は旧 API を残し、数値が変わらないことを比べてから切り替えます。

#### B2. クリップと骨を、毎フレーム名前で突き合わせている。合わない骨があっても警告が無い

**前提：モデルとクリップは別々のファイルで、骨の名前だけでつながっている**

| | 中身 |
|---|---|
| モデル（AlphaScene の Warden は `Warden_Mesh_v30`） | 骨の木（`spine` の子に `upper_arm.L`、その子に `forearm.L`…）と、肌の頂点 |
| クリップ（`Warden_Walk_v26.fbx` など） | 骨の名前ごとの動き。「`upper_arm.L` は0秒でこの角度、0.1秒でこの角度…」 |

クリップを再生するには、モデルの骨1本ずつについて「クリップの中に同じ名前の動きがあるか」を探し、あればその角度を使います。この「名前で探して結び付ける」ことを、ここでは**突き合わせ**と呼んでいます。

**言葉の意味**
- **ローカル姿勢**：1本の骨の位置・向き・大きさを、親の骨から見て表したもの。例えば前腕なら「上腕に対して何度曲がっているか」。親から順に掛け合わせると、全身の形になる。
- **バインド姿勢**：モデルを作ったときの姿勢（腕を横に広げた T ポーズなど）。

**今**
突き合わせを、**毎フレーム、骨の数だけ**やり直しています（`clip->channels.find(node.name)`、[SkeletalMesh.cpp:515](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L515)）。クロスフェード中は、混ぜている全部のクリップについて行います。
- 同じ名前の動きが見つかった骨 → クリップの角度にする。
- 見つからなかった骨 → **その骨自身の、親から見た角度だけ**を作ったときのまま（バインド姿勢のローカル姿勢）にする。位置は親から順に掛け合わせるので、動く親の骨について行く。何も知らせない。

**困ること**

1. **毎回同じ答えを探し直している**
   モデルとクリップが同じなら、どの骨がどの動きに結び付くかは変わりません。それなのに Warden なら145本ぶん、毎フレーム名前で探しています。
2. **間違ったクリップでも、黙って崩れる**
   例えば、プレイヤー（骨の名前が `UpperArm.L`）にWarden のクリップ（動きの名前が `upper_arm.L`）を選ぶと、次のようになります。

   | 骨 | 結果 |
   |---|---|
   | 名前がたまたま同じ骨 | クリップどおりに動く |
   | 名前が違う骨（大文字・小文字の違いも含む） | 親について行くが、自分では曲がらない（例：上腕は下がるのに、肘が伸びたまま） |
   | 全部の骨が違う | どの骨も曲がらないので、全身が作ったときの姿勢（T ポーズなど）のまま |

   実際に Warden の歩き（動き85本）は、Captive の骨とは1本も一致しないので、全身が作ったときの姿勢のままになります。どの場合もエラーも警告も出ないので、「クリップが合っていない」のか「クリップが壊れている」のか分かりません。

**直し方**
`ClipBinding` を作り、**突き合わせを最初の1回だけ**にします。
- モデルとクリップの組み合わせが決まったときに、「骨の番号 → 動き」の対応表を作って取っておく。毎フレームはその表を引くだけにする。
- 作るときに、何本結び付いたかを数えて表示する。例：「85本中85本が一致」「腰・腕・脚の骨が1本も一致しない → 警告」。
- **何％以上なら正しい、という線は引かない。** 正しいクリップでも、モデルの骨（指先や武器の骨も含めて145本）すべてに動きが入っているとは限らないため（`Warden_Walk_v26` は動き85本すべてが一致するが、モデルの骨に対しては58.6％）。
- 体の一部だけを動かすクリップ（腕だけなど）も再生できる。ただし今の全身の混ぜ方では、動きの無い骨は作ったときの角度で混ざるので、「歩きの上半身だけを差し替える」使い方にはならない（それには骨ごとの重みを持つ層が別に要る。5章）。
- モデルを差し替えたら、クロスフェード中の古いクリップも含め、再生中の全部のクリップの表を作り直す。

#### B3. 骨をモデルごとの名前で手入力している

**今**
腕の IK の設定（`LimbIKSettings`）と顔向けの設定（`LookAtSettings`）は、骨の名前の文字列を持っています。既定値は Warden の名前です。
[SkeletalMeshRenderer.h:32](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L32) · [SkeletalMeshRenderer.h:46](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L46)

**困ること**
同じ「左上腕」でも、Warden は `upper_arm.L`、プレイヤーは `UpperArm.L` で、モデルごとに打ち直す必要がある。

**直し方**
骨の役割の対応表 `HumanoidRig` を作ります。

```cpp
// 番号はファイルに保存するため、固定の値を割り当て、途中に追加・並べ替えをしない。
enum class HumanBone
{
	Hips = 0, Spine = 1, Chest = 2, Neck = 3, Head = 4,
	LeftShoulder = 5, LeftUpperArm = 6, LeftLowerArm = 7, LeftLowerArmTwist = 8, LeftHand = 9,
	RightShoulder = 10, RightUpperArm = 11, RightLowerArm = 12, RightLowerArmTwist = 13, RightHand = 14,
	// 脚・指は必要になった時点で、後ろへ追加する。
};
```

- **保存**：モデルの横の `.rig.json` に、役割の番号と骨の名前の組を書く。割り当てが無い役割は書かない。

  ```json
  {
  	"Version": 1,
  	"Bones": [
  		{ "Role": 6, "NodeName": "UpperArm.L" },
  		{ "Role": 7, "NodeName": "Forearm.L" }
  	]
  }
  ```

- **推測は初期候補にする。** 左右の印（`.L` `_L` `Left` など）を読み取り、キーワードと親子関係（上腕 → 前腕 → 手）で候補を出す。候補が1つに決まらなければ割り当てず、プレビューか Inspector で決めてもらう。
- **他のエンジンも同じ流れ**：「自動で割り当てる → 人が画面で確かめて直す → 対応表をアセットとして保存する」。

  | エンジン | 対応表 | 自動の割り当て | 人が直す場所 |
  |---|---|---|---|
  | Unity | Avatar（Humanoid） | 取り込み時に、骨の名前と親子関係から推測する | Avatar の設定画面。必須の骨が足りないと Avatar が無効になる |
  | Unreal Engine 5 | IK Rig（骨の鎖と IK の目標） | よく使われる骨格（UE のマネキン、Mixamo など）を名前で見分けて、一括で作る | IK Rig エディター |
  | Godot 4 | BoneMap（人型のプロファイル） | 取り込み時に、骨の名前と親子関係から推測する | 取り込み設定の画面 |

  どのエンジンでも、推測だけで確定はしていません。名前の付け方はモデルを作る人ごとに違い、推測が外れることがあるためです。なお Unity・Unreal の対応表は、骨格の違うキャラへクリップを移し替える（リターゲット）ためにも使いますが、この案の対応表は IK と部位の指定に使うだけです。この案も、推測した候補を人が確かめて `.rig.json` に保存します。
- **機能ごとに必要な骨を確かめる。** 足りなければ、その機能（IK など）は掛けずにアニメーションのまま描き、警告を出す。
- **ねじれの骨の扱い**：今の決まり（指定したのに無ければ IK をしない、前腕の子孫なら回転を重ねない）を保つ。ねじれの骨がそもそも要らないモデル（Captive）とも区別する（[SkeletalMeshRenderer.cpp:395](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L395)）。
- **限界**：この表は IK や部位の指定に使うもので、骨格の違うキャラ同士でクリップを使い回すことはできない。

#### B4. 鉈など、人の体ではない骨は、名前を打ち込んで指定している

**どういう骨のことか**
B3 の役割の対応表（`HumanoidRig`）は、「左上腕」「頭」のように、どの人型キャラにもある骨のための表です。ですが、ゲームでは次のように**そのモデルにしか無い骨**の位置も使います。

| 使う所 | 骨 | 何に使うか |
|---|---|---|
| `WeaponSparkEmitter` | `prop_cleaver`（Warden の鉈の骨） | 鉈が床をこすった所から火花を出す |
| `WeaponHitbox`（これから作る） | `prop_cleaver` | 鉈に沿った攻撃の当たり判定 |
| `EnemyVision`・`EnemyAnimator` | `head` | 目の位置と向き（見える範囲・顔向け） |

**今**
- 骨は、コードや Inspector に名前の文字列（`"prop_cleaver"` など）を書いて指定している。
- 使うたびに、その名前でモデルの骨を探している（[WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177)・[EnemyAnimator.cpp:266](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L266)・[EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100)）。
- 頭は、位置と向きを求めるために同じ名前を2回探している。

**困ること**
- **打ち間違えに気づきにくい**：`prop_clever` のように1文字間違えると、骨が見つからず、火花が出なくなる。`WeaponSparkEmitter` はログに警告を出す（[WeaponSparkEmitter.cpp:177](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L177)）が、Inspector には何も出ない。頭の骨のように、警告を出さない所もある。
- **モデルを作り直すと切れる**：Blender で骨の名前を変えると、どこで名前を使っていたかを探して全部直す必要がある。
- **無駄**：答えが変わらないのに、毎回名前で探している。

**直し方**
骨を指す専用の型 `BoneReference` を作ります。
- Inspector では、名前を打ち込むのではなく、**そのモデルの骨の一覧（ドロップダウン）から選ぶ**。打ち間違いが起きない。
- ファイルには今と同じく骨の名前を保存する。骨を探して番号を覚え、以後はその番号を使う。
- 番号は「どのモデルの番号か」と一緒に覚える。モデルを後から差し替えた・読み込み直した・Inspector で骨を選び直した、のどれかが起きたら探し直す（番号は同じモデルの中でしか意味を持たないため）。
- 見つからなかったら、Inspector に「この骨はモデルにありません」と出す。
- 火花は、骨の位置に加えて「刃に付いている頂点」も集めて覚えている（[WeaponSparkEmitter.cpp:160](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp#L160)）。これも番号から集められるようにし、モデルが変わったら集め直す。
- 頭のように人型の骨は、B3 の対応表の `Head` を使う。
- Inspector の骨の一覧はエディター側で作り、`BoneReference` 自体は名前と番号だけを持つ値にする（ゲーム側にエディターのコードを持ち込まないため）。

### C. 再生

#### C1. `SkeletalMeshRenderer` の役割が9つある

**今**

| 役割 | 場所 |
|---|---|
| 描画・影・スキニング | `Draw`・`DrawShadow`・`UpdateSkin` |
| 再生の操作 | `SetAnimation`・`BlendToAnimation`・`SetAnimationSpeed`・`SetAnimationPhase`・`Play`・`Pause`・`SetLoop` |
| イベントの通知 | `DispatchAnimationEvents`（[285行](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285)） |
| イベントの音 | `EmitEventSound`（[316行](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L316)） |
| イベント編集の GUI | `DrawAnimationEventEditor` |
| 腕の IK | `SetLimbIK`・`ApplyLimbIK`（[380行](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L380)） |
| IK の確認 GUI | `DrawLimbIKPreview`（[760行](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L760)） |
| 顔向け | `SetLookAt`・`ApplyLookAt`（[461行](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461)） |
| 骨の位置の問い合わせ | `TryGetNodeWorldMatrix`・`TryGetNodeWorldPose` |

**困ること**
- どこを直せばよいか分かりにくい。
- IK を増やす・プレビューを作るたびに、このクラスが大きくなる。
- 姿勢が「描くついで」に作られるので、ゲームの処理が使える姿勢はいつも1フレーム古く、一度も描かれていなければ無い（1.2）。

**直し方**
役割ごとにコンポーネントを分け、**完成した姿勢を作って持つ係を `Animator` 1つに決めます**。

| 移す先 | 受け持つこと |
|---|---|
| `Animator`（新） | 再生・クロスフェード・速度・ループ・イベントの通知（中身は今の `AnimationBlender`）。クリップから姿勢を求め、`LimbIK`・`LookAtIK` を決まった順に掛けて、**完成した姿勢**を作って持つ |
| `AnimationEventSound`（新） | `PlaySE` イベントで SE を鳴らす |
| `LimbIK`・`LookAtIK`（新） | 目標と設定を持つ。姿勢を曲げる計算そのものは `System` の IK の処理を使う（F章） |
| アニメーションプレビュー（新） | イベント編集・IK の確認（H章） |
| `SkeletalMeshRenderer` | `Animator` の完成した姿勢を**読んで**、肌を骨に合わせて描くことだけ。本体・影・複数のビューで同じ姿勢を使う |

- `SkeletalMeshRenderer` から IK を呼ばない。描画の都合（描いたかどうか）で姿勢が変わらないようにするため。
- **姿勢を完成させる呼び出し元**：シーンの全 GameObject の更新が終わった後（描画の前）に、シーンの更新の最後から `Animator` を呼ぶ。`SkeletalMeshRenderer` が呼び出し元になると、また「描くついで」に戻るため。
- **値として渡すもの**：モデルと骨格（とその世代）、モデルの向きの補正（今 `GetRenderWorldMatrix` が掛けている物）、プレイヤーの体の配置の補正（`PlayerAnimator` が毎回の更新で書く `mLocalRenderMatrix`）。これらは変わったときに、モデルを管理する側から `Animator` へ一方向に渡す。`Animator` が `SkeletalMeshRenderer` に問い合わせ、`SkeletalMeshRenderer` も `Animator` に問い合わせる、という行き来をなくすため。
- 「前のフレームの完成した姿勢」を読む今の使い方（頭の向きで見える範囲を決めるなど）は、どの時点の姿勢かを明示して残す。今の骨の問い合わせが返すのは「最後に作ったモデル空間の姿勢 × 今の描画の変換」で、前のフレームのワールドの姿勢そのものではない。この形を保つ。
- `SkeletalMeshRenderer` の `Enable`（描くか）と、再生の `Enable`（動かすか）の組み合わせは I1 の表で決める。

**今の挙動を変えずに移します。**
- 最初は今の更新順のまま移す（`Animator` を更新順0で動かす）。
- 旧 `SkeletalMeshRenderer` の API は残し、`Animator` へ委譲する。委譲は「旧 → 新」の一方向だけにし、段階4の中で消す。
- 実行順を変える作業は、イベントの順と時刻を比べられるようになってから、別の変更で行う。

#### C2. クリップ名が文字列で散らばり、先読みもコンポーネントごと

**今**
- クリップ名は、`PlayerAnimator` に6本（[PlayerAnimator.h:49](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h#L49)）、`EnemyAnimator` に5本（[EnemyAnimator.h:30](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h#L30)）、`EnemyPeekPlanner` の枠（[EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38)）にある。
- 3つのコンポーネントが、それぞれ先読みを呼んでいる（[PlayerAnimator.cpp:65](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L65)・[EnemyAnimator.cpp:52](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L52)・[EnemyPeekPlanner.cpp:57](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L57)）。

**困ること**
- 選ぶときに全クリップから探すことになる。
- 先読みの呼び忘れが起き得る。

**直し方**
- Inspector のドロップダウンは、クリップの一覧（A1）のうち、そのモデルと骨が合う物（B2）を先頭に出す。
- 「待機」「歩き」「攻撃」などの枠は、`enum class PlayerMotion { Idle, Walk, Run, CrouchIdle, CrouchWalk, CrouchTransition }` のように整理する。**既存の JSON キー（`IdleAnimation` など）は変えない。**
- 先読みは、枠の値の一覧を共通の処理に渡す形にする。今と同じく JSON を読んだ後にも行う。

#### C3. 時間の進め方の意図が API から読めない

**今**
`PlayerAnimator` は `Pause()` してから、`SetAnimationPhase` を毎フレーム呼んでいます。歩きは移動距離、しゃがみはしゃがみ量から位相を出しています。
[PlayerAnimator.cpp:148](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L148) · [PlayerAnimator.cpp:163](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L163)

**困ること**
実質は「外から時間を渡す」使い方なのに、「止める」と「位相を入れる」の組み合わせに見え、意図が読み取りにくい。

**直し方**
- `Animator` に「自動で進める」と「外から位相を渡す」の2つの進め方を、はっきり分けて持たせる。
- 次の今の決まりは、それぞれ別の約束として保つ。
  - 位相の指定はシーク扱いで、イベントを起こさない。
  - クロスフェードは、クリップの速度に関係なく実時間の秒で進む。
  - 速度とループは、トラック（混ぜている1本1本のクリップ）ごとに持つ。全体の再生速度は、すべてのトラックに掛かる。
  - 位相を指定したフレームの描画には、新しい位相がすぐ使われる。時間の自動の進みは次の更新から。
- 外から位相を進めるクリップでイベントを鳴らしたくなったら、イベントを鳴らさないシークとは別の関数にする。

  [AnimationBlender.cpp:94](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L94) · [AnimationBlender.cpp:146](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp#L146)

#### C4. 再生に緩急を付けられない

**今**
再生は、速度の倍率で一様に進むだけです。

**困ること**
攻撃の「振りかぶりでためて、振り下ろしを速く」のような調整には、Blender でクリップを作り直すしかない。

**直し方**
緩急カーブを足します。
- **形**：経過時間の進み具合（0〜1）を、クリップの位相（0〜1）へ変える単調な折れ線。両端は固定で、既定は等速。
- **保存場所**：クリップの横のファイル。`EnemyAnimator` が再生しても、プレビューで再生しても同じ緩急になり、プレビューでイベントと並べて見ながら調整できる。
- **イベント**：カーブを通した後に通過したクリップの秒で判定する。カーブで振り下ろしを速くすれば、振り下ろしのイベントも一緒に早く来る。
- **2度掛けしない**：トラックは「速度を掛けた、カーブを通す前の時刻」を持ち、前回と今回の時刻をそれぞれカーブでクリップの秒に変える。カーブを通した後の時刻を次の入力に使うと、カーブが2度掛かるため。
- **決めておく端の扱い**：
  - カーブが平らな所（クリップの時間が止まる所）では、イベントは通過しない。
  - ループするクリップは、終わりと始まりの継ぎ目で範囲を2つに分けて扱う。
  - 「クリップの終わりに着いた」ことと、描画で止めておく位置は別に持つ。終わりの処理を毎フレーム繰り返さないため。
  - シークは、カーブを通した後のクリップの位相で指定する。シークした位置ではイベントを起こさない。クロスフェードはシミュレーションの秒（`GameObject` から渡される秒。クリップの速度には関係しない）のまま。
  - シークの後で自動の再生に戻るときは、折れ線を逆にたどって「カーブを通す前の時刻」を求め直す。カーブが平らな所では、同じ位相になる入力が幅を持つので、その幅の**始まり**を選ぶと決めておく（選び方が揺れると、戻った瞬間に表示が飛ぶため）。
- **カーブの入力の検証**：キーの時刻は昇順で有限、出力は単調に増える（戻らない）、両端は 0 と 1。
- **時期**：攻撃で使うため、`Animator` を分けた直後に作る（4章）。先行の段階では、カーブは無い（等速の1本）ものとして作る。

#### C5. 攻撃のように1回だけ流すクリップも、「毎フレーム言い直す」仕組みに乗っている

**今**
`EnemyAnimator` は、毎フレーム AI の状態を見て「今はこのクリップを流したい」と言い直します。**次のクリップ名が今と同じなら、最初から再生し直さずにそのまま続けます**（[EnemyAnimator.cpp:132](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L132)）。歩きのように続けて流すクリップには、このルールが必要です（無いと毎フレーム一歩目からやり直しになる）。

攻撃もこの仕組みで流しています。今は攻撃が終わると追跡の状態に移り、同じ更新の中で `EnemyAnimator` が走りのクリップを選びます。次に攻撃に戻ったときは、走りとは別のクリップ名なので、最初から再生されます（走りと攻撃に別のクリップが設定されている場合の話）。

**困ること**
- **見えない前提に頼っている**：「攻撃と攻撃の間に別のクリップが必ず挟まる」ことに頼って動いている。走りと攻撃に同じクリップを設定したり、攻撃から直接もう一度攻撃する作りにしたりすると、クリップ名が変わらないので最初から再生されない。
- **1回ごとの区別が無い**：区間の「もう当てた」印や攻撃の終わりをクリップ名で判断すると、1回目と2回目の振りを区別できない。途中で中断された攻撃と、最後まで振り切った攻撃も区別できない。
- **`EnemyAnimator` が攻撃中も書き直す**：同じクリップ名でも毎フレーム速度を書き、切り替えのときはループと再生状態も書く（[EnemyAnimator.cpp:130](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp#L130)）。攻撃を別の入口から始めても、ここで上書きされる。

**直し方**
続けて流すクリップと、1回だけ流すクリップを、別の入口にします（Unity の Trigger や `Play` の時刻指定、Unreal の Montage、Godot の OneShot と同じ分け方）。

| 種類 | 例 | 入口 |
|---|---|---|
| 続けて流す | 待機・歩き・走り | 今のまま。毎フレーム言い直し、同じ名前なら続ける |
| 1回だけ流す | 攻撃・覗き込み | 始めた瞬間に1回だけ「最初から再生」を頼む。同じ名前でも必ず最初から |

- 1回だけ流す入口は、頼むたびに**再生番号**（`PlaybackID`、通し番号）を返す。例：1回目の攻撃は #7、2回目は #9。頼めなかったとき（クリップが無いなど）は空（`std::optional` の空）を返す。
- 番号は「その再生を出している1つの再生元（先行の段階では `SkeletalMeshRenderer` の中の `AnimationBlender`、段階4からは `Animator`）」の中での番号。再生元が作り直されたら、古い番号は使えない。

**ゲーム側の「攻撃の入口」を1つ置く**
`StateAttack`・`EnemyAttack`・`WeaponHitbox` がそれぞれ再生元を見ると、同じ攻撃の情報が3か所に散らばります。そこで、ゲーム側に攻撃の入口（仮称 `EnemyAttackPlayback`）を1つ置き、再生元を見るのはここだけにします。
- **始める**：`StateAttack::EnterState` は、今と同じく移動を止めて相手の方を向いた後、入口に「攻撃を始めて」と1回だけ頼む。
- **クリップの設定**：攻撃のクリップ名・速度・フェードの秒は、今と同じく `EnemyAnimator` の設定（`AttackAnimation`・`AttackAnimationSpeed`・`AttackCrossFadeSeconds`）を入口が読んで使う。ループしない・速度は始めたときに固定、を入口が決める。
- **攻撃中の `EnemyAnimator`**：入口が攻撃中だと知らせている間は、再生・速度・ループを書き直さない。顔向けなどの IK の目標は今までどおり更新する。攻撃が終わったら、`EnemyAnimator` は今流れている再生を見て、通常のクリップへ切り替える（覚えていた走りのクリップ名を根拠に「切り替え不要」と判断しない）。
- **始めたステップ**：`StateAttack`（AI、更新順40）は、時刻を進める処理（更新順0）の後で動く。攻撃を始めたステップでは、攻撃の時刻はまだ進んでいないので、区間は返さない。最初に区間を通過するのは次のステップから。
- **入口の新旧のスイッチ**：入口は「今の判定」と「新しい判定」を切り替えるスイッチを持ち、攻撃を始めたときにどちらで判定するかを固定する（E1）。

**番号が無効になるとき・終わるとき**

| 起きたこと | 番号 | 区間 |
|---|---|---|
| 最後まで再生した | そのステップの区間を返した後で「完了」 | 最後のステップの分は返す |
| 別のクリップへ切り替えた（新しい再生を頼んだ） | その時点で「中断」 | 返さない |
| 停止・シーク・モデルの差し替え | 「中断」 | 返さない |
| 攻撃の入口が取り消した（Warden が怯んだなど） | 「中断」 | 返さない |
| エディターの Pause | そのまま（時間が止まるだけ） | 進まないので空 |

- フェードの重みや、トラック（混ぜている1本1本のクリップ）が残っているかどうかで、完了を推し量らない。トラックは見た目のために残ったり消えたりするため。
- **GameObject の無効化**：今の `SetEnabled`・`SetActive` は印を書き換えるだけで、無効の間は更新ごと飛ぶ。無効から有効に戻っても後から気づけない。先行の段階では、攻撃を止める既存の操作（入口の取り消し）から明示的に「中断」にする。親の無効化まで含めて必ず気づけるようにするのは、使う場面が出てから。
- **連続攻撃**：今は作らない（0章）。今の `EnemyStateMachine::ChangeState` は、同じ状態へ移ろうとしても何もしない（`EnterState` を呼ばない。[EnemyStateMachine.cpp:120](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp#L120)）。作るときは、「もう一度振る」を明示的に頼む入口を足す。

```cpp
// StateAttack：攻撃に入った瞬間に、攻撃の入口へ1回だけ頼む（名前は仮）。
// 移動を止める・相手の方を向くといった今の処理は、この前にそのまま残す。
void StateAttack::EnterState()
{
	// 入口は EnemyAnimator の攻撃の設定を使い、再生番号と判定の方式をこの攻撃の間だけ固定する
	mAttackPlayback->Begin();
}
```

- 1回だけ流す入口は、覗き込み（D3）でも使う。プレイヤーの使う動きは、クリップではなく `HandMotion`（G3）で作るので、この入口は使わない。

### D. イベント

#### D1. イベント名が自由入力の文字列

**今**
`.events.json` は5本で、イベントの名前は `Footstep`（8件）・`Chop`（4件）・`PlaySE`（4件）の3種類です。受け取る側は、名前の文字列を定数と比べています。知らない名前は通知まではされますが、どの受け取り側でも一致せず、実質無視されます。
[AnimationEvent.cpp:52](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L52) · [EnemyMover.cpp:181](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp#L181) · [EnemyAttack.cpp:155](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp#L155)

**困ること**
打ち間違えても何も起きず、気づけない。

**直し方**
- `enum class AnimationEventName` に固定の番号を割り当て、編集画面ではドロップダウンで選ぶ。
- 既存の `Name` キーは、古い文字列と新しい番号の両方を読む。知らない古い名前は消さずに元の値のまま残し、編集画面で警告する。テスト（[SkeletalMeshTests.cpp:674](../tests/SkeletalMeshTests.cpp#L674)）は任意の名前を保存して復元しているので、この挙動を保つ。

#### D2. イベントの音を描画のコンポーネントが鳴らしている

**今**
`SkeletalMeshRenderer::EmitEventSound` が、組み込みの音を空間音として先に鳴らし、その後で受け取り側へ通知しています。Edit 中の試聴は、位置なしの SE で、ゲーム側へは通知しません。
[SkeletalMeshRenderer.cpp:257](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L257) · [SkeletalMeshRenderer.cpp:303](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L303)

**困ること**
描画のコンポーネントが音の再生まで受け持っている（C1）。

**直し方**
`AnimationEventSound` コンポーネントへ移します。今の順番・音源・位置を保ち、古いデータでも1回だけ鳴ることを確かめます。
- 今は「組み込みの音を先に鳴らし、その後で受け取り側へ通知する」順番なので、移した後も、`Animator` の通知の入口で音を最初に処理する。受け取り側の一覧の順番に任せると、コンポーネントを付けた順で音と他の処理の前後が変わるため。
- **2重に鳴らさない**：
  - `AnimationEventSound` が付いていないキャラ（古いデータ）は、今の作りの音をそのまま鳴らす。
  - `AnimationEventSound` が付いていれば、そちらだけが鳴らす。付いていて無効なら鳴らさない（古い作りの音に戻さない）。
  - 通常の受け取り側への通知からは、音の処理を外す。
- Edit 中の試聴（位置なし・ゲーム側へ通知しない）は、エディター側の処理として残す。

#### D3. 覗き込みで「手を家具に置く時刻」が、クリップとは別の場所に数字で書いてある

**覗き込みの仕組み**
Warden は、家具の縁に手をついて向こうを覗き込みます（`Warden_Ledge_Peek_v40`）。クリップの手の位置のままだと、家具の高さによって手が宙に浮いたりめり込んだりします。そこで、手を置いている間だけ、腕の IK で手を家具の縁へ引き寄せています。

IK を効かせる強さは、時刻で変えています。

| 時刻 | 手の動き（クリップ） | IK の強さ |
|---|---|---|
| 0.55秒 | 手を伸ばし始める | 0 から上げ始める |
| 1.35秒 | 手が縁に着く | 1（最大。腕が届く範囲で縁へ寄せる） |
| 3.93秒 | 手を離し始める | 1 から下げ始める |
| 4.65秒 | 手を戻し終える | 0（クリップの手に戻る） |

**今**
- この4つの時刻は、**クリップの中ではなく**、コードの既定値（[EnemyPeekPlanner.cpp:38](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp#L38)）とシーンのファイル（[AlphaScene.json:836](../DirectXFrameworkVer2/Json/AlphaScene.json#L836)）の両方に数字で書いてある。
- 覗き込みのクリップには `.events.json` が無い。
- 低い家具用（`Warden_Low_Peek_v41`）は、時刻をまだ測っていないので使っていない。

**困ること**
- **クリップを作り直すとずれる**：Blender で手を着く瞬間を1.35秒から1.5秒に変えても、数字は1.35秒のまま。まだ手が宙にあるうちに IK が縁へ引っ張り、手がワープしたように見える。数字が別の場所にあるので、直し忘れに気づけない。
- **緩急（C4）を付けたときに、ずれる所とずれない所が混ざる**：
  - IK の強さは、クリップの中の秒（`GetAnimationTime()`）と4つの時刻を比べて決めている。緩急はクリップの中の秒を通して効くので、**IK の強さはずれない**。
  - 一方、覗き込みの終わりは、`PeekAction` が自前の残り時間（[PeekAction.cpp:59](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp#L59) の `mRemainingTime`）で決めている。こちらはシミュレーションの秒で減る。両端を固定した緩急カーブだけなら全体の長さは変わらないが、**再生の速度を変えたり、クリップの始まりがずれたり、途中で止まったりすると、クリップより先に・後に終わる**。
- **見えない**：どの瞬間に手が着く設定なのかを、動きと並べて見る方法が無い。

**直し方**
4つの時刻を、**足音（`Footstep`）と同じようにクリップのイベント**として置きます。
- イベント編集のタイムライン上で、動きを見ながら「ここで手が着く」と印を置ける。
- `EnemyPeekPlanner` は、数字ではなくクリップの印を読む。
- クリップを作り直したら印を動かすだけで済む。
- 覗き込みの終わりも、`PeekAction` の残り時間ではなく、1回だけ流すクリップ（C5）の再生の終わりで決める。`PeekAction` が自分の再生番号を持ち、「完了」「中断」を受け取る。捜索の状態を抜けたとき・覗き込む点が無効になったときは、番号を手放す。この部分は、印を読む変更とは別の変更にする（4章の 7a・7b）。
- **印の検証**：4つがそれぞれ1つずつあり、クリップの長さの中にあり、「伸ばし始め ≦ 着く ≦ 離し始め ≦ 戻し終え」の順になっていること。満たさなければ使わず、編集画面で警告する。
- **どちらを優先するか**：シーンのファイルにも値が保存されているので、クリップの印がそろっていればクリップを優先し、シーンの値は印が無いときの代わりにだけ使う。今の AlphaScene の値はコードの既定値と同じなので、優先を変えても今の動きは変わらない（印を置くときに同じ時刻にする）。シーンで個別に上書きしたい場面が出るまでは、上書きの仕組みは作らない。
- 低い家具用の v41 を直接再生する今のテスト（[LimbIKTests.cpp:441](../tests/LimbIKTests.cpp#L441)）は残す。
- 4つがそろっていなければ、今の数字（コードの既定値とシーンの値）を使う。
- 低い家具用の v41 は、動きを見て印を置くまで使わない（低い家具の枠は空のまま）。

#### D4. イベントの受け取り側の寿命と有効状態が決まっていない

**今**
- 発火したときに、コンポーネントの一覧の写しから生のポインタを取り、まとめて通知している。受け取り側の `Enable` は確かめていない。
- 通知の途中でコンポーネントを削除すると、後の呼び出しが外れたコンポーネントを指すおそれがある。

[SkeletalMeshRenderer.cpp:285](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L285)

**困ること**
受け取り側を増やす（E1 の `WeaponHitbox` など）ほど、危険が増える。

**直し方**
先行の段階で、次の約束を決めてテストで固定します。`AnimationEventSound` へ移すときは、この約束のまま移します。
- **`IAnimationEventReceiver` は点のイベント専用のまま**にする。区間は通知ではなく問い合わせ（E3）なので、このインターフェースには足さない。
- **通知の順番**：今の順番（コンポーネントの並び順）を保つ。音だけは D2 のとおり最初。
- **無効なコンポーネント**：今は `Enable` を確かめずに通知している。ここを変えると挙動が変わるので、変えるなら音・順番と一緒に、別の変更で今と比べる。
- **通知中の変更は予約にする**：
  - コンポーネントの追加・削除・GameObject の破棄は、通知の途中はもちろん、通知が終わった直後でも危ない。`GameObject::UpdateRuntime` はまだコンポーネントの一覧をたどっている最中だから（[GameObject.cpp:244](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L244)）。一覧をたどり終えた区切りで行うよう予約する。
  - 通知を受けた処理が、同じキャラの再生を切り替えることもしない。切り替えると、まだ届けていない点のイベント・同じステップの区間・新しい再生番号が混ざるため。再生の切り替えも、区切りまで予約する。
  - 通知の中身（`AnimationEvent`）が持つクリップへのポインタは、通知の間だけ使い、後で使うために取っておかない。

### E. 敵の攻撃

#### E1. 当たり判定が円柱の1瞬だけで、向きも鉈も見ていない

**今**
1.3 のとおり、足元を中心にした円柱（水平の距離はコードの既定値 3.0・AlphaScene では約 11.4、足元の高さの差 15 以内）の中にいるかを、攻撃に入ってから64/60秒の1瞬だけ調べています。表示もありません。

**困ること**
- Warden の真後ろにいても当たる。
- 鉈がどこを通ったかと関係なく当たり外れが決まる。
- 緩急（C4）や速度を変えると、振り下ろしの見た目と命中の瞬間がずれる。
- 判定が見えないので、調整できない。

**直し方**
新しいコンポーネント `WeaponHitbox`（仮称）を作ります。**アニメーションの作り直しを待たず、今ある仕組みに最小限を足して先に作ります。**

**役割を3つに分けます。** 1つのクラスに「当たったか」「ダメージ」「攻撃の始まりと終わり」を全部持たせると、物を壊す攻撃やプレイヤーの武器に使い回せなくなるため。

| クラス | 受け持つこと | 受け持たないこと |
|---|---|---|
| 攻撃の入口（新、C5） | 攻撃の再生を頼む。区間を通過した秒の範囲と、その時刻の鉈の位置を再生元から受け取り、`WeaponHitbox` と `EnemyAttack` に渡す。再生元を見るのはここだけ | 重なりの計算・ダメージ |
| `WeaponHitbox`（新） | 渡された鉈の位置のカプセルが、指定した相手と重なったかを調べる | 再生元を見ること・ダメージ・回数の管理 |
| `EnemyAttack`（今あるもの） | 重なった結果を受けて、1回の振り（再生番号）につき1回だけダメージを与える。物を壊す | いつ調べるか |
| `StateAttack`（今あるもの） | 攻撃を始める（入口に頼む）・終わったら追跡へ戻る | 当たったかどうか |

- **形**：鉈の骨（`prop_cleaver`）に沿ったカプセル。骨からのずれ・半径・長さは Inspector で調整する。

**鉈の位置の求め方**
今の `TryGetNodeWorldMatrix` は、描画のときに最後に作った姿勢を使う（1.2）。描かれていないフレームでは古いままで、振り下ろしのような速い動きでは判定が見た目より遅れる。そこで、**描画せずに「クリップの◯秒目の鉈の骨の行列」を求める入口**を足します。
- 今の `UpdateSkin` は、①クリップからローカル姿勢を求める → ②親子を掛けてモデル空間の行列にする → ③IK → ④スキン用の行列と頂点を作る → ⑤GPU へ送る、の順。①②を、出力先を引数で受け取る CPU の処理として切り出し、描画とこの入口の両方から呼ぶ。判定用の一時的な入れ物に書くので、描画用の「作り直しの印」や、IK の1回だけの指定を使い切らない。
- 行列は今と同じく「モデル空間の行列 × `globalInverse` × 描画のワールド行列」。描画のワールド行列は、モデルの向きの補正 → 外から渡された配置の補正 → GameObject のワールド行列、の順に掛ける（[SkeletalMeshRenderer.cpp:695](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L695)）。ワールド行列は、そのステップの値を使う。
- **攻撃のクリップだけで求めてよい範囲**：姿勢は、混ぜているすべてのトラックの時刻と重みで決まる。攻撃に入るときは走りから0.1秒（AlphaScene の `AttackCrossFadeSeconds`）かけて混ぜるので、その間の鉈は走りと攻撃の中間にある。そこで、**攻撃判定の区間はフェードが終わった後にだけ置ける**ことにする（0章で決定）。区間の間は攻撃のクリップだけで鉈の位置が決まる。
  - 確かめ方：速度は攻撃を始めたときに固定するので、「区間の開始（クリップの秒）÷ 再生速度 ≧ フェードの秒」を、攻撃を始めるときに確かめる。満たさないときは警告し、新しい判定ではその区間を使わない。
- **IK は掛けない**：Warden は攻撃中も顔向けの IK を掛けている。`Warden_Mesh_v30` を Assimp で調べると、鉈は「胸 → 鎖骨 → 上腕 → 前腕 → 手 → 鉈」の右腕の枝にあり、顔向けが動かす首・頭や、覗き込みの左腕とは別の枝。そのため、鉈の位置を求めるときは IK を掛けなくても描画と同じになる。モデルや IK の対象を変えるときは、この前提を確かめ直す。
- **クリップの終わりで先頭へ折り返さない**：今のクリップの姿勢を求める処理は、時刻をクリップの長さで割った余り（`fmod`）を使う（[SkeletalMesh.cpp:549](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp#L549)）。終わりちょうどの時刻を渡すと先頭の姿勢になり、最後の判定で鉈が振り上げの位置へ飛ぶ。ループしない再生では、終わりの時刻をそのまま終わりの姿勢として求める。
- 中身は鉈の骨とその親だけを求めればよいが、最初は全身を求めてよい（Warden は1体なので重くない）。

**判定の仕方**
- **有効な間**：攻撃のクリップ（`Warden_Player_Overhead_v26`）の上に「攻撃判定の区間」を置き（E3）、再生がその区間を通過した**秒の範囲だけ**を調べる。
- **すり抜け対策**：通過した秒の範囲を細かく分けて、それぞれの時刻の鉈の位置で調べる。
  - 区間を通過したステップでは、少なくとも1か所は必ず調べる。
  - 分ける細かさは、刃元と刃先それぞれの移動の距離と回転、カプセルの半径から決める。両端の位置だけを比べると、途中で大きく振って同じ所に戻る動きを見落とすので、まず一定の時間刻み（または中点）で調べ、動きが大きい所をさらに細かくする。
  - 分ける数に上限を置く。上限に達したら、その数で調べて警告を出す（見た目と完全に一致することまでは保証しない）。
- **相手**：最初は、狙っているプレイヤーの移動用のカプセル（`CapsuleCollider`）だけに決める。カプセル同士の重なりを求める今の関数（[CollisionMath.h:51](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.h#L51)）を直接使う。
  - レイヤーで相手を絞れないため：AlphaScene では Player と壁（`ContainmentWestWall` など）が同じ Layer 1 にある（[AlphaScene.json:210](../DirectXFrameworkVer2/Json/AlphaScene.json#L210)・[9396行](../DirectXFrameworkVer2/Json/AlphaScene.json#L9396)）。また `Physics::OverlapCollider` は結果を1つしか返さず、特定の相手だけに絞る引数も無い（[Physics.h:146](../DirectXFrameworkVer2/Source/System/Physics/Physics.h#L146)）。
- **物を壊す攻撃**：今の `TryBreakTarget` の光線のまま残す（今の命中の時刻・終わり方も含めて、先行の段階では変えない）。鉈のカプセルで壊すのは、相手を複数返す問い合わせを足してから。
- **壁越し対策**：Warden の胸から当たった点まで光線を飛ばし、間に壁などがあれば当てない。今の光線の問い合わせにある「除外する物」と「遮る物」の指定を使い、Warden 自身とプレイヤーで止まらないようにする。レイヤーだけで区別できなければ、絞り込みの条件を最小限足す。
- **1回だけ当てる**：`EnemyAttack` が「この再生番号ではもう当てた」を覚える。
  - 重なり・壁越しの確認を済ませてから、ダメージの入口を呼ぶ。今の `TryHit` は円柱の距離をもう一度調べるので、新しい判定ではその距離の確認を通らない入口を使う（生きているかどうかなどは確かめる）。
  - 今の `PlayerHealth::TakeDamage` には無敵の処理も、成功したかを返す値も無い（[PlayerHealth.cpp:33](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp#L33)）。無敵を足すなら、ダメージを与えたかを返すようにし、与えなかったときは「まだ当てていない」扱いにする。
- **相手の動きは近似**：Warden の鉈を細かく調べても、プレイヤーの位置や開くドアは「その Warden の更新のときの位置」を使う。プレイヤーと Warden は別々の時間刻みで更新されるので、横切る相手との当たりは近似になる。先行の段階ではこの近似で作り、差が遊びで気になったときだけ、相手の前後の位置も合わせて調べる。
  - 近似の差を確かめる場面：シーンでのプレイヤーと Warden の並び順を逆にしたとき、敵の `TimeScale` が 2 のとき、プレイヤーが鉈の前を横切ったとき、間のドアが開いていくとき。
- **表示**：AI カテゴリのデバッグ描画で、実際に調べたカプセルを描く。普段は灰色、有効な間は赤、当たった瞬間は緑。表示のために判定を走らせることはしない。
- **攻撃を始める条件**：今の円柱のまま。当たるかどうかだけを鉈で決める。

**今の判定と新しい判定の切り替え**
- 攻撃の入口に「今の判定／新しい判定」のスイッチを置き、**最初は今の判定を既定**にする（0章で決定）。攻撃のクリップに区間を置き、遊んで確かめてから、新しい判定を既定にする変更を別に行う。
- 判定の方式は、攻撃を始めたときに固定する。振りの途中でスイッチを変えても、その振りは始めたときの方式のまま。同じ振りで今の判定と新しい判定の両方が当たることはない。
- 新しい判定で区間が見つからない（`.events.json` が無い・区間が不正）ときは、その振りは当たらないものとし、警告を出す。
- 攻撃の終わりは、段階5までは今の `AttackDuration`（2.5秒）のまま（E2）。
- **注意**：回り込めば避けられるようになるので、手触りを遊んで確かめる。

#### E2. 命中と攻撃の終了が、クリップと別の秒数で決まる

**今**
`StateAttack` は自前の経過秒で、`HitTiming`（64/60秒）に命中、`AttackDuration`（2.5秒）に終了しています。クリップは「クリップごとの速度 × 全体の速度」で進みます。
[StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45) · [StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61)

**困ること**
速度や緩急を変えるたびに、秒数も手で合わせ直す必要がある。

**直し方**
- 命中は E1 のとおり、クリップの攻撃判定の区間（E3）を通過した範囲で決める。
- 攻撃の終了は、攻撃の入口が頼んだ再生番号（C5）の再生が終わったときにする。
- 終わり方を2つに分ける（C5 の表）。
  - **完了（最後まで振り切った）**：クリップの終わりに着いた。そのステップの区間を処理し、最後の命中を済ませてから、追跡へ戻る（終了と命中が同じステップでも、命中が先）。
  - **中断**：別のクリップへの切り替え・停止・シーク・モデルの差し替え・入口の取り消しで、再生番号が無効になった。区間は返さない。
- クリップが見つからないときは、攻撃を始めずに追跡へ戻し、攻撃の状態に閉じ込められないようにする。
- **速度0**：攻撃の再生速度は Inspector で0にできる。速度0のまま再生の終わりで状態を終える作りにすると、攻撃の状態から出られなくなる。そこで、速度が0以下なら攻撃を始めない（警告を出す）。エディターの Pause とは別の扱い。
- **切り替える時期**：
  - 先行の段階から段階4まで：終わりは今の `AttackDuration`（2.5秒）のまま。新しい判定でも、区間の命中は再生番号で、終わりは今の秒数で決める。
  - 段階5：終わりを「再生の完了・中断」に切り替える。今の秒数と比べるテストを先に用意する。
  - 再生速度を上げると、今の `HitTiming`（64/60秒）より先にクリップが終わることがある。終わりの切り替えと、物を壊す攻撃の時期は、この組み合わせも含めて段階5で確かめる。
- **物を壊す攻撃**：先行の段階では、命中も終わりも今のまま（光線・`HitTiming`）。区間に移すのは段階5以降の別の変更で、そのときも光線で狙った1つだけをもう一度確かめる。同じ再生番号で、家具とプレイヤーの両方を攻撃しない。
- これらをテストで固定する。

#### E3. 攻撃判定が有効なフレームの範囲を、クリップの上で自由に決められない

**今**
- クリップのイベントは、すべて「ある1瞬」の印です（`AnimationEvent` は時刻を1つだけ持つ。[AnimationEvent.h:16](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h#L16)）。
- 攻撃のクリップ `Warden_Player_Overhead_v26` には、`.events.json` がまだ無い。
- 命中の瞬間は、`StateAttack` の `HitTiming`（64/60秒＝64フレーム目）として、コードに書いてある。

**困ること**
- 「40フレーム目から52フレーム目まで当たる」のような**範囲**を、クリップの上で決める方法が無い。
- 1瞬の印を「開始」と「終了」の2つ置く方法もあるが、片方を消し忘れる・順番が逆になる・終了の前に別のクリップへ切り替わると開始しっぱなしになる、といった間違いが起きやすい。

**直し方**
イベントに「**区間**」の種類を足します（Unreal Engine の Anim Notify State と同じ考え方）。
- **持つ値**：開始の時刻と長さ。長さが0なら今までどおりの1瞬の印。
- **範囲の決まり**：区間は「開始を含み、終了を含まない」（`[開始, 終了)`）。2つの区間をすき間なく並べたとき、境目のフレームが両方に入らないようにするため。
- **フレームの数え方**：タイムラインのフレームは、クリップの `ticksPerSecond` から求める。60 フレーム/秒と決め打ちしない（クリップごとに違うことがあるため）。
- **保存**：`.events.json` の各イベントに `Duration` のキーを足す。キーが無い古いデータは長さ0として読むので、今ある5本のファイルはそのまま使える。
- **区間の名前**：最初は `Hitbox` の1つだけ。D1 でイベント名を `enum class` にするときに、その値の1つにする。

**「開始」と「終了」を送る作りにしない理由**
v3 では「区間に入ったら開始、出たら終了を必ず届ける」としていましたが、次のような場面で扱いが難しくなります。

| 場面 | 起きること |
|---|---|
| 1回の更新で区間を丸ごと通り過ぎる（読み込み直後など） | 開始と終了が同じ更新で続けて届き、その間に判定をはさめない。受け取り側が「開始で有効にし、毎更新で調べ、終了で止める」作りだと、1度も調べずに終わる |
| 区間の途中でクロスフェード | 古いクリップの重みが下がる間も時刻は進むので、「終了」をどちらのトラックから送るか決まらない |
| 停止・シーク | シークはイベントを起こさない決まり（C3）なので、「終了」が来ない |
| GameObject の無効化・削除 | 受け取り側が先に消えていて、「終了」を受け取れない |

そこで、**区間は問い合わせる形**にします。
- 攻撃の入口は、更新のたびに「再生番号 #7 で、このステップに通過した区間の範囲は？」を再生元に聞く。
- 返すのは「有効だったか」の真偽ではなく、**区間と重なった秒の範囲**。

  例：区間が `[40, 52)` フレーム。このステップで39から53まで進んだ → 返すのは「40から52の手前まで」。判定は、この範囲の中の時刻だけで行う（52より後は調べない）。

  | このステップで進んだ範囲 | 返す範囲 |
  |---|---|
  | 30 → 35 | 空（区間より前） |
  | 39 → 45 | 40 → 45 |
  | 45 → 50 | 45 → 50 |
  | 39 → 53（丸ごと通過） | 40 → 52 の手前 |
  | 50 → 60（最後のステップで完了） | 50 → 52 の手前。返した後で「完了」 |

- 区間の始まりちょうど（39 → 40）で止まったときは、長さ0なので返さない。40の位置は、次のステップ（40 → 41）で最初に調べる。
- 前回と今回の時刻が同じ（速度0・Pause）、シーク、中断した番号、攻撃を始めたステップでは、空を返す。
- 問い合わせても「使い切る」ことはない。1つのステップの結果は、そのステップの中で攻撃の入口が1回だけ処理する。
- 時間の倍率で1フレームに数回の更新が走るときは、更新1回ごとに別の範囲を返す。

**最初の版は小さくします。**
- **時刻の単位**：`Time` と `Duration` はクリップの中の秒。タイムラインの数字の欄は整数の tick（`ticksPerSecond` から求める）で入れ、帯は秒から描く。攻撃のクリップは 150 tick・60 tick/秒なので、64/60秒は 64 tick。
- **読み込みの検証**：`Duration` が無い・0なら点のイベント。負の値・数でない値・クリップの長さからはみ出す区間・先行の段階で `Hitbox` が2つ以上、は警告して使わない。数字の欄から秒へ直すときの丸めで、クリップの長さを超えないようにする。
- **ループしないクリップだけ**：ループするかどうかはクリップではなく、再生する側が決めている（今の `EnemyAnimator` の設定）。そのため、編集画面ではなく、**再生を始めるときに**確かめる。ループする再生に区間があれば、警告して区間を使わない。編集画面では「この区間はループしない再生でだけ使える」と表示する。
- **フェード中のトラック**：攻撃に入るフェードの間に区間を置けないことは E1 で決めた。フェードで消えていく古いトラックの区間は返さない。今の点のイベントは「いちばん重みの大きいトラック」から出しているが、区間はこの条件を使わず、再生番号で選ぶ（フェードの初めで攻撃の重みがまだ小さいことを理由に、区間を落とさないため）。
- **今の点のイベントは変えない**：点のイベントは今の通知のまま。`alwaysFire` も点のイベントにだけ使う。
- **編集**：イベント編集の画面に「開始フレーム」「終了フレーム」の数字の欄と、タイムラインの上に区間を**横長の帯**で表示する。帯をドラッグして動かすのは後の版。
- **シークで見る**：帯の中をシークすると、その瞬間の鉈の位置に当たり判定のカプセルを描く。表示するだけで、シークで命中は起きない（シークした位置は区間の問い合わせで空になる）。

**ほかの使い道**
最初の版に残すのは、点のイベント、区間と重なった秒の範囲、表示用の「今、区間の中にいるか」、完了と中断の区別まで。
- 足音は点のイベントのままで足りる。
- プレイヤーの使う動きは、`HandMotion` の「使う」時刻（1点）で起こす（G3）。
- 区間の間だけ出し続けるエフェクトを作るときは、表示する側が「今、区間の中にいるか」を毎回読み、無効化や破棄のときに消す。続いている効果の寿命を別に管理する仕組みは、使う場面が増えてから考える。

- **使い方**：攻撃の入口が、区間と重なった範囲の鉈の位置を `WeaponHitbox` に渡す。緩急（C4）や速度を変えても、区間は動きと一緒に伸び縮みするので、見た目と判定がずれない。
- **振り始めの版を使う**：再生を始めたときのイベントと緩急カーブ（の版）を、その再生が終わるまで使う。振りの途中でイベント編集やプレビューから保存しても、今の振りの区間は変わらず、次の振りから新しい版になる。途中で区間が動くと、1回の振りで2回当たったり、1回も当たらなかったりするため。今の Inspector のイベント編集は共有のイベントの表を直接書き換えているので、先行④で、編集中のコピーを持ち、保存できたときだけ差し替える形に変える（H1）。
- **時期**：`WeaponHitbox` を先に作るとき（4章の「先行」）に、今の `AnimationBlender` に区間と再生番号を足す。`Animator` に分けるとき（段階4）は、そのまま移す。

### F. IK

#### F1. 腕の IK が、Warden の覗き込みのためだけの作りになっている

**腕の IK とは**
「手をこの位置に置きたい」と目標を渡すと、肩・肘・手首の角度を逆算して、手がそこに届くように腕を曲げる仕組みです（`SolveTwoBoneIK`）。今は Warden の覗き込み（D3）でだけ使っています。

**今の作りと、プレイヤーで必要なこと**

| | 今（覗き込み用） | プレイヤーが物を持つのに必要なこと |
|---|---|---|
| 腕の数 | 1本だけ。2回指定すると、後の指定で上書きされる | 左腕（ライター）と右腕（バールなど）を同時に |
| 目標の渡し方 | 「クリップの手の位置から、どれだけずらすか」 | 「持ち物の握る点そのもの」 |
| 手の向き | クリップの手の向きのまま変えない | 持ち物の向きに合わせて回す（持ち手を握る向き） |
| 指定の寿命 | 毎フレーム `EnemyAnimator` が指定し、1回描くと消える | 持っている間はずっと効いている |

[SkeletalMeshRenderer.h:162](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L162) · [SkeletalMeshRenderer.cpp:412](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L412)

**困ること**
- **設定を入れる場所が1つしか無い**：`SkeletalMeshRenderer` は腕の IK の設定を `mLimbIKSettings` などに1組だけ持ち、`SetLimbIK` はそこへ書き込む（[SkeletalMeshRenderer.cpp:373](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L373)）。左腕、右腕の順に呼ぶと、左腕の分は右腕の分で消え、右腕だけが曲がる。
- 今の作りのままでは、プレイヤーの両手で物を持たせられない。無理に広げると、覗き込み用の決まりとプレイヤー用の決まりが `SkeletalMeshRenderer` の中で混ざる（C1）。

**直し方**
腕の IK を、`SkeletalMeshRenderer` の中の機能から、**独立したコンポーネント `LimbIK`** に分けます。`CapsuleCollider` や `EnemyMover` と同じように、Inspector の「コンポーネントを追加」で GameObject に付けるものです。

**1つの `LimbIK` が受け持つのは、腕1本だけ**にします（ユーザーが決定）。両手を動かしたいキャラには2つ付けます。

他のエンジンも、腕1本につき1つ、または左右別々の枠を持っています。

| エンジン | 腕の IK の置き場所 | 左右の扱い |
|---|---|---|
| Unity（Animation Rigging） | Two Bone IK Constraint コンポーネント | 腕1本につき1つ |
| Unity（Humanoid の標準の IK） | スクリプトから `SetIKPosition(AvatarIKGoal.LeftHand, …)` | 左手・右手・左足・右足の枠が別々 |
| Unreal Engine | アニメーションブループリントの Two Bone IK ノード | 腕1本につきノード1つ |
| Godot 4 | Skeleton3D の子に置く IK のノード | 腕1本につき1つ |

このエンジンはアニメーションのグラフもノードも無く、GameObject にコンポーネントを付ける作りなので、Unity の Animation Rigging と同じ形にします。両腕を1つにまとめる形（Humanoid の IK 型）と比べて、片腕だけの Warden と両手のプレイヤーが同じ作りで済み、後で足に広げるときも同じコンポーネントを付けるだけで済みます。

```text
Player（GameObject）
├ SkeletalMeshRenderer   … 体を描く
├ Animator               … 歩き・しゃがみのクリップを再生する
├ LimbIK                 … 左腕：ライターの握る点へ手を伸ばす
│   腕          [左腕 ▼]
│   目標        [Lighter/Grip ▼]
│   手の向き    [目標に合わせる ▼]
│   強さ        1.0
└ LimbIK                 … 右腕：選んだアイテムの握る点へ手を伸ばす
    腕          [右腕 ▼]
    目標        [Crowbar/Grip ▼]
    手の向き    [目標に合わせる ▼]
    強さ        1.0

Warden（GameObject）
├ SkeletalMeshRenderer
├ Animator
└ LimbIK                 … 左腕：覗き込みで家具の縁に手をつく
    腕          [左腕 ▼]
    目標        [手の位置からずらす ▼]   （ずらす量は EnemyPeekPlanner が毎フレーム渡す）
    手の向き    [クリップのまま ▼]
    強さ        0〜1（EnemyPeekPlanner が手の時刻に合わせて変える）
```

こうすると、次のようになります。
- **両手を同時に動かせる**：左右で別々のコンポーネントなので、互いに上書きしない。
- **使い方の違いを設定で選べる**：プレイヤーの「物を握る」も Warden の「家具に手をつく」も、同じコンポーネントで設定を変えるだけ。
- **骨の名前を打たない**：「左腕」を選べば、骨は役割の対応表（B3）から引く。Warden でも Player でも同じ。
- **Inspector で見て試せる**：強さを 0 にすれば IK を切ってクリップの腕に戻せる。右手が空のときは、`PlayerInventory` が強さを 0 にする。
- **`SkeletalMeshRenderer` が軽くなる**：IK の設定と計算がそこから出ていく（C1）。

設定の一覧：

| 設定 | 選べる値 | 使う場面 |
|---|---|---|
| 腕 | 左腕・右腕（脚は後から） | 1つのコンポーネントで1本 |
| 目標 | 物（シーンの GameObject）／ コードから渡す位置 ／ クリップの手の位置からずらす | 持ち物は「物」、覗き込みは「ずらす」 |
| 手の向き | クリップのまま ／ 目標に合わせる | 家具に手をつくときはクリップのまま、物を持つときは目標に合わせる |
| 強さ | 0〜1 | 0 でクリップのまま、1 で最大（腕が届く範囲で目標へ寄せる） |
| 届く割合 | 0〜1 | 腕を伸ばし切って肘が裏返らないよう、腕の長さの何割まで伸ばすか（今の `maxReachRatio`） |

- 「強さ 1」は「目標にぴったり」ではなく、「腕が届く範囲（届く割合まで）で目標にできるだけ近づける」という意味。目標が遠すぎるときは、腕を伸ばした所で止まる。
- 計算は今の `SolveTwoBoneIK` をそのまま使う。
- まず Warden の今の挙動（ずれの指定、ねじれの骨、手の向き、1回だけの指定）をそのまま移し、その後でプレイヤー用の指定を足す。

**同じ GameObject に `LimbIK` を2つ付けるための決まり**
`GameObject` は同じ型のコンポーネントを複数持て、保存も1つずつ書きます。ただし `GetComponent<LimbIK>()` は最初の1つしか返しません。そこで次のようにします。
- **左右の見分け**：各 `LimbIK` に「腕」（`enum class LimbRole` の左腕・右腕）を保存し、使う側は「左腕の `LimbIK`」のように腕の種類で探す。Inspector の見出しにも「LimbIK（左腕）」と出す。`LimbRole` は JSON に固定の番号で保存し、Inspector には `RegisterEnumProperty` で選択肢を出す（AGENTS.md の命名規約）。
- **同じ腕が2つあるとき**：コンポーネントの並び順で最初の1つだけを使い、2つ目以降は掛けずに Inspector に警告を出す。両方掛けると、後の方が前の結果を上書きし、どちらが効いているか分からなくなるため。
- **Prefab を更新したとき**：インスタンスは作り直されるので、左右の `LimbIK` を探し直す。
- **目標の渡し方を2種類に分ける**：
  - Warden の覗き込み：毎フレーム `EnemyPeekPlanner` が渡し、姿勢を作ると消える（今と同じ1回だけの指定）。
  - プレイヤーの持ち物：一度渡すと、変えるか切るまで効き続ける。
  - どちらの場合も、`LimbIK` が無効・削除された・目標の物が消えたときは、クリップの腕に戻る。
- **掛ける順番**：`Animator` が、完成した姿勢を作るときに「腕の `LimbIK` → `LookAtIK`（顔向け）」の順で掛ける。同じ順位のもの（左腕と右腕）は、コンポーネントの並び順で掛ける。
  - 腕を先にするのは、**今の `SkeletalMeshRenderer` がこの順で掛けていて、それを変えないため**。Warden では、顔向けが動かすのは首と頭だけで、腕は胸から出る別の枝なので、順番を入れ替えても今は結果が変わらない。
  - 将来、同じ骨を動かす IK（たとえば上半身をひねる IK と腕の IK）を足すときは、その組み合わせごとに順番と理由を決める。
- **今の指示元**：Warden の腕の IK は、今は `EnemyAnimator` が `EnemyPeekPlanner` の求めたずれを使って指定している。移した後も、目標を渡すのは `EnemyAnimator` のままにする。
- **IK に渡すもの**（`PoseModifierContext`）：書き換えてよい骨の姿勢、骨格（`Skeleton`）、役割の対応表から引いた骨の番号、モデルの向きの補正とワールド行列。`LimbIK` は `Animator` や `SkeletalMeshRenderer` を直接見ない。
- **確かめること**：左右の目標が Prefab の中で復元されること、Prefab を更新したときに参照が戻ること、影と本体で IK が2回掛からないこと、読み込み順を変えても同じ結果になること。

#### F2. 顔向けが描画のコンポーネントの中にある

**今**
`SetLookAt`・`ApplyLookAt` が `SkeletalMeshRenderer` の中にあり、首と頭の骨の名前は `EnemyAnimator` が持っています。
[SkeletalMeshRenderer.cpp:461](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L461)

**困ること**
C1 と B3 と同じ（役割の偏り、骨の名前の手入力）。

**直し方**
`LookAtIK` コンポーネントにし、首と頭は `HumanoidRig` の役割で指定します。プレイヤーの方を見る動きは、これで行います。
- `LookAtIK` は設定（回せる範囲・首と頭の配分）と目標を持つ。回す計算は `System` の処理に、姿勢と変換を渡して行う。
- `EnemyAnimator` は目標を渡すだけにする。
- **見える範囲への影響**：`EnemyVision` は頭の骨の向きで見える範囲を決めている（[EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100)）。描画の見た目だけ比べても、見つかりやすさが変わったかは分からない。`EnemyVision` は「前のフレームの完成した姿勢」を読む側として明示し、頭の骨が無いときは今と同じく体の向きを使うことを、テスト（`EnemyHeadVisionTests`）で確かめる。

#### F3. 肘の向きが、アニメーションの上腕しだいで決まる

**今**
`SolveTwoBoneIK` は、肩から目標への線に対して、アニメーションの上腕が出ている側へ肘を曲げます（[TwoBoneIK.cpp:130](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp#L130)）。待機や歩きでは上腕が下を向いているので、物を体の前に構えると肘は下へ曲がり、一人称では自然な形になります。

**困ること**
歩きで腕を振ると上腕の向きが変わり、肘も少し揺れる。

**直し方**
`LimbIK` に、任意の「肘の向きの目安」（ポールベクトル）を足します。
- 指定したときは、その向きへ肘を出す。
- 指定しないときは、今と同じくアニメーションの上腕に従う。
- **向きの書き方**：キャラから見た向き（例：「下・少し外」）で書き、IK を解く空間へ変換して使う。左腕と右腕で「外」が逆になるので、左右で反転させる。
- **使えないときの代わり**：肘の向きは、肩から目標への線に直交する成分だけを使う。指定した向きがその線とほぼ平行（直交する成分がほとんど無い）だと、肘をどちらへ出すか決まらないので、今と同じアニメーションの上腕の向きに戻す。
- **確かめること**：腕を伸ばし切ったとき、向きや強さを変えたとき、モデルの向きの補正がある左右の腕で、肘が裏返らないか。どの形が自然かは画面で見て決める。

#### F4. 姿勢を作り直す時期があいまい

**今**
- `SetModel` は、スキンの作り直しの印を立てない。そのため Edit・Pause 中にモデルを変えると、新しいモデルの姿勢が作られないことがある（[SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148)）。
- 頭の向きや刃の位置は、描画のときに作った姿勢から取っている。返すのは「最後に作ったモデル空間の姿勢 × 今の描画の変換」。最初の描画までは取得できず、描かれていないフレームが続けばさらに古くなり、モデルを差し替えた直後も取得できない（[SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565)）。

**困ること**
IK をコンポーネントにすると、「いつの姿勢を誰が読むか」が増え、ずれの原因が分かりにくくなる。

**直し方**
- `SetModel` の印の問題は、最初の段階で直す。モデルを変えたら、骨の番号の取り置き（B4）と姿勢を一緒に無効にする。
- モデルを差し替えたら「モデルの世代」を進め、その時点で流れている攻撃の再生番号を中断にする（C5）。これは鉈の位置を求める入口（先行②）が完成したと言える条件に入れる。古いモデルの骨の番号で新しいモデルの鉈の位置を求めないようにするため。
- 姿勢には3つの使い方があり、それぞれ取り方を分ける。

| 使い方 | 例 | 取り方 |
|---|---|---|
| ゲームの判定に使う | 攻撃の鉈の位置（E1） | 同じシミュレーションのステップの中で、その時刻の要る骨だけを求める（描画を待たない） |
| 前のフレームの姿勢で足りる | 頭の向きで見える範囲（F2） | 前に完成させたモデル空間の姿勢 × 今の描画の変換を読む。読む側に「前のフレーム」と明示する |
| 描く | 本体・影・複数のビュー | シーンの全 GameObject の更新が終わった後（C1）に1回だけ完成した姿勢を作り、影・本体・各ビューで同じものを使う |

- 最初の描画の前・非表示の間・影だけ描くとき・モデルを差し替えた直後に、それぞれどの値が読めるかを、テストで決めておく。

- `GameObject::UpdateRuntime` は、時間の倍率によって1フレームの更新を数回に分けて呼ぶことがある。ゲームの判定は描画の回数ではなく、この1回1回の更新の時刻で行う。
- テストでは、「時刻から骨を求める」ことと「描画用の頂点を作る」ことを別々に確かめる。

### G. プレイヤーの手

#### G1. 持ち物が宙に浮いている

**今**
1.4 のとおり、持ち物は「手に持つ基準」（`PlayerInventory` の `HoldAnchorUUID`、AlphaScene ではカメラ）の子で、縮めて表示しています（縮め方はアイテムごとに違う）。体の腕とは関係していません。

**困ること**
手で持っているように見えない。

**直し方**
- 持ち物は実寸にし、手に持つ基準（カメラ）の子に置いたまま、各アイテムに「握る点」（子オブジェクト）を置く。
- 左右の `LimbIK` の目標を、それぞれの持ち物の握る点にする。手の向きは「目標の向きに合わせる」。
- **決める順番は一方向だけ**：カメラ → 手に持つ基準 → 持ち物の位置と握る点 → 腕の IK。手の姿勢から持ち物を置き直すことはしない。逆向きの矢印があると、「手が持ち物を動かし、持ち物が手を動かす」の循環になり、1フレームごとに少しずつずれていくため。
- 持つ位置は、下の測り方で握る点まで測ってから決める。
- アイテム側に、実寸と、落としたときの大きさの戻し方を持たせる。古い保存データ（縮めた大きさが保存されている物）を読んでも、落としたときに正しい大きさに戻ることをテストで確かめる。

**ゲームの単位とメートルの関係**
`PlayerAnimator` は、立ったときの目の高さがモデルの目の高さ（1.635 m）と合うように、体を拡大して置いています（[PlayerAnimator.cpp:79](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp#L79)）。AlphaScene の値（立ったときのカメラの高さ 12、カプセルの中心 2.5・高さ 29.3）から計算すると、**1 m ≒ 14.77 ゲーム単位、1 ゲーム単位 ≒ 6.8 cm** です。

**測った値**（2026-12-03 に Codex が CPU で計算し直した値。待機 `Idle_v01` の先頭・体はひねらない・水平を見る）

| 項目 | 値 |
|---|---|
| 右肩の位置（モデル） | 床から 1.389 m、体の中心から右へ 0.191 m |
| 目の高さ（モデル） | 床から 1.635 m |
| 腕の長さ（上腕 0.258 m ＋ 前腕 0.266 m） | 0.524 m。届く割合 0.97 で 約 0.508 m |
| 今の持ち物の位置（カメラから見た `HeldPosition`、ゲーム単位） | ライター (0.60, −0.45, 2)、バール (0.95, −0.65, 2)、瓶 (1.15, −0.45, 2)。前へ2は約 13.5 cm |
| 右肩からアイテムの**原点**まで | ライター 約 0.395 m、バール 約 0.379 m、瓶 約 0.382 m |

- どれも腕の届く距離（約 0.508 m）の内側。ただし測ったのはアイテムの原点までで、握る点はまだ置いていない。
- 第4版までの「約 33 cm 先」「右肩から約 0.53 m」「置き場所は全アイテム共通」は、単位の換算を誤っていたので取り消す。

**持つ位置を決めるときの測り方**
次を記録して、握る点まで測り直す。
- クリップと時刻（例：`Idle_v01` の先頭）、肩・肘・手首の骨
- AlphaScene の体の縮尺（上の 14.77）と、モデルの向きの補正・体の配置の補正
- 見る向き（水平・見上げ・見下ろし）と、体のひねり
- アイテムの `HeldPosition` と握る点の位置
- 左手（ライター）、しゃがみ、見上げ、G6 の近接面まで、同じ方法で確かめる。表の寸法はモデルの単位（m）で書き、ゲーム単位から直すときは換算を書き添える。

**見込み**
クリップに「物を持つ」形が無くても、F3 のとおり IK だけで肘が下に曲がり、前腕と手が画面の下に映る形になります。体は視点の少し後ろにあるので、肩と上腕はほぼ画面の外です。

#### G2. ライターがスロットの選択に入っている

**今**
ライターも、ほかのアイテムと同じくスロットで選び、選んでいる間だけ表示されます。

**困ること**
左手で常に持つことができない。

**直し方**
拾ったら左手専用にし、スロットの選択から外します。
- 点火・消火は、**ゲームパッドの十字キーの上**と**キーボードの L キー**で行う。新しいアクション `ToggleLighter` を `Player` の操作の組に登録する。
- 十字キーの上は今、UI の上下選択にだけ使われていて（[InputAction.cpp:282](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L282)）、`Player` の組では空いている。L キーは、ゲームの操作にもデバッグ用のキーにも使われていない。
- 画面の操作説明（`ControlGuide`）のキーボードとゲームパッドの両方の列に、この操作を足す。
- 点火・消火の中身（光・音・モデルの差し替え）は、今の `LighterItem::Use` をそのまま使う。

**入力より大事なのは「持っている」状態の持ち方**
今の所持品は、スロットとアイテムの UUID で覚えて保存・復元しています（[PlayerInventory.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp)）。ライターをスロットから外すと、次のことを決める必要があります。
- 左手のライターの UUID を、スロットとは別に持って保存する。
- **2個目のライターは拾えない**（0章で決定）。左手にライターがあるとき、別のライターは床に置いたままにする。左手のライターを落としたら、拾える。今の作りは「選んだ物をそのまま右手に出して使う」ので、スロットに予備として入れると左手専用とぶつかるため。
- スロットが満杯でも、左手が空ならライターは拾える（スロットの空きと左手の空きは別に数える）。
- **古い保存データ**：スロットにライターが入っているデータは、シーンの参照が解決できるようになってから、最初の有効なライター1つを左手へ移し、スロットからは外す（2重に持たない）。左手の UUID が既にあるときは左手を優先し、スロットに同じ UUID があれば外す。スロットに2個目のライターがあるときは、そのままスロットに残す（右手に出さない予備として扱う）。
- ライターが消えた・無効になったときは、左手を空にして IK を切る。
- UI を開いている間と Pause 中は、点火・消火しない。
- 同じフレームで「右手で使う」と「左手で点ける」の両方の入力が来ても、両方とも1回ずつ処理されることをテストで確かめる。

#### G3. アイテムを使う動きが無い

**今**
アイテムを使うと、瓶は手を離れて飛び、ライターはモデルが替わって火が点きます。ただし、その前後で腕は動かず、持ち物も「振りかぶる」「構える」といった動きをしません。

**困ること**
振る・投げる・飲むなどの手応えが無い。今後はドアを開ける動きも入れたい。

**直し方**
「手の動き」を、**基準付きのキーと緩急**で作ります（ユーザーが採用を決定）。
- 時刻ごとの位置と向き（キー）を、緩急カーブ（C4 と同じ仕組み）でつないで動かす。
- 腕は `LimbIK` で、その位置へ勝手についてくる。
- 「当たり」「投げる」「ドアを回す」などは、途中のイベントで起こす。
- 位置を**何から見て書くか（基準）**を、動きごとに選ぶ。
  - バールを振る・瓶を投げる：**カメラから見た位置**で書く。どこを向いていても、画面の中では同じように振って見える。
  - ドアを開ける：**ドアのノブから見た位置**で書く。ドアのプレハブに「手を置く点」を置けば、シーンのどこにあるドアでも、手がそのノブへ伸びる。
- Blender でクリップを作る必要はなく、エディターで調整できる。
- 手首の返しや指の細かい動きなど、これで足りない動きが出たときだけ、上半身のクリップ（下半身の歩きに重ねる仕組みが要る）を考える。

**手の目標を渡すのは `PlayerInventory` だけ**
`PlayerInventory`（持っている物の位置）と `HandMotion`（使う動き）の両方が `LimbIK` へ目標を書くと、後に書いた方が勝ち、どちらが効いているか分からなくなります。そこで役割を分けます。
- `PlayerInventory` が持つもの：「持っているだけ」か「使う動きの最中」か、左右どちらの手か、相手のアイテムの UUID、使ってよいか、ゲームの処理（投げる）を1回だけ起こす権利。手の目標を `LimbIK` に渡すのはここ1か所だけ。
- アイテム（とのちのドア）は、参照と結果を渡すだけで、`LimbIK` に書かない。

**`HandMotion` の「定義」と「実行中の状態」を分ける**
第4版では「計算するだけの値」と「今どこまで進んだかを Prefab に置く」の両方を書いていて、食い違っていました。次のように分けます。

| | 中身 | 置き場所 |
|---|---|---|
| 定義（保存する） | 基準（`enum class`、固定の番号で保存）、キーの列（時刻・基準から見た位置・回転）、任意の緩急カーブ、「使う」瞬間の時刻1つ | 使うアイテムの Prefab |
| 実行中の状態（保存しない） | 経過した時間、「使う」をもう起こしたか、始めたときの定義の写し | `PlayerInventory` の中の小さな値。動きが増えて複雑になったら、ゲーム側の別の型に出す（`LimbIK` に書く所は増やさない） |

- `System` 側の `HandMotion` は、「定義と経過時間から、基準から見た手の位置と向きを求める」計算だけ。基準の UUID やアイテム、ゲームの処理は `Component` 側に置く。
- 別のファイルにする・専用の編集画面を作るのは、2つ目のアイテムで同じ動きを使い回すと決まってから。
- 動きを始めたときの定義の写しを使い、途中で編集しても今の動きは変わらない。

**手の目標は相対で渡し、ワールド座標に直すのは最後**
更新の順番は、1つの GameObject の**中**だけの決まりです。AlphaScene ではカメラはプレイヤーとは別の GameObject で、見る向き（上下左右）はカメラの更新で変わります（[FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100)）。`PlayerInventory`（プレイヤーの中で更新順15）がその時点のワールド座標で目標を渡すと、後からカメラが向きを変えたときに、カメラについて行く持ち物と手がずれます。
- そこで `PlayerInventory` は「どちらの手が・どの基準（カメラなど）から見て・どの位置と向きへ」を渡す。
- ワールド座標に直すのは、シーンの全 GameObject の更新が終わった後、`Animator` が姿勢を完成させる直前（C1）。そのときの基準の位置と、同じ時点の握る点を読んで IK を掛ける。

**基準ごとの順番**（矢印は「この値から次を決める」）

```text
カメラ基準（瓶を投げる・バールを振る）
  カメラ → 動きのキー → 持ち物の位置と握る点 → 手の目標 → LimbIK

ドアのノブ基準（ドアを開ける。後回し）
  ドアが操作を受け付ける → ドアの角度 → ノブの位置 → 手の目標 → LimbIK
```

**最初に作るのは瓶を投げる動き**（0章で決定）
- 投げる瞬間（「使う」時刻）の持ち物の位置と向きを、そのときのキーから先に求め、それを使って今の投げる処理（`BottleItem::Use`）を呼ぶ。今の `UseSelectedItem` は、呼んだ時点のアイテムの位置と基準の前方向を使っている（[PlayerInventory.cpp:135](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L135)）。表示だけ後から合わせても、投げる位置と見た目の時刻差は直らないため。
- 投げたら瓶は手を離れ、後は今の飛ぶ処理に任せる。同じ動きで2回投げない。
- 「使う」瞬間の前に、持ち替えた・瓶が消えた、のどちらかが起きたら、動きを取り消す。瓶は狙う相手がいなくても投げられるので、「視線が外れた」は取り消しの条件にしない。
- 確かめること：持ち替え、同時に左手で点火、ボタンの長押し、Pause から戻った直後に2回投げないこと。

**ドアを開ける動きは後回し**（0章で決定）
- 作るときは、ドアの角度を決めるのはドアの側（`DoorBehaviour`）とし、手が着いたかどうかでドアの角度を決めない。「手がノブを動かし、ノブが手を動かす」の循環になるため。
- ドアの操作の受け付け・取り消し（視線が外れた・手を離した・ドアが消えた）は、今の `PlayerDetector` の通知だけでは足りない（その瞬間に見ている物にしか終わりを知らせない）。作るときに、操作ごとの番号を持たせて取り消す仕組みを足す。
- 右手の持ち物をどうするかも、そのときに決める。板が打ち付けられたドアは、今と同じく「バールを手に持ったまま板を外す」操作を先に行う（今の `DoorBarricade` は、選択中で手に持っているバールを条件にしている。[DoorBarricade.cpp:302](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp#L302)）。板を外す操作とノブを回す操作は、別の操作として始める。

#### G4. 手首がねじれて見えるおそれ

**今**
Captive には前腕のねじれの骨が無く、手首から先の回転はすべて手の骨で受けます。

**困ること**
手の向きを持ち物に合わせると、手首の皮が細く絞られて見えることがある。

**直し方**
- まず、持ち物の握る向きを手の自然な向きに近く決める。
- それでも目立つなら、手首のねじれの一部を前腕に分けて掛ける。分けるのは前腕の長さの向きを軸にしたねじれだけにし、手首の位置や、前腕についている骨に余計な回転が入らないことを比べて確かめる。

#### G5. 指が開いたまま

**今**
指は骨1本ずつで関節がなく、IK では動きません。

**直し方**
後回しにします。腕の形を見てから、次のどれかを決めます。
- コードで指の付け根を曲げる
- Blender で握りのクリップを作る
- モデルの指に関節を足す

#### G6. 腕の一部が欠けるおそれ

**今**
カメラの近接面は 1.0 ゲーム単位です（[CameraComponent.h:32](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h#L32)）。G1 の縮尺（1 ゲーム単位 ≒ 6.8 cm）で、目から約 6.8 cm。第4版の「約16 cm」は換算の誤り。

**困ること**
前腕が顔に近すぎると、そこだけ欠けて見える。

**直し方**
持つ位置と使う動きのキーを決めるときに、見た目で確かめます。実装の前に、Captive の待機姿勢に今の `SolveTwoBoneIK` を掛けた一人称の絵を、ゲームを起動せずに描いて PNG に書き出し、肘の曲がり方・映り方・手首のねじれを確かめます。
- 絵は、ゲームと同じ視野角・画面の縦横比・体の縮尺と配置の補正で描く。違うと、画面の端で欠ける・欠けないが変わるため。
- 絵で大まかに決めた後、ゲームの中（一人称）でも同じ場面を見て確かめる。

#### G7. ライターを点けると、モデルが差し替わって握る点がずれるおそれ

**今**
`LighterItem::Use` は、点火・消火のたびに MeshRenderer のモデルを「閉じたライター」と「開いたライター」で差し替え、子のライトも切り替えます（[LighterItem.cpp:38](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp#L38)）。

**困ること**
2つのモデルで原点（柄の位置）が違うと、握る点を共通の子オブジェクトに置いただけでは、点けた瞬間に手とライターがずれる。

**直し方**
- まず2つのモデルの原点と握る位置をそろえる（Blender で書き出し直す）。
- そろえられないときは、モデルごとの握る点のずれをアイテム側に持たせる。
- 点けたままの影・光・読み込み直し・手から離したときを、今のライターのテスト（`LighterFlameTests`）に足す。

### H. 動きを確かめる場所

#### H1. シーンビューでしか動きを見られない

**今**
クリップの切り替え・シーク・イベント編集・IK の確認は、シーンにいるキャラの Inspector で行います。イベント編集は、共有のテーブルを直接書き換えます。
[SkeletalMeshRenderer.cpp:728](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L728) · [AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94)

**困ること**
- UI が重なって見にくい。暗いシーンでは形も分かりにくい。
- 編集が、実行中のすべてのキャラにすぐ反映される。

**直し方**
エディターに「アニメーションプレビュー」パネルを作ります。
- シーンとは別に、モデル・床のグリッド・ライトだけの小さな世界を描く。パネル専用の再生状態・姿勢・カメラを持つ。
- **パネルはコンポーネントを使わない**：再生と姿勢は `System` の処理（`AnimationBlender` と姿勢の計算）を直接使う。`Animator` や `SkeletalMeshRenderer` のコンポーネントを置くと、GameObject とシーンが要り、ゲーム側へイベントが届いたり AI が動いたりするため。依存の向きは「プレビュー → `System`」だけにする。
- 描画先は、パネル専用の RTV・DSV と表示用の SRV。メインスレッドで ImGui を描く前に描く。
  - 同じテクスチャを描画先（RTV）と読み込み（SRV）に同時に付けない。
  - 変えたビューポート・定数バッファなどの描画の状態は元へ戻す。今の画面外テクスチャを使い回すと、シーンの画面に干渉するため。
  - パネルの大きさを変えたとき・閉じたときに、描画先を作り直す・解放する。
- イベントと Rig は編集中のコピーを持ち、保存するときに確かめてから共有データを差し替える。Play 中に保存しても、今流れている再生は変えず、次の再生から新しい版を使う（E3 の「振り始めの版を使う」と同じ）。
  - 今の Inspector のイベント編集も、先行④で同じ形（編集中のコピー → 確かめて保存 → 差し替え）に変える。8b まで共有の表を直接書き換えたままだと、「始めたときの版を使う」約束が破れるため。
  - 歩きのように止まらずループしている再生は、「次の再生」がなかなか来ない。そこで、ループ中の再生に新しい版を使い始めるのは、クリップが切り替わったとき・明示的に読み込み直したとき、と決める。
  - Rig はモデルの世代と結び付け、モデルを読み込み直したときに新しい Rig を使う。
- イベントの試聴（`PlaySE`）は、パネルの中だけで鳴らす。
- **2回に分けて作ります。**
  - **8a（最初の版）**：モデル1体・ライト1つ。表示・再生・シーク・今の時刻の数字。点と区間のイベントを表示するだけ（編集はまだ）。
  - **8b**：今の Inspector の編集を移す（イベント → 役割 → IK の試し → 緩急カーブ）。
  - プレイヤーの手の動き（`HandMotion`）の編集は、段階10で1つの動きを作った後に足す。
  - 今のシーンの Inspector での編集は、パネルで同じことができるようになるまで残す。
- Edit・Pause・Play のそれぞれで、ゲームのイベントや AI に影響しないことを確かめる。

### I. 移行で壊さないために

#### I1. 保存データ

**今**
`SkeletalMeshRenderer` は、`ModelPass`・`AnimationPass` を自分で書き、`Playing`・`Loop`・`PlaybackSpeed` などは登録したプロパティとして保存されます。`Enable` は `GameObject` の側が書きます。`GameObject` は、配列の要素を型名から作ってすぐ読み込みます。
[GameObject.cpp:613](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L613) · [AlphaScene.json:654](../DirectXFrameworkVer2/Json/AlphaScene.json#L654) · [ParticleScene.json:192](../DirectXFrameworkVer2/Json/ParticleScene.json#L192)

**困ること**
コンポーネントを分けると、「古いデータのどの値を、どのコンポーネントが引き継ぐか」が、読み込みの順番で変わってしまう。

**直し方**
- 旧 Renderer だけのデータでも再生できるようにし、新しい形式で `Animator` が明示されていれば、そちらを優先する。
- 引き継ぎは、**GameObject の全コンポーネントを読み終えた後の1か所**で決める。`LoadComponent` の中で決めると、コンポーネントの並び順で結果が変わるため。そこで次の場合をそれぞれ決める。


| 保存データ | 描く | 動かす（再生） | 保存し直したとき |
|---|---|---|---|
| 旧 Renderer だけ・有効 | する | 今と同じく Renderer の値で再生（中で `Animator` 相当を作る） | 新しい形式で `Animator` を書き出す。古い再生の値は書かない |
| 旧 Renderer だけ・無効 | しない | しない（今と同じ） | 同上。作った `Animator` も無効で書き出す |
| Renderer ＋ `Animator`、どちらも有効 | する | `Animator` の値で再生。Renderer に古い再生の値が残っていても読まない | そのまま |
| Renderer 有効・`Animator` 無効 | する（止まった姿勢） | しない。古い値で動かし直さない | そのまま |
| Renderer 無効・`Animator` 有効 | しない | する（イベント・攻撃の判定は動く） | そのまま |

- 古いデータから作った `Animator` は、同じ JSON を何度読んでも1つだけ（増えない）。
- 二重に作ったり、二重に更新したりしない。
- シーンの中の UUID の解決と GPU に触る処理は、メインスレッドで行う（I2）。
- **往復のテスト**：今の `ComponentSerializationTests` は既定値の型・数・`Enable` を主に見ている。古い `AnimationPass`・`Playing`・`Loop`・`PlaybackSpeed`、既定でないクリップ名と速度、影の設定、`Enable` を実際のデータで「読む → 保存 → 読む」し、コンポーネントの並び順を変えた古い／新しい JSON、Prefab の左右の参照、Play → Stop での復元も確かめる。
- 保存済みの JSON キーは変えない。enum は固定の番号で保存し、`SELabel` のように名前を保存に使う enum はリネームしない。
- Prefab を更新すると、インスタンスは作り直され、コンポーネントから引き継がれるのは Transform の値だけになる（ほかに、ルートの名前と Active も残る）。コンポーネントの参照が戻ることを確かめる（[PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230)）。

#### I2. シーンの読み込みスレッド

**今**
`SceneBuilder` は、別スレッド（`std::jthread`）でシーンを読み込み、各コンポーネントの `LoadComponent` もそこで動きます（[SceneBuilder.cpp:40](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L40)）。`ResourceManager` のミューテックスが守っているのは、キャッシュの検索・登録・消去だけで、公開した後のイベントの配列までは守りません。共有のイベントの表は、`const` のクリップからでも書き換えられます。今の Renderer は読み込みのスレッドで GPU の資源（デバイス）を作りますが、即時コンテキストはメインスレッド専用です。

**直し方**
- `Skeleton`・`ClipBinding`・クリップのキー・`.rig.json`・緩急カーブは、作り終えてから変更しない共有データとして公開する。
- 編集した物は、保存するときに確かめた写しへ差し替える。新しい版を最後まで作ってから一度に公開し、読む側は参照を写して持つ（古い版は、持っている物が手放すまで残る）。保存に失敗したときは、今の版のまま。
- イベントやカーブだけを差し替えるときは、クリップと骨の対応（`ClipBinding`）は作り直さない。作り直すのは、骨格やクリップのキーの並びが変わったときだけ。
- 読み込みのスレッドでは、シーンの参照は UUID のまま持ち、相手の GameObject に結び付けるのは公開・開始の後（メインスレッド）。
- 同じ名前のモデル・クリップを読み込み直したときは、「世代」の番号を進めた新しいデータを作り、古いデータは使っている物が手放すまで残す。再生中のキャラが、途中で別のデータに入れ替わらないようにするため。
- エディターの処理と D3D11 の即時コンテキストを使う処理は、メインスレッドに置く。シーンの参照の解決と UI もメインスレッド。
- 確かめること：同じパスを2つのスレッドから同時に読む、編集中に再生する、読み込みを途中でやめる、終了の順番。

#### I3. Release の経路

**今**
Release は GameView だけでタイトルから始まり、ロード画面を通って AlphaScene に入ります。Debugger のコードは Release でもコンパイルされますが、ImGui の準備をしないので動きません。Assimp のリンクも、Debug は DLL、Release は静的ライブラリです。
[Game.cpp:22](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp#L22) · [AssimpParse.cpp:7](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp#L7)

**直し方**
- コンポーネントの登録、Rig・イベント・緩急の読み込みは、ゲーム側の通常の入口（アプリの初期化やシーンの読み込み）に置く。Debugger の初期化に置くと、Release で動かないため。
- プレビューのパネルは、エディターの初期化の中で作る。
- 読み込みの処理を移すたびに、Debug（Assimp は DLL）と Release（静的リンク）の両方でビルドする。
- Release x64 で、起動 → タイトル → ロード → AlphaScene の最初の描画・再生・Warden の最初の攻撃まで通す。

## 3. 直した後の構造

### 3.1 クラスの関係

矢印は「呼ぶ側・使う側 → 呼ばれる側・使われる側」です。点線はインターフェースを通した呼び出しです。図は段階4（`Animator` を分けた後）の形です。先行の段階では、`Animator` の場所に `SkeletalMeshRenderer` の中の `AnimationBlender` が入ります。

```mermaid
classDiagram
    direction LR

    class Skeleton {
        親子の順・名前の索引
        バインド姿勢・ルートの補正
    }
    class SkeletalMesh {
        形・材質・ウェイトの対応
    }
    class AnimationClip {
        骨の名前 → キー
        +events（.events.json）
        +timeCurve（緩急、同じファイル）
    }
    class ClipBinding {
        ノード番号 → チャンネル
        一致数の診断
    }
    class PoseEvaluator {
        クリップ＋時刻 → 骨の姿勢
        出力先を引数で受け取る
    }
    class AnimationBlender {
        トラック・フェード・速度
        再生番号・通過した区間の秒
    }
    class HumanoidRig {
        役割 → 骨（.rig.json）
    }
    class BoneReference {
        骨の名前 → 実行時の番号
        モデルの世代
    }
    class HandMotion {
        <<値の型>>
        相対のキー・緩急・使う時刻
        時刻 → 基準から見た手の位置と向き
    }
    SkeletalMesh --> Skeleton
    ClipBinding --> Skeleton
    ClipBinding --> AnimationClip
    PoseEvaluator --> ClipBinding
    AnimationBlender --> PoseEvaluator
    HumanoidRig --> Skeleton
    BoneReference --> Skeleton

    class Animator {
        続けて流す：SetAnimation
        1回だけ：PlayOneShot → 再生番号
        区間の問い合わせ・◯秒目の骨
        完成した姿勢を作って持つ
    }
    class IPoseModifier {
        <<interface>>
        +ModifyPose(PoseModifierContext)
        +GetOrder() int
    }
    class IAnimationEventReceiver {
        <<interface>>
        +OnAnimationEvent()（点のイベントだけ）
    }
    class LimbIK {
        腕：左腕 ／ 右腕
        相対の目標：基準・ずれ・向き
        肘の目安
    }
    class LookAtIK {
        首と頭
    }
    class SkeletalMeshRenderer {
        完成した姿勢を読んで
        スキニングと描画
    }
    class AnimationEventSound
    Animator --> AnimationBlender
    Animator ..> IPoseModifier : 腕 → 顔の順に掛ける
    Animator ..> IAnimationEventReceiver : 点のイベント
    IPoseModifier <|.. LimbIK
    IPoseModifier <|.. LookAtIK
    IAnimationEventReceiver <|.. AnimationEventSound
    LimbIK --> HumanoidRig
    LookAtIK --> HumanoidRig
    SkeletalMeshRenderer --> Animator : 完成した姿勢を読む
    SkeletalMeshRenderer --> SkeletalMesh

    class StateAttack {
        攻撃を始める・終わったら追跡へ
    }
    class EnemyAttackPlayback {
        <<ゲーム側・仮称>>
        攻撃の再生を頼み、再生番号を持つ
        区間の秒と鉈の位置を受け取って渡す
        今の判定 ／ 新しい判定の切り替え
    }
    class WeaponHitbox {
        渡された鉈のカプセルが
        相手と重なったかだけ
    }
    class EnemyAttack {
        1回の振りに1回だけダメージ
        物を壊す（今の光線）
    }
    class PlayerAnimator
    class EnemyAnimator {
        攻撃の設定（クリップ・速度・フェード）
        攻撃中は再生を書き直さない
    }
    class EnemyVision
    class PlayerInventory {
        左手：ライター
        右手：選んだアイテム
        手の目標を渡す唯一の場所
    }
    StateAttack --> EnemyAttackPlayback : 始める・終わったか
    StateAttack --> EnemyAttack : 物を壊す（先行の間は今のまま）
    EnemyAttackPlayback --> EnemyAnimator : 攻撃の設定を読む・攻撃中と知らせる
    EnemyAttackPlayback --> Animator : PlayOneShot・区間・◯秒目の鉈の骨
    EnemyAttackPlayback --> BoneReference : 鉈の骨
    EnemyAttackPlayback --> WeaponHitbox : 鉈のカプセルと相手
    EnemyAttackPlayback --> EnemyAttack : 重なった結果
    PlayerAnimator --> Animator
    EnemyAnimator --> Animator
    EnemyAnimator --> LimbIK
    EnemyAnimator --> LookAtIK
    EnemyVision --> EnemyAnimator : 頭の位置と向き（今のまま）
    PlayerInventory --> HandMotion : 計算だけ
    PlayerInventory --> LimbIK : 相対の目標
```

- **依存の向きは「`Component` → `System`」だけ**にします。骨格・クリップ・姿勢の計算・IK の計算・緩急カーブ・`HandMotion` の計算は `System` に置き、`GameObject` を参照するものは `Component` に置きます。
- **再生元を見るのは攻撃の入口だけ**にします（C5・E1）。第4版の図では `StateAttack`・`EnemyAttack`・`WeaponHitbox` の3つが `Animator` を見ていて、同じ1回の攻撃の情報（再生番号・区間・鉈の位置）が3か所に散らばっていました。第5版では次のようにします。
  - `StateAttack` は攻撃の入口に「始めて」と「終わったか」を聞くだけ。
  - `WeaponHitbox` は渡された鉈のカプセルと相手を調べるだけで、`Animator` を知らない。
  - `EnemyAttack` は重なった結果を受けてダメージを与えるだけ。
  - 先行の段階から段階4へ移るとき（再生元が Renderer の中から `Animator` に変わるとき）に書き直すのは、攻撃の入口の中だけ。
- **`EnemyVision` は今のまま**、`EnemyAnimator::TryGetHeadPose` で頭の位置と向きを聞きます（[EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100)）。`Animator` を直接見るようにはしません。
- **ゲーム側が知る新しいクラスは少なくします。** `StateAttack` は攻撃の入口だけ、`EnemyAttack` は何も増えない、`PlayerInventory` は `LimbIK` と `HandMotion` だけです。
- **ヘッダーの依存**（コミット `605bf6af` の方針）：ゲーム側のヘッダーには `Animator`・`LimbIK` などを前方宣言で書き、`#include` は `.cpp` に置きます。再生番号のような小さい値の型とインターフェースの定義だけを、専用の小さなヘッダーに分けます。
- **コンポーネント同士の参照**：
  - 同じ GameObject の中の相手（攻撃の入口 → `EnemyAnimator` など）は、**使うときに**その GameObject のコンポーネントの一覧から探します。同じ種類が複数あるときは役割で選びます（`LimbIK` は腕の種類、F1）。
  - 第4版の「`Start` で探してポインタを持ち、使う前に有効か確かめる」は取り消します。相手のコンポーネントが先に削除されると、持っているポインタは消えたメモリを指すので、「有効か」を確かめる呼び出し（`IsEnabled()`）そのものが危険になるためです（[GameObject.cpp:76](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L76)）。
  - 毎回探すのが重いと分かったら、相手が生きているかを確かめられるハンドルを足します。
  - 別の GameObject の物（持ち物の握る点など）は、今の UUID の参照（`GameObjectReference`）で持ち、読み込みが終わった後に解決します。

### 3.2 1フレームの流れ

今のエンジンには、「全員が指示を出し終えてから攻撃を調べる」というまとまった段階はありません。シーンは GameObject を1つずつ更新し、GameObject は自分のコンポーネントを更新順（0 → 40 → 50）に呼びます。時間の倍率で1フレームを数回のステップに分けるときは、**1つの GameObject の中で**この順を回数分繰り返します（[GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241)）。

そこで下の図は、**Warden の1ステップ**の中の順番と、全部の GameObject の更新が終わった後の仕上げを描きます。

```mermaid
sequenceDiagram
    autonumber
    participant Anim as 再生元（更新順0）
    participant Recv as AnimationEventSound など
    participant AI as StateAttack（AI、更新順40）
    participant Entry as 攻撃の入口
    participant Atk as WeaponHitbox・EnemyAttack
    participant EA as EnemyAnimator（更新順50）
    participant End as シーンの更新の末尾
    participant IK as LimbIK・LookAtIK
    participant SMR as SkeletalMeshRenderer

    Note over Anim,EA: Warden の1ステップ（時間の倍率で数回繰り返すことがある）
    Anim->>Anim: 時間を1ステップ進め、点のイベントと再生番号ごとの通過範囲を確定する
    Anim-->>Recv: 組み込みの音 → 点のイベント（今と同じ順）
    AI->>Entry: 攻撃中：このステップの分を処理して
    Entry->>Anim: 再生番号 #7 で、このステップに通過した区間の秒は？
    Entry->>Anim: その秒の鉈の骨の行列（描画しないで求める）
    Entry->>Atk: カプセルを数回に分けて重なりを調べる → 1回だけダメージ
    Entry-->>AI: 区間を処理した後で、#7 が「完了」なら追跡へ
    Note over AI,Entry: 攻撃に入ったステップは再生を頼むだけ。区間は次のステップから
    EA->>EA: 攻撃中は再生を書き直さない。顔向けなどの IK の目標だけ更新する

    Note over End,SMR: 全部の GameObject の更新が終わった後（段階4から）
    End->>End: 手の相対の目標を、カメラ・握る点の今の位置でワールドへ直す
    End->>Anim: 骨格・モデルの向きの補正などを値で渡し、姿勢を完成させる
    loop GetOrder の順（腕 → 顔向け）
        Anim->>IK: ModifyPose(PoseModifierContext)
    end
    SMR->>Anim: 完成した姿勢を読む
    SMR->>SMR: スキニング → 影・本体・各ビューで描画
```

- **区間を処理してから完了を見る**：最後のステップでは、通過した区間の秒を処理してから「完了」を見て追跡へ戻ります。順番が逆だと、終わり際に当たった最後の一振りを落とします。
- **攻撃に入ったステップは区間なし**：`StateAttack`（更新順40）は時間を進める処理（更新順0）より後で動くので、攻撃に入ったステップでは攻撃の時刻はまだ進んでいません。最初に区間を通過するのは次のステップです（C5）。
- **取り消しを優先するとき**：同じステップで Warden が怯むなどして攻撃の入口が取り消したときは、そのステップの区間の結果は捨てます。
- **相手の位置は近似**：上の順番は Warden の中の話です。プレイヤーが Warden より先に更新されるか後かは、シーンでの並び順で決まります。鉈の判定が使うプレイヤーの位置は「その Warden の更新のときの位置」です（E1）。
- **描画を待たない**：攻撃の判定は描画を待たないので、描かれていないフレームでも動き、1フレーム古い姿勢を使うこともありません。
- **点のイベントの順は変えない**：今の点のイベントの届く順を変える作業が要るときは、別の変更にします。
- **確かめ方**：敵の `TimeScale` を 2 にしたとき（1フレームが2ステップになる）と、描画しないときで、当たる回数と時刻が同じになることをテストで確かめます。
- **先行の段階**では `Animator` がまだ無いので、再生元は `SkeletalMeshRenderer` の中の `AnimationBlender` です。図の後半（全部の更新が終わった後の仕上げ）も、今と同じく描画の直前に Renderer が姿勢を作ります。手の相対の目標をワールドへ直す処理は、段階9で手を動かすときに足します。

### 3.3 ファイルの置き場所

```mermaid
flowchart TB
    subgraph SysAnim["System/Animation"]
        direction LR
        A1["Skeleton"]
        A2["SkeletalMesh"]
        A3["AnimationClip・AnimationClipLoader"]
        A4["ClipBinding"]
        A5["AnimationBlender・PoseEvaluator"]
        A6["AnimationEvent（AnimationEventName・区間）"]
        A7["TimeCurve（緩急）"]
        A8["HumanoidRig"]
        A9["BoneReference"]
        A10["IK/TwoBoneIK・LookAtSolver"]
        A11["HandMotion（相対のキーの計算だけ）"]
    end
    subgraph CompAnim["Component/Animation"]
        direction LR
        C1["Animator"]
        C2["IPoseModifier"]
        C3["LimbIK"]
        C4["LookAtIK"]
        C5["AnimationEventSound"]
        C6["IAnimationEventReceiver（今の場所から移す）"]
    end
    subgraph Game["Component（ゲーム側）"]
        direction LR
        G1["攻撃の入口（仮称 EnemyAttackPlayback）<br/>WeaponHitbox・EnemyAttack"]
        G2["PlayerInventory・ItemComponent"]
        G3["PlayerAnimator・EnemyAnimator"]
    end
    subgraph Editor["System/Debug（新しいプレビューの画面）"]
        direction LR
        E1["AnimationPreviewPanel"]
        E2["AnimationEventEditor"]
    end
    subgraph AssetDir["assets"]
        direction LR
        F1["Mesh/〈名前〉/<br/>〈名前〉.fbx・テクスチャ・.rig.json"]
        F2["Animation/〈キャラ〉/<br/>〈クリップ〉.fbx・.events.json（イベント・区間・緩急）"]
    end
    CompAnim --> SysAnim
    Game --> CompAnim
    Game --> SysAnim
    Editor --> SysAnim
    E1 -. 保存時に検証して書き出し .-> AssetDir
```

- **「エディターは `System` だけに依存する」のは、新しく作るプレビューの画面（`AnimationPreviewPanel`）の決まり**です。今の `Debugger` は、Inspector を出すためにゲームのコンポーネントを既に知っているので（[Debugger.cpp:346](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L346)）、エディター全体の決まりにはしません。各コンポーネントの Inspector の表示（`DebugComponent`）は、今と同じくコンポーネントの側に置きます。
- **`HandMotion` で `System` に置くのは、相対のキーから「時刻 → 基準から見た手の位置と向き」を求める計算だけ**です。基準の物（UUID）・アイテム・「使う」ときのゲームの処理・進み具合は、`Component` の側（`PlayerInventory`・`ItemComponent`）に残します（G3）。
- 役割の編集・緩急カーブの編集は、最初は Inspector の簡単な選択欄と数字の欄にし、専用の画面は作りません。後でプレビュー（8b）に移します。手の動きの編集は 8b に入れず、段階10の後で必要になったら作ります。

## 4. 進める順番

各段階で、プロジェクトと該当するテストのランナーがビルドできる状態を保ちます。段階を分けるときは、`.vcxproj`・`.filters`・ファクトリーの登録・テストのインクルードとリンクを、同じ変更でそろえます。Debug と Release の x64 を両方ビルドします。

テストのランナーは、直前の Debug x64 のリンクログを使います。そのため、比べるたびに対応するビルドをしてから動かします。既に失敗しているテストは、基準での失敗の内容を記録し、作業後も同じ失敗であることを比べます。

テストは2種類に分けます。**今のテストで結果が変わらないことの比較**と、**新しい経路を実際に通るテスト**です。新旧が同じ処理を呼んでいるだけの比較は、新しい経路が正しい根拠にしません。

コードを**移す**変更と、**挙動を変える**変更は、別のコミットにします。移しただけの変更で結果が変わらないことを確かめてから、挙動を変えるためです。

| 段階 | 変更 | 直す問題 | 確かめること |
|---|---|---|---|
| 0 | `f37ff4ca` で今の挙動を記録する（先行より前に） | — | 姿勢の行列、点のイベントの順番と時刻、今の攻撃の値・命中・机の破壊・終了、旧シーンと Prefab、既に失敗しているテスト、Debug と Release x64 の起動 |
| 先行① | `Duration` の読み書き、1回だけの再生と再生番号（完了・中断を含む）、通過した区間の秒の問い合わせ。**ゲームの今の呼び出しにはつながない**。点のイベントと `Play`・`CrossFade` の今の入口はそのまま | C5・E3 | 今の5つの `.events.json` がそのまま読める、同じクリップを2回頼むと別の番号、`Duration` が空・不正、シーク・停止・ループ、フェードの重み、中断、最後のステップの区間 → 完了の順、2ステップ続けて区間を通過 |
| 先行② | 描画せずに◯秒目の骨を求める入口。今の Renderer とテストだけから使い、GPU への更新と描画は今のまま | E1・F4 | 描画しないときの、クリップの先頭と終わり・モデルの差し替え・ルートとモデルの向きの補正・フェードの有無を、今の描画の結果と比べる。腕の IK の1回だけの指定と首の指定を使い切らない |
| 先行③ | 攻撃の入口・`WeaponHitbox`・新旧の切り替え。**既定は今の判定**。判定の方式は攻撃を始めたときに固定する。テスト用の区間は数字で作るので④を待たない | E1・E2 | 同じ振りで今の命中の時刻と新しい区間が重なっても、区間を何ステップにまたいでも、体力は1回分だけ減る。振りの途中でスイッチを変えても、その振りの方式は変わらない。今の判定も新しい判定も同じ入口から始まる。区間が無いときは当たらずに警告。壁越し・外れ・停止・描画しない・家具が消えた |
| 先行④ | 数字の欄と帯の表示。判定の実装とは別の変更。今の Inspector の編集を「編集用のコピー」に直す（H1） | D4・E3・H1 | 秒と tick の往復、帯の右端、同じ時刻の点のイベント、シークでは当たらない、保存した内容は次の再生から効く |
| 新しい判定を既定に | 攻撃のクリップの `.events.json`（区間）を同じ変更で入れて、スイッチの既定を新しい判定にする | E1 | 遊んで手触りを確かめる。区間の開始 ÷ 再生速度 ≧ フェードの秒 |
| 1 | `Skeleton` を取り出し、旧 API を残す。次の小さな変更で `ClipBinding` を入れる。`SetModel` の印の問題も直す | B1・B2・F4 | 旧と新の数値の比較（名前の合わない子と動く親、キーの欠け、部分・不一致のクリップ、フェード中の差し替え、影の頂点） |
| 2 | 一覧の互換（新しいフォルダを先・古いフォルダを後に探す）をテストしてから、依存する物ごとにフォルダを移す。失敗の原因を分けて出す | A1・A2・C2 | 旧シーンのキーが同じアセットに解決される、同じ名前の警告、両用の FBX、OBJ の相対パス、直接パスを使うテスト、覗き込みの先読み |
| 3 | `HumanoidRig`・`BoneReference`。イベント名の両形式の読み込みは別の変更にする。役割の編集は簡単な選択欄 | B3・B4・D1 | Warden と Captive で期待した骨に割り当たる、曖昧な名前、既存の5ファイル・知らない名前・番号形式の往復 |
| 4 | 互換の入口を置き、`Animator`・`AnimationEventSound`・完成した姿勢を順に移す。攻撃の入口の再生元を Renderer の中から `Animator` に変える | C1・C3・D2・F4 | 旧 Renderer 経由と `Animator` 経由で、開始・速度・ループ・シーク・フェード・通知の順・音が1回だけ鳴る、既定でないクリップ、旧シーンと Prefab の往復、Play → Stop で戻る。先行の約束（再生番号・区間・◯秒目の骨）が Renderer 経由のときと同じ |
| 5 | 等速のまま比べる → 緩急カーブ → 攻撃の終了を再生の終わりに合わせる、の順に小分けに。今の `AttackDuration` の時計と比べてから置き換える | C4・E2 | 等速で今と同じ、カーブの境目と終わり。旧と新の経路で速度・番号・同じステップの「命中 → 完了」の順、速度0・クリップが無い。アプリの実際の経路でも点のイベントの順と姿勢を比べる |
| 6 | Warden を `LimbIK`・`LookAtIK` に移す | F1・F2・F3 | 旧 API を直接呼ぶテストとは別に、ファクトリー・Prefab・旧シーンから左右の新しいコンポーネントを通る経路、腕と顔の順、1回だけの指定、骨が無いとき、一度も描画していないとき |
| 7a | 覗き込みの印（4点）をクリップのイベントから読む | D3 | v40 の接触の重み、印の検証、シーンの値との優先、印が欠けたとき、空の Low 枠 |
| 7b | 覗き込みの終わりを、`PeekAction` が持つ再生番号の完了・中断にする | D3 | `PeekAction` の終わりとクリップの時計が合う、途中で中断されたとき |
| 8a | 最小のプレビュー（モデル1体・ライト1つ・表示・再生・シーク・時刻の数字・点と区間の表示） | H1 | Edit・Pause・Play でゲームに通知しない、複数ビュー、リサイズ、描画の状態の復元、Release で作られない |
| 8b | プレビューへの編集の移動（イベント → 役割 → IK の試し → 緩急）。手の動きの編集は入れない | H1 | 編集中のコピーと保存、Play 中の保存は次の再生から |
| 9 | プレイヤーの手：一人称の絵で見た目を先に確かめてから、左右の `LimbIK`・握る点・実寸・ライターの左手専用・ライターのモデルの差し替え・相対の目標をワールドへ直す処理 | G1・G2・G4・G6・G7 | 届く範囲、肘の曲がり方、手首のねじれ、欠け、何も持たない腕、落とすときの大きさ、古いライターの保存データ、2つ目のライターを拾えない、同じフレームの入力、Release での通常の遊び |
| 10 | 使う動き：最初は**瓶を投げる動き1つ**（0章）を、瓶の Prefab の小さなデータで作る | G3 | 投げる見た目と「使う」時刻、`BottleItem::Use` が1回だけ、取り消し |
| 11 | 使われていないアセットの削除と、制作用ファイルの移動。**採用するアセットが決まってから** | A3 | 候補の使われ方を確かめ、ユーザーの確認後に専用の変更として |
| 後回し | 指の握り（G5）、ドアを開ける動き（G3）、手の動きの編集画面 | — | 段階9・10の見た目を見てから決める |

### 4.1 この順番にする理由

下の図は「これが無いと始められない」という依存だけを描いたものです。上の表は、比べやすさを考えたおすすめの順番です。図で依存の無い段階（たとえば 8a と 9）は、並べて進めてもかまいません。

```mermaid
flowchart LR
    S0["0 基準の記録"] --> P["先行①〜④<br/>再生番号・区間<br/>鉈の骨・攻撃の入口"]
    S0 --> S1["1 Skeleton<br/>ClipBinding"]
    S0 --> S2["2 一覧の互換<br/>フォルダ分け"]
    S1 --> S3["3 HumanoidRig<br/>BoneReference"]
    S1 --> S4["4 Animator<br/>完成した姿勢"]
    P --> S4
    S4 --> S5["5 緩急カーブ<br/>攻撃の終了"]
    S3 --> S6["6 Warden の IK<br/>コンポーネント"]
    S4 --> S6
    S4 --> S8a["8a 最小のプレビュー"]
    S5 --> S8b["8b プレビューで編集<br/>（手の動きは除く）"]
    S6 --> S8b
    S8a --> S8b
    S6 --> S9["9 プレイヤーの手"]
    S9 --> S10["10 使う動き（瓶）"]
    S5 --> S10
    S10 --> SH["手の動きの編集<br/>（必要になったら）"]
    S8b --> SH
    S0 --> S7a["7a 覗き込みの印"]
    P --> S7b["7b 覗き込みの終わり"]
    S7a --> S7b
    S2 --> S11["11 アセット削除"]
    Adopt["採用するアセットの確定"] --> S11
```

- **0 が最初**：先行の段階でも攻撃の挙動を変えるので、変える前の結果を先に記録する。
- **先行**：攻撃の当たり判定は遊びに直接効き、今の仕組みに最小限を足すだけで作れるので、作り直しを待たない。①〜④はそれぞれ単独でビルドとテストを通せるように分けてある（上の表）。
- **0 → 1**：骨とクリップの土台（`Skeleton`・`ClipBinding`）は、後のすべてが使う。
- **2 は 4 の前提ではない**：一覧は今の名前（キー）で引けるので、フォルダを分ける前でも `Animator` を分けられる。
- **先行・1 → 4**：`Animator` は、先行で足した再生番号・区間と、`ClipBinding` をそのまま持って移る。
- **3・4 → 6**：IK のコンポーネントは、骨を役割で指定するので `HumanoidRig` が要り、`Animator` が IK を掛けるので `Animator` が要る。
- **6 → 9**：プレイヤーの手は、Warden で `LimbIK` コンポーネントが今と同じに動くことを確かめてから使う。
- **5・9 → 10**：使う動きは、緩急カーブと両手の IK がそろって初めて作れる。プレビューでの編集は無くても作れる（最初は瓶の Prefab の値を Inspector で直す）。
- **8b に手の動きの編集を入れない**：手の動きは段階10で初めてできるので、8b の時点では編集する物が無い。第4版の表では 8b に手の動きの編集が入っていて、図の順番（10 より前）と食い違っていた。
- **7a と 7b を分ける**：覗き込みの印（4点）をクリップに置くのは、今の点のイベントの仕組みで足りる。覗き込みの終わりをクリップに合わせるには、再生番号の完了・中断が要る。完了・中断は先行①で作るので、7b は先行の後にできる。
- **11**：削除は戻すのが面倒なので、フォルダを分けて、どのアセットを使うかが確定してから行う。

### 4.2 コード量の目安

増える行数は、`.h` と `.cpp` の合計の**純増**の目安です。

- **移すだけの行は数えません**。`SkeletalMeshRenderer` から `Animator` へ移した100行は、片方で減ってもう片方で増えるだけなので、合計は変わらないためです。
- 旧 API の委譲のように、移行の間だけ残すコードは含めます。
- 日本語のコメントの分も含めます。
- 編集の画面は、最初は Inspector の簡単な欄にし、専用の画面は 8b で1回だけ作る前提です。

| 段階 | 新しく作る主なファイル | 本体の純増 | テストの純増 | 主な中身 |
|---|---|---:|---:|---|
| 0 | — | 0 | 250〜400 | 姿勢・点のイベント・今の攻撃の記録。今のテストを使い回す |
| 先行 | 攻撃の入口・`WeaponHitbox`（区間・再生番号は `AnimationEvent`・`AnimationBlender` に追加） | 750〜1,150 | 450〜700 | 再生番号と完了・中断、区間のデータの版、描画せずに骨を求める入口、新旧の切り替え、数字の欄と帯 |
| 1 | `Skeleton`・`AnimationClipLoader`・`ClipBinding` | 250〜450 | 250〜400 | `SkeletalMesh`（1,032行）から読み込み・姿勢の処理を移す。純増は対応表・互換の入口・無効化 |
| 2 | — （`AssetRegistry`・選択欄の変更） | 250〜400 | 150〜250 | 今の `AssetRegistry.cpp`（209行）に、新しいフォルダ・同じ名前の警告・失敗の原因を足す。アセットの移動は別 |
| 3 | `HumanoidRig`・`BoneReference` | 400〜650 | 250〜400 | Rig の読み書きと検証、骨の参照、簡単な選択欄、イベント名の2形式 |
| 4 | `Animator`・`AnimationEventSound`・`IPoseModifier` | 400〜700 | 350〜550 | `AnimationBlender`（573行）と Renderer の処理は使い回す。純増は接続・古い形式の互換・シーンの更新の末尾で姿勢を仕上げる所 |
| 5 | `TimeCurve` | 300〜500 | 230〜400 | 変換・シーク・読み込み・攻撃の終了（完了と中断）の連携。編集画面は 8b |
| 6 | `LimbIK`・`LookAtIK` | 230〜400 | 200〜330 | 腕と顔の計算は移すだけ。純増はコンポーネント・役割で左右を見分ける・重複の確認・順番・肘の目安 |
| 7 | — （`EnemyPeekPlanner`・`PeekAction` の変更） | 160〜280 | 140〜230 | 4点の印の読み込み（7a）と、覗き込みの終わりを再生番号に合わせる（7b） |
| 8a | `AnimationPreviewPanel` | 450〜700 | 150〜250 | パネル・専用の描画先・姿勢の計算・シーク・帯。今のイベント編集と描画を使い回す |
| 8b | — （プレビューの変更） | 250〜500 | 100〜220 | 今の編集の移動、Rig とカーブの編集 |
| 9 | — （`LimbIK`・`ItemComponent`・`PlayerInventory`・入力の変更） | 450〜750 | 300〜450 | 左手のライターの保存と古いデータの移行、両手の相対の目標、握る点 |
| 10 | `HandMotion` | 300〜500 | 180〜300 | 値の型のキーと、瓶を投げる動き1つ・「使う」を1回だけ |
| 11 | — | 0 | 0 | 使われ方の確認とアセットの整理 |
| **合計** | | **約 4,190〜6,980** | **約 3,000〜4,880** | 移す行は含めない |

**比べるための今の大きさ**

| ファイル | 今の行数（`.h`＋`.cpp`） |
|---|---:|
| `SkeletalMeshRenderer` | 1,155 |
| `SkeletalMesh` | 1,032 |
| `AnimationBlender` | 573 |
| `AnimationEventEditor` | 485 |
| `PlayerInventory.cpp` | 410 |

- **先行の幅に入るもの**：ループしない攻撃・攻撃判定の区間1本・相手はプレイヤー1人・簡単な欄まで。親の GameObject の無効化まで追いかける通知、任意の過去の時刻の「混ぜた姿勢」、手の汎用の編集画面は、この幅に入りません。区間はフェードが終わった後だけに置く（0章）ので、フェード中の混ぜた姿勢を求める分も入れていません。
- **第4版より増やした理由**：第4版の表（本体 3,550〜5,900）は、第4版で足した約束（再生番号の中断、データの版、8a と 8b、覗き込みの終わり、左手のライターの保存と実行、左右の重複の確認）を見込んでいませんでした。第5版は前回のレビューの値に差し替えています。
- **第4版の説明の誤りの訂正**：第4版で「第3版の約12,000行は、移した行を2回数えていた」と書いたのは誤りでした。約12,000行は、今ある関連のコード（約6,300行）に第3版の本体の純増（+5,750行）を足した「作り直した後の全体の大きさ」として説明できます。純増だけを並べたこの表とは、比べる物が違います。また、第3版の段階ごとの本体の値を足すと約 +5,800 で、第5版の幅（4,190〜6,980）の中に入ります。
- 幅が広いのは、どこまで編集の機能を作るかで変わるためです。各段階の前後で実際の行数を測り、この表を直します。

## 5. 決まっていないこと（おすすめの案つき）

| 項目 | おすすめ | 理由 |
|---|---|---|
| 緩急のファイルの形 | `.events.json` に任意の `TimeCurve` のキーを足す。カーブだけでイベントが無いファイルも、`Events` は**空の配列で書く**（これを正しい形とする）。読むときは、`Events` が無くても空として読む | 1つのクリップの付属情報（イベント・区間・緩急）が1か所に集まり、プレビューでも一緒に保存できる。キーが無ければ等速。今の読み込みは `Events` の配列が必ずあるものとして読むので（[AnimationEvent.cpp:43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L43)）、書く側は空の配列にそろえ、読む側だけ無いときも受け付ける。今の `Save` は JSON を作り直すので、イベントだけ保存したときにカーブが**消えない**ことを往復のテストで確かめる |
| 攻撃判定の区間のイベント名 | 先行では文字列 `Hitbox` の1つ。段階3で `AnimationEventName` の値の1つにする | 文字列の比較を攻撃の処理に散らさず、読み込むときに1回だけ変換する。保存のキー（`Name`・`Duration`）は変えない |
| `HandMotion` のデータの置き場所 | 最初は瓶の Prefab に短いキーの列（定義）を置く。基準は `enum class`。進み具合・「使った」かどうか・基準の物は `PlayerInventory` の実行中の状態に置く | 1つの動きのために、別のファイル・参照の解決・専用の編集画面を足すと、変更があちこちに散る。定義と実行中の状態を分けるのは、Prefab に進み具合を書くと保存データに混ざるため（G3）。2つ目のアイテムで同じ動きを使い回すと決まったら、同じ型のまま別のファイルへ出す |
| 上半身のクリップを重ねる仕組み | 必要になるまで作らない | 今の全身の混ぜ方で部分クリップを使うと、指定の無い骨をバインド姿勢として混ぜてしまう（B2）。作るときは、骨ごとの重み（マスク）でローカル姿勢を混ぜ、その後で IK を掛ける。首・武器・ルートをどの層で動かすかもそのときに決める |
| ドアを開ける動き | **後回し**（0章）。作るときの案として、ドアの Prefab のノブに「手を置く点」を置き、手はノブについて行く。ノブの位置と開け閉めはドアが決める | 今のドアは触れたり調べたりして角度を決めているので、「手が着いた」ことで角度を決める必要は無い。バールで封鎖を外す操作は「バールを持っている」ことが条件なので（G3）、ノブに手を伸ばす操作とは別の操作として始める |
| 物を壊す攻撃を鉈で判定するか | 当面は今の光線のまま | `Physics::OverlapCollider` は結果を1つしか返さないので、プレイヤーと家具を同時に調べられない。相手を複数返す問い合わせを足すときに、壁・手前の家具・プレイヤーに同時に触れたときの優先を決める。同じ再生番号で家具とプレイヤーの両方に当てないようにする |
