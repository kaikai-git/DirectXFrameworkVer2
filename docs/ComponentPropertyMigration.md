# Component Property移行一覧

## 方針と登録例

設定値はコンストラクタで登録し、親Componentが登録した一覧へ追加する。
型情報の探索や新規マクロは使用しない。コピー・移動禁止により登録先メンバの参照先を固定する。

```cpp
RegisterIntProperty("HealAmount", "Heal Amount", mHealAmount, 1.0f, 1, 100);
RegisterVector2Property("Pivot", "Pivot", mPivot, 0.01f, 0.0f, 1.0f);
RegisterColor4Property("NormalColor", "Normal Color", mNormalColor);
```

| Flags | Inspector | JSON |
|---|---|---|
| Default | 編集可能 | Load / Save |
| Debug \| ReadOnly | 確認専用 | 対象外 |
| Serialize | 非表示（必要なら専用UIで編集） | Load / Save |

int・Vector2・Color4を追加。Vector4専用設定は見つからなかったため追加しない。
Vector2/3は既存のx/y(/z)形式、UI色はRGBA配列、輪郭色はr/g/b/aオブジェクト、Lightの色はRGB配列を維持する。
Propertyの範囲制約はInspector編集時とJSON読込時に共有する。
NavMeshAgentの速度15とNavMeshSurfaceの高さ0が既存シーンにあるため、それらを許容する範囲を使用する。

## 確認したComponent

「変更前の独自実装」は継承した共通関数を除く。特殊な副作用のある項目はSerializeだけを共通化し、InspectorやLoadのoverrideを残す。

| Component | 変更前の独自実装 | 判断と残した処理 |
|---|---|---|
| [BottleItem](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp) | — | 導入済み。投擲設定を保存し、飛行時間・速度・状態は確認専用。 |
| [BoxCollider](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp) | Load / Save / Debug | CenterとSizeを登録。SizeはSerializeのみとし、寸法を絶対値にするSetterを保持。 |
| [Button](../DirectXFrameworkVer2/Source/Component/UI/Button.cpp) | Debug / Load / Save | 状態色と確認値を登録。InteractableはSerializeのみ。選択解除とImageへの即時反映を保持。 |
| [CameraComponent](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.cpp) | Save | 空のSaveを削除。カメラ行列などRuntimeリソースは登録しない。 |
| [CapsuleCollider](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp) | Debug / Load / Save | Centerと寸法を登録。寸法はSerializeのみとし、半径・高さの相互制約とRuntime高さリセットを保持。 |
| [Collider](../DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.cpp) | Load / Save / Debug | 共通DrawColliderをProperty化。メッシュBoundsへのFit操作を保持。 |
| [Component](../DirectXFrameworkVer2/Source/Component/Base/Component.cpp) | Debug / Save / Load | 共通処理。int / Vector2 / Color4と既存色JSON形式の選択を追加。 |
| [EnemyAIController](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp) | Debug / Load / Save | 調理から開始する設定とBlackboardの確認値をProperty化。照度・視認できた割合・ステート名は専用表示。 |
| [EnemyAnimator](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp) | Debug / Load / Save | アニメーションキーを登録。現在の再生キーは確認専用。 |
| [EnemyAttack](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp) | Debug / Load / Save | 攻撃設定はProperty化。HitTimingはSerialize登録し、攻撃時間に依存する上限補正を保持。 |
| [EnemyHearing](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.cpp) | Debug / Load / Save | 空のDebug/Load/Saveを削除。通知・一時的な聴覚イベントを永続化しない。 |
| [EnemyMover](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp) | Debug / Load / Save | 速度と足音間隔を登録。独自Debug/Load/Saveを削除。 |
| [EnemyVision](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp) | Debug / Load / Save | 視界設定と確認値をProperty化。割合表示のProgressBarを保持。 |
| [FadeBehaviour](../DirectXFrameworkVer2/FadeBehaviour.cpp) | Debug / Load / Save | FadeTimeと確認専用の進行率を登録。完了コールバックはRuntimeのまま。 |
| [FirstPersonCamera](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp) | Debug / Save / Load | カメラ設定はProperty化。PitchはSerialize登録し、上下限が相互依存するInspector処理を保持。 |
| [GameManager](../DirectXFrameworkVer2/GameManager.cpp) | — | 設定メンバ・独自Debug/Load/Saveなし。Startの処理を維持。 |
| [HealingItem](../DirectXFrameworkVer2/Source/Component/Item/HealingItem.cpp) | Debug / Load / Save | HealAmountを追加登録。Load後にItemTypeをHealingへ固定する処理のみ保持。 |
| [Image](../DirectXFrameworkVer2/Source/Component/UI/Image.cpp) | Load / Save / Debug | ColorはSerialize登録。色の頂点反映はSetColor、画像変更はSetImageへ委譲。 |
| [InteractionCursor](../DirectXFrameworkVer2/Source/Component/UI/InteractionCursor.cpp) | Debug / Load / Save | 移行対象外。全項目がオブジェクト参照解決またはカーソル画像切替を伴う。 |
| [ItemComponent](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp) | — | 導入済み。設定はDefault、所持状態はDebug \| ReadOnly。 |
| [LightComponent](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp) | Debug / Load / Save | 種別・範囲・強度・色をProperty化。角度はSerialize登録し、相互制約とcos再計算を保持。 |
| [LockerBehaviour](../DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.cpp) | Debug / Load / Save | 開閉設定をProperty化。CloseAngleの状態反映・カメラ参照・入退室操作を保持。 |
| [MeshCollider](../DirectXFrameworkVer2/MeshCollider.cpp) | Load / Save / Debug | DrawMeshEdgesと継承DrawColliderを共通処理。三角形数表示・BVH再構築ボタンを保持。 |
| [MeshRenderer](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp) | Load / Save / Debug | 描画・影・輪郭設定を登録。輪郭幅Setterとモデル選択・GPU更新を保持。 |
| [NavMeshAgent](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp) | Debug / Load / Save | 速度・停止距離・経路表示を登録。独自Debug/Load/Saveを削除。 |
| [NavMeshSurface](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp) | Load / Save / Debug | 生成設定をProperty化。従来非表示の詳細設定と保存パスはSerializeのみ。Build操作を保持。 |
| [PlayerColliderMarker](../DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.cpp) | Debug / Load / Save | 空のDebug/Load/Saveを削除。収集したCollider参照は登録しない。 |
| [PlayerDetector](../DirectXFrameworkVer2/PlayerDetector.cpp) | Debug / Load / Save | 検出距離を登録。独自Debug/Load/Saveを削除。 |
| [PlayerHealth](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp) | Debug / Load / Save | 最大体力はProperty化。現在体力は確認専用。旧JSONの開始体力読込とゲージを保持。 |
| [PlayerInventory](../DirectXFrameworkVer2/Source/Component/Item/PlayerInventory.cpp) | Debug / Load / Save | 容量とドロップ設定を登録。容量はSerializeのみ。詰め直し・スロットUUID復元・操作UIを保持。 |
| [PlayerLightExposure](../DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.cpp) | Debug / Load / Save | 照度は確認専用Property。ProgressBarを保持、空のLoad/Saveを削除。 |
| [PlayerMover](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp) | Debug / Save / Load | 移動設定をProperty化。旧WalkSpeedキーの互換読込とカメラUUIDを保持。 |
| [RectTransform](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp) | Debug / Load / Save | 位置・サイズ・PivotをVector2登録。従来Setterと同じ制約を登録範囲へ集約。 |
| [SceneCameraController](../DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.cpp) | Debug / Save / Load | 設定をProperty化。操作説明のInspector表示のみ保持。 |
| [SkeletalMeshRenderer](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp) | Debug / Save / Load | 再生・影・回転補正設定を登録。モデル／アニメーション読込を保持。 |
| [SpriteRenderer](../DirectXFrameworkVer2/Source/Component/Common/SpriteRenderer.cpp) | Load / Save / Debug | 移行対象外。全項目がアセット選択とテクスチャ再読込を伴う。 |
| [TestComponent](../DirectXFrameworkVer2/Source/Component/TestComponent.cpp) | — | 設定値・独自のDebug/Load/Saveなし。 |
| [TitleManager](../DirectXFrameworkVer2/TitleManager.cpp) | — | 設定メンバ・独自Debug/Load/Saveなし。Startの処理を維持。 |
| [TitleMenuController](../DirectXFrameworkVer2/Source/Component/UI/TitleMenuController.cpp) | Debug / Load / Save | 移行対象外。全項目がGameObjectReferenceの選択とUUIDの復元。 |
| [TitleRotateStageBehaviour](../DirectXFrameworkVer2/TitleRotateStageBehaviour.cpp) | Load / Save / Debug | 回転速度を登録。回転中心・累積角は保存せずStartで初期化する。 |
| [Transform](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp) | Load / Save / Debug | 移行対象外。座標のSetterによる更新通知、Quaternion/Euler同期、親UUID復元を保持。 |
| [UIText](../DirectXFrameworkVer2/UIText.cpp) | Debug / Load / Save | FontSizeを登録。複数行文字列・UTF変換・フォント選択・テクスチャ再生成通知を保持。 |

確認した型: 42（基底Component・Colliderを含む）。
Debug/Load/Saveの定義数（共通基底を含む）: 109 → 57。

## 互換性と実行時状態

- JSONキーと各値の表現形式を維持する。未指定キーは現在の初期値を使用する。
- PlayerMoverは旧WalkSpeedキーをWalkMoveSpeedへ読み替える。
- ImageはColorのない旧シーンを白にし、ロードした色をSetColor経由で頂点へ反映する。
- PlayerHealthのCurrentHealthは新規保存の対象外。従来のJSONに記載されている開始体力は読み込む。
- PlayerInventoryのSlots / SelectedSlotは既存のインベントリ保存仕様を維持する。生ポインタをPropertyへ登録しない。
- SkeletalMeshRendererのPlayingは従来の再生開始設定として保存を維持する。
- 親子関係、GPU再作成、Colliderの寸法制約などは各Componentの既存処理に残す。
- ComponentFactory / DECLARE_COMPONENT / GameObjectの保存経路は変更しない。

## 確認

- Debug x64 / Release x64: ビルド成功。
- 検証プログラム: int / Vector2 / RGB配列 / RGBA配列 / RGBAオブジェクトのLoad・Save往復を確認。
- Default / Serialize / Debug | ReadOnly、継承Property、編集されていない確認専用値が補正されないことを確認。
- 実際のRectTransformでJSON往復、画面座標計算、Size/Pivotの範囲制約を確認。
- 移行前の保存キーとの照合、同じComponent内の登録キー重複チェック、git diff --checkを実施。
- ゲームを操作しての全画面・全Componentの確認は未実施。

## 変更ファイル

- [DirectXFrameworkVer2/FadeBehaviour.cpp](../DirectXFrameworkVer2/FadeBehaviour.cpp)
- [DirectXFrameworkVer2/FadeBehaviour.h](../DirectXFrameworkVer2/FadeBehaviour.h)
- [DirectXFrameworkVer2/MeshCollider.cpp](../DirectXFrameworkVer2/MeshCollider.cpp)
- [DirectXFrameworkVer2/MeshCollider.h](../DirectXFrameworkVer2/MeshCollider.h)
- [DirectXFrameworkVer2/PlayerDetector.cpp](../DirectXFrameworkVer2/PlayerDetector.cpp)
- [DirectXFrameworkVer2/PlayerDetector.h](../DirectXFrameworkVer2/PlayerDetector.h)
- [DirectXFrameworkVer2/Source/Component/Base/Component.cpp](../DirectXFrameworkVer2/Source/Component/Base/Component.cpp)
- [DirectXFrameworkVer2/Source/Component/Base/Component.h](../DirectXFrameworkVer2/Source/Component/Base/Component.h)
- [DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.cpp](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.cpp)
- [DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h)
- [DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp)
- [DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.h](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.h)
- [DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.cpp](../DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.cpp)
- [DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.h](../DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.h)
- [DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp)
- [DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h)
- [DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp)
- [DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.h)
- [DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.cpp)
- [DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.h)
- [DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp)
- [DirectXFrameworkVer2/Source/Component/Common/LightComponent.h](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.h)
- [DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp)
- [DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.h)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.h)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp)
- [DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.h)
- [DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.cpp)
- [DirectXFrameworkVer2/Source/Component/Item/HealingItem.cpp](../DirectXFrameworkVer2/Source/Component/Item/HealingItem.cpp)
- [DirectXFrameworkVer2/Source/Component/Item/HealingItem.h](../DirectXFrameworkVer2/Source/Component/Item/HealingItem.h)
- [DirectXFrameworkVer2/Source/Component/Item/PlayerInventory.cpp](../DirectXFrameworkVer2/Source/Component/Item/PlayerInventory.cpp)
- [DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp)
- [DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.h](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.h)
- [DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp)
- [DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.h](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.h)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.cpp)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.h)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.h)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.cpp)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.h)
- [DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp)
- [DirectXFrameworkVer2/Source/Component/UI/Button.cpp](../DirectXFrameworkVer2/Source/Component/UI/Button.cpp)
- [DirectXFrameworkVer2/Source/Component/UI/Button.h](../DirectXFrameworkVer2/Source/Component/UI/Button.h)
- [DirectXFrameworkVer2/Source/Component/UI/Image.cpp](../DirectXFrameworkVer2/Source/Component/UI/Image.cpp)
- [DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp)
- [DirectXFrameworkVer2/Source/Component/UI/RectTransform.h](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.h)
- [DirectXFrameworkVer2/TitleRotateStageBehaviour.cpp](../DirectXFrameworkVer2/TitleRotateStageBehaviour.cpp)
- [DirectXFrameworkVer2/TitleRotateStageBehaviour.h](../DirectXFrameworkVer2/TitleRotateStageBehaviour.h)
- [DirectXFrameworkVer2/UIText.cpp](../DirectXFrameworkVer2/UIText.cpp)
