#include "Player/PlayerMover.h"
#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"
#include "InputAction.h"
#include "SceneManager.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include "RuntimeTestSupport.h"

namespace
{
    bool squatRequested = false;

    void Require(bool condition, const char* message)
    {
        if (!condition) throw std::runtime_error(message);
    }

    bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

    /**
     * @brief 実機のキー状態に依存せず、実際の姿勢遷移処理へ一回のしゃがみ入力を渡す
     * @param mover 検証対象のプレイヤー移動コンポーネント
     * @param elapsed 入力後に進める遷移時間
     */
    void ToggleSquat(PlayerMover& mover, float elapsed = 1.0f)
    {
        squatRequested = true;
        mover.RequestSquat();
        squatRequested = false;
        mover.UpdateSquat(elapsed);
    }

    /**
     * @brief 床や天井を実際のシーン走査で検出できるよう、箱をシーンへ登録する
     * @param scene 登録先のシーン
     * @param position 箱の中心位置
     * @param size 箱の全幅
     * @return 登録したコライダー
     */
    BoxCollider* AddBox(Scene& scene, const Vector3& position, const Vector3& size)
    {
        auto object = std::make_unique<GameObject>();
        object->GetComponent<Transform>()->SetWorldPosition(position);
        BoxCollider* box = object->AddComponent<BoxCollider>();
        box->SetSize(size.x, size.y, size.z);
        scene.Instantiate(std::move(object));
        return box;
    }
}

// OS入力だけを置き換え、PlayerMoverとPhysicsはアプリケーションと同じオブジェクトを使う。
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap) {}
bool InputAction::Triggered(Action action) { return action == Action::Squat && squatRequested; }
bool InputAction::Pressed(Action) { return false; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return {0.0f, 0.0f}; }

/**
 * @brief 頭上の障害物による立ち上がり制限を、カメラと実際の衝突形状で検証する
 * @return すべての検証が成功した場合は0、それ以外は1
 */
int main()
{
    try
    {
        SceneManager& manager = SceneManager::GetInstance();
        manager.RequestChangeScene(SceneName::DebugScene);
        manager.ApplyPendingSceneChange();
        Scene* scene = manager.GetCurrentScene();
        Require(scene && scene->GetRawCurrentSceneGameObjects().empty(), "Run from repository root");

        auto cameraObject = std::make_unique<GameObject>();
        GameObject* camera = cameraObject.get();
        Transform* cameraTransform = camera->GetComponent<Transform>();
        scene->Instantiate(std::move(cameraObject));
        auto playerObject = std::make_unique<GameObject>();
        GameObject* player = playerObject.get();
        CapsuleCollider* capsule = player->AddComponent<CapsuleCollider>();
        capsule->SetRadius(0.5f);
        capsule->SetHeight(4.0f);
        scene->Instantiate(std::move(playerObject));

        AddBox(*scene, Vector3(0,-2.5f,0), Vector3(40,1,40));
        BoxCollider* ceiling = AddBox(*scene, Vector3(0,1,0), Vector3(4,1,4));
        BoxCollider* sideWall = AddBox(*scene, Vector3(1.5f,0,0), Vector3(2,20,20));
        ceiling->SetEnabled(false);
        sideWall->SetEnabled(false);
        StepRuntime(scene, 0.0f);

        // シーン登録後に追加し、テストが明示的に進める姿勢遷移だけを実行する。
        PlayerMover* mover = player->AddComponent<PlayerMover>();
        mover->LoadComponent({{"standingHeight", 2.0f}, {"squatHeight", -1.0f},
            {"standingCollisionHeight", 4.0f}, {"squattingCollisionHeight", 1.0f},
            {"PlayerCamera", camera->GetUUID()}});
        mover->StartRuntime();
        const nlohmann::json saved = capsule->SaveComponent();
        Transform* playerTransform = player->GetComponent<Transform>();

        ToggleSquat(*mover);
        Require(Near(capsule->GetWorldCapsule().top.y + 0.5f, -1.0f), "Crouch height");
        Require(Near(cameraTransform->GetLocalPosition().y, -1.0f), "Crouch camera");
        ceiling->SetEnabled(true);
        for (int attempt = 0; attempt < 3; ++attempt)
            ToggleSquat(*mover);
        Require(Near(capsule->GetWorldCapsule().top.y + 0.5f, -1.0f), "Ceiling must block standing");
        Require(Near(cameraTransform->GetLocalPosition().y, -1.0f), "Blocked camera must stay crouched");
        Require(Near(capsule->GetWorldCapsule().bottom.y - 0.5f, -2.0f), "Feet must not move");

        playerTransform->SetWorldPosition(Vector3(0,0,5));
        ToggleSquat(*mover);
        Require(Near(capsule->GetWorldCapsule().top.y + 0.5f, 2.0f), "Standing after leaving ceiling");
        Require(Near(cameraTransform->GetLocalPosition().y, 2.0f), "Standing camera");
        ToggleSquat(*mover);
        playerTransform->SetWorldPosition(Vector3::Zero);

        // 中心線の真上にない張り出しも、頭部の半径まで含めて検出する。
        Transform* ceilingTransform = ceiling->GetOwner()->GetComponent<Transform>();
        ceilingTransform->SetWorldPosition(Vector3(0.45f,1,0));
        ceiling->SetSize(0.2f,1,4);
        ToggleSquat(*mover);
        Require(Near(cameraTransform->GetLocalPosition().y, -1.0f), "Off-center overhang");

        ceiling->SetEnabled(false);
        sideWall->SetEnabled(true);
        ToggleSquat(*mover);
        Require(Near(cameraTransform->GetLocalPosition().y, 2.0f), "Floor and tangent wall must allow standing");
        ToggleSquat(*mover);
        sideWall->SetEnabled(false);

        ToggleSquat(*mover, 0.1f);
        const float intermediateCamera = cameraTransform->GetLocalPosition().y;
        Require(intermediateCamera > -1.0f && intermediateCamera < 2.0f, "Rising transition");
        ceilingTransform->SetWorldPosition(Vector3(0,1,0));
        ceiling->SetSize(4,1,4);
        ceiling->SetEnabled(true);
        mover->UpdateSquat(0.05f);
        Require(cameraTransform->GetLocalPosition().y < intermediateCamera, "Interrupted rise must reverse");
        mover->UpdateSquat(1.0f);
        Require(Near(cameraTransform->GetLocalPosition().y, -1.0f), "Interrupted rise returns to crouch");
        Require(Near(capsule->GetWorldCapsule().top.y + 0.5f, -1.0f), "Interrupted capsule height");

        ceiling->GetOwner()->SetActive(false);
        ToggleSquat(*mover);
        Require(Near(cameraTransform->GetLocalPosition().y, 2.0f), "Inactive ceiling must not block");
        Require(capsule->SaveComponent() == saved, "Runtime queries must not change saved collider settings");
        Require(playerTransform->GetWorldPosition() == Vector3::Zero, "Posture must not move the player");
        manager.Uninit();
        std::cout << "PASS: ceiling, repeated input, floor, tangent wall, self exclusion, overhang, clearance recovery, interrupted rise, disabled/inactive ceiling, camera and feet\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
