# アニメーション周りの実装仕様書（最終確認版）

- 基準のコミット：`f37ff4ca`（dev）
- 元にした文書：[アニメーション周りの設計見直し案（小さい版・第6版）](AnimationRedesignProposal.md)
- この文書の役目：これから行う実装を、**実装する順番（コミットの単位）**に並べ、それぞれ「なぜ必要か → 仕様 → 設計 → 見て確かめること」を書いた物です。2026-12-03 にユーザーと見直した決定と、Codex のレビュー（[AnimationImplementationSpecReview.md](AnimationImplementationSpecReview.md)）を受けて足した決まり（11章）をすべて入れてあり、提案書と食い違ったときは、この文書の方が新しい決定です（8章）。
- 実装する人：**Codex**。この文書だけで迷わず作れるように書いています。本文と11章が食い違ったときは11章に従います。**12章（2026-12-04 の決定：持ち方の変更と、未定だった項目の決定）は、本文と11章の両方より優先します。**決まっていない所に当たったら、推測で決めずにユーザーへ確かめます。
- 読み方：まず2章で「どの順に、なぜその順に作るか」とコミットの一覧を見て、3章で各フェーズの中身を読みます。コミットの名前（`A-2` など）は、git のコミットメッセージの先頭にも付けるので、git の履歴とこの文書を突き合わせられます。

## 0. 前提になる3つの方針

| 方針 | 中身 | なぜ |
|---|---|---|
| 遊びに効く所と困りごとだけを直す | 今は動いていて遊びに影響が出ていない問題は直さない（7章の表）。困ったら第5版の同じ記号の節を見て直す | 全部を正しくしようとすると、起きていない場面のための備えが増え、最初の成果が出るまでが遠くなるため |
| 1フレーム前の姿勢を使ってよい | 鉈の当たり判定・頭の向きで見える範囲などのゲームの処理は、**前のフレームで描いた（完成させた）姿勢**を読む | 遅れはちょうど1フレーム（60fps で約17ミリ秒）で、Warden の大振り（振り始めから命中まで約1.07秒）では見て分からない。遅れが常に同じなので、区間を目で合わせれば遅れも込みで決まる |
| 既存の JSON の変換コードは書かない | 形が変わったら、読み込み時の互換コードではなく、**シーンと Prefab の JSON を直して保存し直す**。直すファイルはフェーズごとに挙げる（一覧は6章） | 遊んだ途中を保存する仕組みが無く、保存データはエディターで作るシーンと Prefab だけ（数ファイル）。直す方が安い |

3つ目の方針にも、守る決まりがあります（AGENTS.md）。
- 識別子をリネームしても、JSON のキーの文字列は変えない。値を別のコンポーネントへ移すときも、同じキーの文字列で書く。
- enum は固定の番号で保存する。
- 無いキーを既定値で読むのは変換ではないので行う（例：`Duration` が無いイベントは長さ0）。

## 1. 全体像

### 1.1 なぜ作り直すのか

きっかけは「プレイヤーの持ち物が宙に浮いているので、左手でライター、右手でバールなどを持たせたい」という要望です。そのために腕の IK を両手で使えるようにしようとして、アニメーション周りの次の困りごとが見えました。

| 困っている場面 | 原因 | 直すフェーズ |
|---|---|---|
| Warden の背中側にいても斬られる | 当たり判定が足元の円柱で、向きも鉈も見ていない | A |
| 攻撃の当たる時間を、クリップを見ながら決められない | 命中の瞬間が `HitTiming`（64/60秒）としてコードにある。イベントは1瞬の印しか無い | A |
| 「振りかぶってためて、振り下ろしを速く」にするには Blender で作り直すしかない。攻撃の速さを変えると、振り終わる前に追跡へ戻ったり、止まった姿勢で待ったりする | 再生は速度の倍率で一様に進むだけ。攻撃の終わりはクリップと別の秒数（`AttackDuration`） | B |
| `SkeletalMeshRenderer` がどこを直せばよいか分からないほど大きい（.h＋.cpp で1,155行）。Renderer を無効にすると攻撃の判定まで止まる | 描画・再生・イベント・音・IK・GUI の9つの役割を持ち、姿勢を「描くついで」に作っている | C |
| 腕の IK の骨を、Warden では `upper_arm.L`、プレイヤーでは `UpperArm.L` と打ち直す | 骨を名前の文字列で持っている | D |
| 左手と右手を同時に IK で動かせない。演出で手を動かしたくなったとき、誰が手を動かすかで取り合いになる | IK の設定の入れ物が1組だけで、後から指定した腕が勝つ | E |
| 持ち物が宙に浮いている。ライターをスロットで選び直さないといけない | 持ち物がカメラの子に縮めて置かれ、腕と関係していない | F |
| 瓶を投げても腕が動かない | 使う動きの仕組みが無い | G |
| モデルの欄に418件が並び、選ぶのに手間がかかる。クリップを間違って選んでも何も描かれないだけ | モデルとクリップが1つの一覧に入っている | H |
| 動きをシーンビューでしか見られず、UI が重なって見にくい | 専用の確認の場所が無い | I |
| 使っていないアセットが多い | 削除の判断をしていない | J |

フェーズの記号（A〜J）は**作る順番**に付けています。表の上から順に作ります（順番の理由は2章）。

### 1.2 作り終えた後のクラスの関係

矢印は「使う側 → 使われる側」、点線はインターフェースを通した呼び出しです。

```mermaid
classDiagram
    direction LR

    class AnimationClip {
        骨の名前 → キー
        ticksPerSecond
    }
    class AnimationEventTable {
        点のイベント
        Hitbox の区間（A）
        TimeCurve（B）
    }
    class AnimationBlender {
        トラック・フェード・速度
    }
    class TimeCurve {
        <<値の型>>
        進み具合 → 位相
    }
    class HumanoidRig {
        HumanBone → 骨の名前
        .rig.json
    }
    class HandMotion {
        <<計算だけ>>
        時刻 → 基準から見た手の位置と向き
    }
    AnimationClip --> AnimationEventTable
    AnimationEventTable --> TimeCurve
    AnimationBlender --> AnimationClip

    class Animator {
        再生・イベントの通知
        完成した姿勢 ＋ PoseRecord
    }
    class IPoseModifier {
        <<interface>>
        +GetPoseModifierOrder() int
        +ModifyPose(context)
    }
    class LimbIK {
        LimbRole（左腕・右腕）
        頼みを優先度で選ぶ
    }
    class LookAtIK {
        首と頭
    }
    class FingerCurl {
        握る強さで指を曲げる（F-7）
    }
    class IAnimationEventReceiver {
        <<interface>>
        +OnAnimationEvent(info)
    }
    class AnimationEventSound {
        PlaySE を鳴らす
    }
    class SkeletalMeshRenderer {
        完成した姿勢を読んで描くだけ
    }
    Animator --> AnimationBlender
    Animator ..> IPoseModifier : 腕 → 顔の順
    Animator ..> IAnimationEventReceiver : 点のイベントを全員へ
    IAnimationEventReceiver <|.. AnimationEventSound
    IPoseModifier <|.. LimbIK
    IPoseModifier <|.. LookAtIK
    IPoseModifier <|.. FingerCurl
    LimbIK --> HumanoidRig
    FingerCurl --> HumanoidRig
    LookAtIK --> HumanoidRig
    SkeletalMeshRenderer --> Animator : 姿勢を読む

    class WeaponHitbox {
        鉈の姿勢と時刻の組
        区間に重なった分だけ調べる
    }
    class EnemyAttack {
        壁越しの確認
        1回の振りに1回だけダメージ
    }
    class StateAttack
    class EnemyAnimator
    class PlayerInventory {
        左手：ライター
        右手：選んだアイテム
        使う動きの実行中の状態
    }
    StateAttack --> WeaponHitbox : 調べて・組を捨てる・終わりに着いたか
    StateAttack --> EnemyAttack : 振りの開始・結果を渡す
    WeaponHitbox --> Animator : 前のフレームの姿勢と時刻
    EnemyAnimator --> Animator
    EnemyAnimator --> LimbIK : 覗き込み（持つ）
    EnemyAnimator --> LookAtIK
    PlayerInventory --> LimbIK : 持つ・使う動き（手先の点を読んで持ち物を置く）
    PlayerInventory --> FingerCurl : 握る強さ
    PlayerInventory --> HandMotion
```

- **依存の向きは `Component` → `System` だけ**。クリップ・姿勢・IK の計算・`TimeCurve`・`HandMotion`・`HumanoidRig` は `System` に置き、GameObject を知る物は `Component` に置きます。プレビュー（I）も `System` だけを使います。
- **再生元（Renderer や `Animator`）を見るのは `WeaponHitbox` だけ**。`StateAttack` と `EnemyAttack` は再生元を知りません。C-4 で再生元が替わるときに書き直すのは `WeaponHitbox` の中だけで済みます。
- **`LimbIK` に頼む側はいくつあってもよい**。優先度で選ぶので、頼む側どうしは互いを知りません。

### 1.3 1フレームの流れ（E-2 の後の完成形）

シーンは GameObject を1つずつ更新し、GameObject は自分のコンポーネントを更新順に呼びます。時間の倍率で1フレームを数回の更新に分けるときは、**1つの GameObject の中で**この順を回数分繰り返します（[GameObject.cpp:241](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L241)）。

```mermaid
sequenceDiagram
    autonumber
    participant Anim as Animator（更新順0）
    participant Snd as AnimationEventSound
    participant Recv as 受け取り側（EnemyMover など）
    participant AI as StateAttack（更新順40）
    participant Hit as WeaponHitbox
    participant Atk as EnemyAttack
    participant EA as EnemyAnimator（更新順50）
    participant SceneEnd as Scene（全員の更新の後）
    participant IK as LimbIK・LookAtIK
    participant SMR as SkeletalMeshRenderer

    Note over Anim,EA: Warden の1回の更新（時間の倍率で数回繰り返すことがある）
    Anim->>Anim: 時間を進める（緩急カーブを通す）
    Anim-->>Snd: 点のイベントを時刻順に通知（PlaySE なら音を鳴らす）
    Anim-->>Recv: 同じイベントを通知（並び順は Inspector で付けた順）
    AI->>Hit: SweepAgainst(プレイヤー)
    Hit->>Anim: 前のフレームの PoseRecord と鉈の行列
    Hit-->>AI: 重なった点（あれば）
    AI->>Atk: TryApplyWeaponHit(プレイヤー, 点)
    Atk->>Atk: 壁越しでなく、この振りでまだ当てていなければダメージ
    EA->>IK: 顔向けの目標・覗き込みの頼み

    Note over SceneEnd,SMR: 全部の GameObject の更新が終わった後
    SceneEnd->>Anim: LateUpdateRuntime()（全コンポーネントに声をかける）
    Anim->>IK: 頼みを選び、相対の目標をワールドへ直す
    loop GetPoseModifierOrder の小さい順（腕 → 顔）
        Anim->>IK: ModifyPose(context)
    end
    Anim->>Anim: 完成した姿勢と PoseRecord（現在のクリップと時刻）を記録
    SMR->>Anim: 完成した姿勢を読む
    SMR->>SMR: スキニング → 影・本体
```

- 判定（更新順40）が読むのは、**前のフレームの末尾で完成させた姿勢**です。C-4 の前（Renderer が描画の直前に姿勢を作る）も後も同じなので、C-4 で判定の結果は変わりません。
- 1フレームを2回の更新に分けても、姿勢は1フレームに1回しか作られません。2回目の更新では新しい組が無いので調べません。

## 2. 実装する順番

### 2.1 順番を決めた考え方

「あなたが git の履歴を上から読んで、何が・なぜ変わったかを追える」ことを一番に考えて並べました。

| 決まり | 中身 | 追うときに助かること |
|---|---|---|
| 1つのコミットに1つの話 | コミットの1行目にやったことを書き、本文に工程番号を書く（例：1行目は `WeaponHitbox を足す（表示だけ）`、本文に `A-5`） | git の履歴とこの文書の2.3の表が1対1で対応する |
| 足す → つなぐ の2段にする | 新しいクラスは、まず**どこからも使われない形でテストと一緒に足し**、次のコミットで今の処理につなぐ | 足すコミットの差分は新しいファイルだけ。つなぐコミットの差分は数行で、挙動の変わる所がはっきりする |
| 移すと変えるを分ける | 置き場所を移すコミットでは結果を変えない（0の記録と比べる）。挙動を変えるコミットは小さくする | 「どこで遊びが変わったか」が1つのコミットに絞れる。良くなかったら、そのコミットだけ戻せる |
| 遊んで分かる成果を先に | Warden の攻撃（A・B）を最初に作る | 早い段階で遊んで確かめられ、その後の大きな整理（C〜E）の前に一度区切りが付く |
| 話のまとまりごとに並べる | 「攻撃を直す → 中を整理する → プレイヤーの手 → 作る道具 → 片付け」の順 | 今どの話をしているかが分かり、間に別の話が挟まらない |
| ファイルの大移動はコードと混ぜない | アセットのフォルダ分け（H）は、ファイルを移すだけのコミットにする | 差分がリネームだけになり、コードの差分が埋もれない |
| どのコミットでもビルドとテストが通る | Debug と Release の x64。既に失敗しているテストは、0で記録した失敗と同じかを比べる | どのコミットに戻っても動くので、途中で「ここまでの状態」を遊んで確かめられる |

コミットの**種類**を次の言葉で表します（2.3の表の「種類」の列）。

| 種類 | 意味 | 遊びは変わるか |
|---|---|---|
| 足す | 新しいクラス・欄・入口を足すだけ。まだどこからも使わない、または表示だけ | 変わらない |
| 移す | 役割の置き場所を替える。結果は0の記録と同じ | 変わらない |
| 変える | ゲームの挙動を変える | **変わる** |
| データ | シーン・Prefab の JSON、`.events.json`、`.rig.json`、アセットのファイルだけ | 物による |
| 消す | 使わなくなった物を消す | 変わらない |
| 確認 | コミットしない作業（絵を書き出して見る、一覧を作ってユーザーが確かめる） | — |

### 2.2 フェーズの流れ

```mermaid
flowchart LR
    S0["0<br/>基準の記録"]
    subgraph Story1["① Warden の攻撃を直す（遊んで分かる）"]
        PA["A<br/>鉈の当たり判定"] --> PB["B<br/>緩急と攻撃の終わり"]
    end
    subgraph Story2["② 中を整理する（遊びは変わらない）"]
        PC["C<br/>Animator・LateUpdate"] --> PD["D<br/>HumanoidRig"] --> PE["E<br/>LimbIK・LookAtIK"]
    end
    subgraph Story3["③ プレイヤーの手（最初の要望）"]
        PF["F<br/>両手で持つ・ライター"] --> PG["G<br/>瓶を投げる動き"]
    end
    subgraph Story4["④ 作る道具"]
        PH["H<br/>フォルダ分け"] --> PI["I<br/>プレビュー"]
    end
    S0 --> PA
    PB --> PC
    PE --> PF
    PG --> PH
    PI --> PJ["J<br/>使わないアセットの削除"]
```

### 2.3 コミットの一覧

「遊び・見た目」の列が「なし」のコミットは、ゲームを動かしても違いが無いはずのコミットです。違いが出たら、そのコミットに間違いがあります。

| 番号 | やること | 種類 | 遊び・見た目 | 確かめ方の要点 |
|---|---|---|---|---|
| **0** | 今の姿勢・イベント・攻撃・シーンの読み書き・失敗しているテストを記録する | 足す（テスト） | なし | 2回取って記録が揺れない |
| **A-1** | `SetModel` でスキンを作り直す印を立てる | 変える（不具合の修正） | モデルを替えた直後も新しいモデルの姿勢で描かれる | Edit でモデルを替える |
| **A-2** | イベントに長さ（`Duration`）を足し、`Hitbox` の区間を読み込み時に1回だけ検証する | 足す | なし | 今の5本の `.events.json` が読める。不正な値で警告（テスト） |
| **A-3** | 姿勢を作ったときのクリップと時刻（`PoseRecord`）を Renderer が記録する | 足す | なし | 記録と描いた姿勢が同じフレームの物（テスト） |
| **A-4** | イベント編集に区間の開始・終了フレームの欄と、タイムラインの帯を足す | 足す（エディター） | エディターに欄と帯が出る | tick ↔ 秒の往復（テスト） |
| **A-5** | `WeaponHitbox` を足し、攻撃中に鉈を調べてカプセルを描く。**ダメージにはつながない**。Warden に付ける | 足す＋データ | AI のデバッグ描画に鉈のカプセルが出る。当たり方は今のまま | カプセルが鉈について動く（区間が無いので灰色） |
| **A-6** | 攻撃のクリップの `.events.json` に `Hitbox` の区間を入れる | データ | カプセルが区間の間だけ赤くなる | A-4 の帯と A-5 のカプセルを見ながら区間を決める |
| **A-7** | 攻撃に入るとき1回だけプレイヤーの方を向き、振っている間は向きを固定する | **変える** | **Warden が攻撃の前にこちらを向く** | 追跡の経路と違う向きからの攻撃・空振りの後の次の攻撃 |
| **A-8** | 鉈の判定をダメージにつなぎ、円柱の命中と `TryHit` を消す | **変える** | **背中側にいれば斬られない** | 正面・背後・壁越し・1回だけ・時間の倍率2 |
| **A-9** | 家具を壊す攻撃も鉈の区間で判定し、`HitTiming` と `TryBreakTarget` を消す | **変える**＋データ | **家具も鉈が当たった時に壊れる** | 時間の倍率・床の机・消えた机・壁越し |
| **B-1** | `TimeCurve`（単調な折れ線）をテスト付きで足す | 足す | なし | 評価・逆評価・検証（テスト） |
| **B-2** | `.events.json` の `TimeCurve` の読み書きと、`AnimationBlender` がカーブを通す処理 | 足す | なし（カーブが無ければ等速） | 0の記録と同じ。カーブ付きのテスト用データで動く |
| **B-3** | 攻撃の終わりを「描いた姿勢がクリップの終わりに着いた」に替え、`AttackDuration` を消す | **変える**＋データ | **振り終わりと追跡へ戻る時刻がそろう** | 速度を変えても途中で切れない・止まって待たない |
| **B-4** | 攻撃のクリップに緩急を入れる（採用）。仮のカーブを入れて止まり、ユーザーが遊んで値を直す | **変える**＋データ | **振りかぶりでためて、振り下ろしが速くなる** | 当たる区間も動きと一緒に動く・攻撃の終わりで切れない |
| **C-1** | 全員の更新の後の入口 `LateUpdateRuntime`・`LateUpdateEditor` を足す（Component・GameObject・Scene） | 足す | なし（使う物がまだ無い） | 呼ばれる順・非表示や無効では呼ばれない（テスト） |
| **C-2** | `Animator` を足して再生を移す。Renderer の再生の関数は `Animator` へ委譲する。6ファイルの JSON を直す | 移す＋データ | なし | 姿勢・イベントが記録と同じ。読む → 保存 → 読む |
| **C-3** | `AnimationEventSound` を足し、イベントの通知を `Animator` へ移す。Warden の JSON を直す | 移す＋データ | なし（同じ瞬間の音と足音の順だけ変わる） | 音が1回だけ鳴る。付いていなければ鳴らない |
| **C-4a** | 姿勢を求める処理と、今の腕の IK・顔向けのコードを中身を変えずに `Animator` へ移す。呼ぶ時期は今と同じ（描画の直前） | 移す | なし | 姿勢の行列が記録と同じ |
| **C-4b** | 姿勢を作る時期を `LateUpdate` へ移す。以下はその後の形：`Animator` が `LateUpdate` で完成した姿勢と `PoseRecord` を作る。今の腕の IK と顔向けのコードは**中身を変えずに**仮に `Animator` へ移す。Renderer は読むだけにする。`WeaponHitbox` の読み先を `Animator` へ | 移す | なし（Renderer を無効にしても鉈の判定が動くようになる） | 姿勢の行列が記録と同じ。影と本体で姿勢を2回作らない |
| **C-5** | ゲーム側の呼び出しを `Animator` へ替え、Renderer の委譲を消す | 消す | なし | Renderer の行数が減る |
| **D-1** | `HumanoidRig`（役割 → 骨の名前・推測・読み書き）をテスト付きで足す | 足す | なし | Warden と Captive の推測（テスト） |
| **D-2** | モデルと一緒に `.rig.json` を読み、Inspector に役割の欄を出す。Warden と Captive の `.rig.json` を作る | 足す＋データ | Inspector に役割の欄が出る | 保存 → 読み込みの往復 |
| **E-1** | `IPoseModifier` と `LookAtIK` を足し、C-4 で仮に移した顔向けのコードと置き換える。Warden の JSON を直す | 移す（作り直し）＋データ | なし（顔向けは今と同じ） | `EnemyHeadVisionTests`。記録と同じ |
| **E-2** | `LimbIK`（腕1本・頼みと優先度）を足し、Warden の覗き込みを「持つ」の頼みへ替える。仮に移した腕の IK を消す。Warden の JSON を直す | 移す（作り直し）＋データ | なし（覗き込みは今と同じ） | 覗き込みが記録と同じ。頼みの優先度と切り替え（テスト） |
| F-0 | 一人称の絵を PNG に書き出し、カメラから見た手の位置（手先と持ち物が画面にちょうどよく収まる位置）と肘の曲がり方を決める | 確認 | — | 絵を見て、手の位置と向き、およびグリップポイントの目安を持ち物ごとに決める |
| **F-1** | 持ち物の Prefab とシーンの持ち物に、グリップポイントを示す子 `Grip` を足し、`ItemComponent` から参照する | 足す＋データ | なし（まだ使わない） | Prefab を置いても参照が切れない |
| **F-2** | Player に `LimbIK` を2つ付け、カメラから見た手の位置へ「持つ」を頼み、**完成した手に持ち物を持たせる**（12章）。手持ち時の大きさを調整する | **変える**＋データ | **手が持ち物を握る** | 届く範囲・肘・見上げ・見下ろし・しゃがみ・素早く上下を見る |
| **F-3** | ライターを左手専用にし、`ToggleLighter`（十字キーの上・L キー）と操作説明を足す | **変える** | **左手でライター、右手でバール** | 2個目を拾えない・スロットが満杯でも拾える・点けた瞬間にライターが手の中でずれない |
| F-4 | 欠番（持ち物は手について行くので、演出に手を取られても隠さない。12章） | — | — | — |
| F-5 | 欠番（設置と手持ちで大きさを別々に設定するため、`HeldScale` を残す。12章） | — | — | — |
| **F-6** | Blender のスクリプトで、プレイヤーのモデルの指に関節を足して書き出し直す | データ（モデル） | 手の見た目が崩れていないかをユーザーが確かめる（止まる） | 骨の数・今の骨の名前と位置・今のクリップの姿勢が同じ |
| **F-7** | `FingerCurl`（握る強さで指を曲げる姿勢の仕上げ）と指の役割を足し、持ち物ごとの握る強さで指を曲げる | **変える**＋データ | **持ち物を持つと指が閉じる** | 持ち替えで滑らかに変わる・何も持たなければ開く |
| **G-1** | `HandMotion`（キーと緩急で手の位置を求める計算）をテスト付きで足す | 足す | なし | 評価（テスト） |
| **G-2** | 瓶に投げる動きを持たせ、`PlayerInventory` が動きの途中で1回だけ `Use` を呼ぶ | **変える**＋データ | **瓶を投げる腕が動く** | 1回だけ投げる。取り消しの3つ |
| **H-1** | `AssetRegistry` の一覧をモデルとクリップに分け、読み込みの失敗を3つの原因に分けて出す | 変える（エディター） | まだ見た目は同じ（ファイルは `assets/Model` のまま） | 全シーンのキーが同じファイルに解決される |
| **H-2〜** | アセットをキャラ・家具のまとまりごとに `assets/Mesh`・`assets/Animation` へ移す（1まとまり1コミット） | 移す（ファイルだけ）＋データ | モデルの欄とクリップの欄が短くなっていく | 毎回、全キーの解決を比べる |
| **H-最後** | `assets/Model` の走査を外す | 消す | なし | 全シーンで警告が増えない |
| **I-1** | 最小のプレビュー（見る・再生・シーク・帯） | 足す（エディター） | プレビューのパネルが出る | シーンの画面と AI に影響しない |
| **I-2** | 編集中のコピー（`AnimationAssetEditSession`）を足し、イベントと区間の編集をプレビューへ移す。Inspector のイベント編集を消す | 移す（エディター） | 編集の場所が替わる | 保存するまで他のキャラに効かない |
| **I-3** | 役割（`HumanoidRig`）の編集をプレビューへ移す | 移す（エディター） | 同上 | 保存と読み込みの往復 |
| **I-4** | IK の試しをプレビューへ移し、Inspector の「Limb IK Preview」を消す | 移す（エディター） | 同上 | 試しがゲームに影響しない |
| **I-5** | 緩急カーブの編集をプレビューに足す | 足す（エディター） | カーブを見ながら直せる | イベントだけ保存してもカーブが消えない |
| J-1 | 削除の候補一覧を取り直し、ユーザーが確かめる | 確認 | — | 名前の検索以外の使われ方も調べる |
| **J-2** | 制作用ファイル（`.blend`・`.py`）を制作専用のフォルダへ移す | 移す（ファイルだけ） | なし | 書き出しスクリプトの相対パス |
| **J-3** | 使わないアセットを消す | 消す | なし | 全シーンと Prefab で警告が増えない |

遊びが変わるコミット（太字の「変える」）は **A-1・A-7・A-8・A-9・B-3・B-4・F-2・F-3・F-7・G-2** の10です（2026-12-04 に B-4 の採用と F-7 の追加が決まった）。F-6 はモデルの見た目を確かめるために止まります。遊んで「前の方が良かった」と思ったら、そのコミットを戻せば元に戻ります。

### 2.4 なぜこの順番か

「本当の依存」は、それが無いと作れない物です。「追いやすさ」は、依存が無くてもその順にした理由です。

| 並び | 本当の依存 | 追いやすさの理由 |
|---|---|---|
| 0 → A | 無い | A と B で攻撃の挙動を変え、C で姿勢を作る場所を変える。変える前の結果を数字で残さないと、「前と同じか」を比べられない |
| A の中（A-1 → A-9） | A-5 は A-2・A-3 を使う。A-6 の区間は A-4 の欄と A-5 の表示で決める。A-8・A-9 は A-6 の区間が無いと1回も当たらない | 遊びが変わるのは A-1・A-7・A-8・A-9。向き直り（A-7）を鉈の判定（A-8）より先に入れるのは、鉈で当たるようにした後の空振りが「向いていないせい」か「判定のせい」かを分けて確かめるため。家具（A-9）をプレイヤー（A-8）と別にするのは、どちらかだけを戻せるようにするため。A-8 の前に、A-5・A-6 で鉈のカプセルと区間を**画面で見て**確かめられる。A-8 の差分は「結果を渡す数行と、円柱の命中を消す行」だけになる |
| A → B | B-3 の「描いた姿勢がクリップの終わりに着いたか」は `WeaponHitbox`（A-5）が答える | 攻撃の話をここで終わらせ、Warden の攻撃を一度通して遊んで確かめる |
| B → C | **無い**（C を先にしても作れる） | C は大きな移動。挙動を変える B を先に済ませておけば、C の間は「結果が変わらない」ことだけを確かめればよい。B のコードは `AnimationBlender`・`AnimationEventTable`・`WeaponHitbox` の中にあり、C は `AnimationBlender` を中身ごと `Animator` へ持って行くだけなので、B のコードを書き直さない |
| C の中（C-1 → C-5） | C-4 は C-1 の入口を使う | 入口（C-1）・再生（C-2）・音（C-3）・姿勢（C-4）・後片付け（C-5）を1つずつ移す。どれも「移す」なので、毎回0の記録と比べて同じなら次へ進める |
| C → D | D-2 で `.rig.json` を `Animator` へ渡す所は C-4 で出来る | D-1 は `System` の新しいクラスなので、いつ作ってもよい。IK（E）の直前に置き、役割の表を作ったらすぐ使う |
| C・D → E | IK を掛けるのは `Animator`（C-4）。骨は役割の表から引く（D） | C-4 では今の IK のコードを**移すだけ**、E では**作り直すだけ**にした。移すと作り直すを同じコミットでやると、差分で「移したせいで変わったのか、作り直したせいで変わったのか」が分からなくなるため |
| E → F | 両手の `LimbIK` と頼みの仕組み | Warden の覗き込みが今と同じに動くことを E で確かめてから、プレイヤーに使う |
| F → G | 右腕に「使う」の頼みを出す仕組み、F-2 の「完成した手に持ち物を持たせる」処理 | 「持つ」が出来てから「使う」 |
| G → H | **無い** | 最初の要望（手）を遊べる形で先に終える。H はファイルの大移動なので、コードの変更が落ち着いてからまとめて行い、移動とコードの差分を混ぜない |
| H → I | プレビューでモデルとクリップを選ぶ欄は、H で分けた一覧を使う。I-3 は D、I-5 は B を使う | 編集の場所を1つずつ移し（I-2〜I-4）、移すたびに Inspector の古い編集を消す |
| I → J | 削除は、フォルダを分け（H）、使うアセットが確定してから | 戻すのが面倒な変更を、最後に独立した1つの変更にする |

**提案書の順番から変えた所**

| 変えた所 | 提案書・前の版 | この文書 | 理由 |
|---|---|---|---|
| 緩急と攻撃の終わり（B）の位置 | `Animator` の後 | `Animator` の前 | 攻撃の話を続けて終わらせるため。カーブは `AnimationBlender` に入るので、`Animator` が無くても作れる |
| フォルダ分け（H）の位置 | 最初の方 | 手の後 | 遊びに効かない大移動を、コードの変更と離すため。フォルダ分けに依存するのはプレビュー（I）と削除（J）だけ |
| 今の IK のコードの扱い | 段階3で Renderer に残し、段階5で消す | C-4 で中身を変えずに `Animator` へ移し、E で作り直して消す | C-4 で Renderer を「読むだけ」にするには、姿勢を書き換える IK も `Animator` 側に要る。移すと作り直すを分けるため |

### 2.5 変更の追い方

- コミットメッセージの1行目にやったことを書きます。本文の1行目に工程番号（例は `F-6`）を書き、続けて「なぜ」を1〜3行書きます。直前の工程番号は `git log -1 --format=%B` で確認します。
- 各フェーズの終わりに、そのフェーズで変わった所を短くまとめて報告します（足したクラス・消したクラス・遊びの変化・直した JSON）。
- 「移す」コミットでは、記録との比較の結果（同じだったか）を報告に書きます。
- 遊びが変わるコミットの後は、ユーザーに遊んで確かめてもらってから次へ進みます。
- 実装は Codex が行います。上の報告は Codex が各コミットの後に書きます。

## 3. フェーズごとの仕様と設計

**11章（レビューを受けて足した決まり）は、この章の本文より優先します。** 実装するコミットの節を読んだら、11章の同じコミットの行も必ず読んでください。

各フェーズは「このフェーズのコミット → なぜ必要か → 仕様 → 設計 → 直す JSON → 確かめること → 作らないこと」の順に書きます。設計に出す C++ は形を示すための下書きで、名前は AGENTS.md の命名規約に合わせています（クラス・関数は Pascal、メンバは `m`＋Pascal、構造体のフィールドは camel、定数は Pascal、enum は `enum class`）。

---

### フェーズ0　基準の記録

**なぜ必要か**
A-8 で攻撃の当たり方を、B-3 で攻撃の終わり方を、C-4 で姿勢を作る場所を変えます。変える前の結果を数字で残しておかないと、「前と同じか」「わざと変えた所だけが変わったか」を比べられません。

**仕様**
基準 `f37ff4ca` で次を記録し、テストのランナーから読める形（期待値のファイルかテストの定数）で残します。

| 記録する物 | 中身 | 後で比べるコミット |
|---|---|---|
| 姿勢の行列 | Warden・Captive の決まったクリップ・時刻での、全骨のモデル空間の行列 | B-2（等速）・C・E |
| 点のイベント | 決まった再生（速度・フェード・ループ）で通過したイベントの名前・時刻・順番 | B-2・C |
| 今の攻撃 | 攻撃の始まる距離、命中した時刻、机の破壊、追跡へ戻った時刻 | A-8（机）・B-3（終了） |
| 旧シーンと Prefab | AlphaScene・NPCTestScene・DebugScene・ParticleScene・CivilianWomanPrefab を読み込み → 保存した結果 | C・E・F |
| 既に失敗しているテスト | 失敗するテストの名前と内容（2026-12-02 時点で59本中12本） | 毎コミット |
| 起動 | Debug と Release の x64 で、タイトル → ロード → AlphaScene の最初の描画 | 毎コミット |

**確かめること**：同じ基準で2回取って、記録が揺れない（乱数・時刻に依存しない）こと。

**取り直し**：B-3 で攻撃の終わりの時刻はわざと変わるので、B-3 の後に「今の攻撃」の行だけを取り直し、C 以降はその記録と比べる。姿勢・イベント・シーンの記録は、緩急カーブが無ければ変わらないので取り直さない。

---

### フェーズA　鉈の当たり判定

**このフェーズのコミット**

| 番号 | やること | 種類 | 書いてある節 |
|---|---|---|---|
| A-1 | `SetModel` でスキンを作り直す印を立てる | 変える（不具合の修正） | A-1〜A-3 |
| A-2 | イベントの長さ（`Duration`）の読み書きと、`Hitbox` の区間の検証 | 足す | A-1〜A-3 |
| A-3 | `PoseRecord` の記録 | 足す | A-1〜A-3 |
| A-4 | 区間の数字の欄とタイムラインの帯 | 足す（エディター） | A-4 |
| A-5 | `WeaponHitbox` を足し、攻撃中に調べてカプセルを描く（ダメージにつながない） | 足す＋データ | A-5〜A-9 |
| A-6 | 攻撃のクリップの `Hitbox` の区間 | データ | A-5〜A-9 |
| A-7 | 攻撃に入るとき1回だけプレイヤーの方を向き、振っている間は向きを固定する | 変える | A-5〜A-9 |
| A-8 | 鉈の判定をプレイヤーへのダメージにつなぎ、円柱の命中と `TryHit` を消す | 変える | A-5〜A-9 |
| A-9 | 家具を壊す攻撃も鉈の区間で判定し、`HitTiming` と `TryBreakTarget` を消す | 変える | A-5〜A-9 |

**フェーズの終わりにできること**：Warden の鉈が実際に通った所だけで当たり、背中側に回り込めば避けられる。当たる範囲を AI のデバッグ描画で見ながら、エディターで区間を調整できる。

#### A-1〜A-3　区間の読み書き・姿勢の時刻の記録・`SetModel` の印

**なぜ必要か**
- 鉈の当たり判定は「クリップの40〜52フレーム目の間だけ当たる」のような**区間**で決めます。今のイベントは1瞬の印しか持てません（[AnimationEvent.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h) の `time` だけ）。
  - 1瞬の印を「開始」「終了」の2つ置く方法は、片方を消し忘れる・順番が逆になる・終了の前に別のクリップへ切り替わると開始しっぱなしになる、といった間違いが起きやすいので採りません。
- 鉈の位置は「前のフレームで描いた姿勢」から取ります。一方、Renderer が今持っている時刻は「更新順0で進んだ後の、今のフレームの時刻」です。そのまま組み合わせると、**鉈の位置は1フレーム前、区間の判定は今のフレーム**になり、区間と鉈の形が食い違います。そこで、姿勢を作ったときの時刻を姿勢と一緒に記録します。
- `SetModel` はスキンを作り直す印を立てません（[SkeletalMeshRenderer.cpp:148](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L148)）。モデルを替えた直後に古いモデルの姿勢が残ると、鉈の骨の位置を古い姿勢から読んでしまいます。

**仕様：区間**

| 項目 | 決まり |
|---|---|
| 持つ値 | 開始の時刻（今の `time`）と長さ（新しい `duration`）。長さ0なら今までどおりの点のイベント |
| 範囲 | `[開始, 開始＋長さ)`。開始を含み、終了を含まない。2つの区間をすき間なく並べたとき、境目のフレームが両方に入らないようにするため |
| 単位 | 保存はクリップの中の**秒**。画面の欄は整数の **tick**（クリップの `ticksPerSecond` から換算。60 と決め打ちしない） |
| 保存のキー | `.events.json` の各イベントに `Duration`。キーが無ければ長さ0として読む（今ある5本のファイルはそのまま読める） |
| 名前 | `Hitbox` の1つだけ。名前は読み込むときに1回だけ比べ、攻撃の処理に文字列の比較を散らさない |
| 使えるクリップ | ループしないクリップだけ。ループする再生で区間を見つけたら使わずに警告（継ぎ目の扱いを作らないため） |
| 連続攻撃 | 1回の振りに `Hitbox` を1区間設定する。`WeaponHitbox` が区間内のポーズで刃との接触を調べ、`EnemyAttack` が各区間で1回だけダメージを与える |
| 不正な値 | 時刻や長さが不正なイベント、クリップからはみ出すイベントは除外する。長さ0の `Hitbox` や区間の重なりがあれば、そのクリップの武器判定を無効にする |

```json
{
  "Events": [
    { "Time": 0.6667, "Duration": 0.2, "Name": "Hitbox", "StringParameter": "", "FloatParameter": 0.0, "IntParameter": 0, "AlwaysFire": false },
    { "Time": 1.0667, "Name": "Chop", "StringParameter": "", "FloatParameter": 0.0, "IntParameter": 0, "AlwaysFire": false }
  ]
}
```

（`Duration` 以外のキーは今の `AnimationEvent.cpp` の読み書きと同じです。`Duration` は長さ0のイベントでは書かず、今のファイルとの差分を小さくします。）

**仕様：姿勢の時刻の記録**
- 姿勢を作るとき（今は `UpdateSkin`）に、現在のクリップの時刻・重み・ループの有無を記録する。クロスフェード中は切り替え先の1件を記録する。
- 記録には、作るたびに1つずつ増える**通し番号**を付ける。読む側は「前回読んだ番号と違えば新しい姿勢」と判断する。
- モデルを替えた・姿勢がまだ一度も作られていないときは、記録を空にする（姿勢が無い）。

**仕様：`SetModel` の印**
- モデルを替えたら、スキンを作り直す印を立て、上の記録を空にする。Edit・Pause 中でも次の描画で新しいモデルの姿勢が作られる。

**設計**

```cpp
// AnimationEvent.h（足す物）
struct AnimationEvent
{
	float time = 0.0f;
	float duration = 0.0f;	///< 区間の長さ（秒）。0なら点のイベント
	// …今のフィールドはそのまま
	bool IsRange() const { return duration > 0.0f; }
};

/// 鉈などの当たり判定を有効にする区間の名前
inline constexpr const char* HitboxEventName = "Hitbox";

/** @brief クリップの中の時刻の区間。[start, end) の半開区間（秒） */
struct AnimationTimeRange
{
	float start = 0.0f;
	float end = 0.0f;
};

class AnimationEventTable
{
public:
	// …今の関数はそのまま
	/** @return 読み込み・編集のたびに検証して求めた Hitbox の区間。無い・不正なら空 */
	const std::optional<AnimationTimeRange>& GetHitboxRange() const { return mHitboxRange; }
private:
	/**
	 * @brief イベント一覧から Hitbox の区間を1回だけ探し、検証して覚える
	 * @param clipDurationSeconds 区間がはみ出していないか調べるためのクリップの長さ
	 */
	void RebuildHitboxRange(float clipDurationSeconds);
	std::optional<AnimationTimeRange> mHitboxRange;
};
```

```cpp
// System/Mesh/Model/PoseRecord.h（新しい小さなヘッダー）
/** @brief 姿勢を作った時点の現在のクリップの情報 */
struct PosedClipTime
{
	// クリップへのポインタは持たない。前のフレームの記録を読む間にクリップが読み直されても安全なように、要る値だけを写す。
	std::string clipKey;
	float clipDuration = 0.0f;								///< クリップの長さ（秒）
	std::optional<AnimationTimeRange> hitboxRange;			///< そのクリップの Hitbox の区間（検証済み）
	float clipTime = 0.0f;	///< その姿勢を作ったときのクリップの中の秒（B-2 からはカーブを通した後）
	float weight = 0.0f;
	bool isLooping = false;
	bool hasReachedEnd = false;	///< ループしないクリップが自然な再生で終わりに着いた。シークでは立てない
};

/** @brief 姿勢を作るたびに記録する、どのクリップの何秒目から作った姿勢か */
struct PoseRecord
{
	std::uint64_t serial = 0;	///< 作るたびに増える番号。0は「まだ姿勢が無い」。記録を空にしても番号は巻き戻さない
	std::uint64_t continuityId = 0;	///< シーク・モデルの差し替え・再生の止め直しで増える。違えば前の記録と補間でつながない
	DirectX::SimpleMath::Matrix modelToWorld;	///< 姿勢を作ったときの GetGlobalInverse() * GetRenderWorldMatrix()
	std::optional<PosedClipTime> currentClipTime;  ///< クリップがない姿勢は空
};
```

- `SkeletalMeshRenderer` に `const PoseRecord& GetPoseRecord() const` を足す。`UpdateSkin` の最後で `AnimationBlender::GetClip()`・`GetTime()` から埋める。
- 鉈の行列は今の `TryGetNodeWorldMatrix` で読む。`PoseRecord` と行列は、どちらも同じ `UpdateSkin` で作られ、ゲームの更新中には書き換わらないので、同じ更新の中で続けて読めば同じフレームの組になる。
- **A-2・A-3 ではゲームの今の呼び出しにつながない**（何も挙動を変えない）。A-1 だけが挙動を変える（モデルを替えた直後の描画が正しくなる）。

**確かめること**
- 今の5つの `.events.json` がそのまま読め、保存し直しても `Duration` の無いイベントは点のまま。
- `Duration` が負・数でない・はみ出し・`Hitbox` が2つ → 警告して区間が空。
- 記録した時刻と描いた姿勢が同じフレームの物（姿勢を作った直後に時刻を進めても、記録は変わらない）。
- モデルを替えたら記録が空になり、次の描画で新しいモデルの姿勢が作られる。

#### A-4　区間の数字の欄とタイムラインの帯

**なぜ必要か**
区間の値（何フレーム目から何フレーム目まで当たるか）は、動きを見ながら決めます。JSON を手で書いて起動し直すのでは、合わせるのに時間がかかります。今のイベント編集の画面（`AnimationEventEditor`）に最小限を足して、A-6 で区間を決められるようにします。

**仕様**
- イベントの行に「開始フレーム」「終了フレーム」の整数の欄を足す。終了フレームは区間に**含まない**最初のフレーム（`[開始, 終了)`）。
- 欄の値は tick で、保存は秒：`秒 = tick ÷ ticksPerSecond`、`tick = round(秒 × ticksPerSecond)`。攻撃のクリップは 150 tick・60 tick/秒なので、64/60秒は 64 tick。
- タイムラインの上に区間を横長の帯で描く。帯は秒から描き、右端は終了の時刻（含まない側）。
- 帯の中をシークすると、その瞬間の鉈のカプセルを描く。表示だけで、シークで命中は起きない。
- 帯をドラッグして動かすのは後の版（作らない）。

**設計**
- `AnimationEventEditor` に「区間の行」の描き方を足す。tick と秒の換算は、`AnimationClip` の `ticksPerSecond` を使う小さな関数2つにして、テストで往復を確かめる。

```cpp
/**
 * @brief クリップの秒を、画面に出す整数の tick へ丸める
 * @param seconds クリップの中の秒
 * @param clip 換算に使う ticksPerSecond を持つクリップ
 * @return 四捨五入した tick
 */
int SecondsToTick(float seconds, const AnimationClip& clip);
/** @brief 画面で入れた tick を、保存するクリップの秒へ直す */
float TickToSeconds(int tick, const AnimationClip& clip);
```

**確かめること**：秒 → tick → 秒の往復で値が変わらない（tick の境目ちょうどの値も）、帯の右端が終了の時刻、同じ時刻に点のイベントと区間があっても両方表示される。

#### A-5〜A-9　`WeaponHitbox` と、円柱の命中の入れ替え

**なぜ必要か**
今の当たり判定は、足元を中心にした円柱（水平の距離が AlphaScene では約 11.4、足元の高さの差 15 以内）の中にいるかを、攻撃に入ってから64/60秒の1瞬だけ調べています（[StateAttack.cpp:45](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L45)）。
- 円柱は向きを見ないので、**Warden の背中側にいても斬られる**。プレイヤーには理不尽に感じられる。
- 鉈が実際に通った所と、当たる範囲が関係していない。
- 判定が見えないので、調整できない。

**仕様：役割の分け方**
1つのクラスに「当たったか」「ダメージ」「攻撃の始まりと終わり」を全部持たせると、物を壊す攻撃や、将来のプレイヤーの武器に使い回せなくなるため、3つに分けます。

| クラス | 受け持つこと | 受け持たないこと |
|---|---|---|
| `WeaponHitbox`（新） | 前のフレームの姿勢から鉈の位置と時刻の組を受け取り、時刻が区間に重なった分だけ、鉈のカプセルが相手のカプセルと重なったかを調べる。**再生元を見るのはここだけ** | ダメージ・回数・誰を狙うか |
| `EnemyAttack`（今ある） | 重なった点を受けて、壁越しでないかを確かめ、1回の振りにつき1回だけダメージを与える（A-8）。家具なら壁越しでないかを確かめて壊す（A-9） | いつ調べるか |
| `StateAttack`（今ある） | 攻撃を始める。攻撃に入るたびに振りの印を戻す。毎回の更新で `WeaponHitbox` に調べさせ、結果を `EnemyAttack` に渡す。終わったら追跡へ戻る | 当たったかどうかの計算 |

提案書の図では `WeaponHitbox` が `EnemyAttack` へ直接結果を渡していましたが、この文書では **`StateAttack` が仲立ちする**形にします。`WeaponHitbox` が `EnemyAttack` を知らなければ、プレイヤーの武器など別のダメージの係とも組み合わせられるためです。

**仕様：鉈の形**
- 鉈の骨（`prop_cleaver`）に沿ったカプセル。骨から見た刃元と刃先の位置・半径を Inspector で調整し、保存する。
- 骨の名前は Inspector に打つ（B4 は許容）。骨が見つからないときは、ログと Inspector に警告を出し、調べない。

**仕様：判定の仕方**
`WeaponHitbox` は前回受け取った組（鉈の行列と攻撃のクリップの時刻）を覚えておき、新しい組が来たら次のように調べます。

1. `PoseRecord` に記録した現在のクリップに `Hitbox` の区間があるか確認する。攻撃のクリップ名を `WeaponHitbox` に打たなくて済むように、区間を持っているかで見分ける。
2. 前回の時刻から今回の時刻までの範囲と、区間 `[開始, 終了)` が重なった範囲を求める。重ならなければ調べない。
3. 重なった範囲の中で、前回と今回の鉈の姿勢を補間して数か所調べる。位置は直線、向きは球面線形補間でつなぐ。
4. 調べる数は、刃元と刃先それぞれの移動距離とカプセルの半径から決める（`移動距離 ÷ 半径` を切り上げ）。少なくとも1か所、上限（既定16）を置き、上限に達したら警告する。半径より大きく飛ぶと、間をすり抜けるため。
5. 相手は、渡された GameObject 自身のコライダー。`CapsuleCollider` は `CollisionMath::CapsuleOverlapsCapsule`（[CollisionMath.h:51](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.h#L51)）、`BoxCollider` は `CollisionMath::CapsuleOverlapsBox`（[CollisionMath.h:90](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.h#L90)）を直接使う。プレイヤーは移動用の `CapsuleCollider`（`PlayerMover` が使う物と同じ。しゃがみも含めた今のカプセル）、家具の机は `BoxCollider`。`MeshCollider` などほかの形は調べずに警告する。
6. 鉈の位置は、`PoseRecord` に記録した `modelToWorld`（姿勢を作ったときの体の位置と向き）で求める。今の `TryGetNodeWorldMatrix` は**今の**体の変換を掛けるので、体が回っている最中に前後の組を結ぶと、描いた鉈と違う弧をなぞるため。頭や火花が使う `TryGetNodeWorldMatrix` の意味は変えない。
7. 重なりは、補間した各時刻の候補を**時刻の順に**返す（上限は調べる数と同じ）。最初の候補が壁越しで捨てられても、同じフレームの後の候補で当てられるようにするため。

レイヤーで相手を絞らない理由：AlphaScene では Player と壁が同じ Layer 1 にあり、`Physics::OverlapCollider` は結果を1つしか返さず、相手を絞る引数も無いため（[Physics.h:146](../DirectXFrameworkVer2/Source/System/Physics/Physics.h#L146)）。

例：区間が `[40, 52)` フレーム。

| 前回 → 今回の姿勢の時刻 | 調べる範囲 |
|---|---|
| 30 → 35 | なし（区間より前） |
| 39 → 45 | 40 → 45 |
| 45 → 50 | 45 → 50 |
| 39 → 53（1回で丸ごと通過） | 40 → 52 の手前 |

```mermaid
flowchart TD
    A["SweepAgainst(相手)"] --> B{"PoseRecord に<br/>姿勢がある?"}
    B -- "無い（描かれる前・モデル差し替え直後）" --> R1["前回の組を捨てる<br/>調べない"]
    B -- ある --> C{"通し番号が<br/>前回と違う?"}
    C -- "同じ（1フレーム2回目の更新）" --> N["調べない"]
    C -- 違う --> D{"現在のクリップに<br/>Hitbox の区間がある?"}
    D -- 無い --> W["警告（1回の振りに1回）<br/>前回の組を捨てる"]
    D -- ある --> E{"前回の組がある?"}
    E -- 無い --> S["今回の組を覚えて終わり"]
    E -- ある --> F{"時刻の進み"}
    F -- "同じ（速度0・Pause）" --> S
    F -- "戻った（最初から流れ直した）" --> S
    F -- 進んだ --> G{"[前回, 今回) と<br/>区間が重なる?"}
    G -- 重ならない --> S
    G -- 重なる --> H["重なった範囲で鉈を補間し<br/>カプセル同士の重なりを調べる"]
    H --> S
```

**仕様：調べない場面と、組を捨てる場面**

| 場面 | 扱い | なぜ |
|---|---|---|
| 新しい組が来ていない | 調べない | 時間の倍率で1フレームを数回の更新に分けたとき、姿勢は1フレームに1回しか作られない。同じ組で2回調べると、同じ区間を2回数える |
| 時刻が進んでいない | 調べない | 速度0・エディターの Pause。動いていない鉈で当て続けない |
| 時刻が戻った | 前回の組を捨て、今回の組から新しい振りとして始める | 攻撃のクリップが最初から流れ直した。戻った範囲を調べると、終わり際から始めまでの存在しない弧を補間してしまう |
| 姿勢が無い | 前回の組を捨てる | 描かれる前・モデルを替えた直後。古いモデルの鉈と補間しない |
| 攻撃の状態を抜けた | `StateAttack::ExitState` が `ResetSwingSample()` を呼ぶ | 次の攻撃に前の振りの姿勢が混ざらないように |

**仕様：ダメージ**
- **壁越し対策**：Warden の胸の高さから重なった点まで光線を飛ばし、間に壁などがあれば当てない。今の `Physics::IsOccluded`（Warden 自身を除外・プレイヤーを遮る物にしない・手前の許容距離）を使う。
- **1回だけ当てる**：`EnemyAttack` が「この振りではもう当てた」を覚える。印は `StateAttack::EnterState` から戻す。連続攻撃を作らないので、攻撃に入るたびに1回の振りが始まる。
- **ダメージの入口**：重なり・壁越しの確認を済ませてから呼ぶ。今の `TryHit` は円柱の距離をもう一度調べるので使わない。新しい入口でも、相手が生きているかは確かめる。
- **物を壊す攻撃（A-9、ユーザーが決定）**：プレイヤーへの攻撃と同じく、**`Hitbox` の区間の間だけ**、鉈のカプセルを狙った家具の `BoxCollider` と重ねて調べる。重なったら壁越しでないかを確かめ、`IBreakable::TryBreak` を呼ぶ。`HitTiming`（攻撃に入ってからの秒数）と `TryBreakTarget` の光線の確かめは消す。時間の倍率や緩急を変えても、当たる時間がクリップの動きと一緒に動くようにするため（`HitTiming` のままだと、B-3 でクリップの終わりに攻撃を終えるようにしたとき、倍率3では当てる前に攻撃が終わる）。
  - 家具を選ぶ処理（`FindBlockingBreakable` の光線）は今のまま。
  - 振りの種類（家具かプレイヤーか）は `EnterState` で決め、振りの途中で家具が消えても、同じ振りでプレイヤーへ切り替えない（今の「壊す物を狙っているときはプレイヤーを調べない」を保つ）。家具が消えたら、その振りは何にも当たらない。
- **向き直り（A-7、ユーザーが決定）**：攻撃に入るとき（`EnterState`）に1回だけ、プレイヤー（家具を狙う振りでは今と同じく狙った位置）の方へ水平に向き直る。振っている間は向きを変えない。追跡の経路の向きのまま止まって振ると、鉈がプレイヤーを通らず空振りを繰り返すため（円柱の命中では隠れていた）。振りの間は固定するので、回り込めば避けられる。
- **攻撃を始める条件**：今の円柱（`IsTargetInRange`）のまま。当たるかどうかだけを鉈で決める。

**仕様：入れ替え（スイッチは作らない）**
- 5つのコミットに分けて入れ替える。挙動が変わるのは A-7・A-8・A-9。

| コミット | すること | 遊び |
|---|---|---|
| A-5 | `WeaponHitbox` を足し、`StateAttack` が攻撃中に `SweepAgainst` を呼ぶ。結果は**捨てる**（ダメージにつながない）。デバッグ描画で調べたカプセルが見える | 今のまま（円柱で当たる） |
| A-6 | 攻撃のクリップ `Warden_Player_Overhead_v26` の `.events.json` に `Hitbox` の区間を入れる。A-4 の帯と A-5 のカプセルを見ながら値を決める | 今のまま（区間の間だけカプセルが赤くなる） |
| A-7 | `EnterState` でプレイヤーの方へ向き直る | **攻撃の前にこちらを向く**（当たり方は円柱のまま） |
| A-8 | プレイヤーを狙う振りの結果を `EnemyAttack::TryApplyWeaponHit` へ渡し、今の円柱の命中（`HitTiming` の1瞬に `TryHit` を呼ぶ所）と `TryHit` を消す | **鉈で当たる** |
| A-9 | 家具を狙う振りも `SweepAgainst(家具)` の結果を `EnemyAttack::TryApplyWeaponBreak` へ渡し、`HitTiming`・`TryBreakTarget` を消す | **家具も鉈が当たった時に壊れる** |

- A-5 で結果を捨てる形を先に入れるのは、ダメージを変える前に「鉈のカプセルがどこを通り、区間の間に何回調べるか」を画面で確かめるため。A-8 の差分は、結果を渡す数行と円柱の命中を消す行だけになる。
- 区間（A-6）を A-8 より前に入れるのは、区間が無いまま鉈の判定をダメージにつなぐと、Warden の攻撃が1回も当たらなくなるため。
- 新旧を切り替えるスイッチは作らない。遊んでみて前の方が良ければ、A-7・A-8・A-9 のうち該当するコミットを git で戻す（後のフェーズがそのコードに依存する前なら）。
- 区間が見つからないときは、その振りは当たらないものとし、警告する。

**仕様：表示**
AI カテゴリのデバッグ描画で、実際に調べたカプセルを描く。区間の外は灰色、区間の間は赤、当たった瞬間は緑。表示のために判定を走らせることはしない（表示の有無で結果が変わらないように）。

**設計**

```cpp
// Component/Enemy/WeaponHitbox.h
/** @brief 1回の調べで見つかった、武器のカプセルと相手の重なり */
struct WeaponHitResult
{
	DirectX::SimpleMath::Vector3 position;	///< 相手側の接触位置（ワールド）
	DirectX::SimpleMath::Vector3 normal;
};

/**
 * @brief 前のフレームに描いた武器の骨のカプセルを、クリップの Hitbox 区間に重なった時間だけ相手と重ねて調べる
 *
 * 姿勢は1フレーム遅れるが、姿勢とそのときのクリップの時刻を組で読むので、区間と武器の形は食い違わない。
 */
class WeaponHitbox : public Component
{
	DECLARE_COMPONENT(WeaponHitbox)
private:
	std::string mBoneName = "prop_cleaver";
	DirectX::SimpleMath::Vector3 mLocalBase;	//骨から見た刃元
	DirectX::SimpleMath::Vector3 mLocalTip;		//骨から見た刃先
	float mRadius = 0.5f;
	int mMaxSamples = 16;

	// 実行中だけの値（保存しない）
	std::uint64_t mLastSerial = 0;
	std::optional<SwingSample> mPreviousSample;	//前回の鉈の行列と攻撃のクリップの時刻
	bool mWasHitThisSample = false;				//表示の色分け用
public:
	/**
	 * @brief 新しい姿勢が来ていれば、区間に重なった時間だけ武器と相手のカプセルを重ねて調べる
	 * @param target 調べる相手。自身の CapsuleCollider と BoxCollider を調べる
	 * @return 重なった接触を時刻の順に並べた物。新しい姿勢が無い・区間の外・重ならない場合は空
	 */
	std::vector<WeaponHitResult> SweepAgainst(GameObject* target);
	/** @brief 覚えている前回の組を捨て、次の呼び出しを新しい振りの始まりにする */
	void ResetSwingSample();
};
```

- `SwingSample` は `WeaponHitbox` の private な入れ子の構造体（鉈の行列・クリップ・クリップの時刻）。メンバに持つので型はヘッダーに要るが、外からは使わせない。
- 姿勢の読み先（C-4 までは `SkeletalMeshRenderer`、C-4 からは `Animator`）は、**使うときに**同じ GameObject のコンポーネントから探す。生のポインタを持ち続けると、相手が先に削除されたときに消えたメモリを触るため。
- 補間とカプセルの組み立ては、`GameObject` を知らない純粋な関数（`System` 側）に分け、テストから直接呼べるようにする。

```cpp
// EnemyAttack.h（足す物）
/** @brief 新しい振りを始める。この振りでまだ当てていない状態に戻す */
void BeginSwing() { mHasHitThisSwing = false; }
/**
 * @brief 武器が重なった相手に、壁越しでなく、この振りでまだ当てていなければダメージを与える
 * @param target 重なった相手
 * @param hitPosition 重なった点。壁越しかを調べる光線の終点に使う
 * @return この呼び出しでダメージを与えた場合 true
 */
bool TryApplyWeaponHit(GameObject* target, const DirectX::SimpleMath::Vector3& hitPosition);
```

- `TryHit` は A-8 で、`TryBreakTarget` と `HitTiming`（値・Inspector・保存のキー）は A-9 で消す。`IsTargetInRange`（攻撃を始める条件）と `FindBlockingBreakable`（壊す物を選ぶ）は残す。テスト（`ParticleTests` の `TryHit`、`BreakableTableBehaviourTests` の時間）も同じコミットで新しい経路に直す。
- A-9 で `EnemyAttack` に `bool TryApplyWeaponBreak(GameObject* target, const DirectX::SimpleMath::Vector3& hitPosition)` を足す（壁越しの確認 → `IBreakable::TryBreak`、1回の振りに1回）。
- 胸の高さは、`EnemyAttack` に光線の始点の高さとして保存する値を足す（D の後は `HumanoidRig` の `Chest` を使ってもよい）。
- `EnemyAIContext` に `weaponHitbox` を足す（今の `enemyAttack`・`enemyMover` と同じ持ち方）。

```cpp
// StateAttack.cpp（A-9 の後の形。A-5 では SweepAgainst の結果を捨て、BeginSwing・向き直り・TryApply… はまだ無い）
void StateAttack::EnterState()
{
	// …今の処理（Stop など）
	// 振りの種類は入るときに決め、振りの途中で家具が消えてもプレイヤーへ切り替えない（A-9）
	mIsBreakSwing = !mContext->breakTarget.GetUUID().empty();
	// 追跡の経路の向きのまま振ると鉈が相手を通らないので、入るときに1回だけ相手へ向き直る。
	// 振っている間は向きを変えないので、回り込めば避けられる（A-7）
	const Vector3 enemyPosition = mContext->enemyMover->GetOwner()->GetTransform()->GetWorldPosition();
	const Vector3 aim = mIsBreakSwing ? mContext->breakAimPosition : player->GetTransform()->GetWorldPosition();
	mContext->enemyMover->LookAtDirection(aim - enemyPosition);
	mContext->enemyAttack->BeginSwing();		// A-8
	mContext->weaponHitbox->ResetSwingSample();	// A-5
}

void StateAttack::UpdateState(float deltaTime)
{
	// 振りの種類は EnterState で決めた mIsBreakSwing を使う。途中で家具が消えてもプレイヤーへ切り替えない
	GameObject* target = mIsBreakSwing ? mContext->breakTarget.Get() : player;
	for (const WeaponHitResult& hit : mContext->weaponHitbox->SweepAgainst(target))
	{
		// 最初の候補が壁越しでも、後の候補で当たれば当てる
		const bool applied = mIsBreakSwing
			? mContext->enemyAttack->TryApplyWeaponBreak(target, hit.position)	// A-9
			: mContext->enemyAttack->TryApplyWeaponHit(target, hit.position);	// A-8
		if (applied) break;
	}
	// 終了は B-3 まで今の AttackDuration のまま
}

void StateAttack::ExitState()
{
	// …今の処理（breakTarget を消す）
	mContext->weaponHitbox->ResetSwingSample();	// A-5
}
```

**直す JSON**
- A-5：AlphaScene・NPCTestScene・DebugScene の Warden に `WeaponHitbox` を足して保存し直す（骨の名前・刃元・刃先・半径）。
- A-6：`assets/Model/…/Warden_Player_Overhead_v26.events.json` を新しく作る（`Hitbox` の区間。値は A-4 の欄で動きを見ながら決める）。
- A-9：3つのシーンの Warden の `EnemyAttack` から `HitTiming` を消す。

**確かめること**
A-5・A-6：遊びが今と同じ（円柱で当たる）、カプセルが鉈について動き、区間の間だけ赤い。
A-8：正面で当たる、後ろで当たらない、壁越しで当たらない、1回の振りで1回だけ当たる、区間を1回の更新で丸ごと通過しても当たる、時間の倍率2（1フレームが2回の更新）と1で当たる回数が同じ、描かれる前・モデルの差し替え直後は当たらない、区間が無いときは当たらずに警告、シークでは当たらない、机の破壊が0の記録と同じ、遊んで手触りを確かめる（回り込めば避けられるようになる）。

**許容したことで残る弱点**

| 場面 | 起きること | 困ったら |
|---|---|---|
| フレームが大きく落ちた（30fps 以下など） | 2つの姿勢の間が開き、補間が鉈の弧の弦をなぞるので、弧の外側をかすめる当たりを外すことがある | 描画せずに◯秒目の骨を求める入口を足す（第5版 E1）。変えるのは `WeaponHitbox` の中だけ |
| プレイヤーが鉈の前を横切る | プレイヤーの位置は「その Warden の更新のときの位置」なので、当たりは近似 | 相手の前後の位置も合わせて調べる |
| Warden の `SkeletalMeshRenderer` を無効にした（C-4 より前） | 姿勢が作られないので当たらない | C-4 で `Animator` が姿勢を作るようになれば直る |
| 将来、カメラの外を描かない処理（カリング）を入れた | 「遅れは常に1フレーム」の前提が崩れる | 前提をコメントとテストに残し、カリングを入れるときに見直す |
| 振りの途中でイベントを保存した | その振りの途中から新しい区間になる。2回当たることは無い（1回も当たらないことはある） | 再生を始めたときの版を使う |

**作らないこと**：新旧のスイッチ、鉈で狙っていない家具まで壊す判定（相手を複数返す問い合わせが要る。狙った1つの家具だけを調べる）、帯のドラッグ、区間の開始・終了の通知。

---

### フェーズB　緩急カーブと攻撃の終了

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| B-1 | `TimeCurve` をテスト付きで足す（まだ使わない） | 足す |
| B-2 | `.events.json` の `TimeCurve` の読み書きと、`AnimationBlender` がカーブを通す処理。`PoseRecord` にカーブを通した後の秒を入れる | 足す（カーブが無ければ今と同じ） |
| B-3 | 攻撃の終わりを「描いた姿勢がクリップの終わりに着いた」に替える。`CanPlayAttack` と抜け道を足し、`AttackDuration` を値と JSON から消す | 変える＋データ |
| B-4（採用） | 攻撃のクリップに緩急を入れる。仮のカーブ（例：入力 0.6 で出力 0.35）を `Warden_Player_Overhead_v26.events.json` に書き、`Hitbox` の区間が振り下ろしに重なることを A-5 の表示で確かめて止まる。値はユーザーが遊んで直す | 変える＋データ |

**フェーズの終わりにできること**：攻撃の速さや緩急を変えても、振り終わった所で追跡へ戻る。クリップに緩急を書けば、Blender で作り直さずに「ためて速く振り下ろす」ができる。

**`Animator`（C）より前に作るので**：カーブは `AnimationBlender` の時間の進め方に入れます（`Animator` は C で `AnimationBlender` を中身ごと持って行くので、ここで入れたカーブもそのまま移ります）。攻撃のクリップの姿勢と時刻は、A-3 から Renderer が記録している `PoseRecord` で読みます。攻撃を始める前の確かめ（`CanPlayAttack`）は、C-5 までは Renderer の再生の値を、C-5 からは `Animator` を見ます。

**なぜ必要か**
- 再生は速度の倍率で一様に進むだけなので、「振りかぶりでためて、振り下ろしを速く」のような調整は Blender で作り直すしかない。
- `StateAttack` は自前の経過秒で、`AttackDuration`（2.5秒）に終わっています（[StateAttack.cpp:61](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp#L61)）。緩急や速度を変えると、クリップの終わりと状態の終わりがずれる（途中で切れる・止まった姿勢で待つ）。

**仕様：緩急カーブ**
- **形**：経過の進み具合（0〜1）をクリップの位相（0〜1）へ変える、単調に増える折れ線。両端は (0, 0) と (1, 1) に固定。キーが無ければ等速。
- **保存場所**：クリップの `.events.json` に任意の `TimeCurve` のキー。どこで再生しても同じ緩急になり、プレビューでイベントと並べて調整できる。カーブだけでイベントが無いファイルも `Events` は**空の配列で書く**。読むときは `Events` が無くても空として読む（今の読み込みは配列が必ずある前提のため。[AnimationEvent.cpp:43](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp#L43)）。
- **2度掛けしない**：トラックは「速度を掛けた、カーブを通す前の時刻」を持ち、前回と今回の時刻をそれぞれカーブでクリップの秒に変える。カーブを通した後の時刻を次の入力に使うと、カーブが2度掛かるため。
- **イベントと区間**：カーブを通した後のクリップの秒で判定する。振り下ろしを速くすれば、イベントも区間も動きと一緒に早く来る。`PoseRecord` に入れる時刻もカーブの後のクリップの秒。
- **端の扱い**：
  - カーブが平らな所（クリップの時間が止まる所）では、イベントは通過しない。
  - ループするクリップは、終わりと始まりの継ぎ目で範囲を2つに分けて扱う。
  - 「クリップの終わりに着いた」ことと、描画で止めておく位置は別に持つ。終わりの処理を毎フレーム繰り返さないため。
  - シークはカーブの後の位相で指定し、シークした位置ではイベントを起こさない。シークから自動の再生に戻るときは、折れ線を逆にたどって「カーブを通す前の時刻」を求める。平らな所で同じ位相になる入力が幅を持つときは、その幅の**始まり**を選ぶ（選び方が揺れると、戻った瞬間に表示が飛ぶため）。
  - クロスフェードはシミュレーションの秒のまま（クリップの速度に関係しない）。
- **入力の検証**：キーの入力は昇順で有限、出力は単調に増える、両端は 0 と 1。破っていれば警告して等速として使う。
- **今のイベントを保存してもカーブが消えない**：今の `Save` は JSON を作り直すので、カーブも一緒に書き出す。

```json
{
  "Events": [],
  "TimeCurve": { "Keys": [ { "Input": 0.0, "Output": 0.0 }, { "Input": 0.6, "Output": 0.35 }, { "Input": 1.0, "Output": 1.0 } ] }
}
```

```mermaid
flowchart LR
    T["シミュレーションの秒"] -->|"× 速度"| Raw["カーブの前の時刻<br/>（トラックが持つ）"]
    Raw -->|"÷ 長さ"| P["進み具合 0〜1"]
    P -->|"TimeCurve"| Ph["位相 0〜1"]
    Ph -->|"× 長さ"| C["クリップの秒"]
    C --> Pose["姿勢を求める"]
    C --> Ev["前回〜今回で<br/>イベント・区間を判定"]
    C --> Rec["PoseRecord に記録"]
```

**仕様：攻撃の終了**
- 攻撃の終了を、**描いた姿勢が攻撃のクリップの終わりに着いたとき**に替える（`AttackDuration` を使わなくなる）。
  - 「クリップの時刻が終わりに着いたとき」ではなく「描いた姿勢が着いたとき」にするのは、`WeaponHitbox` が1フレーム遅れて調べるため。時刻が着いた瞬間に追跡へ戻すと、最後のフレームの振りを調べずに終わる。
- **速度0以下なら攻撃を始めない**（警告する）。攻撃の再生速度は Inspector で0にでき、クリップの終わりで状態を終える作りでは、速度0だと攻撃から出られなくなるため。エディターの Pause とは別の扱い。
- **攻撃のクリップが見つからない・姿勢が作られていない**ときも、攻撃を始めずに追跡へ戻す。攻撃の状態に閉じ込められないようにするため。
- **物を壊す攻撃**：命中は A-9 からプレイヤーと同じ鉈の区間。終わりもプレイヤーへの攻撃と同じ「描いた姿勢がクリップの終わりに着いたとき」。終わりを読む前に、その姿勢までの区間を調べ終える（終わり際の命中を落とさない）。

```mermaid
stateDiagram-v2
    [*] --> Chase
    Chase --> Attack: 円柱の範囲内・攻撃の速度が正・クリップがある
    Chase --> Chase: 速度0以下・クリップが無い（警告）
    Attack --> Attack: 毎回の更新で鉈の判定
    Attack --> Chase: 描いた姿勢がクリップの終わりに着いた
    Attack --> Chase: 攻撃のクリップの姿勢が来ない（抜け道）
    note right of Attack
        EnterState で BeginSwing と ResetSwingSample
        ExitState で ResetSwingSample と breakTarget を消す
    end note
```

**設計**

```cpp
// System/Animation/TimeCurve.h
struct TimeCurveKey
{
	float input = 0.0f;		///< 経過の進み具合（0～1）
	float output = 0.0f;	///< クリップの位相（0～1）
};

/** @brief 経過の進み具合をクリップの位相へ変える単調な折れ線。キーが無ければ等速 */
class TimeCurve
{
public:
	/**
	 * @brief キーを検証してカーブを作る
	 * @param keys 両端が (0,0)・(1,1) で、入力が昇順・出力が単調に増えるキー
	 * @param error 検証に失敗した理由の出力先
	 * @return 検証に通ればカーブ、通らなければ空
	 */
	static std::optional<TimeCurve> Create(std::vector<TimeCurveKey> keys, std::string& error);
	float Evaluate(float progress) const;
	/** @brief 位相から進み具合を逆にたどる。平らな区間では、その幅の始まりを返す */
	float InverseEvaluate(float phase) const;
private:
	std::vector<TimeCurveKey> mKeys;
};
```

- `AnimationEventTable` に `std::optional<TimeCurve>` を足す（読み込み・保存は今のイベントと同じ1つのファイル）。
- `AnimationBlender` のトラックは今の `time` を「カーブの前の時刻」として持ち、姿勢・イベントに使うときだけクリップの秒へ変える関数を通す（B-2）。
- A-3 で Renderer が `PoseRecord` を埋めている所も、カーブを通した後のクリップの秒を入れるように直す（B-2）。`WeaponHitbox` の区間の判定が、描いた鉈の形と同じ時刻で行われるようにするため。
- 攻撃の終わりの判定は `WeaponHitbox` に足す（`StateAttack` は再生元を知らないまま）：

```cpp
/**
 * @brief 最後に読んだ姿勢で、Hitbox を持つ攻撃のクリップが終わりに着いているかを返す
 * @return 着いていれば true。攻撃のクリップの姿勢がまだ無いときは false
 */
bool HasSwingPoseReachedEnd() const;
/** @return 攻撃に入ってから、攻撃のクリップの姿勢が来ない時間が Inspector の値（既定0.5秒）を超えたら true */
bool IsSwingPoseMissing() const;
```

- 攻撃を始める前の確かめ（速度・クリップ）は、`EnemyAnimator` に `bool CanPlayAttack() const` を足し、`StateChase` が攻撃へ移る前に呼ぶ。

**直す JSON**：B-3 で AlphaScene・NPCTestScene・DebugScene の Warden の `EnemyAttack` から `AttackDuration` の値を消す（使わなくなるため）。攻撃のクリップの `.events.json` に緩急を足すのは B-4（採用。仮のカーブで止まり、値はユーザーが遊んで直す）。

**確かめること**
- B-1・B-2：キーが無いとき0の記録と同じ（等速）、カーブの境目と終わり、平らな所でイベントが通過しない、ループの継ぎ目、シークと自動の再生への戻り、イベントだけ保存してもカーブが消えない。
- B-3：速度0では攻撃を始めない、終わり際の命中を落とさない、物を壊す攻撃も終わる、`AttackDuration` で終えていたときとの時刻の比較。

**作らないこと**：非ループ専用への制限（未採用の案②）、カーブの専用の編集画面（I-5 まで Inspector の数字の欄）、連続攻撃。

---

### フェーズC　`Animator`・`LateUpdate`・`AnimationEventSound`

**このフェーズのコミット**（どれも遊びを変えない。毎回0の記録と比べる）

| 番号 | やること | 種類 |
|---|---|---|
| C-1 | `Component` に `LateUpdateRuntime`・`LateUpdateEditor` を足し、`GameObject` と `Scene` から呼ぶ。まだ使う物は無い | 足す |
| C-2 | `Animator` を足し、再生（`AnimationBlender`・再生の値）を移す。Renderer の再生の関数は `Animator` へ委譲する。6ファイルの JSON で再生の値を `Animator` へ移す | 移す＋データ |
| C-3 | `AnimationEventSound` を足し、イベントの通知を `Animator` へ移す。Warden の JSON に `AnimationEventSound` を足す | 移す＋データ |
| C-4a | 姿勢を求める処理と今の腕の IK・顔向けを、中身と呼ぶ時期を変えずに `Animator` へ移す | 移す |
| C-4b | 呼ぶ時期を `LateUpdate` へ移す。`Animator` が `LateUpdate` で完成した姿勢と `PoseRecord` を作る。今の腕の IK と顔向けのコードは中身を変えずに仮に `Animator` へ移す。Renderer は完成した姿勢を読むだけにする。`WeaponHitbox` の読み先を `Animator` へ替える | 移す |
| C-5 | ゲーム側（`EnemyAnimator`・`PlayerAnimator` など）の再生の呼び出しを `Animator` へ替え、Renderer の委譲を消す | 消す |

**フェーズの終わりにできること**：遊びは変わらない。Renderer は描くだけになり、Renderer を無効にしても再生・イベント・鉈の判定が動く。手の姿勢をカメラの動きの後に作れるようになる（F で使う）。

**なぜ必要か**
`SkeletalMeshRenderer` は描画・再生の操作・イベントの通知・イベントの音・イベント編集の GUI・腕の IK・IK の確認 GUI・顔向け・骨の位置の問い合わせ、の9つの役割を持っています。
- どこを直せばよいか分かりにくく、IK やプレビューを増やすたびにこのクラスが大きくなる。
- 姿勢が「描くついで」に作られるので、描画を変えると、ゲームの処理（頭の向き・鉈の位置）が読む姿勢まで変わってしまう。
- Renderer を無効にすると、再生もイベントも鉈の判定も止まる。

**仕様：役割の移し先**

| 移す先 | 受け持つこと |
|---|---|
| `Animator`（新） | 再生・クロスフェード・速度・ループ・イベントの通知（中身は今の `AnimationBlender`）。クリップから姿勢を求め、腕の IK と顔向けを決まった順に掛けて**完成した姿勢**を作って持つ（C-4 では今のコードを仮に移し、E で `IPoseModifier` の `LimbIK`・`LookAtIK` に置き換える）。そのときの `PoseRecord` も記録する |
| `AnimationEventSound`（新） | `PlaySE` イベントで SE を、その GameObject の位置で鳴らす |
| `SkeletalMeshRenderer` | `Animator` の完成した姿勢を**読んで**スキニングし、影と本体を描くだけ |
| IK の確認 GUI・イベント編集 | I-2（イベント編集）・E-2（IK の確認）までは今の Inspector に残す（呼び出し元だけ `Animator` に替える） |

**仕様：姿勢を完成させる時期**
- シーンの全 GameObject の更新が終わった後、描画の前に、`Animator` が**`LateUpdate`（全員の更新の後の入口。下の設計）**で完成した姿勢を作る。
  - `Animator` の普段の更新の中で作らないのは、カメラが別の GameObject だから。AlphaScene の `Camera0` は `Player` の子の別の GameObject で、シーンの一覧では `Player` の後に並び、上下の向きは `Camera0` の更新で変わる（[FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100)）。`Player` の更新の中で手の姿勢を作ると、素早く上下を見たときに、カメラの子の持ち物は新しい向き、手は前のフレームの向きになり、手が持ち物から離れて見える（1秒に180度なら1フレームで3度、手は目から約0.4 m 先なので約2 cm）。更新順は1つの GameObject の中だけの決まりなので、更新順では直せない。
  - Renderer が描く直前に作らないのは、また「描くついで」に戻るため。Renderer を無効にすると鉈の当たり判定も止まり、描く時点では `Scene::Destroy` が済んでいて、消えた物を手の目標にしていると読めなくなる。
  - `Scene` は `Animator` を名指しで呼ばない。`Scene` はどのコンポーネントにも「全員の更新が終わった」と声をかけるだけにし、コンポーネントの型を知らない今の作りを保つ。
- ゲームの処理（鉈・頭の向き）は、今と同じく**前のフレームの完成した姿勢**を読む。骨の問い合わせが返すのは「最後に作ったモデル空間の姿勢 × 今の描画の変換」で、この形を保つ（[SkeletalMeshRenderer.cpp:565](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L565)）。

**仕様：値の流れは一方向**
- モデル・骨格、モデルの向きの補正（今 `GetRenderWorldMatrix` が掛けている物）、プレイヤーの体の配置の補正（`PlayerAnimator` が毎回書く `mLocalRenderMatrix`）は、**変わったときに Renderer から `Animator` へ渡す**。`Animator` が Renderer に問い合わせ、Renderer も `Animator` に問い合わせる、という行き来をなくすため。
- Renderer は描くときに `Animator` の完成した姿勢を読むだけ。

**仕様：描く・動かすの組み合わせ**

| 付いている物 | 描く | 動かす（再生・イベント・鉈の判定） |
|---|---|---|
| Renderer（有効）＋ `Animator`（有効） | する | する |
| Renderer（有効）＋ `Animator`（無効） | 止まった姿勢で描く | しない |
| Renderer（無効）＋ `Animator`（有効） | しない | する（姿勢も作るので鉈の判定は動く） |
| Renderer だけ | バインド姿勢で描き、Inspector に「Animator がありません」と警告 | しない |

**仕様：イベントの音**
- `AnimationEventSound` は、足音の `EnemyMover` などと**同じ受け取り側（`IAnimationEventReceiver`）の1つ**にする（ユーザーが決定）。`Animator` は音の係を知らず、今の `DispatchAnimationEvents` から `EmitEventSound` の行を消した形で、一覧の全員へ同じように知らせるだけ。
- 呼ばれる所は一覧の1か所だけなので、同じ音が2回鳴ることは起きない。
- **順番は今と変わる**：今は「音を先に鳴らし、その後で受け取り側へ知らせる」順。移した後は、音の係もほかの受け取り側も、Inspector でコンポーネントを付けた順に知らせを受ける。同じ瞬間の包丁の音と足音のどちらが先でも聞いて分かる差は無く、遊びは変わらないので許容する。将来「音より先に◯◯したい」が出たら、そのときに順番の決まりを足す。
- **`AnimationEventSound` が付いていなければ鳴らさない**。古いデータのために Renderer の音を残す互換は作らず、必要な GameObject の JSON に付ける（下の「直す JSON」）。
- Edit 中の試聴（位置なし・ゲーム側へ通知しない）は、エディター側の処理として残す。

**設計**

```cpp
// Component/Animation/Animator.h
class Animator : public Component
{
	DECLARE_COMPONENT(Animator)
public:
	// 再生の操作（今の SkeletalMeshRenderer の API の形のまま移す。C3 は許容）
	void SetAnimation(const std::string& animationKey, float speed = 1.0f);
	void BlendToAnimation(const std::string& animationKey, float fadeSeconds, float speed = 1.0f);
	void SetAnimationSpeed(float speed);
	void SetAnimationPhase(float phase);
	void SetLoop(bool loop);
	void Play();
	void Pause();

	/** @brief Renderer がモデルを替えたときに、骨格と補正を受け取る。姿勢と PoseRecord は空に戻す */
	void SetSkeleton(std::shared_ptr<SkeletalMesh> mesh, const HumanoidRig* rig);
	void SetModelToWorldCorrection(const DirectX::SimpleMath::Matrix& correction);

	/**
	 * @brief 全員の更新が終わった後に、クリップの姿勢へ IK を順に掛けて、完成した姿勢と PoseRecord を作る
	 *
	 * カメラなど別の GameObject の動きを受けてから手の目標をワールドへ直すため、普段の更新ではなくここで作る。
	 * ゲームの処理はここで作った姿勢を次のフレームに読むので、1フレーム遅れる（許容）。
	 */
	void LateUpdateRuntime(float deltaTime) override;
	/** @brief Edit と Pause でも、今と同じくキャラの形を作る。Pause では手の切り替えの混ぜを進めない */
	void LateUpdateEditor(float deltaTime) override;

	const std::vector<DirectX::SimpleMath::Matrix>* GetFinalPose() const;	///< 姿勢が無ければ nullptr
	const PoseRecord& GetPoseRecord() const;
	bool TryGetNodeWorldMatrix(const std::string& nodeName, DirectX::SimpleMath::Matrix& nodeToWorld) const;
	bool TryGetNodeWorldMatrix(HumanBone bone, DirectX::SimpleMath::Matrix& nodeToWorld) const;
private:
	AnimationBlender mBlender;
	PoseRecord mPoseRecord;
	// …
};
```

- C-4 の時点では、仮に移した今の腕の IK と顔向けを、今と同じ「腕 → 顔」の順に掛ける。同じ GameObject の `IPoseModifier` を集めて順に掛ける形は E-1 で入れる（フェーズE の設計）。
- **全員の更新の後の入口（`LateUpdate`）を、どのコンポーネントでも使える形で足す**（Unity の `LateUpdate` と同じ考え方）。`Animator` 専用の関数はシーンに作らない。

```cpp
// Component.h（足す物）
/**
 * @brief シーンの全 GameObject の更新が終わった後に、1フレームに1回呼ばれる
 *
 * 別の GameObject（カメラなど）の動きを受けてから決めたい処理に使う。
 * この後に Scene::Destroy が削除の印の付いた GameObject を消すので、ここでは印の付いた物もまだ読める。
 * @param deltaTime 時間の倍率を掛けた経過秒
 */
virtual void LateUpdateRuntime(float deltaTime) {}
/**
 * @brief Edit と Pause で、全 GameObject の更新が終わった後に呼ばれる
 * @param deltaTime 経過秒。Pause では0が渡る
 */
virtual void LateUpdateEditor(float deltaTime) {}
```

```cpp
// GameObject.cpp（足す物。今の UpdateRuntime と同じく、有効なコンポーネントだけを呼ぶ）
void GameObject::LateUpdateRuntime(float deltaTime)
{
	if (!IsActive()) return;

	for (auto& comp : mComponents)
	{
		if (comp->IsEnabled())
		{
			DebugDraw::ScopedCategory debugCategory(comp->GetDebugDrawCategory());
			// UpdateRuntime は時間の倍率で1フレームを数回に分けるが、姿勢は1フレームに1回作れば足りる。
			// 倍率を掛けた1フレーム分の秒をまとめて渡し、手の切り替えの混ぜを倍率どおりに進める。
			comp->LateUpdateRuntime(deltaTime * mTimeScale);
		}
	}
}
// LateUpdateEditor も同じ形（倍率は掛けない）。
```

```cpp
// Scene.cpp（今の3つの更新に1行ずつ足す。どれも Destroy() の前）
void Scene::UpdateRuntime(float deltaTime)
{
	StartRuntime();
	for (auto& o : mSceneGameObjects) o->UpdateRuntime(deltaTime);
	for (auto& o : mSceneGameObjects) o->LateUpdateRuntime(deltaTime);
	Destroy();
}
void Scene::UpdateEditor(float deltaTime)
{
	StartEditor();
	for (auto& object : mSceneGameObjects) object->UpdateEditor(deltaTime);
	for (auto& object : mSceneGameObjects) object->LateUpdateEditor(deltaTime);
	Destroy();
}
void Scene::UpdateEditorPaused(float deltaTime)
{
	// …今のまま…
	for (auto& object : mSceneGameObjects) object->UpdateEditor(deltaTime);
	// 一時停止中は手の切り替えの混ぜなどを進めず、止めた瞬間の形のまま作り直す。
	for (auto& object : mSceneGameObjects) object->LateUpdateEditor(0.0f);
	Destroy();
}
```

- `Destroy()` の前に置くのは、投げて割れた瓶のように、このフレームで削除の印が付いた物を手の目標にしていても、まだ消えていないので印を見て目標から外せるため（E-2）。
- 呼ぶ条件は今の `GameObject::UpdateRuntime`（[GameObject.cpp:233](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp#L233)）に合わせる：非表示（`IsActive` が偽）の GameObject は呼ばず、無効なコンポーネントも呼ばない。削除の印は見ない（今の更新も見ていない）。印の付いた物を手の目標から外すのは `LimbIK` の側で行う。
```cpp
// Component/Animation/AnimationEventSound.h
/**
 * @brief アニメーションの PlaySE イベントで、この GameObject の位置から SE を鳴らす
 *
 * ほかの受け取り側と同じく Animator から通知を受ける。足音などほかのイベントは受け取っても何もしない。
 */
class AnimationEventSound : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(AnimationEventSound)
public:
	/** @brief PlaySE なら、今の SkeletalMeshRenderer::EmitEventSound と同じく、自分を発生源にして鳴らす */
	void OnAnimationEvent(const AnimationEventInfo& info) override;
};

// Animator.cpp（今の SkeletalMeshRenderer::DispatchAnimationEvents から EmitEventSound の行を消した形）
void Animator::DispatchAnimationEvents()
{
	// 受け取り側のポインタを保持すると、Componentが削除されたときに無効なポインタが残るため、発火したフレームごとに探し直す。
	std::vector<IAnimationEventReceiver*> receivers;
	for (Component* component : mOwner->SnapshotComponents())
	{
		if (auto* receiver = dynamic_cast<IAnimationEventReceiver*>(component))
		{
			receivers.push_back(receiver);
		}
	}
	for (const AnimationEventInfo& info : mBlender.GetFiredEvents())
	{
		for (IAnimationEventReceiver* receiver : receivers)
		{
			receiver->OnAnimationEvent(info);
		}
	}
}
```

- **移し方**（どのコミットも挙動を変えずに移し、毎回0の記録と比べる）：

| コミット | 移す物 | この時点の形 |
|---|---|---|
| C-1 | 入口だけ | `Component` に空の `LateUpdateRuntime`・`LateUpdateEditor`、`GameObject` と `Scene` が呼ぶ。上書きするコンポーネントはまだ無い |
| C-2 | 再生 | `Animator`（更新順0）が `AnimationBlender` と再生の値（`AnimationPass`・`Playing`・`Loop`・`PlaybackSpeed`）を持つ。旧 `SkeletalMeshRenderer` の再生の関数は残し、`Animator` へ委譲する（「旧 → 新」の一方向だけ）。姿勢はまだ Renderer が描く直前に、`Animator` の再生の状態から作る |
| C-3 | イベントの通知と音 | `Animator` が通知する。音は `AnimationEventSound` が受け取る |
| C-4 | 姿勢を作ること | `Animator::LateUpdateRuntime`・`LateUpdateEditor` が完成した姿勢と `PoseRecord` を作る。今の腕の IK と顔向け（`SetLimbIK`・`SetLookAt`・`ApplyLimbIK`・`ApplyLookAt` と設定の構造体）は、**中身を変えずに**仮に `Animator` へ移し、今と同じ「腕 → 顔」の順に掛ける。Renderer は完成した姿勢を読むだけ。`WeaponHitbox` の読み先を `Animator` に替える |
| C-5 | 呼び出し元 | `EnemyAnimator`・`PlayerAnimator` などの再生の呼び出しを `Animator` へ替え、Renderer の委譲の関数を消す |

  - C-4 で IK を「作り直さずに移すだけ」にするのは、移すことと作り直すこと（E）を同じコミットでやると、結果が変わったときにどちらのせいか分からなくなるため。
  - 更新順を変える作業が要れば、点のイベントの順と時刻を0の記録と比べてから、別のコミットで行う。

**直す JSON**（変換コードは書かず、ファイルを直して保存し直す）

| コミット | ファイル | 直す所 |
|---|---|---|
| C-2・C-3 | AlphaScene（Warden・Player） | 各 GameObject に `Animator` を足し、Renderer の `AnimationPass`・`Playing`・`Loop`・`PlaybackSpeed` の値を**同じキーの文字列で** `Animator` へ移し、Renderer からは消す（C-2）。Warden には `AnimationEventSound` を足す（C-3） |
| C-2・C-3 | NPCTestScene（2体） | 同上。Warden には `AnimationEventSound` を足す |
| C-2 | DebugScene（1体）・ParticleScene（1体） | `Animator` を足して値を移す |
| C-2 | `Prefabs/CivilianWomanPrefab.prefab.json` | `Animator` を足して値を移す |

- `PlaySE` を使っているのは今 `Warden_Kitchen_Work_Loop_v26.events.json` だけなので、`AnimationEventSound` が要るのは Warden だけ。作業の前にもう一度検索して確かめる。
- 直し方は手作業か、使い捨てのスクリプト（リポジトリに残さない）。直した後にエディターで読み込み → 保存し、書式をそろえる。

```mermaid
flowchart LR
    subgraph Before["今（1つの Renderer）"]
        R0["SkeletalMeshRenderer<br/>ModelPass・AnimationPass<br/>Playing・Loop・PlaybackSpeed<br/>CastShadow…"]
    end
    subgraph After["フェーズCの後"]
        R1["SkeletalMeshRenderer<br/>ModelPass・CastShadow<br/>ModelRotationOffset…"]
        A1["Animator<br/>AnimationPass・Playing<br/>Loop・PlaybackSpeed"]
        S1["AnimationEventSound<br/>（Warden だけ）"]
    end
    R0 -- "描画の値" --> R1
    R0 -- "再生の値（同じキー）" --> A1
    R0 -. "PlaySE を使うキャラだけ" .-> S1
```

**確かめること**
- C-1：非表示の GameObject・無効なコンポーネントでは呼ばれない。全 GameObject の `UpdateRuntime` の後、`Scene::Destroy` の前に1回だけ呼ばれる。Pause では0秒が渡る。
- C-2〜C-5（毎回）：0の記録と比べて、姿勢の行列・点のイベントの順と時刻が同じ。開始・速度・ループ・シーク・フェード。
- C-3：音が1回だけ鳴る、`AnimationEventSound` が無ければ鳴らない。
- C-2・C-3：直した各シーンと Prefab の「読む → 保存 → 読む」で値が変わらない。Play → Stop で元に戻る。Prefab を更新したときに参照が戻る（[PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230)）。
- C-4：鉈の判定の結果が C の前と同じ。Renderer を無効にしても鉈の判定が動く。影と本体で姿勢が2回作られない。Edit・Pause でも姿勢が作られる。
- C-5：Debug と Release の x64 で起動 → AlphaScene → Warden の最初の攻撃まで通る。

**作らないこと**：古いデータの Renderer から `Animator` を作る互換、Renderer の音の残し、再生番号（許容 C5）、`Skeleton` や `ClipBinding` の取り出し（B1・B2）。

---

### フェーズD　骨の役割の対応表 `HumanoidRig`

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| D-1 | `HumanoidRig`（`HumanBone` → 骨の名前、推測、`.rig.json` の読み書き）をテスト付きで足す | 足す |
| D-2 | `ResourceManager` がモデルと一緒に `.rig.json` を読み、`Animator::SetSkeleton` へ渡す。Inspector に役割の欄を出す。Warden と Captive の `.rig.json` を作る | 足す＋データ |

**フェーズの終わりにできること**：遊びは変わらない。骨を「左上腕」のような役割で引けるようになる（E で使う）。`.rig.json` は今のモデルの横（`assets/Model` の中）に作り、H でモデルと一緒に移す。

**なぜ必要か**
腕の IK と顔向けの設定は、骨の名前の文字列を持っています（[SkeletalMeshRenderer.h:32](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L32)・[46](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h#L46)）。同じ「左上腕」でも Warden は `upper_arm.L`、プレイヤー（Captive）は `UpperArm.L` で、モデルごとに打ち直す必要があります。E で両手の `LimbIK` を作ると、打つ欄がさらに増えます。

**仕様**
- 役割（`HumanBone`）ごとに、そのモデルのどの骨かを対応表にし、**モデルの横の `.rig.json`** に保存する（例：`Captive_Mesh_v01.rig.json`）。モデルのアセットに付く情報なので、そのモデルを使う全シーンで同じになる。
- 割り当ての無い役割は書かない。
- **推測は初期候補にする**。左右の印（`.L` `_L` `Left` など）・キーワード・親子関係（上腕 → 前腕 → 手）から候補を出し、1つに決まらなければ割り当てない。人が Inspector（後でプレビュー）で確かめて保存する。Unity の Avatar・Unreal の IK Rig・Godot の BoneMap も、推測だけで確定はしていない。
- **機能ごとに必要な役割を確かめる**。足りなければ、その機能（IK など）は掛けずにアニメーションのまま描き、警告する。
- **ねじれの骨**：今の決まり（指定したのに無ければ IK をしない、前腕の子孫なら回転を重ねない）を保つ。ねじれの骨がそもそも無いモデル（Captive）は「割り当てなし＝使わない」として区別する（[SkeletalMeshRenderer.cpp:395](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L395)）。
- 限界：IK と部位の指定に使うだけで、骨格の違うキャラ同士でクリップを使い回す（リターゲット）ことはできない。

```json
{
  "Version": 1,
  "Bones": [
    { "Role": 6, "NodeName": "UpperArm.L" },
    { "Role": 7, "NodeName": "Forearm.L" },
    { "Role": 9, "NodeName": "Hand.L" }
  ]
}
```

**設計**

```cpp
// System/Animation/HumanoidRig.h
// 番号はファイルに保存するため、固定の値を割り当て、途中に追加・並べ替えをしない。
enum class HumanBone
{
	Hips = 0, Spine = 1, Chest = 2, Neck = 3, Head = 4,
	LeftShoulder = 5, LeftUpperArm = 6, LeftLowerArm = 7, LeftLowerArmTwist = 8, LeftHand = 9,
	RightShoulder = 10, RightUpperArm = 11, RightLowerArm = 12, RightLowerArmTwist = 13, RightHand = 14,
	// 指は F-7 で 15〜44 を後ろへ足す（12章）。脚は必要になった時点で、さらに後ろへ追加する。
};

/** @brief モデルの骨を、IK などが使う役割の名前で引くための対応表 */
class HumanoidRig
{
public:
	/** @return 役割に割り当てた骨の名前。割り当てが無ければ nullptr */
	const std::string* FindNodeName(HumanBone bone) const;
	void SetNodeName(HumanBone bone, std::string nodeName);
	void ClearNodeName(HumanBone bone);

	bool Load(const std::string& filePath);
	bool Save(const std::string& filePath) const;
	/** @brief モデルのファイルパスから、横に置く .rig.json のパスを求める */
	static std::string MakeFilePath(const std::string& modelPath);

	/**
	 * @brief 骨の名前と親子関係から、役割の候補を推測する
	 * @param mesh 骨の木を持つモデル
	 * @return 1つに決まった役割だけを割り当てた対応表
	 */
	static HumanoidRig Guess(const SkeletalMesh& mesh);
private:
	std::map<HumanBone, std::string> mNodeNames;
};
```

- 読み込みは、モデルと一緒に `ResourceManager` が行い、読み込みのスレッドで作り終えてから公開する（I2）。公開した後に読み込みのスレッドは書き換えない。
- 編集（Inspector の簡単な選択欄）はメインスレッドだけで行う。役割ごとに、そのモデルの骨の一覧から選ぶドロップダウンを出す。
- `.rig.json` が無いモデルでは、推測の結果を「保存していない候補」として Inspector に出す。勝手に保存しない。

**直す JSON**：無し（新しく `Captive_Mesh_v01.rig.json` と Warden のメッシュの `.rig.json` を作るだけ）。

**確かめること**：Warden と Captive で期待した骨に割り当たる、`.L` と `_L` などの曖昧な名前、1つに決まらないときは割り当てない、保存と読み込みの往復、必要な役割が無いときに機能を掛けず警告。

**作らないこと**：脚・指の役割、リターゲット、人型でない骨（鉈など）の役割（B4 は許容）。

---

### フェーズE　`LimbIK`・`LookAtIK`（頼みと優先度）

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| E-1 | `IPoseModifier` と `LookAtIK` を足す。C-4 で `Animator` へ仮に移した顔向けのコードを消し、`LookAtIK` に置き換える。`EnemyAnimator` の頭の骨を `HumanoidRig` の `Head` から引く。Warden の JSON を直す | 移す（作り直し）＋データ |
| E-2 | `LimbIK`（腕1本・頼みと優先度・切り替えの混ぜ）を足す。Warden の覗き込みを「持つ」の頼みへ替え、C-4 で仮に移した腕の IK のコードを消す。「Limb IK Preview」を `LimbIK` の Inspector へ移す。Warden の JSON を直す | 移す（作り直し）＋データ |

**フェーズの終わりにできること**：遊びは変わらない（Warden の覗き込みと顔向けは今と同じ）。1体のキャラの左右の腕を、別々の頼み手が同時に動かせるようになる（F で使う）。

E-1 の間は、`Animator` が「仮に移した腕の IK → `IPoseModifier`（`LookAtIK`）」の順に掛けます。今と同じ「腕 → 顔」の順を保つためです。E-2 で腕の IK も `IPoseModifier`（順番 100）になり、仮のコードは無くなります。

**なぜ必要か**
- `SkeletalMeshRenderer` は腕の IK の設定を1組だけ持ち、`SetLimbIK` はそこへ書き込みます（[SkeletalMeshRenderer.cpp:373](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L373)）。**左腕、右腕の順に呼ぶと、左腕の分は右腕の分で消え、右腕だけが曲がる**ので、プレイヤーの両手で物を持たせられません。
- 1本の腕の目標を決めたい物は1つとは限りません（持ち物・使う動き・これから作る演出）。それぞれが直接目標を書くと、同じフレームに2つが書いたとき、更新順で後から書いた方が勝ち、手がちらつきます。
- 首と頭の骨の名前を `EnemyAnimator` が文字列で持っています（`NeckBone`・`HeadBone`）。

**仕様：`LimbIK` の形**
- **1つの `LimbIK` が受け持つのは腕1本**。両手を動かすキャラには2つ付ける（Unity の Animation Rigging の Two Bone IK Constraint と同じ形）。片腕だけの Warden と両手のプレイヤーが同じ作りで済み、後で足にも広げられる。
- 骨は `HumanoidRig` から引く。「左腕」を選べば、上腕・前腕・手・前腕のねじれの役割が決まる。
- 計算は今の `SolveTwoBoneIK` をそのまま使う。

| 種類 | 値 | 説明 |
|---|---|---|
| 設定（保存する） | 腕（`LimbRole`） | 左腕・右腕。JSON に固定の番号で保存し、Inspector は `RegisterEnumProperty` |
| 設定（保存する） | 届く割合 | 0〜1、既定 0.97。腕を伸ばし切って肘が裏返らないよう、腕の長さの何割まで伸ばすか（今の `maxReachRatio`） |
| 設定（保存する） | 切り替えの時間 | 秒、既定 0.15。使う頼みが入れ替わるときに混ぜる時間 |
| 頼み（毎回渡す） | 優先度 | 持つ ＜ 使う動き ＜ 演出 |
| 頼み（毎回渡す） | 目標 | 物から見た位置と向き ／ 基準（カメラなど）から見た位置と向き ／ クリップの手の位置からのずれ |
| 頼み（毎回渡す） | 手の向き | クリップのまま ／ 目標に合わせる |
| 頼み（毎回渡す） | 強さ | 0〜1。0でクリップのまま、1で腕が届く範囲（届く割合まで）で目標へできるだけ寄せる |

**仕様：頼みの決まり**

| 決まり | 中身 | なぜ |
|---|---|---|
| 頼む | 頼む側は毎回の更新で `LimbIK::Request` を呼ぶ | 直接書き込むと、後から書いた方が勝ってちらつくため |
| 選ぶ | 姿勢を完成させるとき、届いた頼みのうち優先度がいちばん高いものを使う | 演出が来れば演出が勝ち、終われば自然に下へ戻る |
| そのフレーム限り | 使った後に頼みは消える | 頼む側が止まった・無効になった・削除されたとき、目標が残り続けないため |
| 切り替えは混ぜる | 使う頼みが入れ替わるとき、前の目標から新しい目標へ「切り替えの時間」で混ぜる。頼みが無くなったときも同じ時間でクリップの腕へ戻す | 一瞬で手が飛ばないように |
| 同じ優先度に2つ | 後から届いた方を使い、警告（同じ組み合わせが続く間は1回だけ） | 同じ腕を2つの物が取り合う設計の間違いに気づけるように |
| 優先度は保存しない | `LimbIKPriority` は実行中だけの値 | 頼みは毎フレーム作り直す物で、保存する意味が無い |
| 相対で渡す | 目標は「どの基準から見て、どの位置と向きへ」で渡し、ワールド座標に直すのは姿勢を完成させる直前 | カメラはプレイヤーとは別の GameObject で、プレイヤーの更新の後に向きが変わる（[FirstPersonCamera.cpp:100](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp#L100)）。その時点のワールド座標で渡すと、カメラについて行く持ち物と手がずれる |

```mermaid
stateDiagram-v2
    [*] --> Clip: 頼みが無い
    Clip --> Blending: 頼みが届いた
    Blending --> Active: 切り替えの時間が過ぎた
    Active --> Blending: いちばん高い頼みの頼み手か優先度が替わった
    Active --> Active: 同じ頼みが毎フレーム届く
    Active --> Leaving: 頼みが1つも届かなかった
    Blending --> Leaving: 頼みが1つも届かなかった
    Leaving --> Clip: 切り替えの時間が過ぎた
    Leaving --> Blending: また頼みが届いた
    note right of Blending
        前の目標（ワールド）から
        新しい目標へ混ぜる
    end note
    note right of Leaving
        前の目標からクリップの腕へ戻す
    end note
```

**仕様：同じ GameObject に `LimbIK` を2つ付ける決まり**
- 使う側は「左腕の `LimbIK`」のように腕の種類で探す（`GetComponent<LimbIK>()` は最初の1つしか返さないため）。Inspector の見出しは「LimbIK（左腕）」。
- 同じ腕が2つあるときは、並び順で最初の1つだけを使い、2つ目以降は掛けずに Inspector に警告する。
- Prefab を更新したらインスタンスは作り直されるので、使う側は毎回探す（ポインタを持ち続けない）。
- Inspector に「今の頼み」（優先度・頼んだコンポーネントの名前・目標の種類・強さ）を表示する。表示だけで保存しない。

**仕様：`LookAtIK`**
- 設定は「首が受け持つ割合」「左右・上下の最大角度」（今の `LookAtSettings` から骨の名前を除いた物）。首と頭は `HumanoidRig` の `Neck`・`Head`。
- 目標は `EnemyAnimator` が毎回渡す（頼み手は1つなので優先度は付けない）。渡されなかったフレームは掛けない（今の「スキニングのたびに重みを0へ戻す」と同じ）。
- `EnemyVision` は頭の骨の向きで見える範囲を決めている（[EnemyVision.cpp:100](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp#L100)）。「前のフレームの完成した姿勢」を読むことを保ち、頭の骨が無いときは今と同じく体の向きを使う。

**仕様：掛ける順番**
`Animator` が「腕の `LimbIK` → `LookAtIK`」の順で掛けます（`GetPoseModifierOrder` が 100 と 200）。今の `SkeletalMeshRenderer` がこの順で掛けていて、それを変えないためです。Warden では顔向けが動かすのは首と頭だけで、腕は胸から出る別の枝なので、今は順番で結果が変わりません。同じ骨を動かす IK を将来足すときは、組み合わせごとに順番と理由を決めます。

**設計**

E-1 で足す `IPoseModifier` は、`Animator` が完成した姿勢を作るときに、姿勢を書き換えるコンポーネントを型を知らずに順に呼ぶための入口です。

```cpp
// Component/Animation/IPoseModifier.h
/** @brief Animator が完成した姿勢を作るときに、姿勢を書き換えるコンポーネントへ渡す値 */
struct PoseModifierContext
{
	std::vector<DirectX::SimpleMath::Matrix>& nodePose;	///< 書き換えてよいモデル空間の骨の姿勢
	const SkeletalMesh& mesh;							///< 骨の木
	const HumanoidRig* rig;								///< 役割の対応表。無いモデルでは nullptr
	DirectX::SimpleMath::Matrix modelToWorld;			///< 向きの補正と配置の補正を含むワールド行列
	float deltaTime;
};

class IPoseModifier
{
public:
	virtual ~IPoseModifier() = default;
	/** @return 掛ける順番。小さい方から掛ける */
	virtual int GetPoseModifierOrder() const = 0;
	virtual void ModifyPose(PoseModifierContext& context) = 0;
};

// 腕を先にするのは、今の SkeletalMeshRenderer がこの順で掛けていて、それを変えないため。
inline constexpr int LimbIKPoseModifierOrder = 100;
inline constexpr int LookAtIKPoseModifierOrder = 200;
```

- 姿勢を作るときは、同じ GameObject の `IPoseModifier` を**そのとき**一覧から集め、`GetPoseModifierOrder` の小さい順・同じ順位はコンポーネントの並び順で掛ける。

```cpp
// Component/Animation/LimbIKTypes.h（ゲーム側のヘッダーから include する小さな型だけ）
// 番号は JSON に保存するため固定する。
enum class LimbRole { LeftArm = 0, RightArm = 1 };

// 実行中だけの値で保存しない。大きい方が勝つ。
enum class LimbIKPriority { Hold = 0, Use = 1, Staging = 2 };

enum class LimbIKTargetSpace
{
	AnchorRelative,	///< anchor の Transform から見た位置と向き（持ち物のグリップポイントや、カメラ基準の動き）
	ClipHandOffset,	///< クリップの手首の位置からのずれ（Warden の覗き込み）
};

enum class LimbIKHandRotation { KeepClip, MatchTarget };

/** @brief 1フレームだけ有効な、腕の目標の頼み */
struct LimbIKRequest
{
	LimbIKPriority priority = LimbIKPriority::Hold;
	LimbIKTargetSpace space = LimbIKTargetSpace::AnchorRelative;
	const Transform* anchor = nullptr;				///< AnchorRelative の基準
	DirectX::SimpleMath::Vector3 localPosition;		///< anchor から見た手首の位置
	DirectX::SimpleMath::Quaternion localRotation;	///< anchor から見た手の向き（MatchTarget のとき使う）
	DirectX::SimpleMath::Vector3 wristOffset;		///< ClipHandOffset のずれ（ワールド）
	LimbIKHandRotation handRotation = LimbIKHandRotation::KeepClip;
	float weight = 1.0f;
	const Component* requester = nullptr;			///< Inspector の表示と、切り替えの見分けに使う
};
```

```cpp
// Component/Animation/LimbIK.h
class LimbIK : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(LimbIK)
private:
	LimbRole mRole = LimbRole::LeftArm;
	float mMaxReachRatio = 0.97f;
	float mSwitchBlendTime = 0.15f;

	// 実行中だけの値（保存しない）
	std::array<std::optional<LimbIKRequest>, EnumUtility::GetCount<LimbIKPriority>()> mPendingRequests;
	std::optional<LimbIKPriority> mActivePriority;		//最後に使った頼みの優先度。頼む側が手を取られたか知るため
	const Component* mActiveRequester = nullptr;
	DirectX::SimpleMath::Vector3 mBlendFromPosition;	//切り替えの始めの手首の位置（ワールド）
	DirectX::SimpleMath::Quaternion mBlendFromRotation;
	float mBlendElapsed = 0.0f;
public:
	/** @brief このフレームの頼みを受け付ける。同じ優先度に2つ来たら後の方を使い、警告する */
	void Request(const LimbIKRequest& request);
	/** @return 前のフレームで使った頼みの優先度。頼みが無ければ空 */
	std::optional<LimbIKPriority> GetActivePriority() const { return mActivePriority; }
	/** @brief 同じ GameObject から、指定した腕を受け持つ最初の LimbIK を探す */
	static LimbIK* Find(GameObject& owner, LimbRole role);

	int GetPoseModifierOrder() const override { return LimbIKPoseModifierOrder; }
	/**
	 * @brief いちばん高い頼みの目標をワールドへ直し、切り替えを混ぜて腕を曲げ直す
	 *
	 * 使った頼みはここで消すので、頼む側が止まれば次のフレームから下の優先度へ戻る。
	 */
	void ModifyPose(PoseModifierContext& context) override;
};
```

- 頼みに入れる `anchor` は生のポインタですが、頼みはその**同じフレームの姿勢の仕上げで必ず使われて消える**ので、フレームをまたいで持ちません。`GameObject::Destroy` は削除の印を付けるだけで、印の付いた GameObject は全部の更新の後の `Scene::Destroy` がその場で消します（[Scene.cpp:75](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L75)。`mPendingDestroySceneGameObjects` は宣言だけで使われていない）。そのため姿勢の仕上げは**更新のループと `Scene::Destroy` の間**（`LateUpdate`。C-1）に置き、`anchor` の GameObject が削除の印を持っていればその頼みを捨てます。`Scene::Destroy` の後に仕上げると、もう消えた GameObject の Transform を読んで落ちます。
- 姿勢の仕上げは Runtime だけでなく、Edit と Pause でも行う（`LateUpdateEditor`）。今は描画の直前に姿勢を作っているので、どのモードでも描かれる。仕上げを Runtime だけにすると、Edit と Pause で姿勢が作られず、Pause 中にギズモで `Grip` の位置や向きを変えても手がついてこない。

```cpp
// Component/Animation/LookAtIK.h
class LookAtIK : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(LookAtIK)
private:
	float mNeckShare = 0.4f;
	float mMaxYawDegrees = 70.0f;
	float mMaxPitchDegrees = 40.0f;
	std::optional<std::pair<DirectX::SimpleMath::Vector3, float>> mTarget;	//このフレームの目標と重み。使ったら消す
public:
	void SetTarget(const DirectX::SimpleMath::Vector3& worldPosition, float weight);
	int GetPoseModifierOrder() const override { return LookAtIKPoseModifierOrder; }
	void ModifyPose(PoseModifierContext& context) override;
};
```

- Warden の移し方：まず今の挙動（ずれの指定・ねじれの骨・手の向きはクリップのまま・毎フレームの指定）を、`EnemyAnimator` からの「持つ」の頼み（`ClipHandOffset`・`KeepClip`）として移す。覗き込みの結果が今と同じことを確かめてから、プレイヤー用の頼み（F-2）を足す。
- `EnemyAnimator::TryGetHeadPose` は、頭の骨を `HumanoidRig` の `Head` から引く。
- C-4 で `Animator` へ仮に移した今のコード（`SetLimbIK`・`SetLookAt`・`ApplyLimbIK`・`ApplyLookAt` と設定の構造体）は、顔向けの分を E-1 で、腕の分を E-2 で消す。Inspector の「Limb IK Preview」は、E-2 で `LimbIK` の Inspector へ移す（I-4 でプレビューへ）。

**直す JSON**

| コミット | ファイル | 直す所 |
|---|---|---|
| E-1 | DebugScene の Warden | 今の既定値の `LookAtIK` を足す（首の保存のキーが無い） |
| E-1 | AlphaScene・NPCTestScene の Warden | `LookAtIK` を足す。`EnemyAnimator` の `NeckLookShare`・`MaxLookYaw`・`MaxLookPitch` の値を**同じキーの文字列で** `LookAtIK` へ移し、`EnemyAnimator` から `NeckBone`・`HeadBone` と3つの値を消す |
| E-2 | AlphaScene・NPCTestScene の Warden | `LimbIK`（左腕）を足す |
| E-1・E-2 | Warden のメッシュの `.rig.json` | `Neck`・`Head`・左腕の役割があることを確かめる（D-2 で作った物） |

**確かめること**
- E-1：顔向けが0の記録と同じ（`EnemyHeadVisionTests` を含む）。腕 → 顔の順が保たれる。`Neck`・`Head` が無いモデルでは掛けずに警告する。
- E-2：今の `SetLimbIK` を直接呼ぶテストとは別に、ファクトリー・Prefab・直したシーンから新しいコンポーネントを通る経路。頼みの優先度、切り替えの混ぜ、頼みが消えたら戻る、同じ優先度の警告、`anchor` が削除されたら頼みを捨てる。左右の `LimbIK` が Prefab の中で復元され、Prefab の更新で探し直せる。同じ腕が2つあれば2つ目を掛けない。覗き込みが0の記録と同じ。Edit・Pause でも姿勢が作られる。

**作らないこと**：脚の IK、肘の向きの目安（F3 は許容）、上半身をひねる IK。

---

### フェーズF　プレイヤーの手（両手で持つ・ライターの左手専用）

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| F-0 | 一人称の絵を PNG に書き出し、持ち物ごとに「カメラから見た手の位置と向き」と肘の曲がり方を決める（下の「持つ位置の決め方」） | 確認 |
| F-1 | 3つの持ち物の Prefab と両シーンの持ち物に、グリップポイントを示す子 `Grip` を足す。`ItemComponent` は `GripPointUUID` で参照する | 足す＋データ |
| F-2 | Player に `LimbIK`（左腕・右腕）を付け、`LimbIK` に手先の点を足す。`PlayerInventory` がカメラから見た手の位置へ「持つ」を頼み、姿勢の仕上げの後に、完成した手へ持ち物を置く。手持ち時の大きさを調整する | 変える＋データ |
| F-3 | ライターを左手専用にする（`LighterUUID`）。`ToggleLighter`（十字キーの上・L キー）と操作説明を足す | 変える |
| F-4 | 欠番（演出に手を取られても持ち物は手について行くので、隠す処理は作らない） | — |
| F-5 | 欠番（設置と手持ちで大きさを別々に設定するため、`HeldScale` を残す） | — |
| F-6 | Blender のスクリプトで Captive の指に関節を足し、メッシュを書き出し直す（下の「指の関節」） | データ（モデル） |
| F-7 | 指の役割と `FingerCurl` を足し、持ち物ごとの握る強さ（`GripCurl`）で指を曲げる（下の「指の握り」） | 変える＋データ |

**フェーズの終わりにできること**：左手でライターを点けたまま、右手でバールや瓶を持てる。手先と持ち物がカメラから見てちょうどよい位置に収まり、指が持ち物を握って見える。

F-2 の時点ではライターはまだスロットの1つなので、ライターを選べば右手で持ちます。左手へ移すのは F-3 です。

**なぜ必要か**
- 持ち物は「手に持つ基準」（AlphaScene ではカメラ）の子に縮めて置かれ、体の腕と関係していないので、**宙に浮いて見える**。
- ライターもスロットで選ぶので、ライターを点けたまま右手でバールを持つことができない。

**仕様：持ち方（2026-12-04 にユーザーが「手に持たせる形」へ変更）**
- 手を持ち物へ伸ばすのではなく、**手をカメラから見てちょうどよい位置へ動かし、完成した手に持ち物を持たせる**。前の形（持ち物の位置へ手を伸ばす）では、腕が届かないと手だけ手前で止まり、持ち物が宙に浮くため。手先と持ち物が画面のどこに収まるかを、手の目標として直接決められる。
- 持ち物ごとに「カメラから見た手先の点の位置と向き」を持つ。今の `HeldPosition`・`HeldRotation`（手に持つ基準から見た値）の意味をこれに替え、キーの文字列はそのまま使う。値は F-0 の絵で決め、F-2 で JSON を直す。
- **手先の点**：`LimbIK` に「手の骨から見た、目標に合わせる点の位置と向き」を足して保存する（キー `EffectorPosition`・`EffectorRotation`。既定は位置0・回転なし＝手の骨そのもの。Warden の覗き込みは既定のままなので変わらない）。プレイヤーは手のひらの中心に置く。
- `PlayerInventory` は、左右の `LimbIK` に「持つ」の優先度で、`space = AnchorRelative`・`anchor = 手に持つ基準`・位置と向き＝その持ち物の `HeldPosition`・`HeldRotation` で頼む。右手に何も持っていなければ右腕に頼まない（クリップの腕に戻る）。
- **持ち物を置く**：姿勢を仕上げた後、同じフレームの中で、`PlayerInventory::LateUpdateRuntime` が完成した姿勢から手先の点のワールド行列を読み、持ち物の子 `Grip` がそこに重なるように持ち物を置く（持ち物のワールド行列 ＝ 持ち物から見た `Grip` の行列の逆 × 手先の点のワールド行列）。持ち物は今の手に持つ基準の子のままにし、求めたワールドの値をローカルに直して入れる。
- **呼ぶ順**：同じ GameObject の中の `LateUpdateRuntime` は更新順に呼ぶ（C-1 の決まり）。`Animator`（更新順0）が姿勢を仕上げた後に `PlayerInventory`（更新順が `Animator` より後）が呼ばれるので、同じフレームの手を読める。この順を C-1 のテストに入れ、`PlayerInventory` が `Animator` より前に呼ばれる設定なら警告する。
- **決める順番は一方向だけ**：カメラ → 手に持つ基準 → 手の目標 → 腕の IK → 完成した手 → 持ち物。持ち物の位置を手の目標に使わない。「手が持ち物を動かし、持ち物が手を動かす」の循環になると、1フレームごとに少しずつずれていくため。
- **手が目標に届かないとき**：手は届く所で止まり、持ち物は手について行く（宙に浮かない）。手の目標は F-0 で届く範囲に決める。
- **手の姿勢が求められないとき**（姿勢がまだ無い・`LimbIK` が無い・骨が見つからない）：手の目標の位置に、`Grip` を合わせて持ち物を置く。持ち物の描画は止めない。警告は同じ原因が続く間1回だけ。
- **演出に手を取られたとき**：持ち物は手について行く。隠さない（F-4 は作らない）。演出ごとに持ち物の扱いが要れば、その演出を作るときに決める。
- **手首のねじれ（許容 G4）**：手の向きを目標として自然な向きに決められるので、持ち物の向きに手首を合わせる必要が無くなり、起きにくい。
- 持ち物を手から離すのは**瓶を投げるときだけ**。アイテムをその場に捨てる操作は作らない。

```mermaid
flowchart LR
    Cam["カメラ<br/>（別の GameObject）"] --> Anchor["手に持つ基準"]
    Anchor --> Target["手先の点の目標<br/>（持ち物の HeldPosition・HeldRotation）"]
    Target -->|"持つの頼み<br/>（相対のまま渡す）"| IK["LimbIK（左腕・右腕）"]
    IK -->|"全員の更新の後に<br/>ワールドへ直して曲げる"| Pose["完成した姿勢"]
    Pose -->|"同じフレームの LateUpdate で<br/>手先の点を読む"| Item["持ち物<br/>（Grip を手先の点に重ねて置く）"]
```

**仕様：ライターの左手専用**
- 拾ったら左手専用にし、スロットの選択から外す。
- 点火・消火はゲームパッドの**十字キーの上**とキーボードの **L キー**。新しいアクション `ToggleLighter` を `Player` の操作の組に登録する。十字キーの上は今 UI の上下選択にだけ使われ（[InputAction.cpp:282](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp#L282)）、`Player` の組では空いている。L キーはどこにも使われていない。
- 画面の操作説明（`ControlGuide`）のキーボードとゲームパッドの列に足す。
- 点火・消火の中身（光・音・モデルの差し替え）は、今の `LighterItem::Use` をそのまま使う。
- 左手にライターがあるとき、2個目のライターは拾えない（床に置いたまま）。ライターは使っても手から離れず、捨てる操作も無いので、一度拾えばずっと左手にある。
- スロットが満杯でも、左手が空ならライターは拾える（スロットと左手の空きは別に数える）。
- ライターが消えた・無効になったら、左手を空にして左腕に頼まない。
- UI を開いている間と Pause 中は点火・消火しない。
- 同じフレームで「右手で使う」と「左手で点ける」の両方が来ても、両方とも1回ずつ処理する。

```mermaid
stateDiagram-v2
    [*] --> Empty: 左手が空
    Empty --> HeldOff: ライターを拾う（スロットが満杯でも拾える）
    HeldOff --> HeldOn: ToggleLighter
    HeldOn --> HeldOff: ToggleLighter
    HeldOff --> HeldOff: 2個目のライターは拾えない
    HeldOn --> HeldOn: 2個目のライターは拾えない
    HeldOff --> Empty: ライターが消えた・無効
    HeldOn --> Empty: ライターが消えた・無効
```

**仕様：設置時と手持ち時の大きさ**
- ステージに置いた持ち物の大きさは、Edit の Inspector で `Transform` の「サイズ」（`Scale`）を設定する。Play 開始時、所持していない持ち物はこの値を `WorldScale` に記録し、投げるなどしてワールドに戻す際に使う。
- 手に持ったときの大きさは、同じ持ち物の `ItemComponent` の「手持ち時のサイズ」（`HeldScale`）で設定する。手に持つ際に適用され、設置時のサイズとは別にシーンと Prefab に保存する。現行データでは、例えば時計の分針は設置時に約25、手持ち時に5を使う。
- サイズを変更するときはシーンまたは Prefab の設定を編集して保存する。

**仕様：持つ位置の決め方**
- 実装の前に、Captive の待機姿勢に今の `SolveTwoBoneIK` を掛けた一人称の絵を、ゲームを起動せずに描いて PNG に書き出し、肘の曲がり方・映り方・手首のねじれ・近接面での欠け（G6）を確かめる。絵はゲームと同じ視野角・縦横比・体の縮尺と配置の補正で描く。
- 測った値（モデルの単位 m。1 m ≒ 14.77 ゲーム単位）：腕の長さ 0.524 m（届く割合 0.97 で約 0.508 m）。右肩から今の持ち物の原点まで、ライター約 0.395 m・バール約 0.379 m・瓶約 0.382 m で、どれも届く。
- 絵では、持ち物ごとに「手先の点の目標（カメラから見た位置と向き）」を動かして、**手先と持ち物が画面にちょうどよく収まる**位置と、手の自然な向きを決める。目標は届く範囲（肩から約 0.508 m 以内）に置く。持ち物の `Grip` の位置と向きも同じ絵で決める。
- 絵で決めた後、ゲームの中（一人称）でも同じ場面を見て確かめる。左手・しゃがみ・見上げ・見下ろしも同じ方法で確かめる。

**設計**

```cpp
// ItemComponent（足す物）
GameObjectReference mGripPoint;	//グリップポイントを示す子オブジェクト Grip の参照（キー "GripPointUUID"）
float mGripCurl = 0.0f;			//持ったときの指の握る強さ 0〜1（キー "GripCurl"。F-7）
/**
 * @brief 持ち物のローカル空間での、グリップポイントの位置と向きを行列で求める
 * @param gripToItem Grip のローカル位置と回転を表す行列（スケールを含まない）
 * @return Grip の参照を解決できないときは false。そのときは持ち物の原点を手先の点に重ねる
 */
bool TryGetGripToItemMatrix(DirectX::SimpleMath::Matrix& gripToItem) const;
```

```cpp
// LimbIK（F-2 で足す物）
DirectX::SimpleMath::Vector3 mEffectorPosition;	//手の骨から見た、目標に合わせる点（キー "EffectorPosition"。既定0＝手の骨）
DirectX::SimpleMath::Vector3 mEffectorRotation;	//同じく向き（度。キー "EffectorRotation"）
/**
 * @brief 前回仕上げた姿勢での、手先の点のワールド行列を求める
 * @param effectorWorld 手先の点のワールド行列
 * @return 姿勢が無い・骨が見つからないときは false
 */
bool TryGetEffectorWorldMatrix(DirectX::SimpleMath::Matrix& effectorWorld) const;
```

- グリップポイントは、Prefab 内の**子オブジェクト** `Grip` のローカル位置と回転で設定する。`ItemComponent` の Inspector にある「グリップポイント」で、その `Grip` を指定する。持ち物は、`Grip` の位置と向きが手先の点の位置と向きにそろうように置く。
  - Pause 中にエディターの移動のギズモ（[Debugger.cpp:840](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L840)）で子を動かすと、持ち物の置き直しは Pause でも動くので、手の中で持ち物がずれるのを見ながら合わせられる。
  - Prefab を置くときは、参照する側とされる側の UUID を一緒に付け替えるので（[PrefabUtility.cpp:230](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp#L230)）、Prefab の中の参照は壊れない。参照の解決は、今の `PlayerInventory` の手に持つ基準（`HoldAnchorUUID`）と同じく、読み込みが終わった後に行う。
  - 合わせた位置は、Play 中に動かすと Stop で戻る。Prefab へ残すときは、Edit で Prefab を開いて同じ位置に置き直す（または Pause 中の値を控えて入れる）。
- 手先の点のワールド行列 ＝ 手先の点（`mEffectorPosition`・`mEffectorRotation`）× 手の骨のワールド行列。`LimbIK` が目標に合わせるのも手先の点にする（手の骨の目標 ＝ 手先の点の逆 × 目標）。

```cpp
// PlayerInventory（足す物）
GameObjectReference mLighter;	//左手のライター。スロットとは別に保存する（キー "LighterUUID"）

/** @brief ライターなら左手へ、それ以外はスロットへ入れる。左手にライターがあれば別のライターは拾わない */
bool TryAddItem(ItemComponent* item);
/** @brief ToggleLighter の入力で左手のライターを使う。UI 表示中と Pause 中は何もしない */
void UpdateLighterInput();
/**
 * @brief 左右の持ち物の「カメラから見た手先の点の位置と向き」を、「持つ」の頼みとして LimbIK に渡す
 *
 * 頼みは相対の目標で渡し、ワールド座標に直すのは姿勢の仕上げのとき。
 */
void UpdateHandRequests();
/**
 * @brief 左右の持ち物を、Grip の位置と向きが最終ポーズの手先の点に合うように置く
 *
 * LateUpdateRuntime と LateUpdateEditor で、Animator が姿勢を仕上げた後に呼ぶ。
 * 手の姿勢が求められないときは、手の目標の位置に置く。
 */
void PlaceHeldItems();
```

- `LimbIK` は使うときに `LimbIK::Find(*GetOwner(), LimbRole::LeftArm)` で探す。プレイヤーの GameObject に `LimbIK`（左腕）と `LimbIK`（右腕）を付ける。
- ライターかどうかは今の `ItemType`（または `LighterItem` を持つか）で見分ける。

**直す JSON**

| コミット | ファイル | 直す所 |
|---|---|---|
| F-2 | AlphaScene・NPCTestScene の Player | `LimbIK`（左腕）・`LimbIK`（右腕）を足す。`PlayerInventory` は `"Slots": []` のままでよい（スロットにライターが入ったデータは無い） |
| F-1 | `LighterPrefab`・`CrowbarPrefab`・`BottlePrefab`、両シーンに置いてあるライター1・バール1・瓶2 | グリップポイントを示す子オブジェクト `Grip` を足し、`ItemComponent` の `GripPointUUID` からつなぐ（時計の分針には付けない） |
| F-2 | 同上 | `HeldScale` で手持ち時の大きさを調整する。`HeldPosition`・`HeldRotation` を F-0 で決めた「カメラから見た手先の点の位置と向き」にする |
| F-2 | AlphaScene・NPCTestScene の Player | `LimbIK` の `EffectorPosition`・`EffectorRotation`（手のひらの中心） |
| F-5 | — | 欠番。シーン・Prefab の `HeldScale` を残す |
| F-2 | Captive のメッシュの `.rig.json` | 左右の腕の役割があることを確かめる |

**仕様：指の関節（F-6、2026-12-04 にユーザーが決定）**
- 今の Captive の指は、左右とも `Thumb`・`Index`・`Middle`・`Ring`・`Pinky` が1本ずつ（親は `Hand.L`・`Hand.R`、骨は全部で31本）で、関節が無い。
- **Codex が Blender のスクリプトで足す**。使う Blender は `C:\Users\kaian\AppData\Local\Programs\Blender\blender-4.5.13-windows-x64\blender.exe`（`C:\Program Files\Blender Foundation\Blender 2.93` は、`Captive_v01.blend` が新しい版で保存されているので開けない）。コマンドで `-b`（画面無し）と `--python` で動かす。
- スクリプトは `assets/Model/Player/Captive_v01/AddFingerJoints.py` としてリポジトリに残す（J-2 で制作用のフォルダへ移す対象）。
- 骨：今の指の骨を**名前を変えずに付け根の節**として残し（今のクリップが付け根を動かしているため）、先へ2節足す（`Index2.L`・`Index3.L` のように、親指も含めて各指3節）。今の骨の長さを3等分し、付け根の骨を1/3に縮めて、その先に2本をつなぐ。骨は 31 → 51 本。
- 重み：今の指の頂点グループの重みを、骨に沿った位置で3つの節へ分ける（境目は少し重ねて滑らかにする）。手の骨やほかの頂点グループの重みは変えない。
- 書き出し：指の頂点を持つメッシュの FBX（`Captive_Mesh_v01.fbx`。`Captive_Lower_v01.fbx` に指があるかを先に確かめ、あればそれも）を、**今と同じファイル名**で書き出し直す。書き出しの設定（軸・縮尺・リーフボーン・アニメーションを含めない等）は、今の FBX と骨の数・バインド姿勢・頂点数を比べて合わせる。アニメーションの FBX は書き出し直さない（新しい節にはキーが無く、バインド姿勢のまま＝今の見た目と同じ）。
- `.blend` は Blender 4.5 で保存し直す（ユーザーの Blender で開ける版）。git で戻せる。
- 確かめること：骨が51本、今の31本の名前と付け根の位置が変わらない、今のクリップで指の新しい節以外の姿勢が0の記録と同じ、頂点の重みの合計が1。**書き出したら止まり、ユーザーに一人称とエディターで手の見た目を確かめてもらう。**

**仕様：指の握り（F-7、2026-12-04 にユーザーが決定）**
- `HumanBone` に指の役割を後ろへ足す（番号は固定）：`LeftThumbProximal = 15`・`LeftThumbIntermediate = 16`・`LeftThumbDistal = 17`、続けて `LeftIndex…`・`LeftMiddle…`・`LeftRing…`・`LeftLittle…`（〜29）、同じ順で `Right…`（30〜44）。推測は「`Index.L` → 付け根、`Index2.L` → 中、`Index3.L` → 先」。Captive の `.rig.json` に足す。
- `FingerCurl`（新しいコンポーネント。`IPoseModifier` を実装、手1つに1つ。`LimbRole` で左右を指定）が、**握る強さ 0〜1** で指の各節を曲げる。
  - 設定（保存）：指ごとの曲げる軸（骨のローカル）と、各節の最大の角度（度）。親指は別の値。切り替えの時間（既定 0.15 秒）。
  - 頼み（毎フレーム、保存しない）：握る強さ。頼み手は `PlayerInventory` だけなので優先度は付けない。頼みが無いフレームは掛けない（クリップの指のまま）。
  - 掛け方：クリップの姿勢の各節に、軸まわりの回転「最大の角度 × 強さ」を足す。強さが変わったら、切り替えの時間をかけて変える（持ち替えで指が飛ばないように）。
  - 掛ける順（`GetPoseModifierOrder`）は腕の IK の後・顔の前。指の曲げは手の骨より先の骨だけを動かすので、腕の結果を変えない。
- `ItemComponent` の `GripCurl`（キー `"GripCurl"`）を、持っている間の握る強さとして `PlayerInventory` が渡す。値は F-7 で一人称を見て決め、3つの Prefab と両シーンの持ち物を直す（ライターは浅め、バールは深め、など）。
- Inspector に試しのスライダー（保存しない）を出し、強さを動かして見られるようにする。
- 指の骨が見つからない役割は掛けずに、Inspector に出す（警告は1回）。

**確かめること**
- F-1：Prefab を置いても、Prefab を更新しても `GripPointUUID` の参照が切れない。同じ Prefab を2つ置いて、それぞれ自分の `Grip` を参照する。
- F-2：届く範囲、肘の曲がり方、近接面での欠け、何も持たない腕がクリップに戻る、手持ち時の大きさ、瓶を投げた後の大きさ、見上げ・見下ろし・しゃがみ、素早く上下を見ても持ち物が手から離れない（同じフレームで置く）、手が届かない目標でも持ち物が手について行く、手の姿勢が無いときに目標の位置に置かれる、Pause 中にギズモで `Grip` を動かすと手の中の持ち物が動く。
- F-3：2個目のライターを拾えない、スロットが満杯でもライターを拾える、同じフレームの右手と左手の入力、UI 表示中と Pause 中に点かない、**点けた瞬間にライターが手の中でずれない**（ずれていたら止まってユーザーに伝える。2つのモデルの原点はユーザーが Blender でそろえる）。
- F-6：上の「指の関節」の確かめること。
- F-7：持つと指が閉じる、持ち替えで滑らかに変わる、何も持たなければクリップの指に戻る、腕と顔の結果が変わらない。
- 全体：Release での通常の遊び。

**作らないこと**：アイテムを捨てる操作、古いライターのデータの移し、持ち物を隠す処理（F-4）、指ごとの細かい握りの形（持ち物ごとの強さ1つだけ）、ドアを開ける動き。

---

### フェーズG　使う動き（瓶を投げる）

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| G-1 | `HandMotion`（キーと緩急で、基準から見た手の位置と向きを求める計算）をテスト付きで足す | 足す |
| G-2 | `BottleItem` に投げる動きの定義を持たせ、`PlayerInventory` が動きを再生して「使う」時刻に1回だけ `Use` を呼ぶ。`BottlePrefab` に定義を足す | 変える＋データ |

**フェーズの終わりにできること**：瓶を使うと、右腕が振りかぶって投げ、手を離れた瓶が飛ぶ。

**なぜ必要か**
瓶を使うと手を離れて飛びますが、その前後で腕は動かず、持ち物も振りかぶりません。投げる手応えがありません。

**仕様**
- 「手の動き」（`HandMotion`）を、**基準付きのキーと緩急**で作る。時刻ごとの**手先の点**の位置と向き（キー）を緩急カーブ（B と同じ `TimeCurve`）でつなぐ。腕は `LimbIK` でその位置へ動き、瓶は F-2 と同じく完成した手について行く（12章）。
- 位置は基準から見て書く。瓶を投げる動きは**カメラから見た位置**。どこを向いていても、画面の中では同じように投げて見える。Blender でクリップを作る必要が無く、エディターで調整できる。
- 最初に作るのは**瓶を投げる動き1つ**。
- **「使う」瞬間**（`useTime` を通過した LateUpdate）に、手について置いた後の瓶の位置を `useOrigin`、そのときのキーの前方向を `useDirection` として `ItemUseContext` に入れ、今の `BottleItem::Use` を**1回だけ**呼ぶ。今の `UseSelectedItem` は呼んだ時点のアイテムの位置と基準の前方向を使っている（[PlayerInventory.cpp:135](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp#L135)）。表示だけ後から合わせても、投げる位置と見た目の時刻差は直らないため。
- 投げたら瓶は手を離れ、後は今の飛ぶ処理に任せる。同じ動きで2回投げない。
- **取り消し**：「使う」の前に、持ち替えた・瓶が消えた・演出が右手を取った、のどれかが起きたら動きを取り消す（瓶は投げない）。瓶は狙う相手がいなくても投げられるので、「視線が外れた」は取り消しの条件にしない。
- 動きの最中は、右腕に「使う動き」の優先度で頼む（「持つ」より勝つ）。演出が来れば演出が勝つ。

```mermaid
sequenceDiagram
    participant In as 入力（使う）
    participant Inv as PlayerInventory
    participant HM as HandMotion（計算だけ）
    participant IK as LimbIK（右腕）
    participant Bottle as BottleItem

    In->>Inv: 使う（瓶を持っている）
    Inv->>Inv: 動きを始める（定義の写し・経過0・使ったか=いいえ）
    loop 毎回の更新
        Inv->>HM: Evaluate(定義, 経過)
        HM-->>Inv: カメラから見た手先の点の位置と向き
        Inv->>IK: 使う動きの頼み（カメラ基準）
        alt 持ち替え・瓶が消えた・演出が右手を取った
            Inv->>Inv: 動きを取り消す（投げない）
        end
        Note over Inv,IK: LateUpdate：腕の姿勢を仕上げた後、瓶を手先の点に置く（F-2）
    end
    Inv->>Inv: useTime を通過した LateUpdate で、手に置いた瓶の位置とキーの前方向を求める
    Inv->>Bottle: Use(useOrigin, useDirection)（1回だけ）
    Bottle->>Bottle: ReleaseToWorld して飛ぶ
    Inv->>Inv: 動きを終える → 右手は空（クリップの腕へ戻る）
```

**設計**

```cpp
// System/Animation/HandMotion.h（GameObject を知らない計算だけ）
// 番号は Prefab に保存するため固定する。
enum class HandMotionSpace { Camera = 0 };

struct HandMotionKey
{
	float time = 0.0f;							///< 動きの始めからの秒
	DirectX::SimpleMath::Vector3 position;		///< 基準から見た手先の点の位置
	DirectX::SimpleMath::Vector3 rotation;		///< 基準から見た手先の点の向き（度）
};

/** @brief 使う動きの定義。Prefab に保存する */
struct HandMotionDefinition
{
	HandMotionSpace space = HandMotionSpace::Camera;
	std::vector<HandMotionKey> keys;
	std::optional<TimeCurve> curve;
	float useTime = 0.0f;	///< アイテムを使う瞬間（秒）
};

namespace HandMotion
{
	/**
	 * @brief 経過時間での、基準から見た手先の点の位置と向きを求める
	 * @return キーが無い・不正なら false
	 */
	bool TryEvaluate(const HandMotionDefinition& definition, float elapsed,
		DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Quaternion& rotation);
	float GetDuration(const HandMotionDefinition& definition);
}
```

```cpp
// PlayerInventory（実行中だけの状態。保存しない）
struct ActiveHandMotion
{
	HandMotionDefinition definition;	//始めたときの定義の写し。途中で Prefab を直しても動きが崩れないように
	GameObjectReference item;
	float elapsed = 0.0f;
	bool hasUsed = false;
};
std::optional<ActiveHandMotion> mActiveHandMotion;
```

- 定義は `BottleItem` に持たせ、瓶の Prefab に保存する（キー例 `"ThrowMotion"`）。別のファイルや専用の編集画面は、2つ目のアイテムで同じ動きを使い回すと決まってから。
- `UseSelectedItem` は、持ち物が動きの定義を持っていれば `Use` を直接呼ばずに動きを始める。持っていなければ今のまま。

**直す JSON**：`BottlePrefab` に投げる動きの定義（キーの列・緩急・使う時刻）を足す。

**確かめること**：投げる見た目と「使う」時刻が合う、`BottleItem::Use` が1回だけ、ボタンの長押しで2回投げない、Pause から戻った直後に2回投げない、取り消しの3つ、同時に左手で点火、演出の頼みが来たとき瓶は手について行き投げは取り消される、投げる前の着地点の予測と実際の投げがずれない。

**作らないこと**：ドアを開ける動き、上半身のクリップを重ねる仕組み、手の動きの編集画面、2つ目以降のアイテムの動き。

---

### フェーズH　モデルとクリップのフォルダ分け

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| H-1 | `AssetRegistry` が `assets/Mesh`・`assets/Animation`・`assets/Model`（移し終えるまで）を走査し、モデルとクリップの一覧を分ける。Inspector の欄をそれぞれの一覧にする。モデルの読み込みの失敗を3つの原因に分けて出す | 変える（エディター） |
| H-2〜 | アセットを参照し合う単位（キャラ1体・家具のまとまり）ごとに移し、切れる相対パスとテストのパスを直す。1まとまり1コミット | 移す（ファイルだけ）＋データ |
| H-最後 | `assets/Model` の走査を外す | 消す |

**フェーズの終わりにできること**：モデルの欄にはモデルだけ、アニメーションの欄にはクリップだけが並ぶ。モデルを読めないときに原因が分かる。

H-1 の時点ではまだファイルが `assets/Model` にあるので、`assets/Model` の物はどちらの一覧にも出ます（今と同じ見た目）。移すたびに欄が短くなります。

**なぜ必要か**
`AssetRegistry` は `assets/Model` 以下の `.obj` `.fbx` `.x` を1つの一覧に入れ（[AssetRegistry.cpp:143](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L143)）、Inspector の「スケルタルモデル」と「アニメーション」はどちらもこの一覧から選びます。
- 選択肢が418件あり、選ぶのに手間がかかる。
- クリップをモデルの欄に選んでもエラーにならず、何も描かれないだけ。原因（キーが無い・解析できない・メッシュが入っていない）の区別もつかない（[SkeletalMeshRenderer.cpp:154](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L154)・[165](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp#L165)）。

**仕様**

| 置き場所 | 入れる物 |
|---|---|
| `assets/Mesh/〈名前〉/` | メッシュとそのテクスチャ・MTL・`.rig.json`（D）。静的な家具もキャラのメッシュもここ |
| `assets/Animation/〈キャラ〉/` | クリップと、その横の `.events.json`（イベント・区間・緩急） |

- `AssetRegistry` は2つのフォルダを別々に走査し、**モデルの一覧**と**クリップの一覧**を作る。Inspector のモデルの欄はモデルの一覧だけ、アニメーションの欄はクリップの一覧だけを出す。
- **保存済みのシーンはキーの上では壊れない**。一覧のキーは拡張子を除いたファイル名だけで、フォルダを含まないため。JSON は直さない。
- 移す途中は、新しいフォルダを先に、`assets/Model` を後に走査する。同じキーが両方にあれば新しい方を使い、警告する。今の一覧は同じ名前が2つあると先に見つけた方を使う（[AssetRegistry.cpp:18](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp#L18)）ので、順番を決めておかないと、どちらが使われるかが走査の順しだいになるため。全部を移し終えたら `assets/Model` の走査を外す。
- メッシュとアニメーションの両方を持つ FBX は `Mesh/` に置き、同じファイルをクリップの一覧にも出す（例外）。移すときに1本ずつ確かめる。
- モデルの読み込みに失敗したら、原因を3つに分けてログと Inspector に出す。

```mermaid
flowchart LR
    subgraph Scan["AssetRegistry の走査"]
        M["assets/Mesh/**"] --> ML["モデルの一覧"]
        A["assets/Animation/**"] --> AL["クリップの一覧"]
        O["assets/Model/**<br/>（移し終えるまで）"] -. "まだ移していない物だけ<br/>同じキーは警告" .-> ML
        O -.-> AL
    end
    ML --> I1["Inspector：スケルタルモデルの欄"]
    AL --> I2["Inspector：アニメーションの欄"]
```

**設計**

```cpp
// AssetRegistry（足す物の形）
enum class AssetKind { Model, AnimationClip };
const std::vector<std::string>& GetKeys(AssetKind kind) const;

// SkeletalMeshRenderer の読み込み結果（Inspector に出す）
enum class SkeletalModelLoadError { KeyNotFound, ParseFailed, NoMesh };
```

- 移す作業はコードの変更と別のコミットにする。FBX・OBJ・MTL・画像は参照し合う単位でまとめて移す。
- フォルダの深さが変わると切れる参照を、移すたびに直す。
  - OBJ の中の `mtllib ../mansion_v04.mtl` のような1つ上を指す書き方（`assets/Model/Mansion_Horror_v04/doors/COL_Door_BathroomHall_v04.obj`）。
  - テストに直接書いたパス（[OutlineSmokeTest.cpp:42](../tests/OutlineSmokeTest.cpp#L42) の `assets/Model/Locker/lockerbody.obj`）。
  - テクスチャはモデルと同じフォルダから探す（[MeshRenderer.cpp:228](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L228)）。

**確かめること**：0で記録した旧シーンのすべてのキーが、移す前と同じファイルに解決される（一覧で比べる）。同じ名前の警告、両用の FBX、OBJ の相対パス、直接パスを使うテスト、覗き込みなどの先読み。

**作らないこと**：一覧の検索欄（未採用の案⑤）、キーへのフォルダの付加。

---

### フェーズI　アニメーションのプレビュー

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| I-1 | 最小のプレビュー（モデルとクリップを選ぶ・再生・シーク・イベントと区間の帯・カメラ） | 足す（エディター） |
| I-2 | `AnimationAssetEditSession`（編集中のコピー）を足し、イベントと区間の編集をプレビューへ移す。Inspector のイベント編集を消す | 移す（エディター） |
| I-3 | 役割（`HumanoidRig`）の編集をプレビューへ移す。Inspector の役割の欄を消す | 移す（エディター） |
| I-4 | IK の試しをプレビューへ移し、`LimbIK` の Inspector の「Limb IK Preview」を消す | 移す（エディター） |
| I-5 | 緩急カーブの編集をプレビューに足す | 足す（エディター） |

**フェーズの終わりにできること**：シーンを開かずに、動き・イベント・区間・役割・IK・緩急を1か所で見て直せる。保存するまで、編集中の値は他のキャラに効かない。

#### I-1　最小のプレビュー

**なぜ必要か**
動きはシーンにいるキャラの Inspector でしか見られず、UI が重なって見にくい。暗いシーンでは形も分かりにくい。区間や緩急を決めるのに、シーンを開いてキャラを探す手間がかかります。

**仕様**
- エディターに「アニメーションプレビュー」パネルを作る。シーンとは別に、モデル1体・床のグリッド・ライト1つだけの小さな世界を描く。
- できること：モデルとクリップを選ぶ、再生・一時停止・シーク、今の時刻（秒と tick）の表示、点のイベントと区間の帯の表示、カメラを回す・寄せる。編集はまだしない。
- **パネルはコンポーネントを使わない**。再生と姿勢は `System` の `AnimationBlender` と姿勢の計算を直接使う。`Animator` などを置くと、GameObject とシーンが要り、ゲーム側へイベントが届いたり AI が動いたりするため。依存は「プレビュー → `System`」だけ。
- イベントの試聴（`PlaySE`）は、パネルの中だけで鳴らす。ゲーム側へは通知しない。
- Release では作らない（エディターの初期化の中で作る）。

**設計**

```mermaid
sequenceDiagram
    participant MainLoop as メインループ（エディター）
    participant Panel as AnimationPreviewPanel
    participant RT as PreviewRenderTarget
    participant Sys as AnimationBlender・SkeletalMesh
    participant ImGui as ImGui

    MainLoop->>Panel: Update(deltaTime)（Edit・Pause・Play のどれでも）
    Panel->>Sys: 時間を進める・姿勢を求める（パネル専用の再生状態）
    MainLoop->>Panel: RenderPreview()（ImGui を描く前）
    Panel->>RT: 描画先を付ける・ビューポートを設定
    Panel->>Sys: モデル・グリッドを描く
    Panel->>RT: 描画の状態を元に戻す
    MainLoop->>ImGui: パネルを描く
    ImGui->>RT: SRV を画像として表示
```

- `AnimationPreviewPanel`（`System/Debug`）：パネルの窓・選んだモデルとクリップ・パネル専用の `AnimationBlender`・カメラを持つ。
- `PreviewRenderTarget`：パネル専用の RTV・DSV と表示用の SRV。
  - 同じテクスチャを描画先と読み込みに同時に付けない。
  - 変えたビューポート・定数バッファなどの描画の状態は元へ戻す。今の画面外テクスチャを使い回すと、シーンの画面に干渉するため。
  - パネルの大きさを変えたとき・閉じたときに作り直す・解放する。

**確かめること**：Edit・Pause・Play でゲームのイベントや AI に影響しない、シーンの画面が変わらない、リサイズと閉じる、描画の状態の復元、Release で作られない。

**作らないこと**：編集（6b）、複数のモデル、手の動きの編集。

#### I-2〜I-5　プレビューで編集する

**なぜ必要か**
今のイベント編集は共有のテーブルを直接書き換えるので（[AnimationEventEditor.cpp:94](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp#L94)）、編集の途中の値が、実行中のすべてのキャラにすぐ効きます。見やすい場所で、保存するまで他に影響しない形で編集したい。

**仕様**
- 移す順番：イベント（点と区間）→ 役割（`HumanoidRig`）→ IK の試し → 緩急カーブ。
- 編集中のコピーを持ち、保存するときに確かめてから共有のデータを差し替える。保存に失敗したときは今のデータのまま。
- Play 中に保存すると、流れている再生にもすぐ効く（振りの途中なら、その振りの途中から新しい区間になる）。これは許容する。
- プレビューで同じことができるようになったら、Inspector の編集（イベント編集・Limb IK Preview）は消す。
- 書き換えはメインスレッドだけ。

**設計**
- `AnimationAssetEditSession`：1つのクリップ（またはモデル）について、`AnimationEventTable`・`TimeCurve`・`HumanoidRig` の編集中のコピーと「変更あり」の印を持つ。`Save()` で検証 → ファイルへ書く → 成功したら共有のデータを差し替える。

**確かめること**：編集中は他のキャラに効かない、保存したら効く、保存に失敗したら変わらない、イベントだけ保存してもカーブが消えない、役割の保存と読み込みの往復。

**作らないこと**：帯のドラッグ、手の動き（`HandMotion`）の編集画面（G の後で要れば）。

---

### フェーズJ　使われていないアセットの削除

**このフェーズのコミット**

| 番号 | やること | 種類 |
|---|---|---|
| J-1 | 削除の候補一覧を取り直し、ユーザーが確かめる | 確認 |
| J-2 | 制作用ファイル（`.blend`・`.py`）を、一覧の対象外の制作専用フォルダへ移す | 移す（ファイルだけ） |
| J-3 | ユーザーが確かめた物を消す | 消す |

**なぜ必要か**
`assets/Model` の FBX / OBJ は418件で、そのうち269件（約83 MiB）はシーン・Prefab・コード・テスト・JSON のどこにも名前が見つかりません（Codex の集計）。選択肢が多く、どれが今使っている物か分かりにくい。ただしこれは「名前で検索して見つからなかった」**候補**で、本当に使われていない件数ではありません。

**仕様**
- フォルダ分け（H）が終わった後に、削除の候補一覧を取り直す。
- 名前の検索以外の使われ方も確かめる：名前を組み立てて選ぶ所、拡張子付きのパス、テクスチャや制作データからの参照、Inspector から選んで保存したもの。
- ユーザーが確認してから、**最後の独立した変更として**消す。コミットしていないファイルは git で戻せないので、消す前にコミットするか対象から外す。
- `.blend`・`.py` などの制作用ファイルは、一覧の対象外の制作専用フォルダへ移す。書き出しスクリプトの相対パスとテクスチャの参照を確かめる。`assets/Model/AGENTS.md` の「元のモデルを残す」決まりは守る。

**確かめること**：削除の後に全シーンと Prefab を開いて、警告が増えていない。Debug と Release でビルドと起動。

## 4. ファイルの置き場所

```mermaid
flowchart TB
    subgraph SysModel["System/Mesh/Model（今のまま置く物）"]
        direction LR
        M1["SkeletalMesh"]
        M2["AnimationClip"]
        M3["AnimationBlender（緩急を通す）"]
        M4["AnimationEvent（区間を追加）"]
        M5["PoseRecord（新）"]
        M6["TwoBoneIK"]
    end
    subgraph SysAnim["System/Animation（新）"]
        direction LR
        A1["TimeCurve"]
        A2["HumanoidRig"]
        A3["HandMotion"]
    end
    subgraph CompAnim["Component/Animation（新）"]
        direction LR
        C1["Animator"]
        C2["IPoseModifier"]
        C3["LimbIK・LimbIKTypes"]
        C4["LookAtIK"]
        C5["AnimationEventSound"]
        C6["FingerCurl（F-7）"]
    end
    subgraph Game["Component（ゲーム側）"]
        direction LR
        G1["WeaponHitbox（新）・EnemyAttack・StateAttack"]
        G2["PlayerInventory・ItemComponent・BottleItem"]
        G3["PlayerAnimator・EnemyAnimator"]
    end
    subgraph Editor["System/Debug"]
        direction LR
        E1["AnimationPreviewPanel（新）"]
        E2["AnimationEventEditor"]
    end
    subgraph AssetDir["assets"]
        direction LR
        F1["Mesh/〈名前〉/<br/>.fbx・テクスチャ・.rig.json"]
        F2["Animation/〈キャラ〉/<br/>.fbx・.events.json（イベント・区間・緩急）"]
    end
    CompAnim --> SysAnim
    CompAnim --> SysModel
    SysAnim --> SysModel
    Game --> CompAnim
    Game --> SysAnim
    Editor --> SysAnim
    Editor --> SysModel
    E1 -. "保存時に検証して書き出し" .-> AssetDir
```

- `SkeletalMesh`・`AnimationClip`・`AnimationBlender` は今の `System/Mesh/Model` に置いたまま（B1 は許容）。新しく作る `System` の物だけを `System/Animation` に置く。
- 「エディターは `System` だけに依存する」は、新しく作る `AnimationPreviewPanel` の決まり。今の `Debugger` は Inspector を出すためにゲームのコンポーネントを既に知っているので、エディター全体の決まりにはしない。
- コミットを分けるときは、`.vcxproj`・`.filters`・ファクトリーの登録・テストのインクルードとリンクを同じ変更でそろえる。

## 5. 全フェーズに共通の決まり

| 決まり | 中身 | なぜ |
|---|---|---|
| 移す変更と挙動を変える変更を分ける | 別のコミットにする | 移しただけで結果が変わらないことを確かめてから、挙動を変えるため |
| 毎コミットでビルドとテストを通す | Debug と Release の x64。既に失敗しているテストは、基準での失敗の内容と同じかを比べる | テストのランナーは直前の Debug x64 のリンクログを使うので、比べるたびに対応するビルドをする |
| テストは2種類 | 今のテストで結果が変わらないことの比較と、新しい経路を実際に通るテスト | 古い API を直接呼ぶテストだけでは、ファクトリー・Prefab・シーンから新しいコンポーネントを通る経路を確かめられない |
| ヘッダーの依存を減らす | ゲーム側のヘッダーには `Animator`・`LimbIK` などを前方宣言で書き、`#include` は `.cpp` に置く。`LimbIKRequest` や優先度の enum のような小さい型だけを専用の小さなヘッダーに分ける | コミット `605bf6af` の方針。1つのヘッダーを直したときに再ビルドされる範囲を小さくするため |
| 同じ GameObject のコンポーネントは使うときに探す | `Start` で探した生のポインタを持ち続けない。同じ種類が複数あれば役割で選ぶ（`LimbIK` は腕） | 相手が先に削除されたとき、消えたメモリを触るため |
| 別の GameObject の物は UUID で持つ | 今の `GameObjectReference` を使い、読み込みが終わった後（メインスレッド）に解決する | 読み込みは別スレッドで動く（[SceneBuilder.cpp:40](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp#L40)） |
| 読み込みのスレッドで作った物は、公開した後に書き換えない | `.rig.json`・緩急・区間。編集で書き換えるのはメインスレッドだけ | `ResourceManager` のミューテックスが守るのはキャッシュの検索・登録・消去だけのため |
| Release の入口に置く | コンポーネントの登録、Rig・イベント・緩急の読み込みは、アプリの初期化やシーンの読み込みに置く。プレビューはエディターの初期化の中 | Debugger の初期化に置くと、Release で動かないため |
| JSON | 変換コードは書かず、フェーズごとの「直す JSON」（一覧は6章）を直して保存し直す。キーの文字列は変えない。enum は固定の番号。無いキーは既定値で読む | 0章の方針 |
| コメント | AGENTS.md のコメント規約に従い、新しい関数には日本語の Doxygen、衝突判定・補間・行列・epsilon・特殊な分岐には「なぜ」のコメント | 衝突判定と姿勢の計算は、コードだけでは意図が読み取りにくいため |
| enum の表示名 | 名前の表を手書きせず `EnumUtility` を使う。`Count` のような終端の値を入れない（数は `EnumUtility::GetCount<T>()`） | 値を足したときに表示とずれないため |

## 6. 直す JSON の一覧（コミットごと）

変換コードを書かない代わりに、次のファイルを直して保存し直します。直し方は手作業か使い捨てのスクリプト（リポジトリに残さない）で、直した後にエディターで読み込み → 保存して書式をそろえます。

| コミット | ファイル | 直す所 |
|---|---|---|
| A-5 | AlphaScene・NPCTestScene・DebugScene の Warden | `WeaponHitbox` を足す（骨の名前・刃元・刃先・半径） |
| A-6 | `Warden_Player_Overhead_v26.events.json`（新） | `Hitbox` の区間 |
| A-9 | AlphaScene・NPCTestScene・DebugScene の Warden | `EnemyAttack` の `HitTiming` を消す |
| B-3 | AlphaScene・NPCTestScene・DebugScene の Warden | `EnemyAttack` の `AttackDuration` を消す |
| B-4 | `Warden_Player_Overhead_v26.events.json` | `TimeCurve` を足す（`Events` と `Hitbox` の区間は残す） |
| C-2 | AlphaScene（2体）・NPCTestScene（2体）・DebugScene（1体）・ParticleScene（1体）・`CivilianWomanPrefab`（基準4ファイル6体、今の HEAD で5ファイル7体） | `Animator` を足し、Renderer の `AnimationPass`・`Playing`・`Loop`・`PlaybackSpeed` を同じキーの文字列で移す |
| C-3 | AlphaScene・NPCTestScene の Warden | `AnimationEventSound` を足す |
| D-2 | Warden と Captive のメッシュの `.rig.json`（新） | 役割の割り当て |
| E-1 | DebugScene の Warden | 首の保存のキーが無いので、今の既定値の `LookAtIK` を足す |
| E-1 | AlphaScene・NPCTestScene の Warden | `LookAtIK` を足し、`EnemyAnimator` の `NeckLookShare`・`MaxLookYaw`・`MaxLookPitch` を同じキーで移す。`NeckBone`・`HeadBone` を消す |
| E-2 | AlphaScene・NPCTestScene の Warden | `LimbIK`（左腕）を足す |
| F-1 | `LighterPrefab`・`CrowbarPrefab`・`BottlePrefab`、AlphaScene と NPCTestScene に置いてあるライター1・バール1・瓶2 | 子 `Grip` を足し、`ItemComponent` の `GripPointUUID` からつなぐ（時計の分針には付けない） |
| F-2 | AlphaScene・NPCTestScene の Player、3つの持ち物の Prefab と両シーンに置いてある持ち物 | Player に `LimbIK`（左腕・右腕、右腕と左腕の手先の点）。`HeldScale` で手持ち時の大きさを調整する。`HeldPosition`・`HeldRotation` を「カメラから見た手先の点の位置と向き」として F-0 で決めた値にする（キーの文字列はそのまま） |
| F-5 | — | 欠番。シーン・Prefab の `HeldScale` を残す |
| F-6 | `Captive_v01.blend`・指の頂点を持つメッシュの FBX | 指に関節を足して書き出し直す（ファイル名とキーは変えない） |
| F-7 | Captive のメッシュの `.rig.json`、AlphaScene・NPCTestScene の Player、3つの持ち物の Prefab と両シーンに置いてある持ち物 | 指の役割を足す。Player に `FingerCurl`（左手・右手）を足す。`ItemComponent` に `GripCurl` を足す |
| G-2 | `BottlePrefab`、両シーンに置いてある瓶2 | 投げる動きの定義（`ThrowMotion`） |
| 対象外 | `assets/Model/Mansion_Horror_v04/TestScene_before_v04.json` | ゲームのシーン一覧に無い古い制作用の写しなので直さない |
| H-2〜 | 無し | キーにフォルダを含まないので、シーンと Prefab の JSON は直さない |

## 7. 許容すること（作らないこと）

今は動いていて遊びに影響が出ていないので、直しません。困ったときは第5版（[AnimationRedesignProposal_v5.md](AnimationRedesignProposal_v5.md)）の同じ記号の節に直し方があります。

| 記号 | 問題 | 許容したときに起きること | 困ったら |
|---|---|---|---|
| B1 | `SkeletalMesh` が形・骨・クリップの読み込みを兼ねている | 中が読みにくいだけ | `Skeleton` を取り出す |
| B2 | クリップと骨を毎フレーム名前で突き合わせ、合わない骨があっても警告しない | 間違ったクリップを選ぶと黙って T ポーズなどに崩れる。プレビューで見れば気づける | `ClipBinding` を作る |
| B4 | 鉈など人の体ではない骨を名前で打つ | 打ち間違えると火花や当たりが出ない。`WeaponHitbox` は見つからないときに警告する | `BoneReference` を作る |
| C2 | クリップ名が文字列で散らばり、先読みもコンポーネントごと | H で一覧は分かれるので選ぶ手間は減る | 枠を `enum class` にし、先読みをまとめる |
| C3 | 時間の進め方の意図が API から読めない | 読みにくいだけ | 「自動で進める」と「外から位相を渡す」を分ける |
| C5 | 1回だけ流すクリップも「毎フレーム言い直す」仕組みに乗っている | 攻撃の間に追跡が挟まるので、今は攻撃が毎回最初から流れる。攻撃から攻撃へ直接つなぐと最初から流れない | 連続攻撃を作るときに再生番号を入れる |
| D1 | イベント名が自由入力の文字列 | 打ち間違えても何も起きず、気づけない | `enum class` にする |
| D3 | 覗き込みの手の時刻が、クリップとは別の場所に数字で書いてある | クリップを作り直したら数字も直す | 印をクリップのイベントに置く |
| D4 | イベントの受け取り側の寿命と有効状態が決まっていない | 「通知の中でコンポーネントを足し引きしない・同じキャラの再生を切り替えない」をコードの決まりとして守る | 通知中の変更を予約にする |
| E1 の一部 | 鉈の位置が1フレーム古い | 判定が約17ミリ秒遅れる。フレームが大きく落ちると、弧の外側をかすめる当たりを外すことがある | 描画せずに◯秒目の骨を求める入口を足す |
| E3 の一部 | 振りの途中で区間を保存すると、その振りの途中から新しい区間になる | 2回当たることは無い。1回も当たらないことはある | 再生を始めたときの版を使う |
| F3 | 肘の向きがアニメーションの上腕しだい | 歩きで腕を振ると肘が少し揺れる | 肘の向きの目安を足す |
| G4 | 手首がねじれて見えるおそれ | 手の向きを目標として自然な向きに決める（12章の持ち方）ので起きにくい。目立てば F-2 で報告する | ねじれの一部を前腕に分ける |
| G7 | ライターを点けてモデルが差し替わると、手の中でライターの位置や向きがずれるおそれ | F-3 で点けた瞬間にずれていたら、Codex は止まって伝え、ユーザーが Blender で2つのモデルの原点をそろえる（コードは足さない） | — |

指が開いたまま（第5版 G5）は、許容をやめて F-6・F-7 で直します（12章）。

作らないと決めた物：新旧の判定のスイッチ、アイテムを捨てる操作、古いライターのデータの移し、古い JSON の読み込み時の変換、連続攻撃、ドアを開ける動き（後回し）、演出で手を取られた持ち物を隠す処理（持ち物は手について行く）、上半身だけのクリップを重ねる仕組み。

## 8. 提案書（第6版）との違い

この文書を書くときに、提案書から変えた所です。提案書を直すまでは、こちらを正とします。

2026-12-03 にユーザーと見直しました。
- 「鉈の判定の結果の渡し方」「攻撃の終わりの抜け道」「`AttackDuration`」は、表のとおり採用（ユーザーが決定）。
- グリップポイントを数値のプロパティで設定する案を取り消し、提案書どおり子オブジェクト `Grip` で設定することにした。値にした理由（Prefab の中の UUID 参照の解決が要らない）は誤りで、今の Prefab は参照する側とされる側の UUID を一緒に付け替えるため。
- 「姿勢の仕上げを呼ぶ所」は、`Scene` が `Animator` を名指しで呼ぶ形をやめ、どのコンポーネントでも使える `LateUpdate` を足す形にした（ユーザーが決定）。
- 「`AnimationEventSound` の呼ばれ方」は、専用の入口にする変更を取り消し、提案書どおり他と同じ受け取り側の1つにした（ユーザーが決定）。今の「音が先」の順番は保たない（遊びは変わらない）。
- Codex のレビューの後（2026-12-03）、ユーザーが2つを決定：攻撃に入るときに1回だけプレイヤーの方を向き、振っている間は向きを固定する（A-7）。家具を壊す攻撃もプレイヤーと同じく鉈の区間で判定する（A-9。`HitTiming` を消す）。そのほかのレビューの指摘は11章。
- 「攻撃のクリップの見分け方」は、表のとおり採用（ユーザーが決定）。これで見直しは終わり。実装の順番を提案書から変えた所は2.4にある。

| 項目 | 提案書 | この文書 | 理由 |
|---|---|---|---|
| 鉈の判定の結果の渡し方 | `WeaponHitbox` → `EnemyAttack` | `StateAttack` が `WeaponHitbox` から受け取り、`EnemyAttack` に渡す | `WeaponHitbox` が `EnemyAttack` を知らなければ、プレイヤーの武器など別のダメージの係と組み合わせられる |
| 攻撃のクリップの見分け方 | 書いていない | `PoseRecord` に記録した現在のクリップに `Hitbox` の区間があるか | `WeaponHitbox` にクリップ名を打たずに済む（C2 の文字列を増やさない） |
| 古いデータの引き継ぎ（I1） | Renderer だけのデータから `Animator` を作る互換の表 | 互換は作らず、C-2 で JSON を直す | 既存の JSON の変換コードは書かない方針（ユーザーが決定） |
| イベントの音（D2） | `AnimationEventSound` が無いキャラは Renderer の音をそのまま鳴らす | 無ければ鳴らさない。Warden の JSON に付ける | 同上。2重に鳴らさない決まりも単純になる |
| 音と他の受け取り側の順番（D2） | `Animator` の通知の入口で音を最初に処理する | 音の係も他と同じ一覧に入れ、順番はコンポーネントの並び順に任せる | 同じ瞬間の音の前後は聞いても分からない。`Animator` が音の係を知らずに済み、呼ぶ所が1か所なので2回鳴ることも無い |
| 姿勢の仕上げを呼ぶ所 | シーンの更新の末尾 | どのコンポーネントでも使える `LateUpdateRuntime`・`LateUpdateEditor` を足し、`Animator` はそこで作る。`Scene` は3つの更新の `Destroy()` の前に、全員へ声をかけるだけ | カメラ（`Camera0`）は `Player` の後に更新される別の GameObject なので、全員の後でないと手が持ち物から遅れる。`Scene` にコンポーネントの型を知らせない。`Scene::Destroy` の前なら、削除の印の付いた目標を見て外せる。Edit・Pause でも姿勢を作る |
| 攻撃の終わりの抜け道 | クリップが見つからないときは攻撃を始めない | それに加えて、攻撃中に攻撃のクリップの姿勢が来なければ追跡へ戻す | `Animator` が無効になったときに攻撃の状態に閉じ込められないように |
| `AttackDuration` | 段階4から使わない | B-3 で値と JSON のキーも消す | 使わない値が Inspector に残ると、調整しても効かない欄になるため |

## 9. 決まっていないこと

2026-12-04 に、ここにあった項目をすべてユーザーが決めました（12章）。今、決まっていないことはありません。作っている途中で決まっていない所に当たったら、推測で決めずにユーザーへ確かめます。

| 項目 | 決定 | 理由 |
|---|---|---|
| 頼みの切り替えの時間 | 0.15 秒（`LimbIK` の設定の既定値。Inspector で変えられる） | 手が飛んで見えず、投げる動きの始まりも遅れない |
| 演出が持ち物の手を取ったときの持ち物 | 手について行く。隠さない（F-4 は欠番） | 持ち方を「手に持たせる形」にしたので、持ち物は手から離れない |
| 設置時と手持ち時の大きさ | `Transform.Scale` と `ItemComponent.HeldScale` で別々に設定する（F-5 は欠番） | ステージ上の大きさと一人称で見える大きさを個別に調整できる |
| 胸の高さ（壁越しの光線の始点） | `EnemyAttack` の値のまま。`HumanoidRig` の `Chest` へは替えない | 胸が数センチずれても壁越しの結果はほぼ変わらず、コードも増えない |
| 物を壊す攻撃を鉈で判定するか | 鉈の区間で、狙った家具1つだけを調べる（A-9） | 狙った家具を直接渡すので、結果を1つしか返さない `Physics::OverlapCollider` を使わずに済む |
| 上半身のクリップを重ねる仕組み | 作らない | 指は F-7 のコードで曲げるので要らない。部分クリップを今の全身の混ぜ方で使うと、指定の無い骨をバインド姿勢として混ぜてしまう |
| 攻撃のクリップに緩急を入れるか | 入れる（B-4） | 仮のカーブで止まり、ユーザーが遊んで値を直す |
| 手首のねじれ（許容 G4） | 手の向きを自然な向きに決めて避ける。目立てば F-2 で報告 | 持ち物の向きに手首を合わせなくなった |
| 指（第5版 G5） | Codex が Blender のスクリプトで関節を足し（F-6）、コードで握る強さで曲げる（F-7） | 一人称で持ち物を握って見せるため |
| ライターのモデルの差し替え（許容 G7） | ずれていたら、ユーザーが Blender で2つのモデルの原点をそろえる | コードを増やさずに済む |
| 工数を減らす未採用の案 | どれも採らない。②緩急はループにも使える（今の仕様のまま）、④`Animator` は作る、⑤検索欄は作らない、⑥`HumanoidRig` を作る、⑦プレビューで編集もする（I-1〜I-5） | ユーザーが決定（④⑥は、`Animator` と `HumanoidRig` を既に選んでいたため） |

## 10. コード量の目安

`.h` と `.cpp` の純増の目安です（第5版の Codex の見積もりから、小さい版で外した物を引いた Claude の推定）。各フェーズの前後で実際の行数を測って直します。

| フェーズ | 本体の純増 | テストの純増 |
|---|---:|---:|
| 0 | 0 | 250〜400 |
| A | 460〜730 | 250〜350 |
| B | 250〜450 | 200〜350 |
| C | 400〜700 | 350〜550 |
| D | 300〜500 | 200〜300 |
| E | 300〜500 | 250〜400 |
| F | 380〜600 | 250〜370 |
| G | 300〜500 | 180〜300 |
| H | 250〜400 | 150〜250 |
| I | 700〜1,200 | 250〜470 |
| J | 0 | 0 |
| **合計** | **約 3,340〜5,580** | **約 2,330〜3,740** |

C は、互換の入口を作らず JSON を直す方針にしたので、表の値より少し減る見込みです。C-4 で仮に移す IK のコードは E で消えるので、C と E の差し引きでは増えません。

## 11. レビュー（第1回）を受けて足した決まり

Codex のレビュー（[AnimationImplementationSpecReview.md](AnimationImplementationSpecReview.md)）の指摘を、コミットごとの決まりとしてここにまとめます。**本文と食い違ったときは、この章に従います**。ユーザーが決めた2つ（向き直り・家具の鉈の判定）は、本文の A-5〜A-9 にも入れてあります。

### 11.1 言葉の決まり

| 言葉 | 意味 |
|---|---|
| フレーム | 画面を1回描く単位。`Game::Update → Draw` の1回 |
| サブステップ | 時間の倍率が1より大きいとき、`GameObject::UpdateRuntime` が1フレームを分けて回す1回分（`max(1, ceil(倍率))` 回）。`LateUpdate` と描画はフレームに1回 |
| クリップ秒 | クリップの中の時刻（秒）。区間・イベント・`PoseRecord` はこれで書く |
| カーブ前の秒 | トラックが持つ「速度を掛けた、緩急カーブを通す前の時刻」（B から） |
| 位相 | クリップ秒 ÷ クリップの長さ（0〜1） |
| tick | 画面の欄に出す整数。`クリップ秒 × ticksPerSecond` を四捨五入 |
| 許容 C5 など | 7章の「許容する問題」の記号。コミット番号（`C-5`）と区別するため、本文では「許容 C5」と書く |

### 11.2 全体

- **基準**：0 の記録は、実装を始める時点の `HEAD` で取る（レビュー中に女性 NPC の Prefab が増えたため）。この文書の行番号の根拠は `f37ff4ca` のまま。
- **テストの比べ方**：0 で、実行したコマンド・ビルドした SHA と構成・ログの場所・失敗したテストの名前と項目・終了コードを2回保存する。失敗の数が同じでも、失敗した項目が入れ替わったら失敗として扱う。既に失敗していたテストが直ったら、そう書いて基準を更新する。テストのスクリプトは更新時刻が最新の Debug のリンクログを拾うので、比べる前に必ず Debug x64 をビルドする。
- **0 で記録する物**：決まった入力で、**フレームごとの**姿勢（モデル空間）・体のワールド変換・IK を掛けた後の頭と手首・点のイベント・家具を壊した時刻・攻撃の終わった時刻。時間の倍率1と2の両方。期待値と比べるプログラムを同じコミットに入れる。
- **「遊びが変わらない」コミットで許す差**：C-3 の受け取り側の順番だけ。それ以外の差は、比べる値と許す誤差（行列の各成分で 1e-4 など）を、そのコミットの確かめることに書いてから実装する。
- **1.3 の図**は E-2 の後の完成形を描いている。更新順40で動くのは `StateAttack` ではなく `EnemyAIController`（その中で `StateAttack` が動く）。C-4 の時点ではまだ `IPoseModifier` は無い。

### 11.3 フェーズA

| コミット | 足す決まり |
|---|---|
| A-1 | スキンを作り直す印を立てるだけ（モデルを替えた次の描画がバインド姿勢のままになる不具合の修正）。`PoseRecord` を空にする処理は A-3 で足す |
| A-2 | イベント1件ずつ `Time`・`Duration` の型・有限・範囲を検証し、**不正な区間だけ**捨てる（今は1件の例外でファイルの全イベントが消える）。区間（`Duration` > 0）と `Hitbox` という名前のイベントは、点のイベントとして通知しない（長さ0の `Hitbox` も通知しない）。読み込みと編集で同じ検証を通す。検証にクリップの長さが要るので、`.events.json` はクリップを読んだ後に検証する。今の5本を読み → 保存 → 読みして、点のイベントの通知が同じことを確かめる |
| A-3 | `PoseRecord` は本文の形（現在のクリップ1件のキー・長さ・区間を値で写す、自然に終わりに着いた印、`continuityId`、姿勢を作ったときの `modelToWorld`）。通し番号は巻き戻さない。シーク・モデルの差し替え・再生の止め直しでは `continuityId` を増やし、前の記録と補間でつながない。終わりに着いたかは `GetTrackTime` から推測せず、自然な再生で終わりに着いたことを記録する。`UpdateSkin` が1フレームに何回呼ばれるか（影・本体・ビュー）をテストで数える。C-4 までは、描かれないフレーム（Renderer が無効・非表示など）では記録が作られない |
| A-4 | tick と秒の換算は今のイベント編集の換算と共通にする。「tick → 秒 → 同じ tick」と、保存する秒の桁をテストする。今の点のドラッグで区間の開始が動かないようにする。鉈のカプセルの表示は A-5 から |
| A-5 | 表示と判定を分ける。**表示**は今の姿勢を読むだけで、判定の状態を書き換えない（Edit・Pause のシークでも描ける）。**判定**（`SweepAgainst`）だけが前回の組を進める。`WeaponHitbox` と `EnemyAttack` は `EnemyAIContext` に生のポインタで持たせず、使うときに同じ GameObject から探す（5章の決まり）。Warden は AlphaScene・NPCTestScene・**DebugScene** の3体に付ける。この時点で区間が無いのは正常なので警告しない（警告は A-8 から） |
| A-5（振りの始まり） | `EnterState` のときに見えている通し番号は、その振りでは使わない（前の振りの姿勢を混ぜない）。その振りで最初に届いた「今のトラックが攻撃のクリップ」の姿勢は、前の組が無いので補間せず、その時刻が区間の中なら1点だけ調べる。別のクリップの骨を補間の始めにしない |
| A-5（調べる数） | 区間で切った範囲の両端の、刃元と刃先のワールド位置を求め、その間を**直線で**補間する（回転の弧を弦で近似する。7章の弱点の表にある近似）。数は `ceil(max(刃元の移動, 刃先の移動) ÷ 半径)`、最小1・最大16。半径はワールドの単位で、正の有限の値だけを受け付ける。上限に達したら1回の振りに1回だけ警告。テストは「回転だけ」「移動だけ」「区間を丸ごと通過」「区間の境目ちょうど」 |
| A-7 | 本文の「向き直り」。`StateAttack::EnterState` で水平に向き直り、`UpdateState` では向きを変えない。追跡の経路と違う向きから攻撃に入る場面と、空振りの後に追跡へ戻って次の攻撃に入る場面をテストする |
| A-8 | 壁越しの光線の始点は、`PoseRecord` の `modelToWorld` から求めた Warden の胸の位置（姿勢を作ったときの体の位置）。接触点までの差を正規化し、距離0なら壁越しではないとする。手前の許容距離は今の `IsOccluded` の値。今の `TryHit` にある「相手が生きているか」と、`TakeDamage` の後の出血の処理を `TryApplyWeaponHit` へ移す。`ParticleTests` の `TryHit` を新しい経路に直す。A-8 から B-3 までは攻撃の終わりが `AttackDuration` のままなので、A-6 の区間が今の速度と倍率で `AttackDuration` の内に収まることを確かめる |
| A-9 | 本文の「物を壊す攻撃」。`BreakableTableBehaviourTests` を時間ではなく鉈の区間で壊れるテストに直す。床の机・消えた机・壁越し・遮られた接触の後の接触を確かめる |

### 11.4 フェーズB

| コミット | 足す決まり |
|---|---|
| B-2 | カーブが無いときは、今の時間の計算をそのまま通す（今は長さの直前で骨を求め、終わりの点のイベントは長さちょうどまで拾い、1回の更新で1周以上進んでも1周分にしている。全部を位相に直すと等速でも差が出るため）。カーブがあるときは、姿勢を求める時刻・イベントを拾う範囲・終わりに着いたかを明示して求め、シークは逆評価を使う。テストは「平らな所の始めと終わり」「1周以上」「時刻0と終わり」「同じ時刻の複数のイベント」「外から位相を渡すプレイヤーの足」。緩急の数字の欄は B では作らない（I-5 までは `.events.json` を直接書く） |
| B-3 | **終わり**：その姿勢までの区間を調べ終えてから、今のトラック（攻撃のクリップ）の「自然に終わりに着いた」印を読む。家具とプレイヤーで同じ。**すぐ追跡へ戻す**：`Animator`（C までは Renderer）が無効・攻撃のクリップが無い・速度が0以下か有限でない・再生が始まらない。**抜け道（0.5秒）**：攻撃のクリップの姿勢の「カーブ前の秒」が進まない時間を数え、進んだら0に戻す（新しい通し番号でも時刻が同じなら進んでいない。緩急の平らな所では、カーブ前の秒は進むので戻さない）。**新しい振りは必ず最初から**：同じクリップ名でも再生を始め直す（今の `EnemyAnimator` は同じキーなら何もしない）。`CanPlayAttack` が偽なら `StateChase` は普通の追跡を続ける。`AttackDuration` の参照・Inspector・保存のキー・テストと、3つのシーンの値を同じコミットで消す |

### 11.5 フェーズC

| コミット | 足す決まり |
|---|---|
| C-1 | 走査の途中でコンポーネントを足したり消したりしない（今の更新と同じ決まり）。テストは「Pause で0秒」「倍率2と0」「無効なコンポーネント」「非表示の親」「`Destroy` の前」。テストが `GameObject` を直接呼ぶ場合は `LateUpdate` も直接呼ぶ |
| C-2 | 再生を持つのは `Animator` だけ。C-4 までは Renderer が `Animator` から「姿勢を求める入力（トラックと時刻）」を読み、同じ入力から姿勢と `PoseRecord` を作る。イベントは各サブステップで AI より先に1回だけ通知する（`Animator` は更新順0）。今「Renderer が無効・モデルが無いと再生と通知が止まる」条件は C-2 では保ち、C-4b で外す。`Animator` と Renderer のつなぎは、両方を読み終えた後に行い、JSON の中のコンポーネントの並び順に依存させない。直す JSON は基準で4ファイル6体、今の `HEAD` では `CivilianWomanPrefab` を足して5ファイル7体 |
| C-3 | 発火したイベントが無いフレームは今と同じく走査しない。受け取り側の順は `mComponents` の順（更新順、同じ更新順なら足した順）。`AnimationEventSound` が2つ付いていたら最初の1つだけ鳴らして警告。無効なら鳴らさない。発生源と位置は今の `SoundEventSystem::Emit` と同じ。Inspector の試聴（位置なし）は残す |
| C-4 | **C-4a と C-4b の2つに分ける**（本文の「C-4」は両方を指す）。C-4a：姿勢を求める処理と仮の IK を `Animator` へ移すが、呼ぶ時期は今と同じ（Renderer の描画の直前）。C-4b：呼ぶ時期を `LateUpdate` へ移す。数値が変わったときに、移したせいか時期のせいかを分けるため |
| C-4b | **エディターの変更**：Inspector とギズモは影と本体の描画の間（`Debugger::BeginFrame`）で値を変える。この変更は次のフレームの `LateUpdate` で姿勢に入れ、1フレームの影・本体・各ビューは同じ姿勢を使う（Renderer は描画の途中で姿勢を作り直さない）。**IK の指定**：そのフレームに届いた最後の指定を1回だけ使い、使わなかったフレームの指定を次へ持ち越さない。**Pause**：時間は進めず、前回の頼みの目標を解決し直して姿勢を作る（空の指定で腕や顔をクリップへ戻さない）。**敵視点**：描画の敵視点（`ViewOverride`）は頭の骨から取るので、C-4b からは同じフレームの姿勢になる。この差を比べる対象に入れる |
| C-5 | 再生以外の Renderer の呼び出しも整理する：`WeaponSparkEmitter` の骨の位置、`PlayerAnimator` の配置の補正、`EnemyVision`、テスト（`EnemyHeadVisionTests` など）。「再生と骨は `Animator`、モデルと描画の配置は Renderer」に分ける。火花の位置と頻度・頭の正面・手の姿勢を、古い関数を消すのと同じコミットでテストする |

### 11.6 フェーズD・E

| コミット | 足す決まり |
|---|---|
| D-2 | `HumanoidRig` は書き換えない値（`std::shared_ptr<const HumanoidRig>`）としてモデルと一緒に持つ。保存したら新しい値に丸ごと差し替える（I-3 も同じ）。推測で1つに決まらなかった役割と、読み込みに失敗した役割を区別して出す。Warden の `forearm_twist.L` と左右の枝を確かめる |
| E-1 | `Head` があって `Neck` が無いモデルは、今と同じく頭だけを回す。DebugScene の Warden には首の保存のキーが無いので、今の既定値の `LookAtIK` を付ける。比べるのは `EnemyVision` が得る頭の向きと、見える範囲の境目 |
| E-2 | Warden の覗き込み（`ClipHandOffset`）は、今の重み（クリップの時刻で変える重み）だけを使い、0.15秒の切り替えの混ぜを重ねない。0.15秒は、**別の頼み手**へ替わるときだけ使う。`anchor` は生のポインタではなく `GameObjectReference`（UUID）で持ち、姿勢の仕上げのときに解決する。頼みにはフレームの番号を付け、古いフレームの頼みは使わない。同じ頼み手が同じフレームに2回頼んだら（サブステップ）後の方で上書きし、警告しない。警告は別の頼み手が同じ優先度で頼んだときだけ。切り替えの始めは最後に描いた手首。Inspector の「今の頼み」は頼み手の名前を写した文字列で出し、ポインタを持ち続けない。腕と首の計算は `System` の関数にし、I-4 のプレビューから同じ関数を呼べるようにする。テストの `SetLimbIK` 直接呼び出しを新しい経路に直す |

### 11.7 フェーズF・G

| コミット | 足す決まり |
|---|---|
| F-1 | Prefab だけでなく、AlphaScene と NPCTestScene に置いてあるライター1・バール1・瓶2にも `Grip` と `GripPointUUID` を足す（シーンの持ち物は Prefab を直しても変わらないため）。時計の分針には `Grip` を付けず、持っても腕に頼まないことをテストに書く。`localRotation` の既定は単位クォータニオン（全成分0にしない）。同じ Prefab を2つ置いて、それぞれ自分の `Grip` を参照することを確かめる |
| F-2 | `HeldScale` はカメラ側の基準から見たローカルの値なので、手持ち時の大きさを試すときは親のスケールを含めて確認する。両シーンの Player と置いてある持ち物を直す。F-0 で `HeldPosition`・`HeldRotation`（12章で「カメラから見た手先の点の位置と向き」に意味を替えた）とグリップポイント（`Grip`）の両方を決める。Pause では `PlayerInventory` が編集用の更新で「持つ」の頼みを出し直し、`LateUpdateEditor` で持ち物を置き直す（入力と時間は進めない）ので、ギズモで `Grip` の位置や向きを変えると手の中の持ち物が動く |
| F-3 | 入力（`ToggleLighter`）はサブステップごとではなく、1フレームに1回だけ読む。ライターの `HeldPosition` は左手側の値にし、右手の持ち物と重ならないようにする。左手の拾う・保存から戻す・離す処理は、右手のスロットと別に書く。通気口とドアでバールを選べることを確かめる |
| F-4 | 欠番。12章で持ち物を手に持たせる形にしたので、演出に手を取られても持ち物は手について行き、隠す処理は作らない |
| F-5 | 欠番。ライター・バール・瓶・時計の分針の Prefab とシーンにある `HeldScale` を、手持ち時の大きさを調整するために残す（12章） |
| G-1 | キーの時刻と `useTime` は同じ時刻（カーブを通した後の動きの秒）で書く。前回 → 今回の範囲が `useTime` を通過したら「使う」（先頭0・終わり・平らな所でも1回だけ）。キーは時刻の昇順・有限・範囲内を検証する。位置は直線、向きは単位クォータニオンの球面線形補間 |
| G-2 | 投げる処理は `PlayerInventory` の `LateUpdateRuntime` で行う（カメラの更新の後）。順番は「取り消しの確かめ → 姿勢を仕上げた手先の点に瓶を置く（F-2 と同じ処理） → その位置を `useOrigin` にして `Use` → 成功したらスロットを空ける」を1回だけ。`useDirection` はキーの前方向。瓶が飛び始めるのは次のフレームの更新から。投げる前に出している着地点の予測は、`useTime` のキーの手先の点に `Grip` を重ねた瓶の位置から計算する（キーを届く範囲に置けば、実際に手に置いた位置と同じになる。差が出たら報告する）。壊れた・演出に右手を取られた・持ち替えた・Pause・同時に左手で点火・予測の表示を試す |

### 11.8 フェーズH・I・J

| コミット | 足す決まり |
|---|---|
| H-1 | 一覧を分けるだけでなく、実際の読み込み（`LoadAnimationClip`・先読み・選ぶ欄）も種類ごとのキーの解決を通す。「メッシュが無い」と「解析できない」を、読み込みの時点で区別できる情報を返す（今はどちらも `nullptr`）。メッシュとアニメーションの両方を持つ FBX は、例外の一覧として明示する |
| H-2〜 | ファイルの移動と、それで切れるパスの直し（OBJ の `mtllib`、テストの直接パス、`.events.json`・`.rig.json`）を同じコミットにする。比べるのはキーだけでなく、種類ごとの解決先・ファイルの中身のハッシュ・横のファイル・相対のテクスチャ |
| I-1 | プレビューの描画先は、シーンの影や UI の描画と分ける。SRV の結び付けを外してから RTV に付ける。大きさ0・閉じる・リサイズ・Release・複数のビューを試す |
| I-2 | 保存は同じフォルダの作業ファイルに書いて、書き終えたことを確かめてから置き換える。失敗したら、ディスク・ゲームが使うデータ・編集中の値のどれも変えない（今の `Save` は直接書き、失敗を確かめずに印を消す） |
| I-5 | 再生中にカーブを変えたら、今のクリップの位相を新しいカーブで逆評価し、イベントを起こさないシークとして扱う（鉈の `continuityId` も増やす） |
| J-2 | 書き出しスクリプトの出力先（Blender ファイルのフォルダに書き出す物がある）とテクスチャの参照を、移した先で確かめ、要る直しを同じコミットに入れる |

### 11.9 レビューで指摘されたが採らなかった物

| 指摘 | 採らなかった理由 |
|---|---|
| 区間の判定で、回転の弧に沿って分割数を決める | 直線で近似する簡単な案（レビューが挙げた代わりの案）を採った。弧の外側をかすめる当たりを外すことは7章で許容済み |
| 緩急の数字の欄を B で作る | 作らない。I-5 までは `.events.json` を直接書く（B-4 も直接書く） |

## 12. 2026-12-04 の決定（持ち方の変更と、未定だった項目）

9章にあった未定の項目を、2026-12-04 にユーザーがすべて決めました。そのときユーザーの提案で、持ち方も変えました。**この章は本文と11章より優先します**。本文の該当の節（F・G・6章・7章・9章）も、この章に合わせて書き直してあります。

### 12.1 持ち方を「手に持たせる形」へ変える（ユーザーの提案で決定）

| | 前の形 | 新しい形 |
|---|---|---|
| 手の目標 | 持ち物のグリップポイント（持ち物はカメラ基準の位置） | 持ち物ごとに決めた「カメラから見た手先の点の位置と向き」 |
| 持ち物の位置 | カメラ基準の `HeldPosition` | 姿勢を仕上げた後、同じフレームの LateUpdate で、手先の点に `Grip` を重ねて置く |
| 腕が届かないとき | 手だけ手前で止まり、持ち物が宙に浮く | 手は届く所で止まり、持ち物は手について行く |
| 演出に手を取られたとき | 持ち物を隠す（F-4） | 持ち物は手について行く。F-4 は欠番 |
| 手首のねじれ | 持ち物の向きに手首を合わせるので起きやすい | 手の向きを自然な向きに決めるので起きにくい |

- 理由：カメラから見て手先と持ち物がちょうどよく画面に収まる位置を、手の目標として直接決められる。持ち物が手から離れて見えることが無くなる。
- 決める順番は一方向（カメラ → 手に持つ基準 → 手の目標 → 腕の IK → 完成した手 → 持ち物）。持ち物の位置を手の目標に使わないので、循環しない。
- `HeldPosition`・`HeldRotation` は「カメラから見た手先の点の位置と向き」に意味を替え、キーの文字列はそのまま使う。値は F-0 の絵で決めて F-2 で直す。
- `LimbIK` に手先の点（`EffectorPosition`・`EffectorRotation`、既定は手の骨そのもの）を足す。Warden は既定のままなので変わらない。
- 同じ GameObject の `LateUpdateRuntime`・`LateUpdateEditor` は更新順に呼ぶ（`Animator` → `PlayerInventory`）。この順を C-1 のテストに入れる。
- 瓶を投げる動き（G）のキーも手先の点の位置と向きにし、瓶は手について行く。`useOrigin` は手に置いた瓶の位置、`useDirection` はキーの前方向。

### 12.2 未定だった項目の決定

| 項目 | 決定 | 入るコミット |
|---|---|---|
| 攻撃のクリップの緩急 | **入れる**。Codex が仮のカーブ（例：入力 0.6 で出力 0.35）を入れて止まり、ユーザーが遊んで値を直す | B-4（遊びが変わる・止まる） |
| 頼みの切り替えの時間 | 0.15 秒（既定値のまま） | E-2 |
| 設置時と手持ち時の大きさ | 2026-12-10 に別々に設定する方針へ変更。`Transform.Scale` と `ItemComponent.HeldScale` を使う | F-5 は欠番 |
| 演出に手を取られたときの持ち物 | 手について行く（隠さない） | F-4 は欠番 |
| 指 | モデルの指に関節を足す。**作業は Codex が Blender 4.5 のスクリプトで行う** | F-6（モデル。書き出したら止まる） |
| 指の曲げ方 | コードで「握る強さ」で曲げる（`FingerCurl`、`IPoseModifier`）。持ち物ごとの `GripCurl` | F-7（遊びが変わる・止まる） |
| ライターの2つのモデルの原点 | ずれていたら、ユーザーが Blender で原点をそろえる。Codex は F-3 で見てずれていれば止まって伝える | F-3 |
| 壁越しの光線の始点（胸） | `EnemyAttack` の値のまま | A-8 |
| 緩急をループするクリップにも使うか | 使える（今の仕様のまま。未採用の案②は採らない） | B-2 |
| プレビュー | 編集もプレビューへ移す（I-1〜I-5。未採用の案⑦は採らない） | I |
| そのほかの工数を減らす案 | ④`Animator` を作らない・⑥骨のドロップダウンは、`Animator` と `HumanoidRig` を既に選んでいるので採らない。⑤検索欄は作らない | — |

### 12.3 コミットの一覧の変わった所

- **B-4**：任意 → 採用（変える＋データ）。
- **F-4**：欠番（隠す処理は作らない）。
- **F-5**：欠番（手持ち時の大きさを調整する `HeldScale` を残す）。
- **F-6**（新）：Blender のスクリプトで指に関節を足し、メッシュを書き出し直す。書き出したら止まり、ユーザーが手の見た目を確かめる。
- **F-7**（新）：指の役割（`HumanBone` 15〜44）と `FingerCurl` を足し、持ち物ごとの握る強さで指を曲げる。
- 止まるコミット：A-1・A-7・A-8・A-9・B-3・**B-4**・F-2・F-3・**F-6**・**F-7**・G-2。確認の F-0・J-1 でも止まる。
