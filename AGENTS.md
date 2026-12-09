# プロジェクト概要

DirectX11で作った自作フレームワークと、その上で動く一人称視点のホラーゲーム。
フレームワークにはImGuiによるエディタ機能（Hierarchy・Inspector・シーン保存・Prefab編集）があり、Edit・Play・Pauseを切り替えながら開発する。
ウィンドウはGameViewの1枚で、DebugビルドではImGuiをその上に重ねる。F1でImGuiの表示、F2でPlayとPauseを切り替える。Play中はゲームカメラ、Edit中・Pause中はシーンカメラ（`SceneCameraController`）を映す。

* 言語・環境：C++、Visual Studio（`DirectXFrameworkVer2.sln`）、x64
* 外部ライブラリ（`DirectXFrameworkVer2/ThirdParty`）：DirectXTK、Assimp、ImGui、ImGuizmo、nlohmann/json、magic_enum、Recast/Detour、stb
* `ThirdParty`と`imgui`の中は外部ライブラリなので変更しない。

---

# 設計

新しい機能を作る・既存の処理を変更するときは、この章の構成と方針に合わせること。
ここに書かれていない構成を新しく作る場合は、先に既存の似た機能を探し、同じ作りにそろえる。

---

## 1. フォルダ構成

ソースは`DirectXFrameworkVer2/Source`の下にある。

| フォルダ | 置くもの |
|---|---|
| `GameObject/Base`、`Component/Base` | GameObjectとComponentの基底クラス |
| `Component/〇〇` | 種類別のComponent（`Player`、`Enemy`、`Gimmick`、`Item`、`UI`、`Camera`、`GameFlow`など） |
| `Component/Property` | Inspector表示とJSON保存を共通化するProperty（`PropertyRegistry`、`EnumUtility`） |
| `AI` | 敵AIのステートマシン、ステート（`State〇〇`）、記憶（`EnemyAIBlackBoard`） |
| `Interact` | プレイヤーが調べる・長押しする・壊す対象のインターフェース（`IInteracted`など） |
| `Prefab` | Prefabの生成・保存 |
| `Scene` | シーン本体（`Scene`）、シーン管理（`SceneManager`）、シーンの組み立て（`SceneBuilder`） |
| `System/〇〇` | エンジン部分（描画、物理、入力、音、アセット、NavMesh、デバッグ、ゲームループ） |

ソース以外の置き場所は次のとおり。

| 場所 | 置くもの |
|---|---|
| `DirectXFrameworkVer2/Shader` | HLSL（`PostProcess`、`UI`はサブフォルダ） |
| `DirectXFrameworkVer2/Json` | シーンの保存データ（`〇〇Scene.json`） |
| `DirectXFrameworkVer2/Json/Prefabs` | Prefabの保存データ（`〇〇.prefab.json`） |
| `DirectXFrameworkVer2/assets` | モデル・画像・音などのアセット |
| `tests` | テスト |
| `docs` | 設計書・解説資料 |

新しいソースファイルを追加したら、Visual Studioのプロジェクト（`.vcxproj`と`.vcxproj.filters`）にも追加する。

---

## 2. GameObjectとComponent

ゲーム内の物はすべてGameObjectで表し、機能はComponentとして付ける。

* 新しい機能はComponentの派生クラスとして作る。GameObjectは継承しない。
* 他のComponentへの参照は`GetComponent<T>()`で取得する。保存が必要な別GameObjectへの参照は`GameObjectReference`をPropertyとして登録し、UUIDで保存する。
* `Destroy()`はその場では消さず、破棄予定の印を付ける。実際の削除はそのフレームの更新の最後に行われるため、`Destroy()`の直後でもポインタはまだ有効。子孫も一緒に破棄予定になる。

### Componentを追加する手順

1. クラス宣言の先頭に`DECLARE_COMPONENT(クラス名)`を置く。マクロの末尾が`private:`なので、公開するメンバには`public:`を付ける。
2. 所有者の`GameObject*`だけで生成できるコンストラクタを用意する（他の引数には既定値を付ける）。
3. `ComponentFactory.cpp`でヘッダーをincludeし、`RegisterComponents()`に`REGISTER_COMPONENT(クラス名)`を足す。cppのstatic変数による自動登録は使わない。
4. Inspectorで編集・JSONに保存したい値は、コンストラクタで`Register〇〇Property`を使って登録する。登録したPropertyは自動で表示・保存されるため、`SaveComponent()` / `LoadComponent()`はPropertyで表せないデータがあるときだけoverrideする。

詳しい仕様は`docs/ComponentRegistration.md`にある。

### 更新関数の使い分け

シーンには、Edit（編集中）・Play（実行中）・Pause（実行を一時停止して編集）の3つの状態がある（`SceneManager`の`EditorState`）。
Componentの関数は、状態によって呼ばれるものが変わる。

| 関数 | 呼ばれる場面 | 書く処理 |
|---|---|---|
| `StartRuntime()` | Play開始時、またはPlay中に追加されたとき | ゲーム開始時の初期化、他Componentの取得 |
| `UpdateRuntime()` | Play中の毎フレーム | ゲームの処理 |
| `UpdateUnscaled()` | Play中、`UpdateRuntime()`より前の毎フレーム | 時間倍率やゲーム内ポーズで止まってはいけない処理（ポーズ画面の操作など） |
| `StartEditor()` | Edit開始時 | 編集中の表示に必要な初期化 |
| `UpdateEditor(deltaTime)` | Edit中・Pause中の毎フレーム | 編集中の表示や操作だけ。ゲームの時間は進めない |

* ゲーム内のポーズ（ポーズ画面）はPlay中の機能で、エディタのPauseとは別物。ゲーム内ポーズ中と時間倍率が0の間は`UpdateRuntime()`が呼ばれず、`UpdateUnscaled()`だけが呼ばれる。ポーズ画面のように止まっている間も動かす処理は`UpdateUnscaled()`に書く。
* Play中に生成したGameObjectは、次の`UpdateRuntime()`の直前に`StartRuntime()`が呼ばれてから更新が始まる。
* 1つのGameObjectのComponentは`mUpdateOrder`の小さい順に更新される。

---

## 3. 時間

* 経過時間は`Time::GetDeltaTime()`から取る。自分で時刻を測って経過時間を計算しない。`Time::GetDeltaTime()`は時間倍率とゲーム内ポーズを反映済みで、ポーズ中は0になるため。
* ポーズや時間倍率の影響を受けずに進めたい処理だけ、`Time::GetUnscaledDeltaTime()`を使う。
* ゲーム内ポーズは`Time::SetGamePaused()`、時間倍率は`Time::SetTimeScale()`で変える。

---

## 4. 描画

`RenderPipeline`がウィンドウごとに、そのウィンドウが映しているカメラから次の順で描画する。影は全ウィンドウで共有するため、その前にフレームにつき一度だけ描く。

1. `DrawShadow`：影を落とす物（`IShadowCaster`）を影マップへ描く
2. `Draw`：不透明な物
3. `DrawTransparent`：半透明な物。深度は読むが書き込まない
4. ポストプロセス：画面全体の効果（ColorGradingなど）
5. `DrawWorldUI`：ワールド空間に置くUI。画面効果を受けず、深度テストもしない
6. `DrawDebug`：デバッグ図形
7. `DrawUI`：画面のUI

Componentは、描く内容に合った関数をoverrideする。例えば、画面効果で色を変えたくない目印は`DrawWorldUI`に描く。

---

## 5. 物理と当たり判定

* 当たり判定の問い合わせ（Raycast、Overlap、Sweep、CapsuleCast）は`Physics`の関数を使う。
* カプセルを壁にめり込ませずに動かす処理（めり込み解消と壁スライド）は`KinematicMover::Move()`を使う。プレイヤーの移動はこれを通している。
* 敵の移動はNavMesh（`NavMeshAgent`、`NavigationSystem`）で経路を求めて行う。

---

## 6. 敵AI

* 敵の行動は`EnemyStateMachine`が管理する。新しい行動は`IEnemyState`を実装したステート（`State〇〇`）として`AI`フォルダに足す。
* 発見や物音などの知覚による割り込みは`EnemyStateMachine`がまとめて判定する。各ステートは、割り込みを受け付けるかどうかだけを答える。各ステートで個別に判定すると、知覚を増やすたびに全ステートへ同じ判定を足すことになり、優先順位もばらばらになるため。
* AIが覚えている情報（最後に見た位置、聞こえた音など）は`EnemyAIBlackBoard`に置く。
* ステートが使う敵のComponent（`EnemyMover`、`EnemyVision`、`EnemyHearing`など）は`EnemyAIContext`経由で参照する。

---

## 7. 入力と音

* ゲームの操作は`InputAction`（`Triggered`、`Pressed`、`GetVector`など）で読む。キーを直接読むのは`DebugInput`を使うデバッグ用の操作だけ。
* 効果音・BGMの再生は`SoundManager`を使う。
* 敵に聞こえる音は`SoundEventSystem::Emit()`で発生させる。こちらは再生ではなく「音が鳴った」という出来事を知らせる仕組みで、`EnemyHearing`がこれを受け取る。音を鳴らして敵にも気付かせたい場合は両方を呼ぶ。

---

## 8. 保存データ（シーン・Prefab）

* シーンとPrefabはJSONで保存する。保存されるのは、PropertyとしてSerialize指定で登録した値と、`SaveComponent()`で書いた値。
* コードと保存済みJSONの形が合わなくなった場合は、古い形を読むための変換コードを書かず、JSONの方を直す。変換コードは一度きりの移行のために残り続け、読み込み処理を複雑にするため。
* JSONのキー名・型名・アセット名は、識別子をリネームしても変えない（命名規約の「文字列リテラル」を参照）。

---

## 9. シングルトン

エンジン全体で1つだけ必要なものはシングルトン（`GetInstance()`）になっている。

* `SceneManager`：シーンの切り替え、Edit・Play・Pauseの切り替え、現在のシーンの取得
* `AssetRegistry`：モデル・画像などのアセットの読み込みと共有
* `SoundManager`、`SoundEventSystem`：音の再生、敵に聞こえる音
* `NavigationSystem`：NavMeshの経路探索
* `Debugger`：エディタのGUI

ゲームの処理（プレイヤーや敵、ギミックなど）は、シングルトンにせずComponentとして作る。
シーンの切り替えやEdit・Play・Pauseの切り替えは、要求した時点ではなくフレームの最後にまとめて反映される（`Request〇〇`）。

---

# コメント規約

このプロジェクトでは、コードの可読性と意図の理解しやすさを重視する。

C++およびHLSLのコードを追加・変更する際は、以下のコメント規約を必ず守ること。

---

## 1. 基本ルール

* 新規追加するコメントは必ず日本語で記述する。
* 英語コメントは新規追加しない。
* 既存コメントが日本語の場合、その文体に合わせる。ただし用語は、既存コメントではなく後述の「用語と文体」と`docs/Glossary.md`に合わせる。
* 変数名・関数名・クラス名は英語で命名する。
* コードをそのまま日本語へ言い換えただけのコメントは追加しない。
* クラス・構造体・enum・関数の説明には、何のために何をするのかを書く。個々の処理には、その方法や条件が必要な理由を該当箇所に書く。
* コメントには、動作の主語（誰・何が処理するか）と対象（何を処理するか）を明記する。「候補を絞る」のように対象を省略せず、例えば「`Guess` は左前腕の候補ノードのうち、左上腕ノードの子孫だけを残す」と書く。条件、戻り値、更新対象も、それぞれ何についての説明か分かるようにする。
* クラス・構造体・enum には、定義の直前に日本語の Doxygen コメント（@brief）を書く。入れ子や cpp 内の定義も対象とする。クラスはどの目的で何を行うか、構造体はどの処理のためにどんな値をまとめるかを説明する。
* namespace の定義の直前に、日本語の Doxygen コメント（@brief）で、何のためにどのような型や処理をまとめているかを書く。公開する namespace はヘッダーに、cpp 内だけで使う namespace はその cpp に書く。
* enum の @brief には、その enum を何の判断に使うのかを先に書き、どんな状態や種類を区別するかを説明する。保存する値の番号や優先順などの決まりは、その用途に続けて書く。
* enum の波括弧はそれぞれ改行し、列挙子は1行に1つずつ並べる。各列挙子の行末に `///<` で、その値の意味や使う場面を日本語で書く。
* 共通クラスのコメントには、特定の呼び出し元を前提にせず、そのクラス自身の役割を書く。呼び出し元に固有の利用目的は、その呼び出し元のコメントに書く。

コメントを書くこと自体を目的とせず、後からコードを読んだ人が処理の意図を理解できることを目的とする。

### 用語と文体

コメントと設計書（`docs`の設計書・仕様書）の読み手は、日本のゲーム開発現場で働くC++プログラマーとする。その読み手が普段使う言葉で書く。

* 技術用語は、日本のゲーム開発で一般に使われる形で書く。カタカナ語として定着している用語（ボーン、ポーズ、ブレンド、リクエスト、キャッシュ、ダーティフラグなど）は和語に言い換えない。日本語訳が定着していない用語は英語のまま書く。
* 英語の識別子を和語へ訳して名詞句を作らない。型名・関数名・変数名はそのまま書くか、業界で通じる呼び方で書く（`mLocalPose`は「`mLocalPose`」または「ローカルポーズ」と書き、「局所の姿勢」とは書かない）。
* このプロジェクト独自の呼び方を作らない。業界に定着した呼び方が無い概念に名前が必要な場合は、`docs/Glossary.md`に用語と意味を追加してから使う。
* 用語は`docs/Glossary.md`に合わせる。既存のコメントや設計書に用語集と異なる呼び方があっても、それに合わせず用語集の呼び方で書く。
* 設計書・仕様書もコメントと同じ用語で書く。
* 用語は単語の置き換えではなく、処理の内容から選ぶ。コードを読んで処理を理解してから、その処理が業界で何と呼ばれているかを決めて書く。
* 書いた後に「このコメントが、Unity・Unreal Engineの日本語ドキュメントやCEDECの講演資料に出てきても不自然でないか」を確認する。

#### 悪い例

```cpp
/** @brief 片腕への頼みを選び、完成する姿勢の手首を目標へ近づける */
```

「頼み」「完成する姿勢」は英語（Request、Final Pose）を和語へ直訳した造語で、実務の読み手には意味が伝わらない。

#### 良い例

```cpp
/** @brief 片腕のIKリクエストを優先度で選択し、最終ポーズの手首を目標位置へ近づける */
```

---

## 2. 関数コメント

新規追加した関数、および処理内容を大きく変更した関数には、必ず関数コメントを追加すること。

関数コメントにはDoxygen形式を使用すること。

ただし、以下のような関数はコメントを省略してよい。

* 単純なGetter / Setter
* 処理内容が自明な1～2行程度の関数

Doxygenの説明文は必ず日本語で記述すること。

### hとcppの書き分け

ヘッダー（.h）とcppでは、書く内容を分ける。
ヘッダーは関数を呼び出す側が読む場所なので「何をする関数なのか」を、cppは中身を読む・直す側が読む場所なので「どのような処理を行っているのか」を書く。
同じ説明を両方に書くと、片方だけ直されて食い違うため、hとcppで同じ内容を繰り返さない。

| 場所 | 書くもの | 内容 |
|---|---|---|
| ヘッダー（.h）の宣言 | `@brief`、`@param`、`@return` | 何をする関数なのか、引数の意味、返り値の意味。返り値が無い場合は`@return`を削除する |
| cppの定義 | `@details` | 関数の中で行う処理の流れ（後述） |

* ヘッダーには宣言が無く、cppにだけある関数（無名名前空間の関数、cpp内のstatic関数など）は、cppの定義に`@brief`・`@param`・`@return`・`@details`をまとめて書く。
* ヘッダーに定義まで書く関数（テンプレート、インライン関数など）は、ヘッダーに`@brief`・`@param`・`@return`・`@details`をまとめて書く。
* 処理が1段階だけの関数は、cppのコメントを省略してよい。

#### ヘッダーの例

```cpp
/**
 * @brief Colliderを仮想的に移動させ、めり込み補正と壁スライドを含む最終位置を返す
 * @param collider 移動対象のCollider
 * @param startWorld 移動開始時のワールド行列
 * @param requestedMove 要求された移動量
 * @param owner 自己衝突判定から除外するGameObject
 * @param layerMask 衝突判定対象のレイヤー
 * @param skinWidth 衝突面との間に確保する隙間
 * @return 衝突解決後の位置と移動量
 */
static Physics::MoveResult Move(...);
```

### cppの関数定義に書く処理の流れ

cppファイルの関数定義の前のコメントには、関数の中で行う処理の流れを`@details`に、処理する順に上から`-`の箇条書きで書くこと。`1.`、`2.`のような番号は付けない。Doxygenで資料を作ったときに、記号の無い連続した行は1つの文につながって表示されるが、`-`を付けると箇条書きとして1段階ずつ分かれて表示されるため。
関数の中身を1行ずつ読まなくても、どの順番で何をしているのかを最初に把握できるようにするため。

* 対象は、処理が2段階以上ある関数とする。上記の省略してよい関数や、処理が1段階だけの関数には書かなくてよい。
* 各段階は、コードの行ではなく処理のまとまり単位で書く。「変数を初期化する」のような、どの関数にもある細かい手順は書かない。
* 途中で処理を終える条件（未対応の形状なら終了する、など）がある場合は、その段階に含めて書く。
* 処理の流れには「何をするか」を書き、「なぜそうするか」は従来どおり関数の中の該当箇所にコメントする。
* 後述のoverride関数で関数コメントを省略する場合でも、処理が2段階以上あるときは処理の流れだけは書く。基底クラスの説明では、派生クラスごとの処理の流れまでは分からないため。
* 関数の処理を変更したときは、処理の流れのコメントも合わせて更新する。

#### cppの例

上記のヘッダーの例と対になるcppの定義。`@brief`・`@param`・`@return`はヘッダーにあるため繰り返さない。

```cpp
/**
 * @details
 * - カプセル以外のColliderは未対応のため、移動させずに終了する
 * - Colliderが無効なら衝突を調べず、要求された移動量をそのまま反映して終了する
 * - 開始位置ですでに他のColliderへめり込んでいれば、外側へ押し出す
 * - 押し出した位置から移動先までSweepし、ぶつかった壁に沿ってスライドさせる
 * - 最終位置と、開始位置からの実際の移動量を結果に書き込む
 */
Physics::MoveResult KinematicMover::Move(...)
```

---

## 3. 複雑な処理へのコメント

以下に該当する処理を追加・変更した場合は、コメントを省略してはならない。

* 衝突判定
* めり込み解消
* Sweep / Cast
* 壁スライド
* 座標変換
* 行列計算
* ベクトルの射影
* Dot積を利用した処理
* Cross積を利用した処理
* 正規化が計算結果に影響する処理
* `skinWidth`などを利用した数値誤差対策
* epsilonを使用する判定
* 複数回の反復計算
* 特殊な`break` / `continue`条件
* 状態遷移
* AIの意思決定
* 描画アルゴリズム
* 一見しただけでは目的を判断しづらい処理

単に「何をしているか」だけではなく、可能な限り「なぜその処理を行う必要があるのか」を説明すること。

### 悪い例

```cpp
// 法線を正規化する
normal.Normalize();
```

コードをそのまま日本語へ言い換えているだけで、正規化する理由が分からない。

### 良い例

```cpp
// 後続のDot値を面への進入成分として扱えるよう、接触法線を単位ベクトルにそろえる。
normal.Normalize();
```

---

## 4. 数式・ベクトル処理

ゲーム挙動に影響する数式やベクトル計算には、その計算の意図をコメントすること。

特に以下のような処理では、計算結果が何を意味するのかを説明する。

```cpp
remainingMove -= slideNormal * intoSurface;
```

この場合は、例えば以下のように記述する。

```cpp
// 壁へ食い込む方向の移動成分だけを除去し、
// 壁に平行な移動成分を残してスライドさせる。
remainingMove -= slideNormal * intoSurface;
```

また、

```cpp
hit.distance - skinWidth
```

のような補正値についても、なぜその値を加算・減算しているのかを説明すること。

### 例

```cpp
// 衝突面まで完全に移動すると数値誤差によって再びめり込む可能性があるため、
// skinWidth分だけ手前を実際に移動可能な距離とする。
const float allowedDistance =
    std::clamp(hit.distance - skinWidth, 0.0f, distance);
```

---

## 5. 特殊な条件分岐

処理の意味がコードだけでは判断しづらい`if`、`break`、`continue`には、その条件が必要な理由をコメントすること。

### 例

```cpp
// 壁から離れる方向へ移動している場合は、これ以上スライド補正を行う必要がない。
if (intoSurface >= 0.0f)
{
    break;
}
```

単純な範囲チェックやnullチェックなど、目的が明らかなものについてはコメントを省略してよい。

---

## 6. 既存コメント

既存の有用なコメントは原則として削除しない。

処理を別関数・別クラスへ移動した場合は、対応するコメントも適切な位置へ移動すること。

実装変更によってコメント内容が古くなった場合は、単純に削除するのではなく、現在の処理に合わせて更新すること。

---

## 7. コメントを追加しなくてよい処理

意味が明確であり、追加コメントによって可読性が向上しない処理についてはコメントを省略してよい。

例えば以下のような処理。

```cpp
position += velocity * deltaTime;
```

```cpp
++count;
```

```cpp
return result;
```

すべての行にコメントを付けるのではなく、処理の意図を理解するために必要な箇所へコメントを追加すること。


### override関数のコメント

基底クラスですでに役割が定義されている `override` 関数については、派生クラス側で同じ内容のDoxygenコメントを繰り返さないこと。

以下のような共通ライフサイクル・描画・シリアライズ・デバッグ関数は、処理内容が基底クラスの契約から容易に理解できる場合、コメントを省略する。

* `Start()`
* `Update()`
* `Draw()`
* `DrawUI()`
* `DebugComponent()`
* `LoadComponent()`
* `SaveComponent()`

ただし、その派生クラス特有の重要な仕様、副作用、前提条件、通常とは異なる処理がある場合はコメントを記述する。

コメントは「関数が何をしているか」を関数名から言い換えるためではなく、「なぜその処理が必要なのか」「呼び出し側が知らなければならない仕様は何か」を補足するために使用する。


---

## 8. 作業完了前の確認

コードの追加・変更が完了したら、必ず変更差分を確認し、このコメント規約を満たしているか確認すること。

特に以下を確認する。

* 追加・変更したクラスと構造体の説明に、何のためにどんな処理を行い、どんな値を扱うかが書かれているか
* 追加・変更した namespace の説明に、何のためにどのような型や処理をまとめているかが書かれているか
* 追加・変更した enum の説明に、何の判断に使い、どんな状態や種類を区別するかが書かれているか
* enum の列挙子が1行に1つずつ並び、それぞれに値の意味や使う場面が書かれているか
* 新規追加・大幅変更した関数のヘッダーの宣言に、何をする関数なのかが`@brief`・`@param`・`@return`で書かれているか
* 処理が2段階以上あるcppの関数定義に、`@details`で処理の流れが書かれているか
* hとcppで同じ説明を繰り返していないか
* 複雑な衝突判定に説明コメントがあるか
* めり込み解消処理の意図が説明されているか
* Sweep / Cast処理の意図が説明されているか
* 壁スライドの計算意図が説明されているか
* ベクトル・行列計算の意図が説明されているか
* Dot積・Cross積を使用する理由が説明されているか
* `skinWidth`やepsilonなどの補正理由が説明されているか
* 特殊な`break` / `continue`条件の理由が説明されているか
* 複数回の反復処理を行う理由が説明されているか
* 既存の有用なコメントを削除していないか
* コメントが単なるコードの日本語訳になっていないか
* 追加・変更した名前が、後述の命名規約に沿っているか
* 用語が`docs/Glossary.md`と一致し、独自の言い換えや識別子の和語への直訳が無いか
* 三項演算子を、後述の「コードの書き方」で認めた場面以外で使っていないか

コメント不足がある場合は、作業完了とせず、不足しているコメントを追加してから完了すること。

---

## 9. 最終確認

実装が正しく動作するだけでなく、後からコードを読んだ際に、

* この処理は何のために存在するのか
* なぜこの計算方法を採用しているのか
* なぜこの条件で処理を終了するのか
* なぜこの補正値が必要なのか

を理解できる状態にすること。

特に衝突判定・AI・描画・数学処理など、ゲームプログラム上の重要な処理については、コードだけでは意図が読み取りづらい箇所を残さないこと。

---

# 命名規約

C++およびHLSLのコードを追加・変更する際は、以下の命名規約を守ること。
既存コードはこの規約に統一済みのため、新しい名前もこれに合わせる。

---

## 1. C++の識別子

| 対象 | 規則 | 例 |
|---|---|---|
| クラス・構造体・enum・型エイリアス | Pascal | `PlayerMover`、`CollisionHit`、`SceneName` |
| インターフェース | `I` + Pascal | `IInteracted`、`IShadowCaster` |
| 関数・メンバ関数 | Pascal | `UpdateMove()`、`ResolveCollision()` |
| クラスのメンバ変数（アクセス指定に関係なく） | `m` + Pascal | `mCapsuleCollider`、`mIsDead` |
| クラスのstaticメンバ変数 | `s` + Pascal | `sInstance`、`sDevice` |
| 構造体のフィールド | camel（接頭辞なし） | `distance`、`boundsMin` |
| ローカル変数・引数 | camel | `requestedMove`、`deltaTime` |
| 定数（`constexpr`・`static const`。関数内も含む） | Pascal | `MaxRenderLights`、`CollisionEpsilon` |
| enumの値 | Pascal | `PlayerMoveState::Walk`、`Tag::Player` |
| 名前空間 | Pascal | `CollisionMath` |
| マクロ | UPPER_SNAKE | `SAFE_RELEASE` |

* 実行時に値が決まるローカルの`const`変数（`const float allowedDistance = ...`など）は定数ではなくローカル変数として扱い、camelとする。
* enumは`enum class`で定義する。通常のenumは値がグローバルな名前になり、`Button`や`DebugScene`のようなクラス名と衝突するため。
* enumの表示名は、名前の表や`switch`の変換関数を手書きせず、`EnumUtility`（magic_enum）で作る。表示名は識別子そのものになる。手書きの表は、値を追加したときに書き忘れて表示と値がずれるため。
  * Inspectorには`RegisterEnumProperty(key, label, value)`で登録する。選択肢は定義から自動で作られる。
  * JSONには名前ではなく番号で保存する。名前で保存すると、enumの値をリネームしたときに保存済みのデータが読めなくなるため。
* enumに`Count`や`Max`のような終端の値を入れない。終端の値は選択肢やループに紛れ込み、「未設定」の目印にも流用されて意味が分かりにくくなるため。
  * 値の数は`EnumUtility::GetCount<T>()`で求める。コンパイル時に決まるため配列の大きさにも使える。全部の値を回す場合は`EnumUtility::GetValues<T>()`を使う。
  * 「未設定」「まだ鳴らしていない」などの状態は`std::optional<T>`で表す。
  * `SELabel`のように識別子の名前をそのまま保存データに使うenumは、既存の値をリネームしない。リネームすると保存済みのデータが読めなくなるため。
  * 識別子と違う表示名が必要になったら、名前の表を作らず、識別子の方を表示したい名前にそろえる（例: `SceneName::AlphaScene`）。
* ポインタを表す`p`やboolを表す`b`など、型を表す接頭辞は付けない（`m_pDevice`ではなく`mDevice`）。
* 引数に`_`は付けない。メンバとは`m`で区別できる。加工した値をローカル変数に持つ場合は、`clampedSpeed`のように意味が分かる名前を付ける。
* `_`で始まる名前、`__`を含む名前は使わない（C++の予約名と衝突するおそれがある）。
* 略語は大文字のまま書く（`UIText`、`mCurrentSELabel`、`GetItemID`）。ただし、camelの先頭に来る場合は小文字にする（`uiRect`）。
* 関数内のstatic変数（シングルトンの`static SceneManager instance;`など）は、ローカル変数と同じくcamelとする。
* 敵AIの状態クラスは`State` + 状態名とする（`StatePatrol`、`StateChase`）。ファイル名もクラス名に合わせる。

---

## 2. 関数名の付け方

* boolを返す取得関数は`Is` / `Has` / `Can`などで始め、`Get`は使わない（`IsEnabled()`、`IsActive()`、`IsDestroyed()`）。
* boolを設定する関数は`Set` + 形容詞・過去分詞とする（`SetEnabled(bool)`、`SetActive(bool)`）。
* 初期化・終了処理は`Init` / `Uninit`に統一する。GPUリソースなど個別の解放は`Release`とする。
* キーやボタンを引数に取る入力判定（`GetKeyTrigger(key)`、`GetButtonPress(button)`など）は例外として`Get`を使う。

---

## 3. 文字列リテラル

JSONのキーやアセット名は保存済みのシーンデータと結び付いているため、識別子をリネームしても文字列は変更しない。
ただし、シェーダーのリフレクションで名前を指定する文字列（`GetConstantBufferByName("ShadowLightConstants")`など）はHLSL側の識別子そのものなので、HLSLの名前に合わせて変更する。

---

## 4. HLSLの識別子

| 対象 | 規則 | 例 |
|---|---|---|
| 構造体・cbuffer | Pascal（略語は大文字） | `VSInput`、`LightBuffer` |
| cbufferのメンバ・テクスチャ・サンプラー・構造体のフィールド | camel（`g`などの接頭辞なし） | `shadowStrength`、`sceneTexture` |
| 関数 | Pascal。エントリポイントは`main` | `ApplyVignette()` |
| マクロ | UPPER_SNAKE | `MAX_RENDER_LIGHTS` |

* `texture`などHLSLの予約語は名前に使えないため、`mainTexture`のように用途を付ける。
* HLSLではグローバルと同名のローカル変数を宣言するとローカル側が優先され、意図しない値を参照してしまう。そのため、ローカル変数にはcbufferのメンバと異なる名前を付ける（例: cbufferの`postProcessEnabled`に対し、ローカル変数は`isPostProcessEnabled`）。

---

# コードの書き方

C++およびHLSLのコードを追加・変更する際は、以下を守ること。

---

## 1. 三項演算子

三項演算子（`条件 ? A : B`）は原則として使わず、`if`文で書く。
条件と処理が縦に並ぶ`if`文の方が読みやすく、デバッガでブレークポイントも置きやすいため。

使ってよいのは、`if`文にするとかえって意図が伝わりにくくなる場合だけとする。

* 2つの値のどちらかで`const`変数を初期化する場合（`if`文で書くと`const`にできないため）
* 2つの値のどちらかを引数や戻り値としてそのまま渡す、1行で読める短い式

上記に当てはまる場合でも、次のときは`if`文で書く。

* 三項演算子を入れ子にする場合
* 条件や選択肢が長く、1行に収まらない場合
* 選択肢に副作用のある処理（状態の変更、関数呼び出しによる処理の実行など）が含まれる場合

既存コードの三項演算子は、その箇所を変更するときに上記に合わせればよく、まとめて書き換える必要はない。

### 使ってよい例

```cpp
// しゃがみ中は当たり判定を低くし、天井の低い場所を通れるようにする。
const float capsuleHeight = isCrouching ? CrouchHeight : StandHeight;
```

### 使わない例

```cpp
// 入れ子になっており、どの条件でどの値になるのかが読み取りにくい。
const float speed = isDash ? DashSpeed : (isCrouching ? CrouchSpeed : WalkSpeed);
```

この場合は`if`文で書く。

```cpp
float speed = WalkSpeed;
if (isDash)
{
    speed = DashSpeed;
}
else if (isCrouching)
{
    speed = CrouchSpeed;
}
```

---

## 2. friend

* C++ の `friend` は原則として使わない。他のクラスが状態を取得・変更する場合は、対象のクラスにその操作を表す公開関数を用意する。
* 非公開メンバーへのアクセスを特定の相手に限る必要がある場合にだけ `friend` を使い、その理由を宣言の近くに書く。
