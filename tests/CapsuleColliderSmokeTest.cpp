#include "CapsuleCollider.h"
#include "BoxCollider.h"
#include "ComponentFactory.h"
#include "Transform.h"
#include "Player/PlayerMover.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace DirectX::SimpleMath;
using nlohmann::json;

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
static bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

int main()
{
    try
    {
        GameObject object;
        auto* capsule = dynamic_cast<CapsuleCollider*>(ComponentFactory::componentFactories.at("CapsuleCollider")(&object));
        Require(capsule != nullptr, "Factory registration");
        capsule->LoadComponent({{"Radius", 0.75f}, {"Height", 10.0f},
            {"Center", {{"x", 0.0f}, {"y", -1.45f}, {"z", 0.0f}}}, {"DrawCollider", false}});
        const json configured = capsule->SaveComponent();
        const auto standing = capsule->GetWorldCapsule();
        Require(Near(standing.bottom.y - standing.radius, -6.45f), "Standing bottom");
        Require(Near(standing.top.y + standing.radius, 3.55f), "Standing top");
        capsule->SetRuntimeHeight(1.5f);
        const auto crouching = capsule->GetWorldCapsule();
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
        auto* transform = object.GetComponent<Transform>();
        transform->SetWorldPosition(Vector3(10,0,0));
        Require(capsule->Raycast({Vector3(13,0,0), -Vector3::UnitX, 10}, distance) && Near(distance, 2), "World translation ray");
        const Matrix world = Matrix::CreateScale(2.0f) * Matrix::CreateRotationZ(DirectX::XM_PIDIV2) * Matrix::CreateTranslation(10,0,0);
        const auto rotated = capsule->GetWorldCapsule(world);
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
        auto* loadedCapsule = legacy.GetComponent<CapsuleCollider>();
        Require(loadedCapsule && Near(loadedCapsule->GetHeight(), 10), "Explicit capsule loading");
        legacy.GetComponent<PlayerMover>()->Start();
        Require(Near(loadedCapsule->GetWorldCapsule().bottom.y - 0.75f, -6.45f), "PlayerMover integration");
        const json saved = legacy.SaveGameObject();
        GameObject reloaded;
        reloaded.LoadGameObject(saved);
        int count = 0;
        for (const auto& component : reloaded.components)
            if (dynamic_cast<CapsuleCollider*>(component.get())) ++count;
        Require(count == 1, "Duplicate capsule after migration and reload");
        Require(reloaded.GetComponent<CapsuleCollider>()->SaveComponent() == loadedCapsule->SaveComponent(), "Capsule round trip");

        // Jsonディレクトリに依存せず、描画リソースを作成しない空のシーンで
        // 実行できるよう、リポジトリルートからTestScene2を使用する。
        auto& manager = SceneManager::GetInstance();
        manager.RequestChangeScene(TEST2);
        manager.ApplyPendingSceneChange();
        Scene* scene = manager.GetCurrentScene();
        Require(scene && scene->GetRawCurrentSceneGameObjects().empty(), "Run test from repository root");
        auto targetObject = std::make_unique<GameObject>();
        GameObject* target = targetObject.get();
        target->GetComponent<Transform>()->SetWorldPosition(Vector3(5,0,0));
        auto* targetCapsule = target->AddComponent<CapsuleCollider>();
        targetCapsule->SetRadius(1);
        targetCapsule->SetHeight(4);
        scene->Instantiate(std::move(targetObject));
        scene->Update(0);
        Physics::Capsule moving{Vector3(0,-1,0), Vector3(0,1,0), 1};
        auto hit = Physics::CapsuleCast(moving, Vector3(10,0,0));
        Require(hit.isHit && hit.hitCollider == targetCapsule && std::fabs(hit.distance - 3) < 0.002f && hit.normal.x < -0.99f, "Capsule cast target");
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0), target).isHit, "Self exclusion");
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0), nullptr, 0).isHit, "Layer filtering");
        targetCapsule->SetEnable(false);
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0)).isHit, "Disabled collider filtering");
        targetCapsule->SetEnable(true);
        target->SetActive(false);
        Require(!Physics::CapsuleCast(moving, Vector3(10,0,0)).isHit, "Inactive object filtering");
        target->SetActive(true);
        GameObject probe;
        auto* probeCapsule = probe.AddComponent<CapsuleCollider>();
        probeCapsule->SetRadius(1);
        probeCapsule->SetHeight(4);
        Require(Physics::SweepCollider(*probeCapsule, Matrix::Identity, Vector3(10,0,0)).isHit, "Generic capsule sweep");
        Require(Physics::OverlapCollider(*probeCapsule, Matrix::CreateTranslation(5,0,0)).isHit, "Generic capsule overlap");
        auto* probeBox = probe.AddComponent<BoxCollider>();
        Require(Physics::OverlapCollider(*probeBox, Matrix::CreateTranslation(5,0,0)).isHit, "Box against capsule");
        Require(Physics::Raycast({Vector3::Zero, Vector3::UnitX, 10}).hitObject == target, "Generic raycast target");
        manager.Shutdown();
        std::cout << "CapsuleCollider smoke tests passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
