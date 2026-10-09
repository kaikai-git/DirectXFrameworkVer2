# タスク: 取得可能アイテムの2段階表示（近接マーカー → 照準時のアイテム名表示）

DirectX11 自作エンジン（`D:\GitHub\DirectXFrameworkVer2`、VS2022 / C++20 / Debug x64）で、取得できるアイテムの案内を次の2段階に変更してください。
作業前に必ず `AGENTS.md`（コメント規約）を読み、すべての変更で守ってください。

## ゴール

- **段階1（近接マーカー）**: アイテムが一定距離内にあり、かつプレイヤーの視点とアイテムの間に障害物がない場合、そのアイテムの位置に白い丸のアイコンを表示する。
- **段階2（照準表示）**: プレイヤーの照準がアイテムに合ったら、既存の取得プロンプト（アイテム名・取得キー）と縁取りを表示する。

段階2のアイテムは必ず段階1の条件も満たすこと（壁越しにアイテム名だけが出る、という状態を作らない）。

## 現状（調査済み。実装前にコードで再確認すること）

- `PlayerDetector`（`Source/Component/Player/PlayerDetector.*`、Player に付いている）
  - `FindInteractableObject()` はプレイヤーカメラから正面へ `DetectRange`（シーン設定 15.2）のレイを飛ばす。レイヤーマスクが **Interactable のみ** なので、**壁を無視して壁越しのアイテムを照準・取得できてしまう**。
  - `GetPickupItem(GameObject*)`（static）が「取得プロンプトと縁取りの共通判定」（UI 操作中・所持済みを除外）。
  - `OnInteract()` の末尾で `UpdatePickupItemOutline()` を呼び、照準中のアイテムを `MeshRenderer::SetOutlineHighlighted()` で縁取る。
  - `playerCam`（Player の子の CameraComponent を持つ GameObject）は private で、取得用の関数がない。
- `ItemPickupPrompt`（`Source/Component/UI/ItemPickupPrompt.*`）: `FindFocusedItem()` で `PlayerDetector::GetPickupItem` を使い、画面中央付近にアイテム名とキー画像を出す。`DetectorObject` が未設定なら Tag::PLAYER の GameObject を使う。
- `InteractionCursor`: `CanInteract()` が true の間、照準画像を `interactCurusor`（白いリング画像）に切り替える。
- `CameraComponent::SetCamera(Renderer*)`: 描画時にビュー行列・射影行列を作る（FOV 45°、near 1、far 1000、aspect は描画先 Renderer の幅/高さ）。**Update 中の `GetViewMatrix()` は前フレームの値で、どのウィンドウ用かも不定**。
- UI 描画: `Scene::DrawUI` は UI レイヤーのルートから「親の DrawUI → 子」の順で再帰的に描画する。UI パスは **GameView と SceneView の両方で、それぞれのウィンドウ解像度で** 実行される。`RectTransform::ResolveRect(w, h)` は「親の矩形中心（ルートなら画面中心）＋ AnchoredPosition − Size × Pivot」の左上座標（ピクセル、y 下向き）を返す。
- 物理: `Physics::Raycast(ray, owner, mask)` は最も近いヒットを返す。`owner` 自身とその子孫、非アクティブな GameObject、無効な Collider は除外される。`MeshCollider`（AlphaScene の HouseBody）、`BoxCollider`、`CapsuleCollider` がレイ判定に対応している。`BoxCollider::GetWorldBox()` でワールド OBB を取得できる。
- フレーム順序: Update の後に `Scene::Destroy()` が破棄予約されたオブジェクトを解放し、その後に描画される。**Update 中に保存した GameObject / Component のポインタを DrawUI で使うと、解放済みメモリを参照する可能性がある**。
- 白い丸の画像: `assets/Image/interactCurusor.png`（中央が透明な白いリング。アセットキーは `interactCurusor`）。

## 決定済みの仕様（変更する場合はここを書き換えてから渡す）

1. 距離と遮蔽の基準点は **プレイヤーカメラのワールド位置**（照準レイの始点と同じ）。
2. 段階1の距離は `PlayerDetector` の新しい Property `ItemIndicatorRange`。実際の判定距離は `max(ItemIndicatorRange, DetectRange)` とし、段階2が常に段階1に含まれるようにする。AlphaScene と TestScene では 30 に設定する（あとで調整する前提）。
3. 遮蔽判定は Collider だけで行う（Collider のないメッシュは遮蔽物にならない）。カメラからアイテムのアンカー点へレイを1本飛ばし、Player の階層は除外する。次のいずれかなら「見えている」とする。
   - 何にも当たらない
   - 当たった物体がそのアイテム自身、またはその子孫
   - 当たった距離が、アンカー点までの距離から小さな epsilon を引いた値以上（数値誤差対策。理由をコメントに書く）
4. アンカー点はアイテムに `BoxCollider` があればそのワールド OBB の中心、なければ Transform のワールド位置。
5. マーカーの見た目
   - 画像: 既定 `interactCurusor`
   - サイズ: 32px
   - 色: 白
   - 画面上のオフセット: (0, 0)
   - すべて Inspector で変更・保存できるようにする
6. **照準中（段階2）のアイテムの丸は非表示**（`HideMarkerOnFocusedItem`、既定 true）。プロンプトと縁取りに役割を引き継ぐ。
7. 範囲内のアイテムをすべて表示する。上限は `MaxMarkers`（既定 16）で、超える場合は近い順に表示する。
8. 状態ごとの表示
   - Edit 中: 表示しない
   - Pause 中: 直前の表示を維持してよい
   - アクションマップが PLAYER 以外（UI 操作中）: 表示しない
   - 所持中・非アクティブ・破棄予約済みのアイテム: 対象外
   - カメラの背後や画面外のアイテム: 表示しない（画面端への寄せ表示はしない）
9. マーカーは **GameView にだけ描画** する（SceneView ではプレイヤーカメラの投影と画面が一致しないため）。
10. 照準カーソル（`InteractionCursor`）の挙動は変更しない。
11. **壁越しにアイテムを照準・取得できないようにする**。対象はアイテムだけとし、ドア・ロッカー・テレビ・時計などの調べる対象の判定は変えない。ロッカー内から扉を調べるとき、レイが LockerPrefab ルートの BoxCollider を通るため、全体に遮蔽判定を入れると既存の操作が壊れる。

## 設計

### 1. PlayerDetector: 段階1と段階2の判定を一元化する

- `ItemIndicatorRange` を `RegisterFloatProperty` で追加する（保存・Inspector 対象）。
- 次の関数を追加する。
  - アイテムのアンカー点を求める関数
  - 「範囲内かつ遮蔽なし」を判定する `IsItemVisible(...)`
  - 段階1の対象一覧を返す関数（例: `CollectVisibleItems(std::vector<VisibleItem>& out)`）。`VisibleItem` はアイテムの GameObject、アンカー点、距離を持ち、**そのフレームの Update 中だけ有効** とヘッダーに明記する。
  - プレイヤーカメラを返す `GetPlayerCamera()`
- 段階1の候補の列挙は `Scene::GetRawCurrentSceneGameObjects()` から `ItemComponent` を持つものを毎フレーム拾う方法でよい（アイテム数は少ない）。投げて落ちたボトルなど、実行中に生成・移動するアイテムも対象になる。
- `GetPickupItem` は static をやめてメンバーにし、`IsItemVisible` を条件に加える。`ItemPickupPrompt` はメンバー呼び出しに変える。
- `FindInteractableObject()`: 当たった物体が `ItemComponent` を持ち、かつ `IsItemVisible` を満たさない場合は nullptr を返す。これで照準カーソル、プロンプト、縁取り、F 取得の判定がそろう。アイテム以外の物体は従来どおりにする。

### 2. CameraComponent: 投影計算を共通化する

- `SetCamera` 内のビュー行列・射影行列の計算を、`BuildViewMatrix()` と `BuildProjectionMatrix(float aspect)` に切り出す。`SetCamera` もそれを使い、FOV / near / far の定義が1か所になるようにする。
- `bool WorldToViewport(const Vector3& world, float aspect, Vector2& outViewport) const` を追加する。
  - SimpleMath は行ベクトルで計算する: `clip = Vector4::Transform(Vector4(world, 1), view * proj)`
  - `clip.w <= 0`（カメラの背後）は false を返す。
  - NDC が画面外（`|x| > 1`、`|y| > 1`、または z が 0〜1 の範囲外）の場合も false を返す。
  - 返す値は 0〜1 で y 下向き: `x = (ndc.x + 1) / 2`、`y = (1 − ndc.y) / 2`
  - 符号や y 反転の理由をコメントに書く。

### 3. 新しい UI Component: `ItemProximityIndicator`（`Source/Component/UI/`）

- シーンには UI レイヤーのルートオブジェクトとして置く。
- Property:
  - `DetectorObject`（未設定なら Tag::PLAYER を使う。`ItemPickupPrompt` と同じ方式）
  - `MarkerImageKey`（`AssetSelectorGUI` でスプライトを選べるようにする）
  - `MarkerSize`
  - `MarkerScreenOffset`
  - `MarkerColor`
  - `MaxMarkers`
  - `HideMarkerOnFocusedItem`
- `StartRuntime`:
  - 参照を解決する。
  - `MaxMarkers` 個のマーカー用 UI オブジェクトを生成し、自分の子にする（`GameObject::Instantiate(name, GameObjectSpace::UI)` ＋ `Image`、RectTransform の親子付けはローカル維持）。
  - 最初はすべて非表示にする。
  - 実行中に生成したオブジェクトは、Play 停止時のスナップショット復元で消える（実装時に確認すること）。
- `UpdateRuntime`:
  - `PlayerDetector` から段階1の対象を取得する。
  - 設定に従って照準中のアイテムを除き、近い順に `MaxMarkers` 個まで選ぶ。
  - **保持するのはアンカー点のワールド座標だけ** にし、ポインタは保持しない（DrawUI までに破棄・解放される可能性があるため）。
- `DrawUI(Renderer*)`:
  - 親の DrawUI は子より先に呼ばれるので、ここで子マーカーの位置を決めて有効・無効を切り替える。
  - 次の場合はすべてのマーカーを隠す: Edit 中、GameView 以外、カメラがない、アクションマップが PLAYER 以外。
  - 各アンカー点を `WorldToViewport(anchor, width / height)` で変換する。
  - ピクセル座標 `(vx × W, vy × H)` から、自分の `RectTransform::ResolveRect(W, H)` の中心を引き、`MarkerScreenOffset` を足して、子の AnchoredPosition にする。
  - ここで計算する理由は2つあり、コメントに書く。
    - ウィンドウごとに解像度が違う
    - 描画直前のカメラ姿勢を使えば、視点を回したときに1フレーム遅れない
- GameView かどうかの判定: 現状、`DrawUI` が受け取る `Renderer` からはウィンドウの種類が分からない。既存の仕組みを探し、なければ最小限の判定手段を追加する（例: `RenderPipeline` か `WindowManager` が `Renderer` に GameView かどうかを設定する）。

### 4. 登録とシーン設定

- `ComponentFactory.cpp` の `REGISTER_COMPONENT` に追加し、`DirectXFrameworkVer2.vcxproj` と `.vcxproj.filters` にも新しいファイルを追加する。手順は `docs/ComponentRegistration.md` を参照する。
- `Json/AlphaScene.json` と `Json/TestScene.json` に `ItemProximityIndicator` の UI ルートオブジェクトを追加する（Layer 3 = UI、Space 1 = UI、RectTransform は画面中央）。Player の `PlayerDetector` には `ItemIndicatorRange: 30` を追加する。
  - JSON はエディタの保存形式に合わせる（キーはアルファベット順、インデントは空白4つ）。
  - **ゲームやエディタを起動したまま JSON を編集すると、エディタの保存で上書きされる**。編集前に `DirectXFrameworkVer2.exe` が起動していないことを確認する。

## コーディング規約・注意点

- `AGENTS.md` を厳守する。
  - コメントは日本語
  - 新しく追加した関数には Doxygen（`@brief` / `@param` / `@return`）
  - 投影・遮蔽判定・epsilon・特殊な return や continue には「なぜそうするか」をコメントする
  - 自明な override にはコメントを付けない
  - 既存の有用なコメントは消さず、移動したら一緒に移す
- **新しく作る .cpp / .h / .ps1 は UTF-8 の BOM 付きで保存する**。
  - メインプロジェクトには `/utf-8` が指定されていないため、BOM がないと日本語コメントで C4819 が出て、誤読される危険もある。
  - BOM のない .ps1 は Windows PowerShell 5.1 で構文エラーになる（`RunGameClearTests.ps1` がこの状態）。
- 既存の変更していない動作（ドア・ロッカーなどの調べる操作、照準カーソル、縁取りの保存値）を壊さない。
- コミットはしない。

## テスト

- 新規に `tests/ItemProximityIndicatorTests.cpp` と `tests/RunItemProximityIndicatorTests.ps1` を作る。`RunItemPickupPromptTests.ps1` と `ItemPickupPromptTests.cpp` の構成（`Renderer::InitDevice`、Player、カメラ、Collider 付きアイテムを生成して検証）を参考にする。最低限、次を確認する。
  - 範囲内で遮蔽がない場合は見えている。範囲外は見えていない。`ItemIndicatorRange < DetectRange` の場合は DetectRange が使われる。
  - 間に BoxCollider の壁がある場合は見えていない。アイテム自身の Collider に当たる場合は見えている。
  - 所持中・非アクティブのアイテムは対象外。
  - カメラの背後・画面外は `WorldToViewport` が false を返す。画面中央の点が (0.5, 0.5) になる。
  - 照準中のアイテムの丸が非表示になる（`HideMarkerOnFocusedItem`）。
  - Edit 中とアクションマップ UI の間はマーカーが出ない。
  - 壁越しのアイテム: `FindInteractableObject()` が nullptr を返し、`CanInteract` が false になり、プロンプトも縁取りも出ない。壁越しでないドアやテレビは従来どおり検出される。
- `ItemPickupPromptTests` を新しいメンバー版 `GetPickupItem` に合わせて更新し、通ること。
- ビルド:

```bash
"/c/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/amd64/MSBuild.exe" DirectXFrameworkVer2.sln -p:Configuration=Debug -p:Platform=x64 -m -nologo -v:minimal
```

  - `DirectXFrameworkVer2.exe` が起動中だと LNK1168 で失敗する。ユーザーのプロセスは終了させず、ユーザーに閉じてもらう。
- テストの実行:
  - 各 `tests/Run*.ps1` は Debug x64 のリンク結果を使う。
  - `C:\Program Files (x86)\Microsoft Visual Studio\Installer` が PATH にないと `vswhere` のエラーになる。
  - テストの標準エラー出力（"Model not found" など）で PowerShell 5.1 が例外として止まるため、生成された `x64\<テスト名>\run.cmd` を `cmd /d /c` で直接実行して終了コードを確認する。
  - 既存テストを一通り実行し、回帰がないことを確認する。現時点で `GameClearTests`（スタブの未定義シンボル）と `TelevisionTests`（プレハブ名の変更）は今回の変更と関係なく失敗する。その2つは原因を報告するだけでよい。

## 完了条件と報告

- ビルドが成功し、追加・更新したテストが通ること。
- 差分を見直し、`AGENTS.md` の第8節のチェック項目を満たしていること。
- 報告に含める内容:
  - 変更したファイル
  - 設計上の判断（特に GameView の判定方法、`FindInteractableObject` の変更範囲）
  - 調整が必要な値（`ItemIndicatorRange`、マーカーのサイズとオフセット）
  - 未確認の事項（実機での見た目など）
