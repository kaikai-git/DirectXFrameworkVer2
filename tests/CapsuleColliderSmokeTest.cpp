#include "CapsuleCollider.h"
#include "BoxCollider.h"
#include "ComponentFactory.h"
#include "SceneManager.h"
#include "Transform.h"
#include "Player/PlayerMover.h"
#include "Physics/KinematicMover.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;
using nlohmann::json;

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
static bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

static void CheckPenetration()
{
    GameObject a, b;
    CapsuleCollider* capsule = a.AddComponent<CapsuleCollider>();
    BoxCollider* box = b.AddComponent<BoxCollider>();
    CapsuleCollider* other = b.AddComponent<CapsuleCollider>();
    capsule->SetRadius(1);
    capsule->SetHeight(4);
    box->SetSize(2, 2, 2);
    other->SetRadius(1);
    other->SetHeight(4);
    const nlohmann::json saved = capsule->SaveComponent();
    auto check = [&](const Collider& target, Matrix firstWorld, Matrix secondWorld, float expected)
    {
        const Physics::PenetrationHit hit = Physics::ComputePenetration(*capsule, firstWorld, target, secondWorld);
        Require(hit.isOverlapping && hit.hitCollider == &target, "Penetration target");
        Require(Near(hit.direction.Length(), 1) && hit.depth > 0, "Penetration unit direction");
        if (expected >= 0) Require(Near(hit.depth, expected), "Penetration depth");
        // 押し出した仮姿勢で再判定し、中心線が箱内に残るケースも検出する。
        Matrix moved = firstWorld;
        moved.Translation(firstWorld.Translation() + hit.direction * (hit.depth + 0.0001f));
        Require(!Physics::ComputePenetration(*capsule, moved, target, secondWorld).isOverlapping,
            "Penetration did not separate shapes");
        moved.Translation(firstWorld.Translation() + hit.direction * hit.depth * 0.99f);
        Require(Physics::ComputePenetration(*capsule, moved, target, secondWorld).isOverlapping,
            "Penetration overshot boundary");
    };
    check(*box, Matrix::CreateTranslation(1.5f,0,0), Matrix::Identity, 0.5f);
    check(*box, Matrix::CreateTranslation(1.5f,0,1.5f), Matrix::Identity, 1-std::sqrt(0.5f));
    check(*box, Matrix::Identity, Matrix::Identity, 2);
    capsule->SetHeight(20);
    check(*box, Matrix::CreateRotationZ(0.7f), Matrix::Identity, -1);
    capsule->SetHeight(4);
    check(*box, Matrix::CreateTranslation(1.5f,0,0), Matrix::CreateRotationY(0.5f), -1);
    check(*other, Matrix::CreateTranslation(1.5f,0,0), Matrix::Identity, 0.5f);
    check(*other, Matrix::Identity, Matrix::Identity, 2);
    check(*other, Matrix::CreateRotationZ(DirectX::XM_PIDIV2), Matrix::Identity, 2);
    capsule->SetHeight(2);
    other->SetHeight(2);
    check(*other, Matrix::Identity, Matrix::Identity, 2);
    check(*box, Matrix::CreateScale(2), Matrix::Identity, 3);
    capsule->SetHeight(4);
    capsule->SetRuntimeHeight(2);
    check(*box, Matrix::CreateTranslation(1.5f,0,0), Matrix::Identity, 0.5f);
    Require(capsule->SaveComponent() == saved, "Penetration modified collider settings");
    Require(a.GetComponent<Transform>()->GetWorldPosition() == Vector3::Zero,
        "Penetration modified transform");
    const Physics::PenetrationHit touching = Physics::ComputePenetration(*capsule, Matrix::CreateTranslation(2,0,0), *box, Matrix::Identity);
    Require(!touching.isOverlapping && touching.depth == 0 && touching.direction == Vector3::Zero && !touching.hitCollider,
        "Touching must return empty result");
    Require(!Physics::ComputePenetration(*capsule, Matrix::CreateTranslation(10,0,0), *box, Matrix::Identity).isOverlapping,
        "Separated shapes");
    const Physics::PenetrationHit reverse = Physics::ComputePenetration(*box, Matrix::Identity, *capsule, Matrix::CreateTranslation(1.5f,0,0));
    Require(reverse.isOverlapping && reverse.direction.x < -0.99f && Near(reverse.depth, 0.5f), "Reverse box order");
    Require(!Physics::ComputePenetration(*capsule, Matrix::Identity, *capsule, Matrix::Identity).isOverlapping, "Self pair");
    std::cout << "PASS: penetration depths, separation, containment, rotation, scale, spheres, crouch, reverse order, no mutation\n";
}

int main()
{
    try
    {
        CheckPenetration();
        GameObject object;
        CapsuleCollider* capsule = dynamic_cast<CapsuleCollider*>(ComponentFactory::sComponentFactories.at("CapsuleCollider")(&object));
        Require(capsule != nullptr, "Factory registration");
        capsule->LoadComponent({{"Radius", 0.75f}, {"Height", 10.0f},
            {"Center", {{"x", 0.0f}, {"y", -1.45f}, {"z", 0.0f}}}, {"DrawCollider", false}});
        const json configured = capsule->SaveComponent();
        const Physics::Capsule standing = capsule->GetWorldCapsule();
        Require(Near(standing.bottom.y - standing.radius, -6.45f), "Standing bottom");
        Require(Near(standing.top.y + standing.radius, 3.55f), "Standing top");
        capsule->SetRuntimeHeight(1.5f);
        const Physics::Capsule crouching = capsule->GetWorldCapsule();
        Require(crouching.top == crouching.bottom, "Minimum height must be a sphere");
        Require(Near(crouching.bottom.y - crouching.radius, -6.45f), "Crouching moved feet");
        Require(capsule->SaveComponent() == configured, "Runtime pose leaked into JSON");
        capsule->LoadComponent(configured);
        Require(capsule->SaveComponent() == configured, "JSON round trip");
        Require(capsule->GetWorldCapsule().top == standing.top, "Load did not clear runtime pose");

        capsule->SetCenter(0, 0, 0);
        capsule->SetRadius(1);
        capsule->SetHeight(4);
        float distance = -1;
        Require(capsule->Raycast({Vector3(3,0,0), Vector3(-2,0,0), 10}, distance) && Near(distance, 2), "Side ray / nonunit direction");
        Require(capsule->Raycast({Vector3(0,5,0), -Vector3::Up, 10}, distance) && Near(distance, 3), "Axial cap ray");
        Require(capsule->Raycast({Vector3::Zero, Vector3::UnitX, 10}, distance) && Near(distance, 0), "Ray starts inside");
        Require(!capsule->Raycast({Vector3(3,0,0), -Vector3::UnitX, 1}, distance), "Ray range");
        Require(!capsule->Raycast({Vector3(3,0,0), Vector3::Zero, 10}, distance), "Zero direction");
        Require(!capsule->Raycast({Vector3(3,4,0), -Vector3::UnitX, 10}, distance), "Ray misses");
        Transform* transform = object.GetComponent<Transform>();
        transform->SetWorldPosition(Vector3(10,0,0));
        Require(capsule->Raycast({Vector3(13,0,0), -Vector3::UnitX, 10}, distance) && Near(distance, 2), "World translation ray");
        const Matrix world = Matrix::CreateScale(2.0f) * Matrix::CreateRotationZ(DirectX::XM_PIDIV2) * Matrix::CreateTranslation(10,0,0);
        const Physics::Capsule rotated = capsule->GetWorldCapsule(world);
        Require(Near(rotated.radius, 2) && Near(rotated.bottom.x, 12) && Near(rotated.top.x, 8), "Rotation and scale");
        capsule->SetHeight(0);
        Require(Near(capsule->GetHeight(), 2), "Height clamp");
        Require(capsule->Raycast({Vector3(10,5,0), -Vector3::Up, 10}, distance) && Near(distance, 4), "Sphere ray");
        capsule->SetRadius(-1);
        Require(Near(capsule->GetRadius(), 0), "Negative radius clamp");

        GameObject legacy;
        const json mover = {{"Type", "PlayerMover"}, {"CollisionRadius", 0.75f},
            {"StandingHeight", 10.0f}, {"CollisionCenterOffsetY", -1.45f}, {"CrouchingHeight", 1.5f}};
        const json explicitCapsule = {{"Type", "CapsuleCollider"}, {"Radius", 0.75f}, {"Height", 10.0f},
            {"Center", {{"x", 0.0f}, {"y", -1.45f}, {"z", 0.0f}}}, {"DrawCollider", false}};
        legacy.LoadGameObject({{"Components", json::array({mover, explicitCapsule})}});
        CapsuleCollider* loadedCapsule = legacy.GetComponent<CapsuleCollider>();
        Require(loadedCapsule && Near(loadedCapsule->GetHeight(), 10), "Explicit capsule loading");
        legacy.GetComponent<PlayerMover>()->StartRuntime();
        Require(Near(loadedCapsule->GetWorldCapsule().bottom.y - 0.75f, -6.45f), "PlayerMover integration");
        const json saved = legacy.SaveGameObject();
        GameObject reloaded;
        reloaded.LoadGameObject(saved);
        int count = 0;
        for (const std::unique_ptr<Component>& component : reloaded.mComponents)
            if (dynamic_cast<CapsuleCollider*>(component.get())) ++count;
        Require(count == 1, "Duplicate capsule after migration and reload");
        Require(reloaded.GetComponent<CapsuleCollider>()->SaveComponent() == loadedCapsule->SaveComponent(), "Capsule round trip");

        // Jsonディレクトリに依存せず、描画リソースを作成しない空のシーンで
        // 実行できるよう、リポジトリルートからDebugSceneを使用する。
        SceneManager& manager = SceneManager::GetInstance();
        manager.RequestChangeScene(SceneName::DebugScene);
        manager.ApplyPendingSceneChange();
        Scene* scene = manager.GetCurrentScene();
        Require(scene && scene->GetRawCurrentSceneGameObjects().empty(), "Run test from repository root");
        auto targetObject = std::make_unique<GameObject>();
        GameObject* target = targetObject.get();
        target->GetComponent<Transform>()->SetWorldPosition(Vector3(5,0,0));
        CapsuleCollider* targetCapsule = target->AddComponent<CapsuleCollider>();
        targetCapsule->SetRadius(1);
        targetCapsule->SetHeight(4);
        scene->Instantiate(std::move(targetObject));
        StepRuntime(scene, 0);
        Physics::Capsule moving{Vector3(0,-1,0), Vector3(0,1,0), 1};
        Physics::SweepHit hit = Physics::CapsuleCast(moving, Vector3(10,0,0));
        Require(hit.isHit && hit.hitCollider == targetCapsule && std::fabs(hit.distance - 3) < 0.002f && hit.normal.x < -0.99f, "Capsule cast target");
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0), target).isHit, "Self exclusion");
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0), nullptr, 0).isHit, "Layer filtering");
        targetCapsule->SetEnabled(false);
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0)).isHit, "Disabled collider filtering");
        targetCapsule->SetEnabled(true);
        target->SetActive(false);
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0)).isHit, "Inactive object filtering");
        target->SetActive(true);
        GameObject probe;
        CapsuleCollider* probeCapsule = probe.AddComponent<CapsuleCollider>();
        probeCapsule->SetRadius(1);
        probeCapsule->SetHeight(4);
        Require(Physics::SweepCollider(*probeCapsule, Matrix::Identity, Vector3(10,0,0)).isHit, "Generic capsule sweep");
        Require(Physics::OverlapCollider(*probeCapsule, Matrix::CreateTranslation(5,0,0)).isHit, "Generic capsule overlap");
        BoxCollider* probeBox = probe.AddComponent<BoxCollider>();
        Require(Physics::OverlapCollider(*probeBox, Matrix::CreateTranslation(5,0,0)).isHit, "Box against capsule");
        Require(Physics::Raycast({Vector3::Zero, Vector3::UnitX, 10}).hitObject == target, "Generic raycast target");
        const Physics::MoveResult selfMove = KinematicMover::Move(*targetCapsule,
            target->GetComponent<Transform>()->GetWorldMatrix(), Vector3::UnitX);
        Require(!selfMove.isHit && selfMove.actualMove == Vector3::UnitX,
            "Default owner must exclude moving collider from sweep");

        targetCapsule->SetEnabled(false);
        auto wallObject = std::make_unique<GameObject>();
        Transform* wallTransform = wallObject->GetComponent<Transform>();
        wallTransform->SetWorldPosition(Vector3(5,0,0));
        BoxCollider* wall = wallObject->AddComponent<BoxCollider>();
        wall->SetSize(2,20,40);
        scene->Instantiate(std::move(wallObject));
        auto secondWallObject = std::make_unique<GameObject>();
        secondWallObject->GetComponent<Transform>()->SetWorldPosition(Vector3(0,0,5));
        BoxCollider* secondWall = secondWallObject->AddComponent<BoxCollider>();
        secondWall->SetSize(40,20,2);
        secondWall->SetEnabled(false);
        scene->Instantiate(std::move(secondWallObject));
        StepRuntime(scene, 0);

        GameObject player;
        CapsuleCollider* playerCapsule = player.AddComponent<CapsuleCollider>();
        playerCapsule->SetRadius(1);
        playerCapsule->SetHeight(4);
        PlayerMover* playerMover = player.AddComponent<PlayerMover>();
        playerMover->StartRuntime();
        const Matrix initialWorld = player.GetComponent<Transform>()->GetWorldMatrix();
        const nlohmann::json originalSettings = playerCapsule->SaveComponent();
        auto resolve = [&](Vector3 position, Vector3 movement)
        {
            const Vector3 result = playerMover->ResolveCollision(position, movement);
            Matrix virtualWorld = initialWorld;
            virtualWorld.Translation(position);
            const Physics::MoveResult physicsResult = KinematicMover::Move(*playerCapsule, virtualWorld, movement);
            Require(physicsResult.isSupported && (physicsResult.position-result).Length() < 0.0001f,
                "Physics and PlayerMover results differ");
            Require((physicsResult.actualMove-(result-position)).Length() < 0.0001f,
                "MoveResult actualMove must include penetration correction");
            Require(player.GetComponent<Transform>()->GetWorldMatrix() == initialWorld,
                "ResolveCollision modified real transform");
            Require(playerCapsule->SaveComponent() == originalSettings, "ResolveCollision modified capsule");
            return result;
        };
        Vector3 result = resolve(Vector3::Zero, Vector3(1,0,2));
        Require((result - Vector3(1,0,2)).Length() < 0.001f, "Unobstructed movement");
        result = resolve(Vector3::Zero, Vector3(10,0,0));
        Require(std::fabs(result.x - 2.95f) < 0.003f && Near(result.y,0), "Wall stop with skin");
        result = resolve(Vector3::Zero, Vector3(8,0,8));
        Require(result.x < 3 && result.x > 2.9f && std::fabs(result.z-8) < 0.003f && Near(result.y,0), "Wall slide");
        secondWall->SetEnabled(true);
        const Physics::MoveResult masked = KinematicMover::Move(*playerCapsule, Matrix::CreateTranslation(3.5f,0,3.5f),
            Vector3(8,0,8), &player, 0);
        Require(masked.isSupported && !masked.isHit && (masked.position-Vector3(11.5f,0,11.5f)).Length() < 0.001f,
            "Layer mask must filter both penetration and sweep");
        const Physics::MoveResult blocked = KinematicMover::Move(*playerCapsule, Matrix::Identity, Vector3(8,0,8));
        Require(blocked.isHit, "Sweep must set MoveResult isHit");
        const Physics::MoveResult corrected = KinematicMover::Move(*playerCapsule, Matrix::CreateTranslation(3.5f,0,3.5f), Vector3::Zero);
        Require(corrected.isHit && corrected.actualMove.LengthSquared() > 0, "Penetration must set MoveResult isHit");
        const Physics::MoveResult unsupported = KinematicMover::Move(*wall, Matrix::Identity, Vector3::UnitX);
        Require(!unsupported.isSupported && !unsupported.isHit && unsupported.actualMove == Vector3::Zero,
            "Unsupported moving collider must be explicit");
        result = resolve(Vector3::Zero, Vector3(8,0,8));
        Require(result.x < 3 && result.x > 2.9f && result.z < 3 && result.z > 2.9f, "Two wall corner");
        result = resolve(Vector3(3.5f,0,3.5f), Vector3::Zero);
        Require(result.x < 3 && result.z < 3 && Near(result.y,0), "Multiple initial penetrations without input");
        secondWall->SetEnabled(false);
        result = resolve(Vector3(3.5f,0,0), Vector3(-1,0,0));
        Require(std::fabs(result.x-1.95f) < 0.003f, "Depenetration then outward movement");
        result = resolve(Vector3(3,0,0), Vector3(0,0,2));
        Require(std::fabs(result.z-2) < 0.003f && Near(result.x,3), "Tangent contact movement");

        wall->SetEnabled(false);
        targetCapsule->SetEnabled(true);
        result = resolve(Vector3::Zero, Vector3(10,0,0));
        Require(std::fabs(result.x-2.95f) < 0.003f, "Capsule target movement");
        result = resolve(Vector3(3.5f,0,0), Vector3::Zero);
        Require(std::fabs(result.x-2.95f) < 0.003f, "Capsule target penetration");
        targetCapsule->SetEnabled(false);
        wall->SetEnabled(true);
        wallTransform->SetWorldPosition(Vector3(0,2,5));
        wall->SetSize(20,1,2);
        result = resolve(Vector3::Zero, Vector3(0,0,10));
        Require(result.z < 4 && Near(result.y,0), "Standing capsule blocked without climbing");
        playerCapsule->SetRuntimeHeight(2);
        result = resolve(Vector3::Zero, Vector3(0,0,10));
        Require(std::fabs(result.z-10) < 0.003f && Near(result.y,0), "Crouched capsule passes opening");
        playerMover->LoadComponent({{"CollisionSkinWidth", 0.2f}});
        Require(Near(playerMover->SaveComponent()["CollisionSkinWidth"].get<float>(),0.2f), "Skin JSON round trip");
        playerMover->LoadComponent({{"CollisionSkinWidth", -1.0f}});
        Require(Near(playerMover->SaveComponent()["CollisionSkinWidth"].get<float>(),0), "Negative skin clamp");

        wall->SetEnabled(false);
        playerMover->LoadComponent({{"CollisionSkinWidth", 0.05f}});
        playerCapsule->SetRuntimeHeight(4);
        auto carpetObject = std::make_unique<GameObject>();
        carpetObject->GetComponent<Transform>()->SetWorldPosition(Vector3(0,-2.002f,0));
        BoxCollider* carpet = carpetObject->AddComponent<BoxCollider>();
        carpet->SetSize(20,0.01f,20);
        scene->Instantiate(std::move(carpetObject));
        StepRuntime(scene, 0);
        Vector3 carpetPosition = Vector3::Zero;
        float previousCarpetY = 0.0f;
        for (int frame = 0; frame < 6; ++frame)
        {
            Matrix carpetWorld = initialWorld;
            carpetWorld.Translation(carpetPosition);
            const Physics::MoveResult carpetMove = KinematicMover::Move(*playerCapsule, carpetWorld,
                Vector3(0.25f,0,0), &player);
            if (frame > 0)
            {
                Require(std::fabs(carpetMove.position.y - previousCarpetY) < 0.0001f,
                    "Thin carpet must not cause frame-to-frame vertical jitter");
            }
            carpetPosition = carpetMove.position;
            previousCarpetY = carpetPosition.y;
        }
        std::cout << "PASS: PlayerMover movement, skin, slide, corner, penetration, crouch, no mutation\n";
        manager.Uninit();
        std::cout << "CapsuleCollider smoke tests passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
