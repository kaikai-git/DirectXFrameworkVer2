#include "ComponentFactory.h"
#include "Transform.h"
#include "SpriteRenderer.h"
#include "MeshRenderer.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Animation/LookAtIK.h"
#include "Animation/LimbIK.h"
#include "Animation/FingerCurl.h"
#include "Animation/AnimationEventSound.h"
#include "Animation/FootstepSurfaceVolume.h"
#include "CameraComponent.h"
#include "FirstPersonCamera.h"
#include "SceneCameraController.h"
#include "GameObject.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Component/Common/Collider/MeshCollider.h"
#include "Player/PlayerMover.h"
#include "Player/PlayerAnimator.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyAnimator.h"
#include "Enemy/EnemyVision.h"
#include "Enemy/EnemyAreaAwareness.h"
#include "NavMeshSurface.h"
#include "NavMeshAgent.h"
#include "NavMeshObstacle.h"
#include "Player/PlayerColliderMarker.h"
#include "Enemy/EnemyHearing.h"
#include "Enemy/EnemyTouch.h"
#include "Enemy/PatrolPointComponent.h"
#include "Enemy/PatrolRouteComponent.h"
#include "Enemy/PeekPointComponent.h"
#include "Enemy/EnemyPeekPlanner.h"
#include "LightComponent.h"
#include "Player/PlayerLightExposure.h"
#include "Environment/RoofVisibilityController.h"
#include "Environment/WindowGlassRenderer.h"
#include "Environment/CurtainRenderer.h"
#include "Environment/GravityDropEmitter.h"
#include "Environment/RippleSurface.h"
#include "Component/Environment/DoorBehaviour.h"
#include "Component/Environment/DoorBarricade.h"
#include "Component/Environment/BreakableTableBehaviour.h"
#include "Component/Environment/ChoppableMeat.h"
#include "Component/Environment/VentCoverBehaviour.h"
#include "Component/Player/PlayerDetector.h"
#include "Player/PlayerHealth.h"
#include "Player/PlayerDamageVignette.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/WeaponSparkEmitter.h"
#include "Enemy/WeaponHitbox.h"
#include "ParticleEmitter.h"
#include "BloodEmitter.h"
#include "PingPongMover.h"
#include "UI/RectTransform.h"
#include "UI/Image.h"
#include "Component/UI/UIText.h"
#include "UI/Button.h"
#include "Component/UI/Title/TitleMenuController.h"
#include "Component/UI/FadeBehaviour.h"
#include "Component/UI/PauseMenu.h"
#include "Component/UI/LoadingScreenController.h"
#include "TitleRotateStageBehaviour.h"
#include "UI/ItemPickupPrompt.h"
#include "UI/ItemPickupMarker.h"
#include "UI/HoldProgressPrompt.h"
#include "UI/ActionHintBanner.h"
#include "UI/ControlGuide.h"
#include "Item/ItemComponent.h"
#include "Item/HealingItem.h"
#include "Item/BottleItem.h"
#include "Item/LighterItem.h"
#include "Item/LighterFlameRenderer.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/Title/TitleManager.h"
#include "Component/GameFlow/GameManager.h"
#include "Component/GameFlow/GameOverManager.h"
#include "Component/GameFlow/GameClearManager.h"
#include "Component/GameFlow/WakeUpCutscene.h"
#include "Component/GameFlow/ContainmentDragEvent.h"
#include "Component/Animation/DragAnkleIK.h"
#include "Component/GameFlow/CrouchTutorialTrigger.h"
#include "Component/GameFlow/MoveTutorialTrigger.h"
#include "Component/Gimmick/GrandfatherClock.h"
#include "Component/Gimmick/Television.h"
#include "Component/Gimmick/LightSwitch.h"
#include "Component/Gimmick/LightCircuit.h"
#include "Component/Gimmick/TelevisionScreenRenderer.h"
#include "Prefab/PrefabInstance.h"
// 一括登録を呼ぶまでは空のままとし、翻訳単位ごとの自動登録は行わない。
std::map<std::string, std::function<Component*(GameObject*)>> ComponentFactory::sComponentFactories;

void ComponentFactory::RegisterComponents()
{
    REGISTER_COMPONENT(Transform)
    REGISTER_COMPONENT(SpriteRenderer)
    REGISTER_COMPONENT(MeshRenderer)
    REGISTER_COMPONENT(Animator)
    REGISTER_COMPONENT(LookAtIK)
    REGISTER_COMPONENT(LimbIK)
    REGISTER_COMPONENT(FingerCurl)
    REGISTER_COMPONENT(AnimationEventSound)
    REGISTER_COMPONENT(FootstepSurfaceVolume)
    REGISTER_COMPONENT(SkeletalMeshRenderer)
    REGISTER_COMPONENT(CameraComponent)
    REGISTER_COMPONENT(FirstPersonCamera)
    REGISTER_COMPONENT(SceneCameraController)
    REGISTER_COMPONENT(BoxCollider)
    REGISTER_COMPONENT(CapsuleCollider)
    REGISTER_COMPONENT(GameManager)
    REGISTER_COMPONENT(GameOverManager)
    REGISTER_COMPONENT(GameClearManager)
    REGISTER_COMPONENT(WakeUpCutscene)
    REGISTER_COMPONENT(ContainmentDragEvent)
    REGISTER_COMPONENT(DragAnkleIK)
    REGISTER_COMPONENT(CrouchTutorialTrigger)
    REGISTER_COMPONENT(MoveTutorialTrigger)
    REGISTER_COMPONENT(GrandfatherClock)
    REGISTER_COMPONENT(Television)
    REGISTER_COMPONENT(LightSwitch)
    REGISTER_COMPONENT(LightCircuit)
    REGISTER_COMPONENT(TelevisionScreenRenderer)
    REGISTER_COMPONENT(MeshCollider)
    REGISTER_COMPONENT(PlayerMover)
    REGISTER_COMPONENT(PlayerAnimator)
    REGISTER_COMPONENT(PlayerColliderMarker)
    REGISTER_COMPONENT(PlayerDetector)
    REGISTER_COMPONENT(PlayerHealth)
    REGISTER_COMPONENT(PlayerDamageVignette)
    REGISTER_COMPONENT(PlayerLightExposure)
    REGISTER_COMPONENT(EnemyMover)
    REGISTER_COMPONENT(EnemyHearing)
    REGISTER_COMPONENT(EnemyTouch)
    REGISTER_COMPONENT(PatrolPointComponent)
    REGISTER_COMPONENT(PatrolRouteComponent)
    REGISTER_COMPONENT(PeekPointComponent)
    REGISTER_COMPONENT(EnemyAIController)
    REGISTER_COMPONENT(EnemyAnimator)
    REGISTER_COMPONENT(EnemyPeekPlanner)
    REGISTER_COMPONENT(EnemyVision)
    REGISTER_COMPONENT(EnemyAreaAwareness)
    REGISTER_COMPONENT(EnemyAttack)
    REGISTER_COMPONENT(WeaponSparkEmitter)
    REGISTER_COMPONENT(WeaponHitbox)
    REGISTER_COMPONENT(NavMeshSurface)
    REGISTER_COMPONENT(NavMeshAgent)
    REGISTER_COMPONENT(NavMeshObstacle)
    REGISTER_COMPONENT(LightComponent)
    REGISTER_COMPONENT(ParticleEmitter)
    REGISTER_COMPONENT(BloodEmitter)
    REGISTER_COMPONENT(ChoppableMeat)
    REGISTER_COMPONENT(PingPongMover)
    REGISTER_COMPONENT(RoofVisibilityController)
    REGISTER_COMPONENT(WindowGlassRenderer)
    REGISTER_COMPONENT(CurtainRenderer)
    REGISTER_COMPONENT(GravityDropEmitter)
    REGISTER_COMPONENT(RippleSurface)
    REGISTER_COMPONENT(DoorBehaviour)
    REGISTER_COMPONENT(DoorBarricade)
    REGISTER_COMPONENT(BreakableTableBehaviour)
    REGISTER_COMPONENT(VentCoverBehaviour)
    REGISTER_COMPONENT(RectTransform)
    REGISTER_COMPONENT(Image)
    REGISTER_COMPONENT(UIText)
    REGISTER_COMPONENT(Button)
    REGISTER_COMPONENT(TitleMenuController)
    REGISTER_COMPONENT(FadeBehaviour)
    REGISTER_COMPONENT(PauseMenu)
    REGISTER_COMPONENT(LoadingScreenController)
    REGISTER_COMPONENT(TitleRotateStageBehaviour)
    REGISTER_COMPONENT(ItemPickupPrompt)
    REGISTER_COMPONENT(ItemPickupMarker)
    REGISTER_COMPONENT(HoldProgressPrompt)
    REGISTER_COMPONENT(ActionHintBanner)
    REGISTER_COMPONENT(ControlGuide)
    REGISTER_COMPONENT(ItemComponent)
    REGISTER_COMPONENT(HealingItem)
    REGISTER_COMPONENT(BottleItem)
    REGISTER_COMPONENT(LighterItem)
    REGISTER_COMPONENT(LighterFlameRenderer)
    REGISTER_COMPONENT(PlayerInventory)
    REGISTER_COMPONENT(TitleManager)
    REGISTER_COMPONENT(PrefabInstance)
}

Component* ComponentFactory::CreateComponent(const std::string& typeName, GameObject* gameObject)
{
    if (!gameObject) return nullptr;
    const auto it = sComponentFactories.find(typeName);
    return it != sComponentFactories.end() ? it->second(gameObject) : nullptr;
}

std::vector<std::string> ComponentFactory::GetRegisteredTypeNames()
{
    std::vector<std::string> names;
    names.reserve(sComponentFactories.size());
    for (const auto& entry : sComponentFactories)
    {
        names.push_back(entry.first);
    }
    return names;
}
