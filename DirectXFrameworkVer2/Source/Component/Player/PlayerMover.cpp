#include "PlayerMover.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include <algorithm>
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
	if (!GetEnable())return;

    if (currentMoveState == PlayerMoveState::NONE)return;


    if (transform == nullptr)
    {
        return;
    }


    RequestSquat();
    UpdateSquat(deltaTime);
    UpdateMoveState();
    //DebugPlaySameSE();
    UpdateMove(deltaTime);
    UpdateFootStepSE(deltaTime);     //足音を鳴らす
   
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
        mFootstepTimer = currentFootstepInterval; //ちょんちょん移動なら足音ならない
    }

    const Vector3 currentPosition = transform->GetWorldPosition();
    const Vector3 requestedMove = moveDirection * currentMoveSpeed * deltaTime;     //当たり判定を考慮しない場合の移動量
    Vector3 nextPosition;
    if (mUseCollision)
    {
        nextPosition = ResolveCollision(currentPosition,requestedMove);
    }
    else
    {
        nextPosition = currentPosition + requestedMove;
    }
    transform->SetWorldPosition(nextPosition);

    //入力していても壁に阻まれて実際には動いていない場合、足音を発生させない。
    if ((nextPosition - currentPosition).LengthSquared() <= 0.000001f)
    {
        mFootstepTimer = currentFootstepInterval;
    }
}


/**
 * @brief 要求された移動量をX方向とZ方向に分けて、移動可能な座標を求める
 *
 * @param currentPosition
 * @param displacement
 * @return 
 */
DirectX::SimpleMath::Vector3 PlayerMover::ResolveCollision(
    const DirectX::SimpleMath::Vector3& currentPosition,
    const DirectX::SimpleMath::Vector3& displacement) const
{
    Vector3 resolvedPosition = currentPosition;

    //軸ごとに移動することで、片方が壁に阻まれてももう片方の移動を残す。
    auto moveAlongAxis = [&](const Vector3& axisMove)
    {
        const float requestedDistance = axisMove.Length();
        if (requestedDistance <= 0.000001f)
        {
            return;
        }

        const Vector3 direction = axisMove / requestedDistance;
        const float allowedDistance = GetAllowedMoveDistance(
            resolvedPosition,
            direction,
            requestedDistance);

        resolvedPosition += direction * allowedDistance;
    };

    const Vector3 moveX(displacement.x, 0.0f, 0.0f);
    const Vector3 moveZ(0.0f, 0.0f, displacement.z);

    //移動量が大きい軸を先に処理し、斜め移動時の偏りを抑える。
    if (std::fabs(displacement.x) >= std::fabs(displacement.z))
    {
        moveAlongAxis(moveX);
        moveAlongAxis(moveZ);
    }
    else
    {
        moveAlongAxis(moveZ);
        moveAlongAxis(moveX);
    }

    return resolvedPosition;
}

float PlayerMover::GetAllowedMoveDistance(
    const DirectX::SimpleMath::Vector3& currentPosition,
    const DirectX::SimpleMath::Vector3& direction,
    float requestedDistance) const
{
    if (!mOwner || requestedDistance <= 0.0f)
    {
        return 0.0f;
    }

    const float radius = (std::max)(mCollisionRadius, 0.0f);
    const float height = (std::max)(mCollisionHeight, radius * 2.0f);
    const float skinWidth = (std::max)(mCollisionSkinWidth, 0.0f);
    const float halfHeight = height * 0.5f;
    const float verticalExtent = (std::max)(halfHeight - radius, 0.0f);

    //進行方向に対して横向きとなるベクトル。身体の左右からもレイを飛ばす。
    const Vector3 lateralDirection(-direction.z, 0.0f, direction.x);
    constexpr int HeightSampleCount = 3;
    constexpr int LateralSampleCount = 3;
    float allowedDistance = requestedDistance;

    for (int heightIndex = 0; heightIndex < HeightSampleCount; ++heightIndex)
    {
        const float heightRate = static_cast<float>(heightIndex) /
            static_cast<float>(HeightSampleCount - 1);
        const float heightOffset = mCollisionCenterOffsetY +
            std::lerp(-verticalExtent, verticalExtent, heightRate);

        for (int lateralIndex = 0; lateralIndex < LateralSampleCount; ++lateralIndex)
        {
            const float lateralRate = static_cast<float>(lateralIndex) /
                static_cast<float>(LateralSampleCount - 1);
            const float lateralOffset = std::lerp(-radius, radius, lateralRate);

            Physics::Ray collisionRay{};
            collisionRay.origin = currentPosition +
                Vector3::Up * heightOffset +
                lateralDirection * lateralOffset;
            collisionRay.direction = direction;
            collisionRay.distance = requestedDistance + radius + skinWidth;

            const Physics::RaycastHit hit = Physics::Raycast(collisionRay, mOwner);
            if (mDrawCollisionRays)
            {
                Physics::DrawRay( collisionRay, hit.isHit ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f));
            }

            if (!hit.isHit)
            {
                continue;
            }

            //表面から半径とSkinWidthを離した位置までを移動可能距離とする。
            const float distanceBeforeObstacle = hit.distance - radius - skinWidth;
            allowedDistance = (std::min)( allowedDistance,(std::max)(distanceBeforeObstacle, 0.0f));
        }
    }

    return allowedDistance;
}

void PlayerMover::UpdateFootStepSE(float deltaTime)
{
    mFootstepTimer -= deltaTime;
    if (mFootstepTimer > 0.0f)
    {
        return;
    }

    //足音を鳴らす 
    SoundEmitRequest walkSound{};
    walkSound.position = transform->GetWorldPosition(); //音源位置を登録
    walkSound.seLabel = currentSeLabel;                 
    walkSound.source = mOwner;                          //発生源のゲームオブジェクトを指定
    SoundEventSystem::GetInstance().Emit(walkSound);

    mFootstepTimer = currentFootstepInterval;     //足音を鳴らした時は初期化してもどす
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
        currentSeLabel = SE_LABEL::WALK;
        break;

    case PlayerMoveState::DASH:
        currentMoveSpeed = dashMoveSpeed;
        currentFootstepInterval = mFootstepDashInterval;
        currentSeLabel = SE_LABEL::DASH;
        break;

    case PlayerMoveState::SQUAT_WALK:
        currentMoveSpeed = squatMoveSpeed;
        currentFootstepInterval = mSquatWalkInterval;
        currentSeLabel = SE_LABEL::SQUAT_WALK;

        break;

    default:
        currentMoveState = PlayerMoveState::WALK;
        currentMoveSpeed = walkMoveSpeed;
        currentFootstepInterval = mFootstepWalkInterval;
        currentSeLabel = SE_LABEL::WALK;

        break;
    }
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

    ImGui::SeparatorText("Collision");
    ImGui::Checkbox("Use Collision", &mUseCollision);
    ImGui::DragFloat("Collision Radius", &mCollisionRadius, 0.05f, 0.0f, 10.0f);
    ImGui::DragFloat("Collision Height", &mCollisionHeight, 0.05f, 0.0f, 20.0f);
    ImGui::DragFloat("Collision Center Y", &mCollisionCenterOffsetY, 0.05f, -20.0f, 20.0f);
    ImGui::DragFloat("Collision Skin Width", &mCollisionSkinWidth, 0.01f, 0.0f, 1.0f);
    ImGui::Checkbox("Draw Collision Rays", &mDrawCollisionRays);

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

    //移動時の当たり判定設定
    compJson["UseCollision"] = mUseCollision;
    compJson["CollisionRadius"] = mCollisionRadius;
    compJson["CollisionHeight"] = mCollisionHeight;
    compJson["CollisionCenterOffsetY"] = mCollisionCenterOffsetY;
    compJson["CollisionSkinWidth"] = mCollisionSkinWidth;
    compJson["DrawCollisionRays"] = mDrawCollisionRays;

    return compJson;
}



void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
    //旧シーンデータのWalkSpeedも読み込めるようにする
    walkMoveSpeed = compJson.value("WalkMoveSpeed",compJson.value("WalkSpeed", walkMoveSpeed));
    dashMoveSpeed = compJson.value("DashMoveSpeed", dashMoveSpeed);


    squatDownHeight = compJson.value("SquatDownHeight", squatDownHeight);
    squatMoveSpeed = compJson.value("SquatMoveSpeed", squatMoveSpeed);

    mUseCollision = compJson.value("UseCollision", mUseCollision);
    mCollisionRadius = (std::max)(compJson.value("CollisionRadius", mCollisionRadius), 0.0f);
    mCollisionHeight = (std::max)(compJson.value("CollisionHeight", mCollisionHeight), 0.0f);
    mCollisionCenterOffsetY = compJson.value("CollisionCenterOffsetY", mCollisionCenterOffsetY);
    mCollisionSkinWidth = (std::max)(compJson.value("CollisionSkinWidth", mCollisionSkinWidth), 0.0f);
    mDrawCollisionRays = compJson.value("DrawCollisionRays", mDrawCollisionRays);

}
