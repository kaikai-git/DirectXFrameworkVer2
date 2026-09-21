#include "BottleItem.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include "LineRenderer.h"
#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"
#include <algorithm>
#include <cmath>


BottleItem::BottleItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	SetItemType(ItemType::Lure);
}

void BottleItem::Update(float deltaTime)
{
	switch (mState)
	{
		case BottleState::WAIT:
			UpdateTrajectory();
			break;
		case BottleState::FLYING:
			mTrajectoryPoints.clear();
			Fly(deltaTime);
			break;
		case BottleState::CRACKED:
			mTrajectoryPoints.clear();
			Crack();
			break;
		case BottleState::END:
			mTrajectoryPoints.clear();
			break;
	}
}

/**
 * @brief 予測線の描画
 *
 * @param renderer
 */
void BottleItem::Draw(Renderer* renderer)
{
	if (!renderer || !mDrawTrajectory || !IsHeld() || mTrajectoryPoints.size() < 2)
	{
		return;
	}

	//デバッグ表示ではなく通常描画として、すべての描画環境で予測線を表示する
	for (std::size_t pointIndex = 1; pointIndex < mTrajectoryPoints.size(); ++pointIndex)
	{
		LineRenderer::DrawLine(renderer, mTrajectoryPoints[pointIndex - 1], mTrajectoryPoints[pointIndex], mTrajectoryColor);
	}
}

/**
 * @brief カメラの向きと投擲設定から、ボトルを投げ始める瞬間の速度を計算する
 * @param forward カメラまたは手持ち位置の前方向。Y成分をカメラのピッチとして使用する
 * @return 投擲開始時の速度。前方向を取得できない場合はゼロベクトル
 */
DirectX::SimpleMath::Vector3 BottleItem::CalculateInitialVelocity(const DirectX::SimpleMath::Vector3& forward) const
{
	//前方向を正規化し、Transformのスケールなどによって投げる速度が変化しないようにする
	DirectX::SimpleMath::Vector3 normalizedForward = forward;
	if (normalizedForward.LengthSquared() <= 0.000001f)
	{
		return DirectX::SimpleMath::Vector3::Zero;
	}
	normalizedForward.Normalize();

	//XとZだけを残した方向は水平方向、Y成分はカメラが上下を向いている角度の計算に使用する
	DirectX::SimpleMath::Vector3 horizontalForward = normalizedForward;
	horizontalForward.y = 0.0f;
	if (horizontalForward.LengthSquared() <= 0.000001f)
	{
		//真上または真下では水平方向を決められないため、+Zを補助方向として使用する
		horizontalForward = DirectX::SimpleMath::Vector3::UnitZ;
	}
	else
	{
		horizontalForward.Normalize();
	}

	//正規化した前方向のY成分から、カメラが水平面に対して向いているピッチ角を求める
	const float cameraPitchRadians = std::asin(std::clamp(normalizedForward.y, -1.0f, 1.0f));
	const float angleOffsetRadians = DirectX::XMConvertToRadians(mThrowAngle);
	const float minimumPitchRadians = DirectX::XMConvertToRadians(-89.0f);
	const float maximumPitchRadians = DirectX::XMConvertToRadians(89.0f);
	const float throwPitchRadians = std::clamp(cameraPitchRadians + angleOffsetRadians, minimumPitchRadians, maximumPitchRadians);

	//カメラのピッチを含む投擲角度を水平成分と垂直成分へ分解し、それぞれに投げる力を掛ける
	const DirectX::SimpleMath::Vector3 horizontalVelocity = horizontalForward * (std::cos(throwPitchRadians) * mThrowForce);
	const DirectX::SimpleMath::Vector3 verticalVelocity = DirectX::SimpleMath::Vector3::Up * (std::sin(throwPitchRadians) * mThrowForce);
	return horizontalVelocity + verticalVelocity;
}

/**
 * @brief ボトルの投擲軌道を予測して更新する
 * 重力を一定時間ずつ適用して将来の位置を求め、保存した点をDrawで線として描画する
 * 実際の投擲と同じ初速、重力、Colliderのスイープ判定を使用する
 */
void BottleItem::UpdateTrajectory()
{
	mTrajectoryPoints.clear();

	//予測線を計算できる状態か確認
	if (!mDrawTrajectory || !IsHeld() || !transform)
	{
		return;
	}

	//所持中のボトルの親は手持ち位置なので、その前方向からカメラのヨーとピッチを取得する
	Transform* holdAnchor = transform->GetParent();
	if (!holdAnchor)
	{
		return;
	}

	//実際に投げるときと同じ関数を使い、予測線と本番の軌道で初速がずれないようにする
	DirectX::SimpleMath::Vector3 predictedVelocity = CalculateInitialVelocity(holdAnchor->GetForward());
	if (predictedVelocity.LengthSquared() <= 0.000001f)
	{
		return;
	}

	//現在のボトル位置を軌道の始点として保存する
	DirectX::SimpleMath::Vector3 predictedPosition = transform->GetWorldPosition();
	mTrajectoryPoints.emplace_back(predictedPosition);

	//所持中のBottle、カメラ、プレイヤーを予測用の衝突判定対象から除外する
	GameObject* ignoredObject = mOwner;
	while (ignoredObject && ignoredObject->GetParent())
	{
		ignoredObject = ignoredObject->GetParent();
	}

	//予測時間を実際の最大飛行時間以内に制限し、時間間隔からシミュレーション回数を求める
	const float predictionDuration = (std::min)((std::max)(mTrajectoryDuration, 0.0f), mMaximumFlightTime);
	const float stepTime = (std::max)(mTrajectoryStepTime, 0.01f);
	const int stepCount = static_cast<int>(std::ceil(predictionDuration / stepTime));

	//点ではなく実際のボトルの大きさで障害物との衝突を予測するため、BoxColliderを使用する
	BoxCollider* bottleCollider = mOwner ? mOwner->GetComponent<BoxCollider>() : nullptr;
	if (!bottleCollider)
	{
		return;
	}

	for (int stepIndex = 0; stepIndex < stepCount; ++stepIndex)
	{
		//時間の経過に応じて落下速度を加え、現在の速度からこの区間の移動量を計算する
		predictedVelocity.y -= mGravity * stepTime;
		const DirectX::SimpleMath::Vector3 displacement = predictedVelocity * stepTime;
		const float moveDistance = displacement.Length();
		if (moveDistance <= 0.000001f)
		{
			continue;
		}

		//回転とスケールは実物の行列を維持し、位置だけを現在の予測位置へ置き換える
		DirectX::SimpleMath::Matrix startWorldMatrix = transform->GetWorldMatrix();
		startWorldMatrix.Translation(predictedPosition);

		//現在の予測位置から次の予測位置までColliderを動かし、途中の障害物も含めて調べる
		const Physics::CollisionHit collisionHit = Physics::SweepCollider(*bottleCollider, startWorldMatrix, displacement, ignoredObject);
		if (collisionHit.isHit)
		{
			//最初に衝突した位置を軌道の終点として追加し、障害物より先の予測は行わない
			mTrajectoryPoints.emplace_back(collisionHit.position);
			break;
		}

		//衝突しなければ次の位置へ進め、Drawで結ぶための軌道点として保存する
		predictedPosition += displacement;
		mTrajectoryPoints.emplace_back(predictedPosition);
	}
}

void BottleItem::Fly(float deltaTime)
{
	if (mState != BottleState::FLYING)
	{
		return;
	}

	mFlightTime += deltaTime;
	mVelocity.y -= mGravity * deltaTime;

	const DirectX::SimpleMath::Vector3 currentPosition = transform->GetWorldPosition();
	const DirectX::SimpleMath::Vector3 displacement = mVelocity * deltaTime;
	const float moveDistance = displacement.Length();

	//現在位置から次の位置までボトルのColliderを動かし、ステージ側のColliderと判定する
	if (moveDistance > 0.000001f)
	{
		BoxCollider* bottleCollider = mOwner ? mOwner->GetComponent<BoxCollider>() : nullptr;
		const Physics::CollisionHit collisionHit = bottleCollider
			? Physics::SweepCollider(*bottleCollider, transform->GetWorldMatrix(), displacement, mThrower)
			: Physics::CollisionHit{};

		if (collisionHit.isHit)
		{
			transform->SetWorldPosition(collisionHit.position);
			mState = BottleState::CRACKED;
			return;
		}

		transform->SetWorldPosition(currentPosition + displacement);

		Quaternion currentQ = transform->GetWorldRotation();

		const float deltaAngle = mThrowRotateSpeed * deltaTime;

		const float deltaRad = DirectX::XMConvertToRadians(deltaAngle);

		Quaternion deltaQ = Quaternion::CreateFromYawPitchRoll(
			0.0f,
			0.0,
			deltaRad);

		Quaternion newQ = currentQ * deltaQ;
		newQ.Normalize();

		transform->SetWorldRotation(transform->QuaternionToEuler(newQ));
	}

	//ステージ外へ落下した場合なども、一定時間後には破棄する
	if (mFlightTime >= mMaximumFlightTime)
	{
		mState = BottleState::CRACKED;
	}
}

ItemUseResult BottleItem::Use(const ItemUseContext& context)
{
	if ( !context.user || !mOwner)
	{
		return ItemUseResult::Failed;
	}

	const DirectX::SimpleMath::Vector3 initialVelocity = CalculateInitialVelocity(context.useDirection);
	if (initialVelocity.LengthSquared() <= 0.000001f)
	{
		return ItemUseResult::Failed;
	}

	//手持ち状態を解除し、投げ始める位置へワールドオブジェクトとして配置する
	Drop(context.useOrigin);
	//移動中は自身のコライダーにレイが当たらないよう無効にする
	SetColliderEnabled(false);

	mVelocity = initialVelocity;
	mThrower = context.user;
	mFlightTime = 0.0f;
	//mThrowStartRotation = transform->GetWorldRotation();

	mState = BottleState::FLYING;
	//ボトルは消滅させずにインベントリから取り出し、飛翔中のオブジェクトとして残す
	return ItemUseResult::Released;
}

void BottleItem::Crack()
{
	if (mState != BottleState::CRACKED || !mOwner)
	{
		return;
	}


	//足音を鳴らす 
	SoundEmitRequest clackSound{};
	clackSound.position = transform ? transform->GetWorldPosition() : DirectX::SimpleMath::Vector3::Zero; //音源位置を登録
	clackSound.seLabel = SE_LABEL::GLASS_CRACK;
	clackSound.source = mOwner;                          //発生源のゲームオブジェクトを指定
	SoundEventSystem::GetInstance().Emit(clackSound);

	mState = BottleState::END;
	mOwner->Destroy(); //瓶のゲームオブジェクトを破棄する
}


void BottleItem::DebugComponent()
{
	ItemComponent::DebugComponent();
	ImGui::DragFloat("Throw Force", &mThrowForce, 0.1f, 0.1f, 100.0f);
	ImGui::DragFloat("Throw Angle", &mThrowAngle, 1.0f, -89.0f, 89.0f);
	ImGui::DragFloat("Gravity", &mGravity, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat("Maximum Flight Time", &mMaximumFlightTime, 0.1f, 0.1f, 60.0f);
	ImGui::Checkbox("Draw Trajectory", &mDrawTrajectory);
	ImGui::DragFloat("Trajectory Duration", &mTrajectoryDuration, 0.1f, 0.1f, 10.0f);
	ImGui::DragFloat("Trajectory Step Time", &mTrajectoryStepTime, 0.01f, 0.01f, 0.5f);
	ImGui::ColorEdit3("Trajectory Color", &mTrajectoryColor.x);
}

void BottleItem::LoadComponent(const nlohmann::json& compJson)
{
	ItemComponent::LoadComponent(compJson);
	SetItemType(ItemType::Lure);
	mThrowForce = (std::max)(compJson.value("ThrowForce", mThrowForce), 0.1f);
	mThrowAngle = std::clamp(compJson.value("ThrowAngle", mThrowAngle), -89.0f, 89.0f);
	mGravity = (std::max)(compJson.value("Gravity", mGravity), 0.0f);
	mMaximumFlightTime = (std::max)(compJson.value("MaximumFlightTime", mMaximumFlightTime), 0.1f);
	mDrawTrajectory = compJson.value("DrawTrajectory", mDrawTrajectory);
	mTrajectoryDuration = (std::max)(compJson.value("TrajectoryDuration", mTrajectoryDuration), 0.1f);
	mTrajectoryStepTime = std::clamp(compJson.value("TrajectoryStepTime", mTrajectoryStepTime), 0.01f, 0.5f);
	if (compJson.contains("TrajectoryColor"))
	{
		const auto& colorJson = compJson["TrajectoryColor"];
		mTrajectoryColor = {
			colorJson.value("x", mTrajectoryColor.x),
			colorJson.value("y", mTrajectoryColor.y),
			colorJson.value("z", mTrajectoryColor.z) };
	}
}

nlohmann::json BottleItem::SaveComponent()
{
	nlohmann::json compJson = ItemComponent::SaveComponent();
	compJson["ThrowForce"] = mThrowForce;
	compJson["ThrowAngle"] = mThrowAngle;
	compJson["Gravity"] = mGravity;
	compJson["MaximumFlightTime"] = mMaximumFlightTime;
	compJson["DrawTrajectory"] = mDrawTrajectory;
	compJson["TrajectoryDuration"] = mTrajectoryDuration;
	compJson["TrajectoryStepTime"] = mTrajectoryStepTime;
	compJson["TrajectoryColor"] = {
		{ "x", mTrajectoryColor.x },
		{ "y", mTrajectoryColor.y },
		{ "z", mTrajectoryColor.z } };
	return compJson;
}
