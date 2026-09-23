#include "BottleItem.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include "LineRenderer.h"
#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"
#include <algorithm>
#include <cmath>
#include <random>


BottleItem::BottleItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	RegisterFloatProperty("ThrowForce", "Throw Force", mThrowForce, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("ThrowRotateSpeed", "Throw Spin Speed (deg/s)", mThrowRotateSpeed, 0.1f, 0.0f, 1000.0f);
	RegisterFloatProperty("ThrowAngle", "Throw Angle", mThrowAngle, 1.0f, -89.0f, 89.0f);
	RegisterFloatProperty("Gravity", "Gravity", mGravity, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("MaximumFlightTime", "Maximum Flight Time", mMaximumFlightTime, 0.1f, 0.1f, 60.0f);
	RegisterBoolProperty("DrawTrajectory", "Draw Trajectory", mDrawTrajectory);
	RegisterFloatProperty("TrajectoryDuration", "Trajectory Duration", mTrajectoryDuration, 0.1f, 0.1f, 10.0f);
	RegisterFloatProperty("TrajectoryStepTime", "Trajectory Step Time", mTrajectoryStepTime, 0.01f, 0.01f, 0.5f);
	RegisterColor3Property("TrajectoryColor", "Trajectory Color", mTrajectoryColor);

	//// 飛行中の値を調べられるようにするが、実行途中の状態をシーン設定へ持ち込まない。
	//constexpr PropertyFlags runtimeFlags = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	//RegisterFloatProperty("FlightTime", "Flight Time", mFlightTime, 0.1f, 0.0f, 0.0f, runtimeFlags);
	//RegisterVector3Property("Velocity", "Velocity", mVelocity, 0.1f, 0.0f, 0.0f, runtimeFlags);
	/*const char* stateNames[] = { "Wait", "Flying", "Cracked", "End" };
	RegisterEnumProperty("State", "State", mState, stateNames, 4, runtimeFlags);*/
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

/**
 * @brief 衝突まで放物運動と投擲時に決めた角速度による回転を進める
 * @param deltaTime 前フレームからの経過秒数
 */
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

	}

	// 重力は並進速度にだけ作用させ、空中では投擲時に与えた角速度を保つ。
	const float angularSpeed = mAngularVelocity.Length();
	if (angularSpeed > 0.000001f)
	{
		// 角速度ベクトルの方向を回転軸、長さをrad/sとして、経過時間分の姿勢変化へ変換する。
		const DirectX::SimpleMath::Vector3 rotationAxis = mAngularVelocity / angularSpeed;
		const float deltaAngle = angularSpeed * deltaTime;
		const Quaternion deltaRotation = Quaternion::CreateFromAxisAngle(rotationAxis, deltaAngle);

		// 既存と同じ積順序を保ち、投擲時に定めたワールド空間の回転を姿勢へ重ねる。
		mFlightRotation *= deltaRotation;
		mFlightRotation.Normalize();
		// Useで親子関係を解除しているため、飛行中のローカル姿勢はワールド姿勢と一致する。
		transform->SetLocalRotation(mFlightRotation);
	}

	//ステージ外へ落下した場合なども、一定時間後には破棄する
	if (mFlightTime >= mMaximumFlightTime)
	{
		mState = BottleState::CRACKED;
	}
}

/**
 * @brief 手持ち姿勢を維持して投擲を開始し、主回転と副回転を角速度として確定する
 * @param context 使用者と投擲の開始位置・方向
 * @return 投擲を開始できた場合はReleased、開始できない場合はFailed
 */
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
	DirectX::SimpleMath::Vector3 throwDirection = initialVelocity;
	throwDirection.Normalize();

	// 上方向との外積で瓶の上側を進行方向へ倒す主軸を作り、毎フレーム軸が流れないよう投擲時に固定する。
	DirectX::SimpleMath::Vector3 mainSpinAxis =
		DirectX::SimpleMath::Vector3::Up.Cross(throwDirection);
	if (mainSpinAxis.LengthSquared() <= 0.000001f)
	{
		mainSpinAxis = DirectX::SimpleMath::Vector3::UnitX;
	}
	else
	{
		mainSpinAxis.Normalize();
	}

	// NavMesh側の乱数生成と同じ標準ライブラリ方式を使い、投擲ごとに一度だけ副回転を変化させる。
	static thread_local std::mt19937 randomGenerator(std::random_device{}());
	std::uniform_real_distribution<float> twistRatioDistribution(0.05f, 0.20f);
	std::bernoulli_distribution reverseTwistDistribution(0.5f);
	float twistRatio = twistRatioDistribution(randomGenerator);
	if (reverseTwistDistribution(randomGenerator))
	{
		twistRatio = -twistRatio;
	}

	// 主回転はInspector値、副回転は進行方向まわりへ主回転の5～20%だけ足し、手投げの小さな捻りを表す。
	const float mainAngularSpeed = DirectX::XMConvertToRadians(mThrowRotateSpeed);
	const float twistAngularSpeed = mainAngularSpeed * twistRatio;
	mAngularVelocity = mainSpinAxis * mainAngularSpeed + throwDirection * twistAngularSpeed;
	mFlightRotation = transform->GetWorldRotation();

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
