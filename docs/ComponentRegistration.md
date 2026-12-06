# Componentの追加と保存

1. Componentの派生クラスを作り、クラス宣言の先頭に `DECLARE_COMPONENT(MyComponent)` を置く。マクロ末尾は `private:` なので、公開するメンバには通常通り `public:` を付ける。
2. 所有者の `GameObject*` だけで生成できるコンストラクタを用意する。他の引数には必要に応じて既定値を付ける。
3. `ComponentFactory.cpp` にヘッダーをincludeし、`RegisterComponents()` に `REGISTER_COMPONENT(MyComponent)` を追加する。新規ソースはVisual Studioのプロジェクトにも追加する。
4. 保存する固有データがあれば `SaveComponent()` / `LoadComponent()` を実装する。`Type` と `Enable` は書かない。固有データがなければoverride自体が不要。

`Game::Game()`（ゲームのコンストラクタ）が、最初のシーンを読み込む前に一括登録する。各cppのstatic変数による自動登録は行わない。GUIの一覧はFactoryから取得し、GUI追加とJSONロードはともに `ComponentFactory::Create()` を使用する。

`GameObject::SaveGameObject()` は固有データへ `GetTypeName()` の結果と有効状態を付加する。固有データが空のオブジェクトまたはnullでも共通情報を保存できる。`SaveComponent()` はJSONオブジェクトまたはnullを返す。

`ItemComponent` のような具象Componentを継承する場合も、派生クラス自身に `DECLARE_COMPONENT` を記述する。抽象基底クラスは登録しない。

既存JSONの型名・構造は維持している。ただし今後クラス名を変更すると保存する型名も変わるため、既存シーンの移行を併せて検討する必要がある。

過去の保存時点ですでに `Type` が欠落しているエントリは、Componentの種類を特定できないため自動復元できない。該当ComponentをGUIから追加して保存し直す必要がある。現在の `TitleScene.json` の `TitleManager` オブジェクトには、この状態のエントリが1件存在する。

## 回帰確認

Debug x64でプロジェクトをビルドした後、リポジトリ直下から次を実行する。

```powershell
powershell -ExecutionPolicy Bypass -File Tests/RunComponentSerializationTests.ps1
```

Visual Studioの場所が異なる場合は `-VsInstall` で指定する。直前のビルドのオブジェクトとリンク設定を利用するため、別構成の成果物と混ぜないこと。

テストはウィンドウを開かず、実際のGameObjectとFactoryで型名を書かないComponent、固有データのないComponent、登録済みComponentの保存・読込、有効状態、未登録型、旧JSONの既定値を確認する。描画Componentの生成にDirectX11デバイスが必要。シーンのStart/Updateやゲーム操作は実行せず、シーンファイルへの書き込みもしない。

既存のImage/SpriteRendererは空の画像キーの読込を許容しないため、これらのテストには `default` 画像を設定する。タイトルシーンの既存エントリも読み込み、型名が保存されているComponentの復元を確認する。型名がすでにないエントリは件数を報告する。

## 変更ファイル

- `DirectXFrameworkVer2/FadeBehaviour.cpp`
- `DirectXFrameworkVer2/FadeBehaviour.h`
- `DirectXFrameworkVer2/GameManager.cpp`
- `DirectXFrameworkVer2/GameManager.h`
- `DirectXFrameworkVer2/MeshCollider.cpp`
- `DirectXFrameworkVer2/MeshCollider.h`
- `DirectXFrameworkVer2/PlayerDetector.cpp`
- `DirectXFrameworkVer2/PlayerDetector.h`
- `DirectXFrameworkVer2/Source/Component/Base/Component.cpp`
- `DirectXFrameworkVer2/Source/Component/Base/Component.h`
- `DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.cpp`
- `DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h`
- `DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp`
- `DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.h`
- `DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.cpp`
- `DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.h`
- `DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h`
- `DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.h`
- `DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/LightComponent.h`
- `DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.h`
- `DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h`
- `DirectXFrameworkVer2/Source/Component/Common/SpriteRenderer.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/SpriteRenderer.h`
- `DirectXFrameworkVer2/Source/Component/Common/Transform.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/Transform.h`
- `DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp`
- `DirectXFrameworkVer2/Source/Component/ComponentFactory.h`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.cpp`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.h`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.h`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp`
- `DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.h`
- `DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.cpp`
- `DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.h`
- `DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp`
- `DirectXFrameworkVer2/Source/Component/Item/BottleItem.h`
- `DirectXFrameworkVer2/Source/Component/Item/HealingItem.cpp`
- `DirectXFrameworkVer2/Source/Component/Item/HealingItem.h`
- `DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp`
- `DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h`
- `DirectXFrameworkVer2/Source/Component/Item/PlayerInventory.cpp`
- `DirectXFrameworkVer2/Source/Component/Item/PlayerInventory.h`
- `DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp`
- `DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.h`
- `DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp`
- `DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.h`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.cpp`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.h`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.h`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.cpp`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.h`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp`
- `DirectXFrameworkVer2/Source/Component/Player/PlayerMover.h`
- `DirectXFrameworkVer2/Source/Component/TestComponent.h`
- `DirectXFrameworkVer2/Source/Component/UI/Button.cpp`
- `DirectXFrameworkVer2/Source/Component/UI/Button.h`
- `DirectXFrameworkVer2/Source/Component/UI/Image.cpp`
- `DirectXFrameworkVer2/Source/Component/UI/Image.h`
- `DirectXFrameworkVer2/Source/Component/UI/InteractionCursor.cpp`
- `DirectXFrameworkVer2/Source/Component/UI/InteractionCursor.h`
- `DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp`
- `DirectXFrameworkVer2/Source/Component/UI/RectTransform.h`
- `DirectXFrameworkVer2/Source/Component/UI/TitleMenuController.cpp`
- `DirectXFrameworkVer2/Source/Component/UI/TitleMenuController.h`
- `DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp`
- `DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp`
- `DirectXFrameworkVer2/Source/System/Meta/Application.cpp`
- `DirectXFrameworkVer2/TitleManager.cpp`
- `DirectXFrameworkVer2/TitleManager.h`
- `DirectXFrameworkVer2/TitleRotateStageBehaviour.cpp`
- `DirectXFrameworkVer2/TitleRotateStageBehaviour.h`
- `DirectXFrameworkVer2/UIText.cpp`
- `DirectXFrameworkVer2/UIText.h`
- `docs/ComponentRegistration.md`
- `tests/ComponentSerializationTests.cpp`
- `tests/RunComponentSerializationTests.ps1`
