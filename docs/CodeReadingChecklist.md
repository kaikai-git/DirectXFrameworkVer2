# コードの読み直しチェックリスト

`DirectXFrameworkVer2/Source` と `DirectXFrameworkVer2/Shader` の .h・.cpp・.hlsl・.hlsli を、上位の仕組みから順に読めるように並べたもの。
読み終えたファイルは `- [ ]` を `- [x]` に書き換える。Visual Studio CodeやGitHubのMarkdownプレビューでは、チェックボックスをクリックして付けられる場合もある。

* 同じ名前の .h と .cpp は、.h（何ができるか）→ .cpp（どう動くか）の順に並べている。
* 1回目は関数の呼び出しの流れだけを追い、細かい計算は飛ばしてよい。
* `ThirdParty` と `imgui` の外部ライブラリは対象外。
* 対象は全部で440ファイル、62,610行。
* 「割合」は、プロジェクト全体に対してその章が占める量。読む量の目安には行数の割合を使う（空行・コメントも含めて数えている）。

## 目次

| 章 | ファイル数 | ファイルの割合 | 行数 | 行数の割合 |
|---|---:|---:|---:|---:|
| 1. 起動とゲームループ | 10 | 2.3% | 1,183 | 1.9% |
| 2. シーンの管理 | 18 | 4.1% | 1,551 | 2.5% |
| 3. GameObjectとComponentの基盤 | 23 | 5.2% | 4,605 | 7.4% |
| 4. 入力 | 21 | 4.8% | 2,157 | 3.4% |
| 5. 数学と当たり判定 | 25 | 5.7% | 4,601 | 7.3% |
| 6. アセットとメッシュ | 30 | 6.8% | 4,178 | 6.7% |
| 7. 描画 | 53 | 12.0% | 9,988 | 16.0% |
| 8. シェーダー | 32 | 7.3% | 1,328 | 2.1% |
| 9. 音 | 18 | 4.1% | 2,502 | 4.0% |
| 10. カメラ | 6 | 1.4% | 649 | 1.0% |
| 11. プレイヤー | 21 | 4.8% | 2,719 | 4.3% |
| 12. アイテム | 12 | 2.7% | 1,599 | 2.6% |
| 13. ギミックと環境 | 30 | 6.8% | 4,127 | 6.6% |
| 14. NavMesh | 12 | 2.7% | 4,121 | 6.6% |
| 15. 敵 | 58 | 13.2% | 7,801 | 12.5% |
| 16. UI | 30 | 6.8% | 3,531 | 5.6% |
| 17. ゲームの進行 | 16 | 3.6% | 2,145 | 3.4% |
| 18. エディタとデバッグ | 25 | 5.7% | 3,825 | 6.1% |
| 合計 | 440 | 100.0% | 62,610 | 100.0% |

## 1. 起動とゲームループ

プログラムの入口から、1フレームの処理が回るまで。ここが全体の土台になる。

10ファイル（全体の2.3%）・1,183行（全体の1.9%）

- [x] [main.h](../DirectXFrameworkVer2/Source/System/Meta/main.h) `Source/System/Meta/main.h`
- [x] [main.cpp](../DirectXFrameworkVer2/Source/System/Meta/main.cpp) `Source/System/Meta/main.cpp`
- [x] [Application.h](../DirectXFrameworkVer2/Source/System/Meta/Application.h) `Source/System/Meta/Application.h`
- [x] [Application.cpp](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp) `Source/System/Meta/Application.cpp`
- [x] [PlatformWindows.h](../DirectXFrameworkVer2/Source/System/Platform/PlatformWindows.h) `Source/System/Platform/PlatformWindows.h`
- [x] [WindowManager.h](../DirectXFrameworkVer2/Source/System/Window/WindowManager.h) `Source/System/Window/WindowManager.h`
- [x] [WindowManager.cpp](../DirectXFrameworkVer2/Source/System/Window/WindowManager.cpp) `Source/System/Window/WindowManager.cpp`
- [x] [Game.h](../DirectXFrameworkVer2/Source/System/GameLoop/Game.h) `Source/System/GameLoop/Game.h`
- [x] [Game.cpp](../DirectXFrameworkVer2/Source/System/GameLoop/Game.cpp) `Source/System/GameLoop/Game.cpp`
- [x] [GameTime.h](../DirectXFrameworkVer2/Source/System/GameLoop/GameTime.h) `Source/System/GameLoop/GameTime.h`

## 2. シーンの管理

シーンの切り替え、Edit・Play・Pauseの切り替え、シーンが全GameObjectを更新・描画する流れ。

18ファイル（全体の4.1%）・1,551行（全体の2.5%）

- [ ] [SceneManager.h](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.h) `Source/Scene/Manager/SceneManager.h`
- [ ] [SceneManager.cpp](../DirectXFrameworkVer2/Source/Scene/Manager/SceneManager.cpp) `Source/Scene/Manager/SceneManager.cpp`
- [ ] [Scene.h](../DirectXFrameworkVer2/Source/Scene/Base/Scene.h) `Source/Scene/Base/Scene.h`
- [ ] [Scene.cpp](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp) `Source/Scene/Base/Scene.cpp`
- [ ] [SceneBuilder.h](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.h) `Source/Scene/Manager/SceneBuilder.h`
- [ ] [SceneBuilder.cpp](../DirectXFrameworkVer2/Source/Scene/Manager/SceneBuilder.cpp) `Source/Scene/Manager/SceneBuilder.cpp`
- [ ] [TitleScene.h](../DirectXFrameworkVer2/Source/Scene/TitleScene.h) `Source/Scene/TitleScene.h`
- [ ] [TitleScene.cpp](../DirectXFrameworkVer2/Source/Scene/TitleScene.cpp) `Source/Scene/TitleScene.cpp`
- [ ] [AlphaScene.h](../DirectXFrameworkVer2/Source/Scene/AlphaScene.h) `Source/Scene/AlphaScene.h`
- [ ] [AlphaScene.cpp](../DirectXFrameworkVer2/Source/Scene/AlphaScene.cpp) `Source/Scene/AlphaScene.cpp`
- [ ] [LoadingScene.h](../DirectXFrameworkVer2/Source/Scene/LoadingScene.h) `Source/Scene/LoadingScene.h`
- [ ] [LoadingScene.cpp](../DirectXFrameworkVer2/Source/Scene/LoadingScene.cpp) `Source/Scene/LoadingScene.cpp`
- [ ] [DebugScene.h](../DirectXFrameworkVer2/Source/Scene/DebugScene.h) `Source/Scene/DebugScene.h`
- [ ] [DebugScene.cpp](../DirectXFrameworkVer2/Source/Scene/DebugScene.cpp) `Source/Scene/DebugScene.cpp`
- [ ] [NPCTestScene.h](../DirectXFrameworkVer2/Source/Scene/NPCTestScene.h) `Source/Scene/NPCTestScene.h`
- [ ] [NPCTestScene.cpp](../DirectXFrameworkVer2/Source/Scene/NPCTestScene.cpp) `Source/Scene/NPCTestScene.cpp`
- [ ] [ParticleScene.h](../DirectXFrameworkVer2/Source/Scene/ParticleScene.h) `Source/Scene/ParticleScene.h`
- [ ] [ParticleScene.cpp](../DirectXFrameworkVer2/Source/Scene/ParticleScene.cpp) `Source/Scene/ParticleScene.cpp`

## 3. GameObjectとComponentの基盤

すべてのゲーム内の物の仕組み。Componentの登録、Inspector表示、JSON保存、Prefab。

23ファイル（全体の5.2%）・4,605行（全体の7.4%）

- [ ] [GameObject.h](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h) `Source/GameObject/Base/GameObject.h`
- [ ] [GameObject.cpp](../DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp) `Source/GameObject/Base/GameObject.cpp`
- [ ] [GameObjectSpace.h](../DirectXFrameworkVer2/Source/GameObject/GameObjectSpace.h) `Source/GameObject/GameObjectSpace.h`
- [ ] [Layer.h](../DirectXFrameworkVer2/Source/GameObject/Layer.h) `Source/GameObject/Layer.h`
- [ ] [Tag.h](../DirectXFrameworkVer2/Source/GameObject/Tag.h) `Source/GameObject/Tag.h`
- [ ] [GameObjectReference.h](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.h) `Source/GameObject/GameObjectReference.h`
- [ ] [GameObjectReference.cpp](../DirectXFrameworkVer2/Source/GameObject/GameObjectReference.cpp) `Source/GameObject/GameObjectReference.cpp`
- [ ] [Component.h](../DirectXFrameworkVer2/Source/Component/Base/Component.h) `Source/Component/Base/Component.h`
- [ ] [Component.cpp](../DirectXFrameworkVer2/Source/Component/Base/Component.cpp) `Source/Component/Base/Component.cpp`
- [ ] [ComponentProperty.h](../DirectXFrameworkVer2/Source/Component/Property/ComponentProperty.h) `Source/Component/Property/ComponentProperty.h`
- [ ] [PropertyRegistry.h](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.h) `Source/Component/Property/PropertyRegistry.h`
- [ ] [PropertyRegistry.cpp](../DirectXFrameworkVer2/Source/Component/Property/PropertyRegistry.cpp) `Source/Component/Property/PropertyRegistry.cpp`
- [ ] [EnumUtility.h](../DirectXFrameworkVer2/Source/Component/Property/EnumUtility.h) `Source/Component/Property/EnumUtility.h`
- [ ] [ComponentFactory.h](../DirectXFrameworkVer2/Source/Component/ComponentFactory.h) `Source/Component/ComponentFactory.h`
- [ ] [ComponentFactory.cpp](../DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp) `Source/Component/ComponentFactory.cpp`
- [ ] [Transform.h](../DirectXFrameworkVer2/Source/Component/Common/Transform.h) `Source/Component/Common/Transform.h`
- [ ] [Transform.cpp](../DirectXFrameworkVer2/Source/Component/Common/Transform.cpp) `Source/Component/Common/Transform.cpp`
- [ ] [RectTransform.h](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.h) `Source/Component/UI/RectTransform.h`
- [ ] [RectTransform.cpp](../DirectXFrameworkVer2/Source/Component/UI/RectTransform.cpp) `Source/Component/UI/RectTransform.cpp`
- [ ] [PrefabInstance.h](../DirectXFrameworkVer2/Source/Prefab/PrefabInstance.h) `Source/Prefab/PrefabInstance.h`
- [ ] [PrefabInstance.cpp](../DirectXFrameworkVer2/Source/Prefab/PrefabInstance.cpp) `Source/Prefab/PrefabInstance.cpp`
- [ ] [PrefabUtility.h](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.h) `Source/Prefab/PrefabUtility.h`
- [ ] [PrefabUtility.cpp](../DirectXFrameworkVer2/Source/Prefab/PrefabUtility.cpp) `Source/Prefab/PrefabUtility.cpp`

## 4. 入力

キーボード・マウス・ゲームパッドの読み取りと、ゲームの操作（InputAction）への変換。

21ファイル（全体の4.8%）・2,157行（全体の3.4%）

- [ ] [IInputDevice.h](../DirectXFrameworkVer2/Source/System/Input/IInputDevice.h) `Source/System/Input/IInputDevice.h`
- [ ] [IButtonInput.h](../DirectXFrameworkVer2/Source/System/Input/IButtonInput.h) `Source/System/Input/IButtonInput.h`
- [ ] [IAnalogInput.h](../DirectXFrameworkVer2/Source/System/Input/IAnalogInput.h) `Source/System/Input/IAnalogInput.h`
- [ ] [IPointerInput.h](../DirectXFrameworkVer2/Source/System/Input/IPointerInput.h) `Source/System/Input/IPointerInput.h`
- [ ] [KeyboardDevice.h](../DirectXFrameworkVer2/Source/System/Input/KeyboardDevice.h) `Source/System/Input/KeyboardDevice.h`
- [ ] [KeyboardDevice.cpp](../DirectXFrameworkVer2/Source/System/Input/KeyboardDevice.cpp) `Source/System/Input/KeyboardDevice.cpp`
- [ ] [MouseDevice.h](../DirectXFrameworkVer2/Source/System/Input/MouseDevice.h) `Source/System/Input/MouseDevice.h`
- [ ] [MouseDevice.cpp](../DirectXFrameworkVer2/Source/System/Input/MouseDevice.cpp) `Source/System/Input/MouseDevice.cpp`
- [ ] [KeyboardMouseDevice.h](../DirectXFrameworkVer2/Source/System/Input/KeyboardMouseDevice.h) `Source/System/Input/KeyboardMouseDevice.h`
- [ ] [KeyboardMouseDevice.cpp](../DirectXFrameworkVer2/Source/System/Input/KeyboardMouseDevice.cpp) `Source/System/Input/KeyboardMouseDevice.cpp`
- [ ] [GamePadDevice.h](../DirectXFrameworkVer2/Source/System/Input/GamePadDevice.h) `Source/System/Input/GamePadDevice.h`
- [ ] [GamePadDevice.cpp](../DirectXFrameworkVer2/Source/System/Input/GamePadDevice.cpp) `Source/System/Input/GamePadDevice.cpp`
- [ ] [Mapping.h](../DirectXFrameworkVer2/Source/System/Input/Mapping.h) `Source/System/Input/Mapping.h`
- [ ] [InputSystem.h](../DirectXFrameworkVer2/Source/System/Input/InputSystem.h) `Source/System/Input/InputSystem.h`
- [ ] [InputSystem.cpp](../DirectXFrameworkVer2/Source/System/Input/InputSystem.cpp) `Source/System/Input/InputSystem.cpp`
- [ ] [InputAction.h](../DirectXFrameworkVer2/Source/System/Input/InputAction.h) `Source/System/Input/InputAction.h`
- [ ] [InputAction.cpp](../DirectXFrameworkVer2/Source/System/Input/InputAction.cpp) `Source/System/Input/InputAction.cpp`
- [ ] [CursorLock.h](../DirectXFrameworkVer2/Source/System/Input/CursorLock.h) `Source/System/Input/CursorLock.h`
- [ ] [CursorLock.cpp](../DirectXFrameworkVer2/Source/System/Input/CursorLock.cpp) `Source/System/Input/CursorLock.cpp`
- [ ] [DebugInput.h](../DirectXFrameworkVer2/Source/System/Input/DebugInput.h) `Source/System/Input/DebugInput.h`
- [ ] [DebugInput.cpp](../DirectXFrameworkVer2/Source/System/Input/DebugInput.cpp) `Source/System/Input/DebugInput.cpp`

## 5. 数学と当たり判定

計算の道具、Raycast・Sweepなどの問い合わせ、カプセルの移動、Collider。

25ファイル（全体の5.7%）・4,601行（全体の7.3%）

- [ ] [MathUtility.h](../DirectXFrameworkVer2/Source/System/Physics/MathUtility.h) `Source/System/Physics/MathUtility.h`
- [ ] [RandomUtility.h](../DirectXFrameworkVer2/Source/System/Physics/RandomUtility.h) `Source/System/Physics/RandomUtility.h`
- [ ] [CollisionMath.h](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.h) `Source/System/Physics/CollisionMath.h`
- [ ] [CollisionMath.cpp](../DirectXFrameworkVer2/Source/System/Physics/CollisionMath.cpp) `Source/System/Physics/CollisionMath.cpp`
- [ ] [PolygonMath.h](../DirectXFrameworkVer2/Source/System/Physics/PolygonMath.h) `Source/System/Physics/PolygonMath.h`
- [ ] [PolygonMath.cpp](../DirectXFrameworkVer2/Source/System/Physics/PolygonMath.cpp) `Source/System/Physics/PolygonMath.cpp`
- [ ] [ProjectileMath.h](../DirectXFrameworkVer2/Source/System/Physics/ProjectileMath.h) `Source/System/Physics/ProjectileMath.h`
- [ ] [ProjectileMath.cpp](../DirectXFrameworkVer2/Source/System/Physics/ProjectileMath.cpp) `Source/System/Physics/ProjectileMath.cpp`
- [ ] [PhysicsQuery.h](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.h) `Source/System/Physics/PhysicsQuery.h`
- [ ] [PhysicsQuery.cpp](../DirectXFrameworkVer2/Source/System/Physics/PhysicsQuery.cpp) `Source/System/Physics/PhysicsQuery.cpp`
- [ ] [Physics.h](../DirectXFrameworkVer2/Source/System/Physics/Physics.h) `Source/System/Physics/Physics.h`
- [ ] [Physics.cpp](../DirectXFrameworkVer2/Source/System/Physics/Physics.cpp) `Source/System/Physics/Physics.cpp`
- [ ] [KinematicMover.h](../DirectXFrameworkVer2/Source/System/Physics/KinematicMover.h) `Source/System/Physics/KinematicMover.h`
- [ ] [KinematicMover.cpp](../DirectXFrameworkVer2/Source/System/Physics/KinematicMover.cpp) `Source/System/Physics/KinematicMover.cpp`
- [ ] [ITouchReceiver.h](../DirectXFrameworkVer2/Source/System/Physics/ITouchReceiver.h) `Source/System/Physics/ITouchReceiver.h`
- [ ] [ClothSimulation.h](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.h) `Source/System/Physics/ClothSimulation.h`
- [ ] [ClothSimulation.cpp](../DirectXFrameworkVer2/Source/System/Physics/ClothSimulation.cpp) `Source/System/Physics/ClothSimulation.cpp`
- [ ] [Collider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.h) `Source/Component/Common/Collider/Collider.h`
- [ ] [Collider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/Collider.cpp) `Source/Component/Common/Collider/Collider.cpp`
- [ ] [BoxCollider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.h) `Source/Component/Common/Collider/BoxCollider.h`
- [ ] [BoxCollider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/BoxCollider.cpp) `Source/Component/Common/Collider/BoxCollider.cpp`
- [ ] [CapsuleCollider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.h) `Source/Component/Common/Collider/CapsuleCollider.h`
- [ ] [CapsuleCollider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/CapsuleCollider.cpp) `Source/Component/Common/Collider/CapsuleCollider.cpp`
- [ ] [MeshCollider.h](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.h) `Source/Component/Common/Collider/MeshCollider.h`
- [ ] [MeshCollider.cpp](../DirectXFrameworkVer2/Source/Component/Common/Collider/MeshCollider.cpp) `Source/Component/Common/Collider/MeshCollider.cpp`

## 6. アセットとメッシュ

画像・モデル・アニメーションの読み込みと、GPUへ渡すバッファ。

30ファイル（全体の6.8%）・4,178行（全体の6.7%）

- [ ] [AssetRegistry.h](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.h) `Source/System/Asset/AssetRegistry.h`
- [ ] [AssetRegistry.cpp](../DirectXFrameworkVer2/Source/System/Asset/AssetRegistry.cpp) `Source/System/Asset/AssetRegistry.cpp`
- [ ] [AssetPreloadUtility.h](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.h) `Source/System/Asset/AssetPreloadUtility.h`
- [ ] [AssetPreloadUtility.cpp](../DirectXFrameworkVer2/Source/System/Asset/AssetPreloadUtility.cpp) `Source/System/Asset/AssetPreloadUtility.cpp`
- [ ] [Texture.h](../DirectXFrameworkVer2/Source/System/Image/Texture.h) `Source/System/Image/Texture.h`
- [ ] [Texture.cpp](../DirectXFrameworkVer2/Source/System/Image/Texture.cpp) `Source/System/Image/Texture.cpp`
- [ ] [StbImageImplementation.cpp](../DirectXFrameworkVer2/Source/System/Image/StbImageImplementation.cpp) `Source/System/Image/StbImageImplementation.cpp`
- [ ] [ResourceManager.h](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.h) `Source/System/Image/ResourceManager.h`
- [ ] [ResourceManager.cpp](../DirectXFrameworkVer2/Source/System/Image/ResourceManager.cpp) `Source/System/Image/ResourceManager.cpp`
- [ ] [VertexBuffer.h](../DirectXFrameworkVer2/Source/System/Mesh/VertexBuffer.h) `Source/System/Mesh/VertexBuffer.h`
- [ ] [IndexBuffer.h](../DirectXFrameworkVer2/Source/System/Mesh/IndexBuffer.h) `Source/System/Mesh/IndexBuffer.h`
- [ ] [Shader.h](../DirectXFrameworkVer2/Source/System/Mesh/Shader.h) `Source/System/Mesh/Shader.h`
- [ ] [Shader.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Shader.cpp) `Source/System/Mesh/Shader.cpp`
- [ ] [Material.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/Material.h) `Source/System/Mesh/Model/Material.h`
- [ ] [Mesh.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/Mesh.h) `Source/System/Mesh/Model/Mesh.h`
- [ ] [AssimpParse.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.h) `Source/System/Mesh/Model/AssimpParse.h`
- [ ] [AssimpParse.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Model/AssimpParse.cpp) `Source/System/Mesh/Model/AssimpParse.cpp`
- [ ] [StaticMesh.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.h) `Source/System/Mesh/Model/StaticMesh.h`
- [ ] [StaticMesh.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Model/StaticMesh.cpp) `Source/System/Mesh/Model/StaticMesh.cpp`
- [ ] [AnimationClip.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationClip.h) `Source/System/Mesh/Model/AnimationClip.h`
- [ ] [AnimationEvent.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.h) `Source/System/Mesh/Model/AnimationEvent.h`
- [ ] [AnimationEvent.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationEvent.cpp) `Source/System/Mesh/Model/AnimationEvent.cpp`
- [ ] [PoseRecord.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/PoseRecord.h) `Source/System/Mesh/Model/PoseRecord.h`
- [ ] [AnimationBlender.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.h) `Source/System/Mesh/Model/AnimationBlender.h`
- [ ] [AnimationBlender.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Model/AnimationBlender.cpp) `Source/System/Mesh/Model/AnimationBlender.cpp`
- [ ] [SkeletalMesh.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.h) `Source/System/Mesh/Model/SkeletalMesh.h`
- [ ] [SkeletalMesh.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Model/SkeletalMesh.cpp) `Source/System/Mesh/Model/SkeletalMesh.cpp`
- [ ] [TwoBoneIK.h](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.h) `Source/System/Mesh/Model/TwoBoneIK.h`
- [ ] [TwoBoneIK.cpp](../DirectXFrameworkVer2/Source/System/Mesh/Model/TwoBoneIK.cpp) `Source/System/Mesh/Model/TwoBoneIK.cpp`
- [ ] [OutlineGeometry.h](../DirectXFrameworkVer2/Source/System/Mesh/OutlineGeometry.h) `Source/System/Mesh/OutlineGeometry.h`

## 7. 描画

描画の流れ（RenderPipeline）、ライト、影、ポストプロセス、パーティクル、描画するComponent。

53ファイル（全体の12.0%）・9,988行（全体の16.0%）

- [ ] [VertexTypes.h](../DirectXFrameworkVer2/Source/System/Render/VertexTypes.h) `Source/System/Render/VertexTypes.h`
- [ ] [Renderer.h](../DirectXFrameworkVer2/Source/System/Render/Renderer.h) `Source/System/Render/Renderer.h`
- [ ] [Renderer.cpp](../DirectXFrameworkVer2/Source/System/Render/Renderer.cpp) `Source/System/Render/Renderer.cpp`
- [ ] [RenderPipeline.h](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.h) `Source/System/Render/RenderPipeline.h`
- [ ] [RenderPipeline.cpp](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp) `Source/System/Render/RenderPipeline.cpp`
- [ ] [RenderViewFilter.h](../DirectXFrameworkVer2/Source/System/Render/RenderViewFilter.h) `Source/System/Render/RenderViewFilter.h`
- [ ] [RenderViewFilter.cpp](../DirectXFrameworkVer2/Source/System/Render/RenderViewFilter.cpp) `Source/System/Render/RenderViewFilter.cpp`
- [ ] [LightType.h](../DirectXFrameworkVer2/Source/System/Render/Light/LightType.h) `Source/System/Render/Light/LightType.h`
- [ ] [LightManager.h](../DirectXFrameworkVer2/Source/System/Render/Light/LightManager.h) `Source/System/Render/Light/LightManager.h`
- [ ] [LightManager.cpp](../DirectXFrameworkVer2/Source/System/Render/Light/LightManager.cpp) `Source/System/Render/Light/LightManager.cpp`
- [ ] [ShadowTypes.h](../DirectXFrameworkVer2/Source/System/Render/ShadowTypes.h) `Source/System/Render/ShadowTypes.h`
- [ ] [IShadowCaster.h](../DirectXFrameworkVer2/Source/System/Render/IShadowCaster.h) `Source/System/Render/IShadowCaster.h`
- [ ] [ShadowRenderer.h](../DirectXFrameworkVer2/Source/System/Render/Shadow/ShadowRenderer.h) `Source/System/Render/Shadow/ShadowRenderer.h`
- [ ] [ShadowRenderer.cpp](../DirectXFrameworkVer2/Source/System/Render/Shadow/ShadowRenderer.cpp) `Source/System/Render/Shadow/ShadowRenderer.cpp`
- [ ] [OutlineRenderer.h](../DirectXFrameworkVer2/Source/System/Render/OutlineRenderer.h) `Source/System/Render/OutlineRenderer.h`
- [ ] [OutlineRenderer.cpp](../DirectXFrameworkVer2/Source/System/Render/OutlineRenderer.cpp) `Source/System/Render/OutlineRenderer.cpp`
- [ ] [SpriteQuadRenderer.h](../DirectXFrameworkVer2/Source/System/Render/SpriteQuadRenderer.h) `Source/System/Render/SpriteQuadRenderer.h`
- [ ] [SpriteQuadRenderer.cpp](../DirectXFrameworkVer2/Source/System/Render/SpriteQuadRenderer.cpp) `Source/System/Render/SpriteQuadRenderer.cpp`
- [ ] [TrajectoryRibbonRenderer.h](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.h) `Source/System/Render/TrajectoryRibbonRenderer.h`
- [ ] [TrajectoryRibbonRenderer.cpp](../DirectXFrameworkVer2/Source/System/Render/TrajectoryRibbonRenderer.cpp) `Source/System/Render/TrajectoryRibbonRenderer.cpp`
- [ ] [TextRenderer.h](../DirectXFrameworkVer2/Source/System/Render/Text/TextRenderer.h) `Source/System/Render/Text/TextRenderer.h`
- [ ] [TextRenderer.cpp](../DirectXFrameworkVer2/Source/System/Render/Text/TextRenderer.cpp) `Source/System/Render/Text/TextRenderer.cpp`
- [ ] [UIDefine.h](../DirectXFrameworkVer2/Source/System/Render/UI/UIDefine.h) `Source/System/Render/UI/UIDefine.h`
- [ ] [ScreenEffectState.h](../DirectXFrameworkVer2/Source/System/Render/PostProcess/ScreenEffectState.h) `Source/System/Render/PostProcess/ScreenEffectState.h`
- [ ] [ScreenEffectState.cpp](../DirectXFrameworkVer2/Source/System/Render/PostProcess/ScreenEffectState.cpp) `Source/System/Render/PostProcess/ScreenEffectState.cpp`
- [ ] [PostProcess.h](../DirectXFrameworkVer2/Source/System/Render/PostProcess/PostProcess.h) `Source/System/Render/PostProcess/PostProcess.h`
- [ ] [PostProcess.cpp](../DirectXFrameworkVer2/Source/System/Render/PostProcess/PostProcess.cpp) `Source/System/Render/PostProcess/PostProcess.cpp`
- [ ] [PostProcessSettingsJson.h](../DirectXFrameworkVer2/Source/System/Render/PostProcess/PostProcessSettingsJson.h) `Source/System/Render/PostProcess/PostProcessSettingsJson.h`
- [ ] [ColorGrading.h](../DirectXFrameworkVer2/Source/System/Render/PostProcess/ColorGrading.h) `Source/System/Render/PostProcess/ColorGrading.h`
- [ ] [ColorGrading.cpp](../DirectXFrameworkVer2/Source/System/Render/PostProcess/ColorGrading.cpp) `Source/System/Render/PostProcess/ColorGrading.cpp`
- [ ] [Vignette.h](../DirectXFrameworkVer2/Source/System/Render/PostProcess/Vignette.h) `Source/System/Render/PostProcess/Vignette.h`
- [ ] [Vignette.cpp](../DirectXFrameworkVer2/Source/System/Render/PostProcess/Vignette.cpp) `Source/System/Render/PostProcess/Vignette.cpp`
- [ ] [VHS.h](../DirectXFrameworkVer2/Source/System/Render/PostProcess/VHS.h) `Source/System/Render/PostProcess/VHS.h`
- [ ] [VHS.cpp](../DirectXFrameworkVer2/Source/System/Render/PostProcess/VHS.cpp) `Source/System/Render/PostProcess/VHS.cpp`
- [ ] [ParticleEffect.h](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.h) `Source/System/Render/Particle/ParticleEffect.h`
- [ ] [ParticleEffect.cpp](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffect.cpp) `Source/System/Render/Particle/ParticleEffect.cpp`
- [ ] [ParticleSystem.h](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.h) `Source/System/Render/Particle/ParticleSystem.h`
- [ ] [ParticleSystem.cpp](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp) `Source/System/Render/Particle/ParticleSystem.cpp`
- [ ] [ParticleEffectLibrary.h](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.h) `Source/System/Render/Particle/ParticleEffectLibrary.h`
- [ ] [ParticleEffectLibrary.cpp](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectLibrary.cpp) `Source/System/Render/Particle/ParticleEffectLibrary.cpp`
- [ ] [ParticleEffectEditor.h](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectEditor.h) `Source/System/Render/Particle/ParticleEffectEditor.h`
- [ ] [ParticleEffectEditor.cpp](../DirectXFrameworkVer2/Source/System/Render/Particle/ParticleEffectEditor.cpp) `Source/System/Render/Particle/ParticleEffectEditor.cpp`
- [ ] [MeshRenderer.h](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.h) `Source/Component/Common/MeshRenderer.h`
- [ ] [MeshRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp) `Source/Component/Common/MeshRenderer.cpp`
- [ ] [SkeletalMeshRenderer.h](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.h) `Source/Component/Common/SkeletalMeshRenderer.h`
- [ ] [SkeletalMeshRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Common/SkeletalMeshRenderer.cpp) `Source/Component/Common/SkeletalMeshRenderer.cpp`
- [ ] [IAnimationEventReceiver.h](../DirectXFrameworkVer2/Source/Component/Common/IAnimationEventReceiver.h) `Source/Component/Common/IAnimationEventReceiver.h`
- [ ] [SpriteRenderer.h](../DirectXFrameworkVer2/Source/Component/Common/SpriteRenderer.h) `Source/Component/Common/SpriteRenderer.h`
- [ ] [SpriteRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Common/SpriteRenderer.cpp) `Source/Component/Common/SpriteRenderer.cpp`
- [ ] [LightComponent.h](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.h) `Source/Component/Common/LightComponent.h`
- [ ] [LightComponent.cpp](../DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp) `Source/Component/Common/LightComponent.cpp`
- [ ] [ParticleEmitter.h](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.h) `Source/Component/Common/ParticleEmitter.h`
- [ ] [ParticleEmitter.cpp](../DirectXFrameworkVer2/Source/Component/Common/ParticleEmitter.cpp) `Source/Component/Common/ParticleEmitter.cpp`

## 8. シェーダー

GPUで動く描画の処理。.hlsliは複数のシェーダーで共有する部品なので、使う側より先に読む。

32ファイル（全体の7.3%）・1,328行（全体の2.1%）

- [ ] [CommonTransform.hlsli](../DirectXFrameworkVer2/Shader/CommonTransform.hlsli) `Shader/CommonTransform.hlsli`
- [ ] [CommonModel.hlsli](../DirectXFrameworkVer2/Shader/CommonModel.hlsli) `Shader/CommonModel.hlsli`
- [ ] [CommonImage.hlsli](../DirectXFrameworkVer2/Shader/CommonImage.hlsli) `Shader/CommonImage.hlsli`
- [ ] [VertexShader.hlsl](../DirectXFrameworkVer2/Shader/VertexShader.hlsl) `Shader/VertexShader.hlsl`
- [ ] [PixelShader.hlsl](../DirectXFrameworkVer2/Shader/PixelShader.hlsl) `Shader/PixelShader.hlsl`
- [ ] [ModelVertexShader.hlsl](../DirectXFrameworkVer2/Shader/ModelVertexShader.hlsl) `Shader/ModelVertexShader.hlsl`
- [ ] [ModelPixelShader.hlsl](../DirectXFrameworkVer2/Shader/ModelPixelShader.hlsl) `Shader/ModelPixelShader.hlsl`
- [ ] [UnlitModelPixelShader.hlsl](../DirectXFrameworkVer2/Shader/UnlitModelPixelShader.hlsl) `Shader/UnlitModelPixelShader.hlsl`
- [ ] [ShadowVertexShader.hlsl](../DirectXFrameworkVer2/Shader/ShadowVertexShader.hlsl) `Shader/ShadowVertexShader.hlsl`
- [ ] [Outline.hlsli](../DirectXFrameworkVer2/Shader/Outline.hlsli) `Shader/Outline.hlsli`
- [ ] [OutlineVertexShader.hlsl](../DirectXFrameworkVer2/Shader/OutlineVertexShader.hlsl) `Shader/OutlineVertexShader.hlsl`
- [ ] [OutlinePixelShader.hlsl](../DirectXFrameworkVer2/Shader/OutlinePixelShader.hlsl) `Shader/OutlinePixelShader.hlsl`
- [ ] [ParticleSoftPixelShader.hlsl](../DirectXFrameworkVer2/Shader/ParticleSoftPixelShader.hlsl) `Shader/ParticleSoftPixelShader.hlsl`
- [ ] [ParticleTexturePixelShader.hlsl](../DirectXFrameworkVer2/Shader/ParticleTexturePixelShader.hlsl) `Shader/ParticleTexturePixelShader.hlsl`
- [ ] [ParticleStreakPixelShader.hlsl](../DirectXFrameworkVer2/Shader/ParticleStreakPixelShader.hlsl) `Shader/ParticleStreakPixelShader.hlsl`
- [ ] [FlamePixelShader.hlsl](../DirectXFrameworkVer2/Shader/FlamePixelShader.hlsl) `Shader/FlamePixelShader.hlsl`
- [ ] [WindowGlassPixelShader.hlsl](../DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl) `Shader/WindowGlassPixelShader.hlsl`
- [ ] [TelevisionPixelShader.hlsl](../DirectXFrameworkVer2/Shader/TelevisionPixelShader.hlsl) `Shader/TelevisionPixelShader.hlsl`
- [ ] [DebugLinePixelShader.hlsl](../DirectXFrameworkVer2/Shader/DebugLinePixelShader.hlsl) `Shader/DebugLinePixelShader.hlsl`
- [ ] [ThickLineGeometryShader.hlsl](../DirectXFrameworkVer2/Shader/ThickLineGeometryShader.hlsl) `Shader/ThickLineGeometryShader.hlsl`
- [ ] [PostProcess.hlsli](../DirectXFrameworkVer2/Shader/PostProcess/PostProcess.hlsli) `Shader/PostProcess/PostProcess.hlsli`
- [ ] [PostProcessVertexShader.hlsl](../DirectXFrameworkVer2/Shader/PostProcess/PostProcessVertexShader.hlsl) `Shader/PostProcess/PostProcessVertexShader.hlsl`
- [ ] [ColorGrading.hlsli](../DirectXFrameworkVer2/Shader/PostProcess/ColorGrading.hlsli) `Shader/PostProcess/ColorGrading.hlsli`
- [ ] [Vignette.hlsli](../DirectXFrameworkVer2/Shader/PostProcess/Vignette.hlsli) `Shader/PostProcess/Vignette.hlsli`
- [ ] [VHS.hlsli](../DirectXFrameworkVer2/Shader/PostProcess/VHS.hlsli) `Shader/PostProcess/VHS.hlsli`
- [ ] [VisionBlur.hlsli](../DirectXFrameworkVer2/Shader/PostProcess/VisionBlur.hlsli) `Shader/PostProcess/VisionBlur.hlsli`
- [ ] [PostProcessPixelShader.hlsl](../DirectXFrameworkVer2/Shader/PostProcess/PostProcessPixelShader.hlsl) `Shader/PostProcess/PostProcessPixelShader.hlsl`
- [ ] [CommonUI.hlsli](../DirectXFrameworkVer2/Shader/UI/CommonUI.hlsli) `Shader/UI/CommonUI.hlsli`
- [ ] [UIVertexShader.hlsl](../DirectXFrameworkVer2/Shader/UI/UIVertexShader.hlsl) `Shader/UI/UIVertexShader.hlsl`
- [ ] [UIPixelShader.hlsl](../DirectXFrameworkVer2/Shader/UI/UIPixelShader.hlsl) `Shader/UI/UIPixelShader.hlsl`
- [ ] [UIRadialFillPixelShader.hlsl](../DirectXFrameworkVer2/Shader/UI/UIRadialFillPixelShader.hlsl) `Shader/UI/UIRadialFillPixelShader.hlsl`
- [ ] [resource.h](../DirectXFrameworkVer2/Shader/resource.h) `Shader/resource.h`

## 9. 音

効果音・BGMの再生と、敵に聞こえる音の仕組み（SoundEventSystem）。

18ファイル（全体の4.1%）・2,502行（全体の4.0%）

- [ ] [SoundTypes.h](../DirectXFrameworkVer2/Source/System/Sound/SoundTypes.h) `Source/System/Sound/SoundTypes.h`
- [ ] [SoundLabelUtility.h](../DirectXFrameworkVer2/Source/System/Sound/SoundLabelUtility.h) `Source/System/Sound/SoundLabelUtility.h`
- [ ] [SoundLabelUtility.cpp](../DirectXFrameworkVer2/Source/System/Sound/SoundLabelUtility.cpp) `Source/System/Sound/SoundLabelUtility.cpp`
- [ ] [SoundDataBase.h](../DirectXFrameworkVer2/Source/System/Sound/SoundDataBase.h) `Source/System/Sound/SoundDataBase.h`
- [ ] [SoundDataBase.cpp](../DirectXFrameworkVer2/Source/System/Sound/SoundDataBase.cpp) `Source/System/Sound/SoundDataBase.cpp`
- [ ] [XAudio2Backend.h](../DirectXFrameworkVer2/Source/System/Sound/XAudio2Backend.h) `Source/System/Sound/XAudio2Backend.h`
- [ ] [XAudio2Backend.cpp](../DirectXFrameworkVer2/Source/System/Sound/XAudio2Backend.cpp) `Source/System/Sound/XAudio2Backend.cpp`
- [ ] [BGMFader.h](../DirectXFrameworkVer2/Source/System/Sound/BGMFader.h) `Source/System/Sound/BGMFader.h`
- [ ] [BGMFader.cpp](../DirectXFrameworkVer2/Source/System/Sound/BGMFader.cpp) `Source/System/Sound/BGMFader.cpp`
- [ ] [SoundManager.h](../DirectXFrameworkVer2/Source/System/Sound/SoundManager.h) `Source/System/Sound/SoundManager.h`
- [ ] [SoundManager.cpp](../DirectXFrameworkVer2/Source/System/Sound/SoundManager.cpp) `Source/System/Sound/SoundManager.cpp`
- [ ] [SoundEmitRequest.h](../DirectXFrameworkVer2/Source/System/Sound/SoundEmitRequest.h) `Source/System/Sound/SoundEmitRequest.h`
- [ ] [ResolvedSoundEvent.h](../DirectXFrameworkVer2/Source/System/Sound/ResolvedSoundEvent.h) `Source/System/Sound/ResolvedSoundEvent.h`
- [ ] [ISoundObserver.h](../DirectXFrameworkVer2/Source/System/Sound/ISoundObserver.h) `Source/System/Sound/ISoundObserver.h`
- [ ] [SoundEventSystem.h](../DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.h) `Source/System/Sound/SoundEventSystem.h`
- [ ] [SoundEventSystem.cpp](../DirectXFrameworkVer2/Source/System/Sound/SoundEventSystem.cpp) `Source/System/Sound/SoundEventSystem.cpp`
- [ ] [SoundVisualizer.h](../DirectXFrameworkVer2/Source/System/Sound/SoundVisualizer.h) `Source/System/Sound/SoundVisualizer.h`
- [ ] [SoundVisualizer.cpp](../DirectXFrameworkVer2/Source/System/Sound/SoundVisualizer.cpp) `Source/System/Sound/SoundVisualizer.cpp`

## 10. カメラ

ゲームの一人称カメラと、エディタのカメラ。

6ファイル（全体の1.4%）・649行（全体の1.0%）

- [ ] [CameraComponent.h](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.h) `Source/Component/Camera/CameraComponent.h`
- [ ] [CameraComponent.cpp](../DirectXFrameworkVer2/Source/Component/Camera/CameraComponent.cpp) `Source/Component/Camera/CameraComponent.cpp`
- [ ] [FirstPersonCamera.h](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.h) `Source/Component/Camera/FirstPersonCamera.h`
- [ ] [FirstPersonCamera.cpp](../DirectXFrameworkVer2/Source/Component/Camera/FirstPersonCamera.cpp) `Source/Component/Camera/FirstPersonCamera.cpp`
- [ ] [SceneCameraController.h](../DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.h) `Source/Component/Camera/SceneCameraController.h`
- [ ] [SceneCameraController.cpp](../DirectXFrameworkVer2/Source/Component/Camera/SceneCameraController.cpp) `Source/Component/Camera/SceneCameraController.cpp`

## 11. プレイヤー

調べる・壊すなどのインターフェースと、プレイヤーの移動・調査・持ち物・体力。

21ファイル（全体の4.8%）・2,719行（全体の4.3%）

- [ ] [IInteracted.h](../DirectXFrameworkVer2/Source/Interact/IInteracted.h) `Source/Interact/IInteracted.h`
- [ ] [IHoldInteracted.h](../DirectXFrameworkVer2/Source/Interact/IHoldInteracted.h) `Source/Interact/IHoldInteracted.h`
- [ ] [IHoldProgressTarget.h](../DirectXFrameworkVer2/Source/Interact/IHoldProgressTarget.h) `Source/Interact/IHoldProgressTarget.h`
- [ ] [IInteractionMarker.h](../DirectXFrameworkVer2/Source/Interact/IInteractionMarker.h) `Source/Interact/IInteractionMarker.h`
- [ ] [IBreakable.h](../DirectXFrameworkVer2/Source/Interact/IBreakable.h) `Source/Interact/IBreakable.h`
- [ ] [PlayerMover.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.h) `Source/Component/Player/PlayerMover.h`
- [ ] [PlayerMover.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerMover.cpp) `Source/Component/Player/PlayerMover.cpp`
- [ ] [PlayerColliderMarker.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.h) `Source/Component/Player/PlayerColliderMarker.h`
- [ ] [PlayerColliderMarker.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerColliderMarker.cpp) `Source/Component/Player/PlayerColliderMarker.cpp`
- [ ] [PlayerAnimator.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.h) `Source/Component/Player/PlayerAnimator.h`
- [ ] [PlayerAnimator.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerAnimator.cpp) `Source/Component/Player/PlayerAnimator.cpp`
- [ ] [PlayerDetector.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.h) `Source/Component/Player/PlayerDetector.h`
- [ ] [PlayerDetector.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerDetector.cpp) `Source/Component/Player/PlayerDetector.cpp`
- [ ] [PlayerInventory.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.h) `Source/Component/Player/PlayerInventory.h`
- [ ] [PlayerInventory.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerInventory.cpp) `Source/Component/Player/PlayerInventory.cpp`
- [ ] [PlayerHealth.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.h) `Source/Component/Player/PlayerHealth.h`
- [ ] [PlayerHealth.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerHealth.cpp) `Source/Component/Player/PlayerHealth.cpp`
- [ ] [PlayerLightExposure.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.h) `Source/Component/Player/PlayerLightExposure.h`
- [ ] [PlayerLightExposure.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerLightExposure.cpp) `Source/Component/Player/PlayerLightExposure.cpp`
- [ ] [PlayerDamageVignette.h](../DirectXFrameworkVer2/Source/Component/Player/PlayerDamageVignette.h) `Source/Component/Player/PlayerDamageVignette.h`
- [ ] [PlayerDamageVignette.cpp](../DirectXFrameworkVer2/Source/Component/Player/PlayerDamageVignette.cpp) `Source/Component/Player/PlayerDamageVignette.cpp`

## 12. アイテム

拾って使うアイテム（ライター・瓶・回復）。

12ファイル（全体の2.7%）・1,599行（全体の2.6%）

- [ ] [ItemTypes.h](../DirectXFrameworkVer2/Source/Component/Item/ItemTypes.h) `Source/Component/Item/ItemTypes.h`
- [ ] [IItemUseTarget.h](../DirectXFrameworkVer2/Source/Component/Item/IItemUseTarget.h) `Source/Component/Item/IItemUseTarget.h`
- [ ] [ItemComponent.h](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.h) `Source/Component/Item/ItemComponent.h`
- [ ] [ItemComponent.cpp](../DirectXFrameworkVer2/Source/Component/Item/ItemComponent.cpp) `Source/Component/Item/ItemComponent.cpp`
- [ ] [LighterItem.h](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.h) `Source/Component/Item/LighterItem.h`
- [ ] [LighterItem.cpp](../DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp) `Source/Component/Item/LighterItem.cpp`
- [ ] [LighterFlameRenderer.h](../DirectXFrameworkVer2/Source/Component/Item/LighterFlameRenderer.h) `Source/Component/Item/LighterFlameRenderer.h`
- [ ] [LighterFlameRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Item/LighterFlameRenderer.cpp) `Source/Component/Item/LighterFlameRenderer.cpp`
- [ ] [BottleItem.h](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.h) `Source/Component/Item/BottleItem.h`
- [ ] [BottleItem.cpp](../DirectXFrameworkVer2/Source/Component/Item/BottleItem.cpp) `Source/Component/Item/BottleItem.cpp`
- [ ] [HealingItem.h](../DirectXFrameworkVer2/Source/Component/Item/HealingItem.h) `Source/Component/Item/HealingItem.h`
- [ ] [HealingItem.cpp](../DirectXFrameworkVer2/Source/Component/Item/HealingItem.cpp) `Source/Component/Item/HealingItem.cpp`

## 13. ギミックと環境

スイッチ・時計・テレビなどの仕掛けと、ドア・ロッカー・机などステージに置く物。

30ファイル（全体の6.8%）・4,127行（全体の6.6%）

- [ ] [LightSwitch.h](../DirectXFrameworkVer2/Source/Component/Gimmick/LightSwitch.h) `Source/Component/Gimmick/LightSwitch.h`
- [ ] [LightSwitch.cpp](../DirectXFrameworkVer2/Source/Component/Gimmick/LightSwitch.cpp) `Source/Component/Gimmick/LightSwitch.cpp`
- [ ] [LightCircuit.h](../DirectXFrameworkVer2/Source/Component/Gimmick/LightCircuit.h) `Source/Component/Gimmick/LightCircuit.h`
- [ ] [LightCircuit.cpp](../DirectXFrameworkVer2/Source/Component/Gimmick/LightCircuit.cpp) `Source/Component/Gimmick/LightCircuit.cpp`
- [ ] [GrandfatherClock.h](../DirectXFrameworkVer2/Source/Component/Gimmick/GrandfatherClock.h) `Source/Component/Gimmick/GrandfatherClock.h`
- [ ] [GrandfatherClock.cpp](../DirectXFrameworkVer2/Source/Component/Gimmick/GrandfatherClock.cpp) `Source/Component/Gimmick/GrandfatherClock.cpp`
- [ ] [Television.h](../DirectXFrameworkVer2/Source/Component/Gimmick/Television.h) `Source/Component/Gimmick/Television.h`
- [ ] [Television.cpp](../DirectXFrameworkVer2/Source/Component/Gimmick/Television.cpp) `Source/Component/Gimmick/Television.cpp`
- [ ] [TelevisionScreenRenderer.h](../DirectXFrameworkVer2/Source/Component/Gimmick/TelevisionScreenRenderer.h) `Source/Component/Gimmick/TelevisionScreenRenderer.h`
- [ ] [TelevisionScreenRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Gimmick/TelevisionScreenRenderer.cpp) `Source/Component/Gimmick/TelevisionScreenRenderer.cpp`
- [ ] [DoorBehaviour.h](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.h) `Source/Component/Environment/DoorBehaviour.h`
- [ ] [DoorBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/Environment/DoorBehaviour.cpp) `Source/Component/Environment/DoorBehaviour.cpp`
- [ ] [DoorBarricade.h](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.h) `Source/Component/Environment/DoorBarricade.h`
- [ ] [DoorBarricade.cpp](../DirectXFrameworkVer2/Source/Component/Environment/DoorBarricade.cpp) `Source/Component/Environment/DoorBarricade.cpp`
- [ ] [LockerBehaviour.h](../DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.h) `Source/Component/Environment/LockerBehaviour.h`
- [ ] [LockerBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/Environment/LockerBehaviour.cpp) `Source/Component/Environment/LockerBehaviour.cpp`
- [ ] [VentCoverBehaviour.h](../DirectXFrameworkVer2/Source/Component/Environment/VentCoverBehaviour.h) `Source/Component/Environment/VentCoverBehaviour.h`
- [ ] [VentCoverBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/Environment/VentCoverBehaviour.cpp) `Source/Component/Environment/VentCoverBehaviour.cpp`
- [ ] [BreakableTableBehaviour.h](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.h) `Source/Component/Environment/BreakableTableBehaviour.h`
- [ ] [BreakableTableBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/Environment/BreakableTableBehaviour.cpp) `Source/Component/Environment/BreakableTableBehaviour.cpp`
- [ ] [CurtainRenderer.h](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.h) `Source/Component/Environment/CurtainRenderer.h`
- [ ] [CurtainRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Environment/CurtainRenderer.cpp) `Source/Component/Environment/CurtainRenderer.cpp`
- [ ] [WindowGlassRenderer.h](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.h) `Source/Component/Environment/WindowGlassRenderer.h`
- [ ] [WindowGlassRenderer.cpp](../DirectXFrameworkVer2/Source/Component/Environment/WindowGlassRenderer.cpp) `Source/Component/Environment/WindowGlassRenderer.cpp`
- [ ] [RoofVisibilityController.h](../DirectXFrameworkVer2/Source/Component/Environment/RoofVisibilityController.h) `Source/Component/Environment/RoofVisibilityController.h`
- [ ] [RoofVisibilityController.cpp](../DirectXFrameworkVer2/Source/Component/Environment/RoofVisibilityController.cpp) `Source/Component/Environment/RoofVisibilityController.cpp`
- [ ] [BloodEmitter.h](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.h) `Source/Component/Common/BloodEmitter.h`
- [ ] [BloodEmitter.cpp](../DirectXFrameworkVer2/Source/Component/Common/BloodEmitter.cpp) `Source/Component/Common/BloodEmitter.cpp`
- [ ] [PingPongMover.h](../DirectXFrameworkVer2/Source/Component/Common/PingPongMover.h) `Source/Component/Common/PingPongMover.h`
- [ ] [PingPongMover.cpp](../DirectXFrameworkVer2/Source/Component/Common/PingPongMover.cpp) `Source/Component/Common/PingPongMover.cpp`

## 14. NavMesh

敵が歩ける範囲の作成と、経路探索。

12ファイル（全体の2.7%）・4,121行（全体の6.6%）

- [ ] [NavigationBuildSetting.h](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationBuildSetting.h) `Source/System/NavMesh/NavigationBuildSetting.h`
- [ ] [NavigationBuildSetting.cpp](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationBuildSetting.cpp) `Source/System/NavMesh/NavigationBuildSetting.cpp`
- [ ] [NavigationBuildSource.h](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationBuildSource.h) `Source/System/NavMesh/NavigationBuildSource.h`
- [ ] [NavigationObstacleVolume.h](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationObstacleVolume.h) `Source/System/NavMesh/NavigationObstacleVolume.h`
- [ ] [NavigationSystem.h](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.h) `Source/System/NavMesh/NavigationSystem.h`
- [ ] [NavigationSystem.cpp](../DirectXFrameworkVer2/Source/System/NavMesh/NavigationSystem.cpp) `Source/System/NavMesh/NavigationSystem.cpp`
- [ ] [NavMeshSurface.h](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.h) `Source/Component/NavMesh/NavMeshSurface.h`
- [ ] [NavMeshSurface.cpp](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshSurface.cpp) `Source/Component/NavMesh/NavMeshSurface.cpp`
- [ ] [NavMeshObstacle.h](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.h) `Source/Component/NavMesh/NavMeshObstacle.h`
- [ ] [NavMeshObstacle.cpp](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshObstacle.cpp) `Source/Component/NavMesh/NavMeshObstacle.cpp`
- [ ] [NavMeshAgent.h](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.h) `Source/Component/NavMesh/NavMeshAgent.h`
- [ ] [NavMeshAgent.cpp](../DirectXFrameworkVer2/Source/Component/NavMesh/NavMeshAgent.cpp) `Source/Component/NavMesh/NavMeshAgent.cpp`

## 15. 敵

敵のAI（ステートマシンと各ステート）と、敵の知覚・移動・攻撃・アニメーション。

58ファイル（全体の13.2%）・7,801行（全体の12.5%）

- [ ] [EnemyAIController.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.h) `Source/Component/Enemy/EnemyAIController.h`
- [ ] [EnemyAIController.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAIController.cpp) `Source/Component/Enemy/EnemyAIController.cpp`
- [ ] [IEnemyState.h](../DirectXFrameworkVer2/Source/AI/IEnemyState.h) `Source/AI/IEnemyState.h`
- [ ] [EnemyAIContext.h](../DirectXFrameworkVer2/Source/AI/EnemyAIContext.h) `Source/AI/EnemyAIContext.h`
- [ ] [EnemyAIBlackBoard.h](../DirectXFrameworkVer2/Source/AI/EnemyAIBlackBoard.h) `Source/AI/EnemyAIBlackBoard.h`
- [ ] [EnemyAIBlackBoard.cpp](../DirectXFrameworkVer2/Source/AI/EnemyAIBlackBoard.cpp) `Source/AI/EnemyAIBlackBoard.cpp`
- [ ] [EnemyStateMachine.h](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.h) `Source/AI/EnemyStateMachine.h`
- [ ] [EnemyStateMachine.cpp](../DirectXFrameworkVer2/Source/AI/EnemyStateMachine.cpp) `Source/AI/EnemyStateMachine.cpp`
- [ ] [StateIdle.h](../DirectXFrameworkVer2/Source/AI/StateIdle.h) `Source/AI/StateIdle.h`
- [ ] [StateIdle.cpp](../DirectXFrameworkVer2/Source/AI/StateIdle.cpp) `Source/AI/StateIdle.cpp`
- [ ] [StatePatrol.h](../DirectXFrameworkVer2/Source/AI/StatePatrol.h) `Source/AI/StatePatrol.h`
- [ ] [StatePatrol.cpp](../DirectXFrameworkVer2/Source/AI/StatePatrol.cpp) `Source/AI/StatePatrol.cpp`
- [ ] [StateAlert.h](../DirectXFrameworkVer2/Source/AI/StateAlert.h) `Source/AI/StateAlert.h`
- [ ] [StateAlert.cpp](../DirectXFrameworkVer2/Source/AI/StateAlert.cpp) `Source/AI/StateAlert.cpp`
- [ ] [StateInvestigate.h](../DirectXFrameworkVer2/Source/AI/StateInvestigate.h) `Source/AI/StateInvestigate.h`
- [ ] [StateInvestigate.cpp](../DirectXFrameworkVer2/Source/AI/StateInvestigate.cpp) `Source/AI/StateInvestigate.cpp`
- [ ] [StateSearch.h](../DirectXFrameworkVer2/Source/AI/StateSearch.h) `Source/AI/StateSearch.h`
- [ ] [StateSearch.cpp](../DirectXFrameworkVer2/Source/AI/StateSearch.cpp) `Source/AI/StateSearch.cpp`
- [ ] [StateChase.h](../DirectXFrameworkVer2/Source/AI/StateChase.h) `Source/AI/StateChase.h`
- [ ] [StateChase.cpp](../DirectXFrameworkVer2/Source/AI/StateChase.cpp) `Source/AI/StateChase.cpp`
- [ ] [StateAttack.h](../DirectXFrameworkVer2/Source/AI/StateAttack.h) `Source/AI/StateAttack.h`
- [ ] [StateAttack.cpp](../DirectXFrameworkVer2/Source/AI/StateAttack.cpp) `Source/AI/StateAttack.cpp`
- [ ] [StateTouched.h](../DirectXFrameworkVer2/Source/AI/StateTouched.h) `Source/AI/StateTouched.h`
- [ ] [StateTouched.cpp](../DirectXFrameworkVer2/Source/AI/StateTouched.cpp) `Source/AI/StateTouched.cpp`
- [ ] [StateCook.h](../DirectXFrameworkVer2/Source/AI/StateCook.h) `Source/AI/StateCook.h`
- [ ] [StateCook.cpp](../DirectXFrameworkVer2/Source/AI/StateCook.cpp) `Source/AI/StateCook.cpp`
- [ ] [LookAroundMotion.h](../DirectXFrameworkVer2/Source/AI/LookAroundMotion.h) `Source/AI/LookAroundMotion.h`
- [ ] [LookAroundMotion.cpp](../DirectXFrameworkVer2/Source/AI/LookAroundMotion.cpp) `Source/AI/LookAroundMotion.cpp`
- [ ] [PeekAction.h](../DirectXFrameworkVer2/Source/AI/PeekAction.h) `Source/AI/PeekAction.h`
- [ ] [PeekAction.cpp](../DirectXFrameworkVer2/Source/AI/PeekAction.cpp) `Source/AI/PeekAction.cpp`
- [ ] [AreaAwarenessMap.h](../DirectXFrameworkVer2/Source/AI/AreaAwarenessMap.h) `Source/AI/AreaAwarenessMap.h`
- [ ] [AreaAwarenessMap.cpp](../DirectXFrameworkVer2/Source/AI/AreaAwarenessMap.cpp) `Source/AI/AreaAwarenessMap.cpp`
- [ ] [AreaAwarenessGridBuilder.h](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.h) `Source/AI/AreaAwarenessGridBuilder.h`
- [ ] [AreaAwarenessGridBuilder.cpp](../DirectXFrameworkVer2/Source/AI/AreaAwarenessGridBuilder.cpp) `Source/AI/AreaAwarenessGridBuilder.cpp`
- [ ] [EnemyVision.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.h) `Source/Component/Enemy/EnemyVision.h`
- [ ] [EnemyVision.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyVision.cpp) `Source/Component/Enemy/EnemyVision.cpp`
- [ ] [EnemyHearing.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.h) `Source/Component/Enemy/EnemyHearing.h`
- [ ] [EnemyHearing.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyHearing.cpp) `Source/Component/Enemy/EnemyHearing.cpp`
- [ ] [EnemyTouch.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyTouch.h) `Source/Component/Enemy/EnemyTouch.h`
- [ ] [EnemyTouch.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyTouch.cpp) `Source/Component/Enemy/EnemyTouch.cpp`
- [ ] [EnemyAreaAwareness.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAreaAwareness.h) `Source/Component/Enemy/EnemyAreaAwareness.h`
- [ ] [EnemyAreaAwareness.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAreaAwareness.cpp) `Source/Component/Enemy/EnemyAreaAwareness.cpp`
- [ ] [EnemyMover.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.h) `Source/Component/Enemy/EnemyMover.h`
- [ ] [EnemyMover.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyMover.cpp) `Source/Component/Enemy/EnemyMover.cpp`
- [ ] [EnemyAttack.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.h) `Source/Component/Enemy/EnemyAttack.h`
- [ ] [EnemyAttack.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAttack.cpp) `Source/Component/Enemy/EnemyAttack.cpp`
- [ ] [EnemyAnimator.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.h) `Source/Component/Enemy/EnemyAnimator.h`
- [ ] [EnemyAnimator.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyAnimator.cpp) `Source/Component/Enemy/EnemyAnimator.cpp`
- [ ] [EnemyPeekPlanner.h](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.h) `Source/Component/Enemy/EnemyPeekPlanner.h`
- [ ] [EnemyPeekPlanner.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/EnemyPeekPlanner.cpp) `Source/Component/Enemy/EnemyPeekPlanner.cpp`
- [ ] [PatrolRouteComponent.h](../DirectXFrameworkVer2/Source/Component/Enemy/PatrolRouteComponent.h) `Source/Component/Enemy/PatrolRouteComponent.h`
- [ ] [PatrolRouteComponent.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/PatrolRouteComponent.cpp) `Source/Component/Enemy/PatrolRouteComponent.cpp`
- [ ] [PatrolPointComponent.h](../DirectXFrameworkVer2/Source/Component/Enemy/PatrolPointComponent.h) `Source/Component/Enemy/PatrolPointComponent.h`
- [ ] [PatrolPointComponent.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/PatrolPointComponent.cpp) `Source/Component/Enemy/PatrolPointComponent.cpp`
- [ ] [PeekPointComponent.h](../DirectXFrameworkVer2/Source/Component/Enemy/PeekPointComponent.h) `Source/Component/Enemy/PeekPointComponent.h`
- [ ] [PeekPointComponent.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/PeekPointComponent.cpp) `Source/Component/Enemy/PeekPointComponent.cpp`
- [ ] [WeaponSparkEmitter.h](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.h) `Source/Component/Enemy/WeaponSparkEmitter.h`
- [ ] [WeaponSparkEmitter.cpp](../DirectXFrameworkVer2/Source/Component/Enemy/WeaponSparkEmitter.cpp) `Source/Component/Enemy/WeaponSparkEmitter.cpp`

## 16. UI

画像・文字・ボタンなどの部品と、ポーズ画面・ロード画面・操作案内。

30ファイル（全体の6.8%）・3,531行（全体の5.6%）

- [ ] [Image.h](../DirectXFrameworkVer2/Source/Component/UI/Image.h) `Source/Component/UI/Image.h`
- [ ] [Image.cpp](../DirectXFrameworkVer2/Source/Component/UI/Image.cpp) `Source/Component/UI/Image.cpp`
- [ ] [UIText.h](../DirectXFrameworkVer2/Source/Component/UI/UIText.h) `Source/Component/UI/UIText.h`
- [ ] [UIText.cpp](../DirectXFrameworkVer2/Source/Component/UI/UIText.cpp) `Source/Component/UI/UIText.cpp`
- [ ] [Button.h](../DirectXFrameworkVer2/Source/Component/UI/Button.h) `Source/Component/UI/Button.h`
- [ ] [Button.cpp](../DirectXFrameworkVer2/Source/Component/UI/Button.cpp) `Source/Component/UI/Button.cpp`
- [ ] [VerticalButtonMenu.h](../DirectXFrameworkVer2/Source/Component/UI/VerticalButtonMenu.h) `Source/Component/UI/VerticalButtonMenu.h`
- [ ] [VerticalButtonMenu.cpp](../DirectXFrameworkVer2/Source/Component/UI/VerticalButtonMenu.cpp) `Source/Component/UI/VerticalButtonMenu.cpp`
- [ ] [FadeBehaviour.h](../DirectXFrameworkVer2/Source/Component/UI/FadeBehaviour.h) `Source/Component/UI/FadeBehaviour.h`
- [ ] [FadeBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/UI/FadeBehaviour.cpp) `Source/Component/UI/FadeBehaviour.cpp`
- [ ] [DeviceKeyIcon.h](../DirectXFrameworkVer2/Source/Component/UI/DeviceKeyIcon.h) `Source/Component/UI/DeviceKeyIcon.h`
- [ ] [DeviceKeyIcon.cpp](../DirectXFrameworkVer2/Source/Component/UI/DeviceKeyIcon.cpp) `Source/Component/UI/DeviceKeyIcon.cpp`
- [ ] [ControlGuide.h](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.h) `Source/Component/UI/ControlGuide.h`
- [ ] [ControlGuide.cpp](../DirectXFrameworkVer2/Source/Component/UI/ControlGuide.cpp) `Source/Component/UI/ControlGuide.cpp`
- [ ] [ActionHintBanner.h](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.h) `Source/Component/UI/ActionHintBanner.h`
- [ ] [ActionHintBanner.cpp](../DirectXFrameworkVer2/Source/Component/UI/ActionHintBanner.cpp) `Source/Component/UI/ActionHintBanner.cpp`
- [ ] [HoldProgressPrompt.h](../DirectXFrameworkVer2/Source/Component/UI/HoldProgressPrompt.h) `Source/Component/UI/HoldProgressPrompt.h`
- [ ] [HoldProgressPrompt.cpp](../DirectXFrameworkVer2/Source/Component/UI/HoldProgressPrompt.cpp) `Source/Component/UI/HoldProgressPrompt.cpp`
- [ ] [ItemPickupMarker.h](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.h) `Source/Component/UI/ItemPickupMarker.h`
- [ ] [ItemPickupMarker.cpp](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupMarker.cpp) `Source/Component/UI/ItemPickupMarker.cpp`
- [ ] [ItemPickupPrompt.h](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.h) `Source/Component/UI/ItemPickupPrompt.h`
- [ ] [ItemPickupPrompt.cpp](../DirectXFrameworkVer2/Source/Component/UI/ItemPickupPrompt.cpp) `Source/Component/UI/ItemPickupPrompt.cpp`
- [ ] [PauseMenu.h](../DirectXFrameworkVer2/Source/Component/UI/PauseMenu.h) `Source/Component/UI/PauseMenu.h`
- [ ] [PauseMenu.cpp](../DirectXFrameworkVer2/Source/Component/UI/PauseMenu.cpp) `Source/Component/UI/PauseMenu.cpp`
- [ ] [LoadingScreenController.h](../DirectXFrameworkVer2/Source/Component/UI/LoadingScreenController.h) `Source/Component/UI/LoadingScreenController.h`
- [ ] [LoadingScreenController.cpp](../DirectXFrameworkVer2/Source/Component/UI/LoadingScreenController.cpp) `Source/Component/UI/LoadingScreenController.cpp`
- [ ] [LoadingTipPicker.h](../DirectXFrameworkVer2/Source/Component/UI/LoadingTipPicker.h) `Source/Component/UI/LoadingTipPicker.h`
- [ ] [LoadingTipPicker.cpp](../DirectXFrameworkVer2/Source/Component/UI/LoadingTipPicker.cpp) `Source/Component/UI/LoadingTipPicker.cpp`
- [ ] [TitleMenuController.h](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.h) `Source/Component/UI/Title/TitleMenuController.h`
- [ ] [TitleMenuController.cpp](../DirectXFrameworkVer2/Source/Component/UI/Title/TitleMenuController.cpp) `Source/Component/UI/Title/TitleMenuController.cpp`

## 17. ゲームの進行

起き上がり演出・チュートリアル・ゲームオーバー・クリア・タイトル。

16ファイル（全体の3.6%）・2,145行（全体の3.4%）

- [ ] [GameManager.h](../DirectXFrameworkVer2/Source/Component/GameFlow/GameManager.h) `Source/Component/GameFlow/GameManager.h`
- [ ] [GameManager.cpp](../DirectXFrameworkVer2/Source/Component/GameFlow/GameManager.cpp) `Source/Component/GameFlow/GameManager.cpp`
- [ ] [WakeUpCutscene.h](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.h) `Source/Component/GameFlow/WakeUpCutscene.h`
- [ ] [WakeUpCutscene.cpp](../DirectXFrameworkVer2/Source/Component/GameFlow/WakeUpCutscene.cpp) `Source/Component/GameFlow/WakeUpCutscene.cpp`
- [ ] [MoveTutorialTrigger.h](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.h) `Source/Component/GameFlow/MoveTutorialTrigger.h`
- [ ] [MoveTutorialTrigger.cpp](../DirectXFrameworkVer2/Source/Component/GameFlow/MoveTutorialTrigger.cpp) `Source/Component/GameFlow/MoveTutorialTrigger.cpp`
- [ ] [CrouchTutorialTrigger.h](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.h) `Source/Component/GameFlow/CrouchTutorialTrigger.h`
- [ ] [CrouchTutorialTrigger.cpp](../DirectXFrameworkVer2/Source/Component/GameFlow/CrouchTutorialTrigger.cpp) `Source/Component/GameFlow/CrouchTutorialTrigger.cpp`
- [ ] [GameOverManager.h](../DirectXFrameworkVer2/Source/Component/GameFlow/GameOverManager.h) `Source/Component/GameFlow/GameOverManager.h`
- [ ] [GameOverManager.cpp](../DirectXFrameworkVer2/Source/Component/GameFlow/GameOverManager.cpp) `Source/Component/GameFlow/GameOverManager.cpp`
- [ ] [GameClearManager.h](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.h) `Source/Component/GameFlow/GameClearManager.h`
- [ ] [GameClearManager.cpp](../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.cpp) `Source/Component/GameFlow/GameClearManager.cpp`
- [ ] [TitleManager.h](../DirectXFrameworkVer2/Source/Component/Title/TitleManager.h) `Source/Component/Title/TitleManager.h`
- [ ] [TitleManager.cpp](../DirectXFrameworkVer2/Source/Component/Title/TitleManager.cpp) `Source/Component/Title/TitleManager.cpp`
- [ ] [TitleRotateStageBehaviour.h](../DirectXFrameworkVer2/Source/Component/TitleRotateStageBehaviour.h) `Source/Component/TitleRotateStageBehaviour.h`
- [ ] [TitleRotateStageBehaviour.cpp](../DirectXFrameworkVer2/Source/Component/TitleRotateStageBehaviour.cpp) `Source/Component/TitleRotateStageBehaviour.cpp`

## 18. エディタとデバッグ

ImGuiのエディタ画面とデバッグ表示。ゲームの動きには関係しないので最後でよい。

25ファイル（全体の5.7%）・3,825行（全体の6.1%）

- [ ] [Debugger.h](../DirectXFrameworkVer2/Source/System/Debug/Debugger.h) `Source/System/Debug/Debugger.h`
- [ ] [Debugger.cpp](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp) `Source/System/Debug/Debugger.cpp`
- [ ] [DebugDraw.h](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.h) `Source/System/Debug/DebugDraw.h`
- [ ] [DebugDraw.cpp](../DirectXFrameworkVer2/Source/System/Debug/DebugDraw.cpp) `Source/System/Debug/DebugDraw.cpp`
- [ ] [DebugDrawSettings.h](../DirectXFrameworkVer2/Source/System/Debug/DebugDrawSettings.h) `Source/System/Debug/DebugDrawSettings.h`
- [ ] [DebugDrawSettings.cpp](../DirectXFrameworkVer2/Source/System/Debug/DebugDrawSettings.cpp) `Source/System/Debug/DebugDrawSettings.cpp`
- [ ] [LineRenderer.h](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.h) `Source/System/Debug/LineRenderer.h`
- [ ] [LineRenderer.cpp](../DirectXFrameworkVer2/Source/System/Debug/LineRenderer.cpp) `Source/System/Debug/LineRenderer.cpp`
- [ ] [ThickLineShader.h](../DirectXFrameworkVer2/Source/System/Debug/ThickLineShader.h) `Source/System/Debug/ThickLineShader.h`
- [ ] [ThickLineShader.cpp](../DirectXFrameworkVer2/Source/System/Debug/ThickLineShader.cpp) `Source/System/Debug/ThickLineShader.cpp`
- [ ] [AssetSelectorGUI.h](../DirectXFrameworkVer2/Source/System/Debug/AssetSelectorGUI.h) `Source/System/Debug/AssetSelectorGUI.h`
- [ ] [AssetSelectorGUI.cpp](../DirectXFrameworkVer2/Source/System/Debug/AssetSelectorGUI.cpp) `Source/System/Debug/AssetSelectorGUI.cpp`
- [ ] [SoundLabelGUI.h](../DirectXFrameworkVer2/Source/System/Debug/SoundLabelGUI.h) `Source/System/Debug/SoundLabelGUI.h`
- [ ] [SoundLabelGUI.cpp](../DirectXFrameworkVer2/Source/System/Debug/SoundLabelGUI.cpp) `Source/System/Debug/SoundLabelGUI.cpp`
- [ ] [PrefabEditorPanel.h](../DirectXFrameworkVer2/Source/System/Debug/PrefabEditorPanel.h) `Source/System/Debug/PrefabEditorPanel.h`
- [ ] [PrefabEditorPanel.cpp](../DirectXFrameworkVer2/Source/System/Debug/PrefabEditorPanel.cpp) `Source/System/Debug/PrefabEditorPanel.cpp`
- [ ] [AnimationEventEditor.h](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.h) `Source/System/Debug/AnimationEventEditor.h`
- [ ] [AnimationEventEditor.cpp](../DirectXFrameworkVer2/Source/System/Debug/AnimationEventEditor.cpp) `Source/System/Debug/AnimationEventEditor.cpp`
- [ ] [EnemyBehaviorDebugSettings.h](../DirectXFrameworkVer2/Source/System/Debug/EnemyBehaviorDebugSettings.h) `Source/System/Debug/EnemyBehaviorDebugSettings.h`
- [ ] [EnemyBehaviorDebugSettings.cpp](../DirectXFrameworkVer2/Source/System/Debug/EnemyBehaviorDebugSettings.cpp) `Source/System/Debug/EnemyBehaviorDebugSettings.cpp`
- [ ] [EnemyPerceptionDebugSettings.h](../DirectXFrameworkVer2/Source/System/Debug/EnemyPerceptionDebugSettings.h) `Source/System/Debug/EnemyPerceptionDebugSettings.h`
- [ ] [EnemyPerceptionDebugSettings.cpp](../DirectXFrameworkVer2/Source/System/Debug/EnemyPerceptionDebugSettings.cpp) `Source/System/Debug/EnemyPerceptionDebugSettings.cpp`
- [ ] [EnemyViewDebugSettings.h](../DirectXFrameworkVer2/Source/System/Debug/EnemyViewDebugSettings.h) `Source/System/Debug/EnemyViewDebugSettings.h`
- [ ] [EnemyViewDebugSettings.cpp](../DirectXFrameworkVer2/Source/System/Debug/EnemyViewDebugSettings.cpp) `Source/System/Debug/EnemyViewDebugSettings.cpp`
- [ ] [ParentSelectCombo.h](../DirectXFrameworkVer2/Source/Component/Common/ParentSelectCombo.h) `Source/Component/Common/ParentSelectCombo.h`
