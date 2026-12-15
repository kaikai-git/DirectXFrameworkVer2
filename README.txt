Hide And Hide

【動作環境】
  OS            Windows 10 / 11（64ビット）
  グラフィックス  DirectX 11 対応GPU
  入力機器       キーボード、マウス
  開発環境       Visual Studio 2022、C++20、MSVC v143、Windows SDK 10.0

【操作方法】
  Release ではタイトルで「NEW GAME」を選び、Enter で開始します。
  Debug では左上の「SceneList」で「Play」を押します。

  移動                       W / A / S / D
  視点変更                   マウス移動
  ダッシュ                   Shift 長押し
  しゃがみ                   C
  左右ののぞき込み           Q / E
  調べる・拾う               F（長押しの表示がある場合は押し続ける）
  アイテムの切り替え         マウスホイール
  アイテムの使用             左クリック
  瓶を構える                 右クリック長押し
  瓶を投げる                 構えたまま左クリック
  ライターの点火・消火       L
  ゲーム内ポーズの開閉       Tab

  Debug のエディタ操作
  F1                         エディタの表示・非表示
  F2                         Play と Pause の切り替え
  F3                         Play 中のカメラ切り替え
  F4                         SceneView の表示・非表示
  Stop                       Edit に戻る

【ファイル構成】
.
|   DirectXFrameworkVer2.sln
|   README.txt
|
\---DirectXFrameworkVer2/
    |   assimp-vc143-mtd.dll
    |   DirectXFrameworkVer2.vcxproj
    |   DirectXFrameworkVer2.vcxproj.filters
    |
    +---assets/
    +---Json/
    |   \---Prefabs/
    +---Shader/
    |   +---PostProcess/
    |   \---UI/
    +---Source/
    \---ThirdParty/

DirectXFrameworkVer2\Source

Source/
+---AI/
|       AreaAwarenessGridBuilder.cpp
|       AreaAwarenessGridBuilder.h
|       AreaAwarenessMap.cpp
|       AreaAwarenessMap.h
|       EnemyAIBlackBoard.cpp
|       EnemyAIBlackBoard.h
|       EnemyAIContext.h
|       EnemyStateMachine.cpp
|       EnemyStateMachine.h
|       IEnemyState.h
|       LookAroundMotion.cpp
|       LookAroundMotion.h
|       PeekAction.cpp
|       PeekAction.h
|       StateAlert.cpp
|       StateAlert.h
|       StateAttack.cpp
|       StateAttack.h
|       StateChase.cpp
|       StateChase.h
|       StateCook.cpp
|       StateCook.h
|       StateIdle.cpp
|       StateIdle.h
|       StateInvestigate.cpp
|       StateInvestigate.h
|       StatePatrol.cpp
|       StatePatrol.h
|       StateSearch.cpp
|       StateSearch.h
|       StateTouched.cpp
|       StateTouched.h
+---Component/
|   |   ComponentFactory.cpp
|   |   ComponentFactory.h
|   |   TitleRotateStageBehaviour.cpp
|   |   TitleRotateStageBehaviour.h
|   |
|   +---Animation/
|   |       AnimationEventSound.cpp
|   |       AnimationEventSound.h
|   |       Animator.cpp
|   |       Animator.h
|   |       DragAnkleIK.cpp
|   |       DragAnkleIK.h
|   |       FingerCurl.cpp
|   |       FingerCurl.h
|   |       IPoseModifier.h
|   |       LimbIK.cpp
|   |       LimbIK.h
|   |       LimbIKTypes.h
|   |       LookAtIK.cpp
|   |       LookAtIK.h
|   +---Base/
|   |       Component.cpp
|   |       Component.h
|   +---Camera/
|   |       CameraComponent.cpp
|   |       CameraComponent.h
|   |       FirstPersonCamera.cpp
|   |       FirstPersonCamera.h
|   |       SceneCameraController.cpp
|   |       SceneCameraController.h
|   +---Common/
|   |   |   BloodEmitter.cpp
|   |   |   BloodEmitter.h
|   |   |   IAnimationEventReceiver.h
|   |   |   LightComponent.cpp
|   |   |   LightComponent.h
|   |   |   MeshRenderer.cpp
|   |   |   MeshRenderer.h
|   |   |   ParentSelectCombo.h
|   |   |   ParticleEmitter.cpp
|   |   |   ParticleEmitter.h
|   |   |   PingPongMover.cpp
|   |   |   PingPongMover.h
|   |   |   SkeletalMeshRenderer.cpp
|   |   |   SkeletalMeshRenderer.h
|   |   |   SpriteRenderer.cpp
|   |   |   SpriteRenderer.h
|   |   |   Transform.cpp
|   |   |   Transform.h
|   |   |
|   |   \---Collider/
|   |           BoxCollider.cpp
|   |           BoxCollider.h
|   |           CapsuleCollider.cpp
|   |           CapsuleCollider.h
|   |           Collider.cpp
|   |           Collider.h
|   |           MeshCollider.cpp
|   |           MeshCollider.h
|   +---Enemy/
|   |       EnemyAIController.cpp
|   |       EnemyAIController.h
|   |       EnemyAnimator.cpp
|   |       EnemyAnimator.h
|   |       EnemyAreaAwareness.cpp
|   |       EnemyAreaAwareness.h
|   |       EnemyAttack.cpp
|   |       EnemyAttack.h
|   |       EnemyHearing.cpp
|   |       EnemyHearing.h
|   |       EnemyMover.cpp
|   |       EnemyMover.h
|   |       EnemyPeekPlanner.cpp
|   |       EnemyPeekPlanner.h
|   |       EnemyTouch.cpp
|   |       EnemyTouch.h
|   |       EnemyVision.cpp
|   |       EnemyVision.h
|   |       PatrolPointComponent.cpp
|   |       PatrolPointComponent.h
|   |       PatrolRouteComponent.cpp
|   |       PatrolRouteComponent.h
|   |       PeekPointComponent.cpp
|   |       PeekPointComponent.h
|   |       WeaponHitbox.cpp
|   |       WeaponHitbox.h
|   |       WeaponSparkEmitter.cpp
|   |       WeaponSparkEmitter.h
|   +---Environment/
|   |       BreakableTableBehaviour.cpp
|   |       BreakableTableBehaviour.h
|   |       ChoppableMeat.h
|   |       CurtainRenderer.cpp
|   |       CurtainRenderer.h
|   |       DoorBarricade.cpp
|   |       DoorBarricade.h
|   |       DoorBehaviour.cpp
|   |       DoorBehaviour.h
|   |       GravityDropEmitter.cpp
|   |       GravityDropEmitter.h
|   |       RippleSurface.cpp
|   |       RippleSurface.h
|   |       RoofVisibilityController.cpp
|   |       RoofVisibilityController.h
|   |       VentCoverBehaviour.cpp
|   |       VentCoverBehaviour.h
|   |       WindowGlassRenderer.cpp
|   |       WindowGlassRenderer.h
|   +---GameFlow/
|   |       ContainmentDragEvent.cpp
|   |       ContainmentDragEvent.h
|   |       CrouchTutorialTrigger.cpp
|   |       CrouchTutorialTrigger.h
|   |       GameClearManager.cpp
|   |       GameClearManager.h
|   |       GameManager.cpp
|   |       GameManager.h
|   |       GameOverManager.cpp
|   |       GameOverManager.h
|   |       MoveTutorialTrigger.cpp
|   |       MoveTutorialTrigger.h
|   |       WakeUpCutscene.cpp
|   |       WakeUpCutscene.h
|   +---Gimmick/
|   |       GrandfatherClock.cpp
|   |       GrandfatherClock.h
|   |       LightCircuit.cpp
|   |       LightCircuit.h
|   |       LightSwitch.cpp
|   |       LightSwitch.h
|   |       Television.cpp
|   |       Television.h
|   |       TelevisionScreenRenderer.cpp
|   |       TelevisionScreenRenderer.h
|   +---Item/
|   |       BottleItem.cpp
|   |       BottleItem.h
|   |       HealingItem.cpp
|   |       HealingItem.h
|   |       IItemUseTarget.h
|   |       ItemComponent.cpp
|   |       ItemComponent.h
|   |       ItemTypes.h
|   |       LighterFlameRenderer.cpp
|   |       LighterFlameRenderer.h
|   |       LighterItem.cpp
|   |       LighterItem.h
|   +---NavMesh/
|   |       NavMeshAgent.cpp
|   |       NavMeshAgent.h
|   |       NavMeshObstacle.cpp
|   |       NavMeshObstacle.h
|   |       NavMeshSurface.cpp
|   |       NavMeshSurface.h
|   +---Player/
|   |       PlayerAnimator.cpp
|   |       PlayerAnimator.h
|   |       PlayerColliderMarker.cpp
|   |       PlayerColliderMarker.h
|   |       PlayerDamageVignette.cpp
|   |       PlayerDamageVignette.h
|   |       PlayerDetector.cpp
|   |       PlayerDetector.h
|   |       PlayerHealth.cpp
|   |       PlayerHealth.h
|   |       PlayerInventory.cpp
|   |       PlayerInventory.h
|   |       PlayerLightExposure.cpp
|   |       PlayerLightExposure.h
|   |       PlayerMover.cpp
|   |       PlayerMover.h
|   +---Property/
|   |       ComponentProperty.h
|   |       EnumUtility.h
|   |       PropertyRegistry.cpp
|   |       PropertyRegistry.h
|   +---Title/
|   |       TitleManager.cpp
|   |       TitleManager.h
|   \---UI/
|       |   ActionHintBanner.cpp
|       |   ActionHintBanner.h
|       |   Button.cpp
|       |   Button.h
|       |   ControlGuide.cpp
|       |   ControlGuide.h
|       |   DeviceKeyIcon.cpp
|       |   DeviceKeyIcon.h
|       |   FadeBehaviour.cpp
|       |   FadeBehaviour.h
|       |   HoldProgressPrompt.cpp
|       |   HoldProgressPrompt.h
|       |   Image.cpp
|       |   Image.h
|       |   ItemPickupMarker.cpp
|       |   ItemPickupMarker.h
|       |   ItemPickupPrompt.cpp
|       |   ItemPickupPrompt.h
|       |   LoadingScreenController.cpp
|       |   LoadingScreenController.h
|       |   LoadingTipPicker.cpp
|       |   LoadingTipPicker.h
|       |   PauseMenu.cpp
|       |   PauseMenu.h
|       |   RectTransform.cpp
|       |   RectTransform.h
|       |   UIText.cpp
|       |   UIText.h
|       |   VerticalButtonMenu.cpp
|       |   VerticalButtonMenu.h
|       |
|       \---Title/
|               TitleMenuController.cpp
|               TitleMenuController.h
+---GameObject/
|   |   GameObjectReference.cpp
|   |   GameObjectReference.h
|   |   GameObjectSpace.h
|   |   Layer.h
|   |   Tag.h
|   |
|   \---Base/
|           GameObject.cpp
|           GameObject.h
+---Interact/
|       IAttackable.h
|       IBreakable.h
|       IHoldInteracted.h
|       IHoldProgressTarget.h
|       IInteracted.h
|       IInteractionMarker.h
+---Prefab/
|       PrefabInstance.cpp
|       PrefabInstance.h
|       PrefabUtility.cpp
|       PrefabUtility.h
+---Scene/
|   |   AlphaScene.cpp
|   |   AlphaScene.h
|   |   DebugScene.cpp
|   |   DebugScene.h
|   |   LoadingScene.cpp
|   |   LoadingScene.h
|   |   NPCTestScene.cpp
|   |   NPCTestScene.h
|   |   ParticleScene.cpp
|   |   ParticleScene.h
|   |   TitleScene.cpp
|   |   TitleScene.h
|   |
|   +---Base/
|   |       Scene.cpp
|   |       Scene.h
|   \---Manager/
|           SceneBuilder.cpp
|           SceneBuilder.h
|           SceneManager.cpp
|           SceneManager.h
\---System/
    +---Animation/
    |       HandMotion.cpp
    |       HandMotion.h
    |       HumanoidRig.cpp
    |       HumanoidRig.h
    |       LimbIKSolver.cpp
    |       LimbIKSolver.h
    |       LookAtSolver.cpp
    |       LookAtSolver.h
    |       TimeCurve.h
    +---Asset/
    |       AssetPreloadUtility.cpp
    |       AssetPreloadUtility.h
    |       AssetRegistry.cpp
    |       AssetRegistry.h
    +---Debug/
    |       AnimationEventEditor.cpp
    |       AnimationEventEditor.h
    |       AssetSelectorGUI.cpp
    |       AssetSelectorGUI.h
    |       DebugDraw.cpp
    |       DebugDraw.h
    |       DebugDrawSettings.cpp
    |       DebugDrawSettings.h
    |       Debugger.cpp
    |       Debugger.h
    |       EditorPicking.cpp
    |       EditorPicking.h
    |       EnemyBehaviorDebugSettings.cpp
    |       EnemyBehaviorDebugSettings.h
    |       EnemyPerceptionDebugSettings.cpp
    |       EnemyPerceptionDebugSettings.h
    |       EnemyViewDebugSettings.cpp
    |       EnemyViewDebugSettings.h
    |       LineRenderer.cpp
    |       LineRenderer.h
    |       PrefabEditorPanel.cpp
    |       PrefabEditorPanel.h
    |       SoundLabelGUI.cpp
    |       SoundLabelGUI.h
    |       ThickLineShader.cpp
    |       ThickLineShader.h
    +---GameLoop/
    |       FrameRateSettings.h
    |       Game.cpp
    |       Game.h
    |       GameTime.h
    +---Image/
    |       ResourceManager.cpp
    |       ResourceManager.h
    |       StbImageImplementation.cpp
    |       Texture.cpp
    |       Texture.h
    +---Input/
    |       CursorLock.cpp
    |       CursorLock.h
    |       DebugInput.cpp
    |       DebugInput.h
    |       GamePadDevice.cpp
    |       GamePadDevice.h
    |       IAnalogInput.h
    |       IButtonInput.h
    |       IInputDevice.h
    |       InputAction.cpp
    |       InputAction.h
    |       InputSystem.cpp
    |       InputSystem.h
    |       IPointerInput.h
    |       KeyboardDevice.cpp
    |       KeyboardDevice.h
    |       KeyboardMouseDevice.cpp
    |       KeyboardMouseDevice.h
    |       Mapping.h
    |       MouseDevice.cpp
    |       MouseDevice.h
    +---Mesh/
    |   |   IndexBuffer.h
    |   |   OutlineGeometry.h
    |   |   Shader.cpp
    |   |   Shader.h
    |   |   VertexBuffer.h
    |   |
    |   \---Model/
    |           AnimationBlender.cpp
    |           AnimationBlender.h
    |           AnimationClip.h
    |           AnimationEvent.cpp
    |           AnimationEvent.h
    |           AssimpParse.cpp
    |           AssimpParse.h
    |           Material.h
    |           Mesh.h
    |           MeshRaycast.cpp
    |           MeshRaycast.h
    |           PoseRecord.h
    |           SkeletalMesh.cpp
    |           SkeletalMesh.h
    |           StaticMesh.cpp
    |           StaticMesh.h
    |           TwoBoneIK.cpp
    |           TwoBoneIK.h
    +---Meta/
    |       Application.cpp
    |       Application.h
    |       main.cpp
    |       main.h
    +---NavMesh/
    |       NavigationBuildSetting.cpp
    |       NavigationBuildSetting.h
    |       NavigationBuildSource.h
    |       NavigationObstacleVolume.h
    |       NavigationSystem.cpp
    |       NavigationSystem.h
    +---Physics/
    |       ClothSimulation.cpp
    |       ClothSimulation.h
    |       CollisionMath.cpp
    |       CollisionMath.h
    |       ITouchReceiver.h
    |       KinematicMover.cpp
    |       KinematicMover.h
    |       MathUtility.h
    |       Physics.cpp
    |       Physics.h
    |       PhysicsQuery.cpp
    |       PhysicsQuery.h
    |       PolygonMath.cpp
    |       PolygonMath.h
    |       ProjectileMath.cpp
    |       ProjectileMath.h
    |       RandomUtility.h
    +---Platform/
    |       PlatformWindows.h
    +---Render/
    |   |   IShadowCaster.h
    |   |   OutlineRenderer.cpp
    |   |   OutlineRenderer.h
    |   |   Renderer.cpp
    |   |   Renderer.h
    |   |   RenderPipeline.cpp
    |   |   RenderPipeline.h
    |   |   RenderViewFilter.cpp
    |   |   RenderViewFilter.h
    |   |   ShadowTypes.h
    |   |   SpriteQuadRenderer.cpp
    |   |   SpriteQuadRenderer.h
    |   |   TrajectoryRibbonRenderer.cpp
    |   |   TrajectoryRibbonRenderer.h
    |   |   VertexTypes.h
    |   |
    |   +---Light/
    |   |       LightManager.cpp
    |   |       LightManager.h
    |   |       LightType.h
    |   +---Particle/
    |   |       ParticleEffect.cpp
    |   |       ParticleEffect.h
    |   |       ParticleEffectEditor.cpp
    |   |       ParticleEffectEditor.h
    |   |       ParticleEffectLibrary.cpp
    |   |       ParticleEffectLibrary.h
    |   |       ParticleSystem.cpp
    |   |       ParticleSystem.h
    |   +---PostProcess/
    |   |       ColorGrading.cpp
    |   |       ColorGrading.h
    |   |       PostProcess.cpp
    |   |       PostProcess.h
    |   |       PostProcessSettingsJson.h
    |   |       ScreenEffectState.cpp
    |   |       ScreenEffectState.h
    |   |       VHS.cpp
    |   |       VHS.h
    |   |       Vignette.cpp
    |   |       Vignette.h
    |   +---Shadow/
    |   |       ShadowRenderer.cpp
    |   |       ShadowRenderer.h
    |   +---Text/
    |   |       TextRenderer.cpp
    |   |       TextRenderer.h
    |   \---UI/
    |           UIDefine.h
    +---Sound/
    |       BGMFader.cpp
    |       BGMFader.h
    |       ISoundObserver.h
    |       ResolvedSoundEvent.h
    |       SoundDataBase.cpp
    |       SoundDataBase.h
    |       SoundEmitRequest.h
    |       SoundEventSystem.cpp
    |       SoundEventSystem.h
    |       SoundLabelUtility.cpp
    |       SoundLabelUtility.h
    |       SoundManager.cpp
    |       SoundManager.h
    |       SoundTypes.h
    |       SoundVisualizer.cpp
    |       SoundVisualizer.h
    |       XAudio2Backend.cpp
    |       XAudio2Backend.h
    \---Window/
            WindowManager.cpp
            WindowManager.h
