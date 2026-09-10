#include "PlayerMover.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include "Camera/FirstPersonCamera.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include "CapsuleCollider.h"
#include "DebugDraw.h"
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
    if (const auto* capsule = mOwner->GetComponent<CapsuleCollider>())
    {
        standingHeight = capsule->GetHeight();
    }
	standingHeight = (std::max)(standingHeight, GetCollisionRadius() * 2.0f);
	crouchingHeight = std::clamp(crouchingHeight, GetCollisionRadius() * 2.0f, standingHeight);


    //プレイヤーカメラの参照を復元
    GameObject* playerCam = mPlayerCam.Get();
    cameraTransform = playerCam ? playerCam->GetComponent<Transform>() : nullptr;

	if (cameraTransform)
	{
        std::cout << "PlayerCameraTransform is Null" << std::endl;
		// 既存シーンの立ち位置を保ったまま、高さ設定を適用する。
		cameraBaseOffsetY = cameraTransform->GetLocalPosition().y - standingHeight;
		cameraBaseInitialized = true;
	}
	currentHeight = isSquat ? crouchingHeight : standingHeight;
	ApplyHeight(currentHeight);

}

void PlayerMover::Update(float deltaTime)
{

    if (currentMoveState == PlayerMoveState::NONE)return;


    if (transform == nullptr)
    {
        return;
    }


    if (const auto* capsule = mOwner->GetComponent<CapsuleCollider>())
    {
        standingHeight = capsule->GetHeight();
        crouchingHeight = std::clamp(crouchingHeight, capsule->GetRadius() * 2.0f, standingHeight);
        if (!isTransitionSquating) ApplyHeight(isSquat ? crouchingHeight : standingHeight);
    }
    RequestSquat();
    UpdateSquat(deltaTime);
    UpdateMoveState();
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



void PlayerMover::ApplyHeight(float height)
{
	const float minimumHeight = (std::max)(GetCollisionRadius() * 2.0f, 0.001f);
	currentHeight = (std::max)(height, minimumHeight);
	if (auto* capsule = mOwner->GetComponent<CapsuleCollider>())
		capsule->SetRuntimeHeight(currentHeight);
	if (!cameraTransform)
	{
		return;
	}
	if (!cameraBaseInitialized)
	{
		cameraBaseOffsetY = cameraTransform->GetLocalPosition().y - standingHeight;
		cameraBaseInitialized = true;
	}

	Vector3 cameraPosition = cameraTransform->GetLocalPosition();
	cameraPosition.y = cameraBaseOffsetY + currentHeight;
	cameraTransform->SetLocalPosition(cameraPosition);
}

float PlayerMover::GetCollisionRadius() const
{
	const auto* capsule = mOwner ? mOwner->GetComponent<CapsuleCollider>() : nullptr;
	return capsule ? capsule->GetRadius() : 0.0f;
}

bool PlayerMover::CanReachHeight(float targetHeight) const
{
	if (!mUseCollision || !mOwner || targetHeight <= currentHeight + 0.000001f)
	{
		return true;
	}

	const auto* collider = mOwner->GetComponent<CapsuleCollider>();
	if (!collider || !collider->GetEnable() || !transform) return true;
	const float radius = collider->GetRadius();
	const float currentCollisionHeight = (std::max)(currentHeight, radius * 2.0f);
	const float targetCollisionHeight = (std::max)(targetHeight, radius * 2.0f);
	const float heightDifference = targetCollisionHeight - currentCollisionHeight;
	const Physics::Capsule currentCapsule = collider->GetWorldCapsule();
	const Vector3 heightMovement = Vector3::TransformNormal(Vector3::Up * heightDifference, transform->GetWorldMatrix());

	// しゃがみカプセルを立ち上がる高さまで上へSweepする。Rayのサンプル漏れがないため、
	// 柱や壁の角が頭上にある場合も立ち上がりを拒否できる。床から離れる方向の
	// 接触はCapsuleCast側で無視されるため、床に立ったままでも立ち上がれる。
	const Physics::SweepHit hit = Physics::CapsuleCast(
		currentCapsule, heightMovement, mOwner);
	if (mDrawCollisionDebug)
	{
		const Vector3 color = hit.isHit ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
		DebugDraw::AddCapsule(currentCapsule.bottom, currentCapsule.top, currentCapsule.radius, color);
		DebugDraw::AddLine({ currentCapsule.bottom + heightMovement, currentCapsule.top + heightMovement, color });
	}
	return !hit.isHit;
}


/**
 * @brief カプセルをSweepし、衝突面に沿って残りの移動量を滑らせる
 *
 * @param currentPosition 現在のプレイヤー位置
 * @param displacement 要求された移動量
 * @return 衝突解決後のプレイヤー位置
 */
DirectX::SimpleMath::Vector3 PlayerMover::ResolveCollision(
    const DirectX::SimpleMath::Vector3& currentPosition,
    const DirectX::SimpleMath::Vector3& displacement) const
{
    Vector3 resolvedPosition = currentPosition;
    Vector3 remainingMove = displacement;
    constexpr int MaxSlideIterations = 3;
    const auto* collider = mOwner ? mOwner->GetComponent<CapsuleCollider>() : nullptr;
    if (!collider || !collider->GetEnable() || !transform) return currentPosition + displacement;
    Matrix capsuleWorld = transform->GetWorldMatrix();

    for (int iteration = 0; iteration < MaxSlideIterations; ++iteration)
    {
        const float remainingDistance = remainingMove.Length();
        if (remainingDistance <= 0.000001f)
        {
            break;
        }

        capsuleWorld.Translation(resolvedPosition);
        const Physics::Capsule capsule = collider->GetWorldCapsule(capsuleWorld);
        const Physics::SweepHit hit = Physics::CapsuleCast(capsule, remainingMove, mOwner);
        if (mDrawCollisionDebug)
        {
            const Vector3 color = hit.isHit ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
            DebugDraw::AddCapsule(capsule.bottom, capsule.top, capsule.radius, color);
            DebugDraw::AddLine({ resolvedPosition, resolvedPosition + remainingMove, color });
            if (hit.isHit)
            {
                DebugDraw::AddLine({ hit.position, hit.position + hit.normal, Vector3(1.0f, 1.0f, 0.0f) });
            }
        }

        if (!hit.isHit)
        {
            resolvedPosition += remainingMove;
            break;
        }

        const float safeDistance = (std::max)(hit.distance - (std::max)(mCollisionSkinWidth, 0.0f), 0.0f);
        const float travelDistance = (std::min)(safeDistance, remainingDistance);
        const Vector3 direction = remainingMove / remainingDistance;
        resolvedPosition += direction * travelDistance;

        const float leftDistance = remainingDistance - travelDistance;
        if (leftDistance <= 0.000001f || hit.normal.LengthSquared() <= 0.000001f)
        {
            break;
        }

        remainingMove = direction * leftDistance;
        const float intoSurface = remainingMove.Dot(hit.normal);
        if (intoSurface < 0.0f)
        {
            remainingMove -= hit.normal * intoSurface;
        }
    }

    return resolvedPosition;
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
		const bool nextSquatState = !isSquat;
		const float targetHeight = nextSquatState ? crouchingHeight : standingHeight;
		if (!nextSquatState && !CanReachHeight(targetHeight))
		{
			// 天井がある場合は、しゃがみ状態を維持する。
			return;
		}

        //音の設定
        SoundEmitRequest squat;
        squat.position = transform->GetWorldPosition();
        squat.seLabel = SE_LABEL::Squat;
        squat.source = mOwner;

        SoundEventSystem::GetInstance().Emit(squat);



        isTransitionSquating = true;
        isSquat = nextSquatState;
        squatElapsedTime = 0.0f;

        squatStartHeight = currentHeight;
        squatTargetHeight = targetHeight;
    }
}

/**
 * @brief しゃがみ遷移中の高さとカメラ位置を更新する
 *
 * @param deltaTime 前フレームからの経過時間
 */
void PlayerMover::UpdateSquat(float deltaTime)
{
    if (!isTransitionSquating)
    {
        return;
    }

    squatElapsedTime += deltaTime;

    const float progressRate = std::clamp(
        squatElapsedTime / (std::max)(squatDuration, 0.0001f),
        0.0f,
        1.0f
    );

    currentHeight = std::lerp(
        squatStartHeight,
        squatTargetHeight,
        progressRate
    );
	ApplyHeight(currentHeight);

    //遷移終了
    if (progressRate >= 1.0f)
    {
		currentHeight = squatTargetHeight;
		ApplyHeight(currentHeight);
        isTransitionSquating = false;
        squatElapsedTime = 0.0f;
    }
}


void PlayerMover::DebugComponent()
{
	ImGui::DragFloat("WalkMoveSpeed", &walkMoveSpeed, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat("DashMoveSpeed", &dashMoveSpeed, 0.1f, 0.0f, 100.0f);

	bool heightSettingsChanged = false;
	if (const auto* capsule = mOwner->GetComponent<CapsuleCollider>())
		standingHeight = capsule->GetHeight();
	else
		ImGui::TextUnformatted("Add CapsuleCollider to enable movement collision.");
	heightSettingsChanged |= ImGui::DragFloat("Crouching Height", &crouchingHeight, 0.1f, 0.01f, 100.0f);
	heightSettingsChanged |= ImGui::DragFloat("Squat Duration", &squatDuration, 0.01f, 0.01f, 10.0f);
	ImGui::DragFloat("SquatMoveSpeed", &squatMoveSpeed, 0.1f, 0.0f, 10.0f);

	standingHeight = (std::max)(standingHeight, GetCollisionRadius() * 2.0f);
	crouchingHeight = std::clamp(crouchingHeight, GetCollisionRadius() * 2.0f, standingHeight);
	squatDuration = (std::max)(squatDuration, 0.01f);
	if (heightSettingsChanged && isTransitionSquating)
	{
		squatTargetHeight = isSquat ? crouchingHeight : standingHeight;
	}
	else if (heightSettingsChanged && !isTransitionSquating)
	{
		const float targetHeight = isSquat ? crouchingHeight : standingHeight;
		if (isSquat || CanReachHeight(targetHeight))
		{
			ApplyHeight(targetHeight);
		}
	}

    ImGui::SeparatorText("Collision");
    ImGui::Checkbox("Use Collision", &mUseCollision);
    ImGui::DragFloat("Collision Skin Width", &mCollisionSkinWidth, 0.01f, 0.0f, 1.0f);
	ImGui::Checkbox("Draw Collision Debug", &mDrawCollisionDebug);

}


nlohmann::json PlayerMover::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["WalkMoveSpeed"] = walkMoveSpeed;
    compJson["DashMoveSpeed"] = dashMoveSpeed;

    //しゃがみ関係
    compJson["SquatMoveSpeed"] = squatMoveSpeed;

    compJson["StandingHeight"] = standingHeight;
    compJson["CrouchingHeight"] = crouchingHeight;
    compJson["SquatDuration"] = squatDuration;

    // 旧ツールや旧シーンとの互換性を保つため、従来の差分も保存する。
    compJson["SquatDownHeight"] = standingHeight - crouchingHeight;

    //移動時の当たり判定設定
    compJson["UseCollision"] = mUseCollision;
    compJson["CollisionSkinWidth"] = mCollisionSkinWidth;
    compJson["DrawCollisionDebug"] = mDrawCollisionDebug;
    // 旧シーンのキーも残し、既存のデバッグ設定を維持する。
    compJson["DrawCollisionRays"] = mDrawCollisionDebug;

    return compJson;
}



void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
    //旧シーンデータのWalkSpeedも読み込めるようにする
    walkMoveSpeed = compJson.value("WalkMoveSpeed",compJson.value("WalkSpeed", walkMoveSpeed));
    dashMoveSpeed = compJson.value("DashMoveSpeed", dashMoveSpeed);


	const float legacySquatDownHeight = (std::max)(compJson.value("SquatDownHeight", 2.0f), 0.0f);
	const float legacyCollisionHeight = (std::max)(compJson.value("CollisionHeight", standingHeight), 0.01f);
	standingHeight = (std::max)(compJson.value("StandingHeight", legacyCollisionHeight), 0.01f);
	crouchingHeight = (std::max)(compJson.value("CrouchingHeight", standingHeight - legacySquatDownHeight), 0.01f);
	squatDuration = (std::max)(compJson.value("SquatDuration", compJson.value("SquatDurationTime", squatDuration)), 0.01f);
	squatMoveSpeed = compJson.value("SquatMoveSpeed", squatMoveSpeed);

    mUseCollision = compJson.value("UseCollision", mUseCollision);
    mCollisionSkinWidth = (std::max)(compJson.value("CollisionSkinWidth", mCollisionSkinWidth), 0.0f);
	mDrawCollisionDebug = compJson.value("DrawCollisionDebug", compJson.value("DrawCollisionRays", mDrawCollisionDebug));
	crouchingHeight = (std::min)(crouchingHeight, standingHeight);
}
