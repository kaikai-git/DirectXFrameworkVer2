#include "ComponentFactory.h"
#include "Transform.h"
#include "SpriteRenderer.h"
#include "MeshRenderer.h"
#include "SkeletalMeshRenderer.h"
#include "CameraComponent.h"
#include "FirstPersonCamera.h"
#include "SceneCameraController.h"
#include "GameObject.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "MeshCollider.h"
#include "Player/PlayerMover.h"
#include "TestComponent.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyAnimator.h"
#include "Enemy/EnemyVision.h"
#include "NavMeshSurface.h"
#include "NavMeshAgent.h"
#include "Player/PlayerColliderMarker.h"
#include "Enemy/EnemyHearing.h"
#include "LightComponent.h"
#include "Player/PlayerLightExposure.h"
#include "Environment/LockerBehaviour.h"
#include "PlayerDetector.h"
#include "Player/PlayerHealth.h"
#include "Enemy/EnemyAttack.h"
#include "UI/RectTransform.h"
#include "UI/Image.h"
#include "UIText.h"
#include "UI/Button.h"
#include "UI/TitleMenuController.h"
#include "FadeBehaviour.h"
#include "TitleRotateStageBehaviour.h"
#include "UI/InteractionCursor.h"
#include "Item/ItemComponent.h"
#include "Item/HealingItem.h"
#include "Item/BottleItem.h"
#include "Item/PlayerInventory.h"
#include "TitleManager.h"
#include "GameManager.h"
 /// <summary>
 /// コンポーネントを登録するマップ
 /// </summary>
std::map<std::string, std::function<Component* (GameObject*)>> ComponentFactory::componentFactories =
{
    { "Transform",      [](GameObject* g) { return (Component*)g->AddComponent<Transform>(); } },
    { "SpriteRenderer", [](GameObject* g) { return (Component*)g->AddComponent<SpriteRenderer>(); } },
    { "MeshRenderer",   [](GameObject* g) { return (Component*)g->AddComponent<MeshRenderer>(); } },
    { "SkeletalMeshRenderer", [](GameObject* g) { return (Component*)g->AddComponent<SkeletalMeshRenderer>(); } },
    { "CameraComponent",   [](GameObject* g) { return (Component*)g->AddComponent<CameraComponent>(); } },
    { "FirstPersonCamera", [](GameObject* g) { return (Component*)g->AddComponent<FirstPersonCamera>(); } },
    { "SceneCameraController", [](GameObject* g) { return (Component*)g->AddComponent<SceneCameraController>(); } },
    { "BoxCollider",   [](GameObject* g) { return (Component*)g->AddComponent<BoxCollider>(); } },
    { "CapsuleCollider", [](GameObject* g) { return (Component*)g->AddComponent<CapsuleCollider>(); } },
    { "GameManager", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<GameManager>()); } },

    { "MeshCollider",  [](GameObject* g) { return (Component*)g->AddComponent<MeshCollider>(); } },
    { "PlayerMover",   [](GameObject* g) { return (Component*)g->AddComponent<PlayerMover>(); } },
    { "PlayerColliderMarker",   [](GameObject* g) { return (Component*)g->AddComponent<PlayerColliderMarker>(); } },
    { "PlayerDetector", [](GameObject* g) { return (Component*)g->AddComponent<PlayerDetector>(); } },
	{ "PlayerHealth", [](GameObject* g) { return (Component*)g->AddComponent<PlayerHealth>(); } },

	{ "PlayerLightExposure", [](GameObject* g) { return (Component*)g->AddComponent<PlayerLightExposure>(); } },

    { "EnemyMover",   [](GameObject* g) { return (Component*)g->AddComponent<EnemyMover>(); } },
    { "EnemyHearing",   [](GameObject* g) { return (Component*)g->AddComponent<EnemyHearing>(); } },

    { "EnemyAIController",   [](GameObject* g) { return (Component*)g->AddComponent<EnemyAIController>(); } },
    { "EnemyAnimator",   [](GameObject* g) { return (Component*)g->AddComponent<EnemyAnimator>(); } },
    { "EnemyVision",   [](GameObject* g) { return (Component*)g->AddComponent<EnemyVision>(); } },
	{ "EnemyAttack",   [](GameObject* g) { return (Component*)g->AddComponent<EnemyAttack>(); } },
    { "NavMeshSurface",   [](GameObject* g) { return (Component*)g->AddComponent<NavMeshSurface>(); } },
    { "NavMeshAgent",   [](GameObject* g) { return (Component*)g->AddComponent<NavMeshAgent>(); } },
    { "LightComponent",   [](GameObject* g) { return (Component*)g->AddComponent<LightComponent>(); } },
	{ "LockerBehaviour", [](GameObject* g) { return (Component*)g->AddComponent<LockerBehaviour>(); } },
	{ "RectTransform", [](GameObject* g) { return (Component*)g->AddComponent<RectTransform>(); } },
	{ "Image", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<Image>()); } },
	{ "UIText", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<UIText>()); } },
	{ "Button", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<Button>()); } },
	{ "TitleMenuController", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<TitleMenuController>()); } },
	{ "FadeBehaviour", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<FadeBehaviour>()); } },
	{ "TitleRotateStageBehaviour", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<TitleRotateStageBehaviour>()); } },
	{ "InteractionCursor", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<InteractionCursor>()); } },
	{ "ItemComponent", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<ItemComponent>()); } },
	{ "HealingItem", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<HealingItem>()); } },
	{ "BottleItem", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<BottleItem>()); } },
	{ "PlayerInventory", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<PlayerInventory>()); } },
    { "TitleManager", [](GameObject* g) { return static_cast<Component*>(g->AddComponent<TitleManager>()); } },

    
 };
