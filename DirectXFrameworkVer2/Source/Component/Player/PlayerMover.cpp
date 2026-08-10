#include "PlayerMover.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include <cmath>
#include <DebugInput.h>

PlayerMover::PlayerMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "PlayerMover";

}

void PlayerMover::Start()
{
	transform = mOwner->GetComponent<Transform>();
  //  SoundManager::GetInstance().PlayBGM(BGM_LABEL::TITLE);

}

void PlayerMover::Update(float deltaTime)
{
    


    if (transform == nullptr)
    {
        return;
    }

    RequestSquat();
    UpdateSquat(deltaTime);


    // InputActionから2軸の移動入力を取得
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(MOVE);

    // プレイヤーの回転行列を作る
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(transform->GetLocalRotation());

    // プレイヤーの正面方向
    Vector3 forward =Vector3::TransformNormal(Vector3::UnitZ,rotationMatrix);

    // プレイヤーの右方向
    Vector3 right =Vector3::TransformNormal(Vector3::UnitX,rotationMatrix);

    // 見上げ・見下ろしをしても地面と平行に移動する
    forward.y = 0.0f;
    right.y = 0.0f;
    if (forward.LengthSquared() > 0.0f)
    {
        forward.Normalize();
    }
    if (right.LengthSquared() > 0.0f)
    {
        right.Normalize();
    }

    Vector3 moveDirection = right * moveInput.x + forward * moveInput.y;

    // 斜め移動が速くならないように正規化
    if (moveDirection.LengthSquared() > 1.0f)
    {
        moveDirection.Normalize();
    }

    if (moveDirection.LengthSquared() <= 0.0f)
    {
        return;
    }

    moveSpeed = isSquat ? squatMoveSpeed : walkSpeed;

    const Vector3 nextPosition = transform->GetLocalPosition() + moveDirection * moveSpeed * deltaTime;

    transform->SetLocalPosition(nextPosition);

}


/**
 * @brief しゃがみオンオフ
 *
 */
void PlayerMover::RequestSquat()
{
    if (isTransitionSquating)return;    //しゃがみ遷移中は入力うけつけない

    // ボタンが押されたら、しゃがみフラグを反転（立ち ⇄ しゃがみ）
    if (InputAction::Triggered(SQUAT))
    {
        //音の設定
        SoundEventA squat;
        squat.position = transform->GetWorldPosition();
        squat.loudness = 100.0f;
        squat.volume = 1.0f;
        squat.seLavel = SE_LABEL::Squat;
        squat.maxDistance = 100.0f;

        SoundEventSystem::GetInstance().Emit(squat);



        isTransitionSquating = true;
        isSquat = !isSquat;
        squatElapsedTime = 0.0f;

        // 今いる位置を補間開始地点として保存
        squatStartHeight = transform->GetLocalPosition().y;

        if (isSquat)
        {
            // 現在位置から下へ移動
            squatTargetHeight = squatStartHeight - squatDownHeight;
        }
        else
        {
            // 現在位置から上へ移動
            squatTargetHeight = squatStartHeight + squatDownHeight;
        }
    }
}

/**
 * @brief しゃがみの
 *
 * @param deltaTime
 */
void PlayerMover::UpdateSquat(float deltaTime)
{
    if (!isTransitionSquating)
    {
        return;
    }

    squatElapsedTime += deltaTime;

    const float progressRate = std::clamp(
        squatElapsedTime / squatDurationTime,
        0.0f,
        1.0f
    );

    Vector3 currentPosition = transform->GetLocalPosition();

    currentPosition.y = std::lerp(
        squatStartHeight,
        squatTargetHeight,
        progressRate
    );

    transform->SetLocalPosition(currentPosition);

    //遷移終了
    if (progressRate >= 1.0f)
    {
        currentPosition.y = squatTargetHeight;      //目標位置に補正
        transform->SetLocalPosition(currentPosition);
        isTransitionSquating = false;
        squatElapsedTime = 0.0f;
    }
}


void PlayerMover::DebugComponent()
{
	ImGui::DragFloat("WalkSpeed", &walkSpeed, 0.1f, 0.0f, 100.0f);

    ImGui::DragFloat("SquatDownHeight", &squatDownHeight, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("SquatMoveSpeed", &squatMoveSpeed, 0.1f, 0.0f, 10.0f);

}


nlohmann::json PlayerMover::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["WalkSpeed"] = walkSpeed;

    //しゃがみ関係
    compJson["SquatMoveSpeed"] = squatMoveSpeed;

    compJson["SquatDownHeight"] = squatDownHeight;

    return compJson;
}

void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
    walkSpeed = compJson.value("WalkSpeed", walkSpeed);


    squatDownHeight = compJson.value("SquatDownHeight", squatDownHeight);
    squatMoveSpeed = compJson.value("SquatMoveSpeed", squatMoveSpeed);

}
