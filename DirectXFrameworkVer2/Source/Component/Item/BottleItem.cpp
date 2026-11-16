#include "BottleItem.h"
#include "Physics/MathUtility.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include "Physics/ITouchReceiver.h"
#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"
#include "ParticleEmitter.h"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <utility>

namespace
{
	// 手前から見下ろすと放物線の頂点付近で区間が縮んで折れ目が目立つため、予測の刻みよりも細かく点を打つ。
	constexpr int RibbonSegmentsPerStep = 4;
	// 向きを決められない短いベクトルの判定にはMathUtility::ZeroEpsilonを使う。
	// 移動距離や回転速度がMathUtility::ZeroEpsilon以下なら動いていないとみなし、その値で割る計算や、移動量0のSweepを行わない。
}


BottleItem::BottleItem(GameObject* owner, int updateOrder)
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
	RegisterFloatProperty("TrajectoryOpacity", "Trajectory Opacity", mTrajectoryOpacity, 0.01f, 0.0f, 1.0f);
	RegisterStringProperty("ShardEffect", "Shard Effect", mShardEffectName);
	RegisterIntProperty("ShardCount", "Shard Count", mShardCount, 1.0f, 0, 128);
	RegisterStringProperty("GlintEffect", "Glint Effect", mGlintEffectName);
	RegisterIntProperty("GlintCount", "Glint Count", mGlintCount, 1.0f, 0, 128);
	RegisterFloatProperty("TrajectoryStartWidth", "Trajectory Start Width", mTrajectoryStartWidth, 0.001f, 0.001f, 0.2f);
	RegisterFloatProperty("TrajectoryEndWidth", "Trajectory End Width", mTrajectoryEndWidth, 0.001f, 0.001f, 0.2f);
	RegisterFloatProperty("ImpactMarkerSize", "Impact Marker Size", mImpactMarkerSize, 0.005f, 0.0f, 1.0f);
}

void BottleItem::UpdateRuntime(float deltaTime)
{
	// 予測線は構えている間だけのものなので、投げた後は構えていた最後の点を残さない。
	if (mState != BottleState::Wait)
	{
		mTrajectoryPoints.clear();
	}

	switch (mState)
	{
		case BottleState::Wait:
			UpdateTrajectory(deltaTime);
			break;
		case BottleState::Flying:
			Fly(deltaTime);
			break;
		case BottleState::Cracked:
			Crack();
			break;
		case BottleState::End:
			break;
	}
}

void BottleItem::DrawWorldUI(Renderer* renderer)
{
	if (!renderer || !IsTrajectoryVisible())
	{
		return;
	}

	// 描画はすべての更新の後に行われるため、ここで作り直すことでカメラの更新順によらず視点の動きへ遅れず追従する。
	RebuildTrajectoryPoints();

	// 見た目の設定は保存済みのシーンとPropertyのキーで結び付いているため瓶側で持ち、描画のたびに渡す。
	TrajectoryRibbonRenderer::Style style{};
	style.color = DirectX::SimpleMath::Color(mTrajectoryColor.x, mTrajectoryColor.y, mTrajectoryColor.z, mTrajectoryOpacity);
	style.startWidth = mTrajectoryStartWidth;
	style.endWidth = mTrajectoryEndWidth;
	style.impactMarkerSize = mImpactMarkerSize;
	mTrajectoryRenderer.Draw(renderer, mTrajectoryPoints, mHasPredictedImpact, style);
}

/**
 * @brief 現在の投擲設定で、ボトルを投げ始める瞬間の速度を求める
 *
 * 予測線と実際の投擲が必ず同じ設定値で初速を求めるよう、投擲設定の受け渡しをここへ集める。
 * @param forward カメラまたは手持ち位置の前方向。Y成分をカメラのピッチとして使用する
 * @return 投擲開始時の速度。前方向を取得できない場合はゼロベクトル
 */
DirectX::SimpleMath::Vector3 BottleItem::CalculateInitialVelocity(const DirectX::SimpleMath::Vector3& forward) const
{
	return ProjectileMath::CalculateInitialVelocity(forward, mThrowAngle, mThrowForce);
}

bool BottleItem::IsTrajectoryVisible() const
{
	return mDrawTrajectory && mState == BottleState::Wait && IsHeld() && mTransform;
}

bool BottleItem::TryGetReleaseData(ProjectileMath::ProjectileData& outData) const
{
	//所持中のボトルの親は手持ち位置なので、その前方向からカメラのヨーとピッチを取得する
	Transform* holdAnchor = mTransform ? mTransform->GetParent() : nullptr;
	if (!holdAnchor)
	{
		return false;
	}

	//実際に投げるときと同じ関数を使い、予測線と本番の軌道で初速がずれないようにする
	outData.velocity = CalculateInitialVelocity(holdAnchor->GetForward());
	if (outData.velocity.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return false;
	}

	//現在のボトル位置を軌道の始点とする
	outData.position = mTransform->GetWorldPosition();
	return true;
}

DirectX::SimpleMath::Matrix BottleItem::CreateFlightColliderMatrix(const DirectX::SimpleMath::Vector3& position, const DirectX::SimpleMath::Quaternion& rotation) const
{
	// 手持ち表示の倍率ではなく、所持解除後の倍率で衝突判定を行う。
	// 極小ColliderのままではSweep分割数が過剰になり、予測処理だけで負荷が高くなる。
	DirectX::SimpleMath::Matrix worldMatrix =
		DirectX::SimpleMath::Matrix::CreateScale(GetWorldItemScale()) *
		DirectX::SimpleMath::Matrix::CreateFromQuaternion(rotation);
	worldMatrix.Translation(position);
	return worldMatrix;
}

Physics::CollisionHit BottleItem::SweepFlightPath(const DirectX::SimpleMath::Vector3& position, const DirectX::SimpleMath::Vector3& displacement, const DirectX::SimpleMath::Quaternion& rotation, GameObject* ignoredObject) const
{
	//点ではなく実際のボトルの大きさで障害物との衝突を調べるため、BoxColliderを使用する
	BoxCollider* bottleCollider = mOwner ? mOwner->GetComponent<BoxCollider>() : nullptr;
	if (!bottleCollider)
	{
		return {};
	}

	//現在の位置から次の位置までColliderを動かし、途中の障害物も含めて調べる
	return Physics::SweepCollider(*bottleCollider, CreateFlightColliderMatrix(position, rotation), displacement, ignoredObject);
}

bool BottleItem::TryFindImpactPoint(const DirectX::SimpleMath::Vector3& breakPosition, const DirectX::SimpleMath::Quaternion& rotation, const DirectX::SimpleMath::Vector3& velocity, const GameObject* hitObject, GameObject* ignoredObject, DirectX::SimpleMath::Vector3& outImpactPoint) const
{
	const BoxCollider* bottleCollider = mOwner ? mOwner->GetComponent<BoxCollider>() : nullptr;
	if (!bottleCollider)
	{
		return false;
	}

	const DirectX::BoundingOrientedBox worldBox = bottleCollider->GetWorldBox(CreateFlightColliderMatrix(breakPosition, rotation));
	const DirectX::SimpleMath::Vector3 center(worldBox.Center);
	const DirectX::SimpleMath::Vector3 extents(worldBox.Extents);
	const DirectX::SimpleMath::Matrix axes = DirectX::SimpleMath::Matrix::CreateFromQuaternion(rotation);
	const DirectX::SimpleMath::Vector3 axisX(axes._11, axes._12, axes._13);
	const DirectX::SimpleMath::Vector3 axisY(axes._21, axes._22, axes._23);
	const DirectX::SimpleMath::Vector3 axisZ(axes._31, axes._32, axes._33);

	DirectX::SimpleMath::Vector3 moveDirection = velocity;
	moveDirection.Normalize();

	// Sweepの探索誤差や面の傾きがあっても届くよう、最短辺の半分だけレイを延ばす。
	const float searchMargin = (std::min)({ extents.x, extents.y, extents.z });

	// 予測線は瓶の基点の経路なので、基点がそのまま進んだ先の面上の点を終点にすると、線が素直に面へつながる。
	// 壁の正面へ投げたときに中心からのレイで探すと瓶の中心の高さが選ばれ、手元より上に着弾点が出る。
	// 近い壁ではそのずれを見上げる角度が大きく、着弾点が画面の上へ外れるため、まずこちらで探す。
	// 天井へ瓶の上端が先に触れた場合のように、触れた部分が基点から離れていても届くよう、Boxの対角線の長さまで探す。
	if (velocity.LengthSquared() > MathUtility::ZeroEpsilon)
	{
		const float boxDiagonal = extents.Length() * 2.0f;
		const Physics::Ray forwardRay{ breakPosition, moveDirection, boxDiagonal + searchMargin };
		const Physics::RaycastHit forwardHit = Physics::Raycast(forwardRay, ignoredObject);
		// Sweepが当たった物と別の物に届いた場合は、瓶が触れた面ではないので使わない。
		if (forwardHit.isHit && forwardHit.hitObject == hitObject)
		{
			outImpactPoint = breakPosition + moveDirection * forwardHit.distance;
			return true;
		}
	}

	// 進む方向に面が無いときは、壁をかすめたように瓶の側面が触れている。
	// どの面が触れたかは分からないので、進行方向とBoxの各面の向きへ中心からレイを飛ばして調べる。
	const std::array<std::pair<DirectX::SimpleMath::Vector3, float>, 7> probes = { {
		{ moveDirection, extents.Length() },
		{ axisX, extents.x }, { -axisX, extents.x },
		{ axisY, extents.y }, { -axisY, extents.y },
		{ axisZ, extents.z }, { -axisZ, extents.z },
	} };

	bool isFound = false;
	float smallestGap = FLT_MAX;
	for (const auto& [direction, reach] : probes)
	{
		if (direction.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			continue;
		}

		const Physics::Ray ray{ center, direction, reach + searchMargin };
		const Physics::RaycastHit hit = Physics::Raycast(ray, ignoredObject);
		if (!hit.isHit)
		{
			continue;
		}

		// Boxの表面から面までの隙間が最も小さいレイが、実際に触れた面を指している。
		const float gap = hit.distance - reach;
		if (gap < smallestGap)
		{
			smallestGap = gap;
			outImpactPoint = center + direction * hit.distance;
			isFound = true;
		}
	}
	return isFound;
}

/**
 * @brief ボトルの投擲軌道を予測して更新する
 * 衝突判定は重いため一定間隔で行い、軌道の形は衝突時刻を使って毎フレーム作り直す
 * @param deltaTime 前フレームからの経過時間
 */
void BottleItem::UpdateTrajectory(float deltaTime)
{
	//予測線を計算できる状態か確認
	if (!IsTrajectoryVisible())
	{
		mTrajectoryPoints.clear();
		mHasPredictedImpact = false;
		mTrajectoryUpdateTimer = mTrajectoryUpdateInterval;
		return;
	}

	// 物理Sweepを毎フレーム繰り返さず、画面上の照準に十分追従する頻度で更新する。
	mTrajectoryUpdateTimer += (std::max)(deltaTime, 0.0f);
	if (mTrajectoryUpdateTimer >= mTrajectoryUpdateInterval)
	{
		mTrajectoryUpdateTimer = 0.0f;
		UpdatePredictedImpact();
	}

	RebuildTrajectoryPoints();
}

void BottleItem::UpdatePredictedImpact()
{
	//予測時間を実際の最大飛行時間以内に制限する
	const float predictionDuration = (std::min)((std::max)(mTrajectoryDuration, 0.0f), mMaximumFlightTime);
	mPredictedFlightTime = predictionDuration;
	mHasPredictedImpact = false;
	mPredictedImpactOffsetInHand = DirectX::SimpleMath::Vector3::Zero;

	ProjectileMath::ProjectileData projectileData{};
	if (!TryGetReleaseData(projectileData))
	{
		return;
	}

	//所持中のBottle、カメラ、プレイヤーを予測用の衝突判定対象から除外する
	GameObject* ignoredObject = mOwner;
	while (ignoredObject && ignoredObject->GetParent())
	{
		ignoredObject = ignoredObject->GetParent();
	}

	//時間間隔からシミュレーション回数を求める
	const float stepTime = (std::max)(mTrajectoryStepTime, 0.01f);
	const int stepCount = static_cast<int>(std::ceil(predictionDuration / stepTime));

	// 投げ始めの姿勢を維持し、各ステップの予測位置だけを反映する。
	const DirectX::SimpleMath::Quaternion releaseRotation = mTransform->GetWorldRotation();

	for (int stepIndex = 0; stepIndex < stepCount; ++stepIndex)
	{
		//実際の飛行と同じ計算で次の位置を求め、この区間の移動量を計算する
		const ProjectileMath::ProjectileData nextData = ProjectileMath::AdvanceFlight(projectileData, mGravity, stepTime);
		const DirectX::SimpleMath::Vector3 displacement = nextData.position - projectileData.position;
		const float moveDistance = displacement.Length();
		if (moveDistance <= MathUtility::ZeroEpsilon)
		{
			projectileData = nextData;
			continue;
		}

		const Physics::CollisionHit collisionHit = SweepFlightPath(projectileData.position, displacement, releaseRotation, ignoredObject);
		if (collisionHit.isHit)
		{
			// Sweepは区間を直線で調べるので、区間内で進んだ割合から衝突した時刻を求める。障害物より先の予測は行わない。
			const float hitRate = std::clamp((collisionHit.position - projectileData.position).Length() / moveDistance, 0.0f, 1.0f);
			mPredictedFlightTime = stepTime * (static_cast<float>(stepIndex) + hitRate);
			mHasPredictedImpact = true;
			mPredictedBreakPosition = collisionHit.position;

			DirectX::SimpleMath::Vector3 impactPoint;
			if (TryFindImpactPoint(collisionHit.position, releaseRotation, nextData.velocity, collisionHit.hitObject, ignoredObject, impactPoint))
			{
				// 手持ち位置の回転の逆を掛け、ワールドでのずれを手持ち位置から見た向きへ直して保持する。
				DirectX::SimpleMath::Quaternion worldToHand;
				mTransform->GetParent()->GetWorldRotation().Inverse(worldToHand);
				mPredictedImpactOffsetInHand = DirectX::SimpleMath::Vector3::Transform(impactPoint - collisionHit.position, worldToHand);
			}
			return;
		}

		//衝突しなければ次の位置へ進める
		projectileData = nextData;
	}
}

void BottleItem::RebuildTrajectoryPoints()
{
	mTrajectoryPoints.clear();

	ProjectileMath::ProjectileData releaseData{};
	if (!TryGetReleaseData(releaseData))
	{
		return;
	}

	const float stepTime = (std::max)(mTrajectoryStepTime, 0.01f);
	const int segmentCount = (std::max)(1, static_cast<int>(std::ceil(mPredictedFlightTime / stepTime)) * RibbonSegmentsPerStep);
	mTrajectoryPoints.reserve(static_cast<std::size_t>(segmentCount) + 1);

	// 手持ち位置から見た向きで保持していたずれを、現在の手持ち位置の向きでワールドへ戻す。
	// TryGetReleaseDataが成功しているので、手持ち位置は必ず存在する。
	const DirectX::SimpleMath::Vector3 impactOffset =
		DirectX::SimpleMath::Vector3::Transform(mPredictedImpactOffsetInHand, mTransform->GetParent()->GetWorldRotation());

	for (int pointIndex = 0; pointIndex <= segmentCount; ++pointIndex)
	{
		const float progress = static_cast<float>(pointIndex) / static_cast<float>(segmentCount);
		const ProjectileMath::ProjectileData projectileData = ProjectileMath::AdvanceFlight(releaseData, mGravity, mPredictedFlightTime * progress);

		// 飛行経路は瓶の基点の動きだが、着弾点は基点から離れた面上にある。
		// 進み具合に比例してずらすと、始点は手元の瓶、終点は着弾点に合ったまま、ずらし方そのものは曲がりを生まないので、
		// 線の曲がり方は重力による放物線と同じに保てる。
		// 終盤へ寄せてずらす（進み具合の二乗を掛けるなど）と、ずらし方が余分な曲がりを生む。天井に当てたときのように、
		// 瓶の高さ分のずれが短い経路の重力の曲がりより大きいと、曲線が逆向きに曲がって見えるため、一定の割合でずらす。
		mTrajectoryPoints.emplace_back(projectileData.position + impactOffset * progress);
	}
}

/**
 * @brief 衝突まで放物運動と投擲時に決めた角速度による回転を進める
 *
 * 飛行中の状態でだけUpdateRuntimeから呼ばれる。衝突するか最大飛行時間を過ぎるとCrackedへ移る。
 * @param deltaTime 前フレームからの経過秒数
 */
void BottleItem::Fly(float deltaTime)
{
	mFlightTime += deltaTime;

	const DirectX::SimpleMath::Vector3 currentPosition = mTransform->GetWorldPosition();
	const ProjectileMath::ProjectileData nextData = ProjectileMath::AdvanceFlight({ currentPosition, mVelocity }, mGravity, deltaTime);
	const DirectX::SimpleMath::Vector3 displacement = nextData.position - currentPosition;
	const float moveDistance = displacement.Length();
	mVelocity = nextData.velocity;

	//現在位置から次の位置までボトルのColliderを動かし、ステージ側のColliderと判定する
	if (moveDistance > MathUtility::ZeroEpsilon)
	{
		// 回転中の姿勢で判定すると当たる位置がフレームごとの向きに左右されて予測線とずれるため、投擲時の姿勢で判定する。
		const Physics::CollisionHit collisionHit = SweepFlightPath(currentPosition, displacement, mCollisionRotation, mThrower);

		if (collisionHit.isHit)
		{
			mTransform->SetWorldPosition(collisionHit.position);
			// 割れる音は次の更新のCrackで鳴る。接触を先に伝えることで、
			// 当てられた敵が足元で鳴るその音を調べに行く前に、飛んできた方向へ振り向き始められる。
			NotifyTouch(collisionHit);
			mState = BottleState::Cracked;
			return;
		}

		mTransform->SetWorldPosition(nextData.position);

	}

	// 重力は並進速度にだけ作用させ、空中では投擲時に与えた角速度を保つ。
	const float angularSpeed = mAngularVelocity.Length();
	if (angularSpeed > MathUtility::ZeroEpsilon)
	{
		// 角速度ベクトルの方向を回転軸、長さをrad/sとして、経過時間分の姿勢変化へ変換する。
		const DirectX::SimpleMath::Vector3 rotationAxis = mAngularVelocity / angularSpeed;
		const float deltaAngle = angularSpeed * deltaTime;
		const Quaternion deltaRotation = Quaternion::CreateFromAxisAngle(rotationAxis, deltaAngle);

		mFlightRotation *= deltaRotation;
		mFlightRotation.Normalize();
		mTransform->SetLocalRotation(mFlightRotation);
	}

	//ステージ外へ落下した場合なども、一定時間後には破棄する
	if (mFlightTime >= mMaximumFlightTime)
	{
		mState = BottleState::Cracked;
	}
}

void BottleItem::NotifyTouch(const Physics::CollisionHit& collisionHit) const
{
	TouchEvent touchEvent{};
	touchEvent.position = collisionHit.position;
	touchEvent.velocity = mVelocity;
	touchEvent.source = mOwner;
	ITouchReceiver::Send(collisionHit.hitObject, touchEvent);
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
	if (initialVelocity.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return ItemUseResult::Failed;
	}

	//手持ち状態を解除し、投げ始める位置へワールドオブジェクトとして配置する
	ReleaseToWorld(context.useOrigin);
	//移動中は自身のコライダーにレイが当たらないよう無効にする
	SetColliderEnabled(false);

	mVelocity = initialVelocity;
	mThrower = context.user;
	mFlightTime = 0.0f;
	DirectX::SimpleMath::Vector3 throwDirection = initialVelocity;
	throwDirection.Normalize();

	//前方へ回転するような軸を作成
	DirectX::SimpleMath::Vector3 mainSpinAxis = DirectX::SimpleMath::Vector3::Up.Cross(throwDirection);

	//真上に投げてUp × throwDirection = (0, 0, 0)となった時のために一応例外処理
	if (mainSpinAxis.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		mainSpinAxis = DirectX::SimpleMath::Vector3::UnitX;
	}
	else
	{
		mainSpinAxis.Normalize();
	}

	// 主回転はInspector値、副回転は進行方向まわりへ主回転のTwistRatio分だけ足し、手投げの小さな捻りを表現
	const float mainAngularSpeed = DirectX::XMConvertToRadians(mThrowRotateSpeed);
	constexpr float TwistRatio = 0.3f;								//主回転の30%だけ副回転を加える
	const float twistAngularSpeed = mainAngularSpeed * TwistRatio;

	mAngularVelocity = mainSpinAxis * mainAngularSpeed + throwDirection * twistAngularSpeed;
	mFlightRotation = mTransform->GetWorldRotation();
	mCollisionRotation = mFlightRotation;

	mState = BottleState::Flying;
	//ボトルは消滅させずにインベントリから取り出し、飛翔中のオブジェクトとして残す
	return ItemUseResult::Released;
}

/**
 * @brief 割れた音を鳴らし、瓶のGameObjectを破棄する
 *
 * Crackedの状態でだけUpdateRuntimeから呼ばれ、一度鳴らしたらEndへ移って二重に鳴らさない。
 */
void BottleItem::Crack()
{
	if (!mOwner)
	{
		return;
	}

	//割れた音を周囲へ知らせ、聞こえた敵が音のした場所を調べに来るようにする
	SoundEmitRequest crackSound{};
	crackSound.position = mTransform ? mTransform->GetWorldPosition() : DirectX::SimpleMath::Vector3::Zero; //音源位置を登録
	crackSound.seLabel = SELabel::GlassCrack;
	crackSound.source = mOwner;                          //発生源のゲームオブジェクトを指定
	SoundEventSystem::GetInstance().Emit(crackSound);
	SpawnBreakParticles(crackSound.position);

	mState = BottleState::End;
	mOwner->Destroy(); //瓶のゲームオブジェクトを破棄する
}

void BottleItem::SpawnBreakParticles(const DirectX::SimpleMath::Vector3& breakPosition) const
{
	// 瓶の基点は底にあり、床で割れたときは床の面と同じ高さになる。そこから出すと半分の破片が床の下から始まるため、
	// 瓶の胴の高さだけ持ち上げた位置を中心にし、さらに胴の太さほどの球の中へ散らして、瓶の形から崩れたように見せる。
	constexpr float BreakCenterHeight = 1.5f;
	constexpr float BreakSpreadRadius = 0.8f;
	// 破片は当たった面から跳ね返るように、飛んできた向きの逆へ傾けて上へ飛ばす。
	// 面の向きは衝突結果に含まれないため、壁でも床でも手前の上側へ散る向きとして、来た向きの逆と真上を混ぜる。
	constexpr float BackwardBias = 0.6f;

	DirectX::SimpleMath::Vector3 incoming = mVelocity;
	DirectX::SimpleMath::Vector3 scatterDirection = DirectX::SimpleMath::Vector3::Up;
	if (incoming.LengthSquared() > MathUtility::ZeroEpsilon)
	{
		incoming.Normalize();
		scatterDirection = DirectX::SimpleMath::Vector3::Up - incoming * BackwardBias;
	}

	const DirectX::SimpleMath::Vector3 center = breakPosition + DirectX::SimpleMath::Vector3::Up * BreakCenterHeight;
	ParticleEmitter::SpawnBurst(mShardEffectName, center, scatterDirection, mShardCount, BreakSpreadRadius);
	ParticleEmitter::SpawnBurst(mGlintEffectName, center, scatterDirection, mGlintCount, BreakSpreadRadius);
}
