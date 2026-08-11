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
    UpdateMoveState();
    //DebugPlaySameSE();
    UpdateMove(deltaTime);

   
}

void PlayerMover::UpdateMove(float deltaTime)
{
    // InputActionから2軸の移動入力を取得
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(MOVE);

    // プレイヤーの回転行列を作る
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(transform->GetLocalRotation());

    // プレイヤーの正面方向
    Vector3 forward = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);

    // プレイヤーの右方向
    Vector3 right = Vector3::TransformNormal(Vector3::UnitX, rotationMatrix);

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

    //移動量してない場合
    if (moveDirection.LengthSquared() <= 0.0f)
    {
        mFootstepTimer = 0; //ちょんちょん移動防止
        return;
    }

    const Vector3 nextPosition = transform->GetLocalPosition() + moveDirection * currentMoveSpeed * deltaTime;

    transform->SetLocalPosition(nextPosition);

    mFootstepTimer -= deltaTime;
    if (mFootstepTimer > 0.0f) 
    {
        return;
    }


    //足音を鳴らす
    SoundEmitRequest walkSound{};
    walkSound.position = transform->GetWorldPosition();
    walkSound.seLabel = SE_LABEL::WALK;
    walkSound.source = mOwner;
    SoundEventSystem::GetInstance().Emit(walkSound);

    mFootstepTimer = currentFootstepInterval;     //初期化してもどす
}


/**
 * @brief 同じSEを同一フレームに複数回再生するデバッグ処理
 */
void PlayerMover::DebugPlaySameSE()
{
    if (DebugInput::GetKeyTrigger(VK_P))
    {
        SoundEmitRequest firstSound{};
        firstSound.position = transform->GetWorldPosition();
        firstSound.seLabel = SE_LABEL::Squat;
        firstSound.volumeMultiplier = 1.0f;
        firstSound.source = mOwner;
        SoundEventSystem::GetInstance().Emit(firstSound);

    }

    if (DebugInput::GetKeyTrigger(VK_O))
    {
        SoundEmitRequest secondSound{};
        secondSound.position = transform->GetWorldPosition();
        secondSound.seLabel = SE_LABEL::Squat;
        secondSound.volumeMultiplier = 0.8f;
        secondSound.source = mOwner;
        SoundEventSystem::GetInstance().Emit(secondSound);

    }

}

/**
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 */
void PlayerMover::UpdateMoveState()
{
    //しゃがみ中はダッシュ入力よりもしゃがみ歩きを優先する
    if (isSquat)
    {
        currentMoveState = PlayerMoveState::SQUAT_WALK;
    }
    else if (InputAction::Pressed(DASH))
    {
        currentMoveState = PlayerMoveState::DASH;
    }
    else
    {
        currentMoveState = PlayerMoveState::WALK;
    }

    switch (currentMoveState)
    {
    case PlayerMoveState::WALK:
        currentMoveSpeed = walkMoveSpeed;
        currentFootstepInterval = mFootstepWalkInterval;
        break;

    case PlayerMoveState::DASH:
        currentMoveSpeed = dashMoveSpeed;
        currentFootstepInterval = mFootstepDashInterval;

        break;

    case PlayerMoveState::SQUAT_WALK:
        currentMoveSpeed = squatMoveSpeed;
        currentFootstepInterval = mSquatWalkInterval;

        break;

    default:
        currentMoveState = PlayerMoveState::WALK;
        currentMoveSpeed = walkMoveSpeed;
        currentFootstepInterval = mFootstepWalkInterval;

        break;
    }
}

void PlayerMover::EmitFootstep(float deltaTime)
{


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
        SoundEmitRequest squat;
        squat.position = transform->GetWorldPosition();
        squat.seLabel = SE_LABEL::Squat;
        squat.source = mOwner;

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
	ImGui::DragFloat("WalkMoveSpeed", &walkMoveSpeed, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat("DashMoveSpeed", &dashMoveSpeed, 0.1f, 0.0f, 100.0f);

    ImGui::DragFloat("SquatDownHeight", &squatDownHeight, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("SquatMoveSpeed", &squatMoveSpeed, 0.1f, 0.0f, 10.0f);

}


nlohmann::json PlayerMover::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["WalkMoveSpeed"] = walkMoveSpeed;
    compJson["DashMoveSpeed"] = dashMoveSpeed;

    //しゃがみ関係
    compJson["SquatMoveSpeed"] = squatMoveSpeed;

    compJson["SquatDownHeight"] = squatDownHeight;

    return compJson;
}



void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
    //旧シーンデータのWalkSpeedも読み込めるようにする
    walkMoveSpeed = compJson.value(
        "WalkMoveSpeed",
        compJson.value("WalkSpeed", walkMoveSpeed));
    dashMoveSpeed = compJson.value("DashMoveSpeed", dashMoveSpeed);


    squatDownHeight = compJson.value("SquatDownHeight", squatDownHeight);
    squatMoveSpeed = compJson.value("SquatMoveSpeed", squatMoveSpeed);

}
