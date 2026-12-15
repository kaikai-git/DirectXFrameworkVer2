#include "EnemyMover.h"
#include "System/GameLoop/GameTime.h"
#include "GameObject.h"
#include <iostream>
#include "Transform.h"
#include "NavMeshAgent.h"
#include "Physics/Physics.h"
#include "Physics/MathUtility.h"
#include "SoundEventSystem.h"
#include "SoundLabelUtility.h"
#include "SoundLabelGUI.h"
#include <algorithm>

namespace
{
	// 床で鳴った音は基点が床へわずかに食い込むことがあり、その位置からでは床を見逃すため、この高さだけ上からレイを飛ばす。
	constexpr float RayStartHeight = 1.0f;
	// 音源の真下の床を探す距離の上限。高い天井で鳴った音でも真下の床まで届くよう、十分に長くとる。
	constexpr float MaximumFloorDistance = 500.0f;
}

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyMover::EnemyMover(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("WalkSpeed", "歩行速度", mEnemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("DashSpeed", "走行速度", mEnemyDashSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("TurnSpeed", "旋回速度 (度/秒)", mTurnSpeedDegrees, 1.0f, 0.0f, 1440.0f);
	RegisterSoundListProperty("WalkFootstepSounds", "歩行時の足音", mWalkFootstepSounds);
	RegisterSoundListProperty("DashFootstepSounds", "走行時の足音", mDashFootstepSounds);
	RegisterSoundListProperty("WalkWeaponDragSounds", "歩行時の武器引きずり音", mWalkWeaponDragSounds);
	RegisterSoundListProperty("DashWeaponDragSounds", "走行時の武器引きずり音", mDashWeaponDragSounds);
	RegisterFloatProperty("WalkWeaponDragInterval", "歩行時の引きずり音の間隔", mWalkWeaponDragInterval, 0.05f, 0.1f, 2.0f);
	RegisterFloatProperty("DashWeaponDragInterval", "走行時の引きずり音の間隔", mDashWeaponDragInterval, 0.05f, 0.1f, 2.0f);
	RegisterFloatProperty("WeaponDragVolume", "引きずり音の音量", mWeaponDragVolume, 0.05f, 0.0f, 1.0f);
}

void EnemyMover::RegisterSoundListProperty(const char* key, const char* label, std::vector<SELabel>& sounds)
{
	// keyとlabelは登録後も使い続けるため、呼び出し元の文字列の寿命に頼らないよう複製して持つ。
	RegisterCustomProperty(
		PropertyFlags::Default,
		[label = std::string(label), &sounds]
		{
			SoundLabelGUI::DrawList(label.c_str(), sounds);
		},
		[key = std::string(key), &sounds](const nlohmann::json& compJson)
		{
			SoundLabelUtility::LoadSoundLabels(compJson, key, sounds);
		},
		[key = std::string(key), &sounds](nlohmann::json& compJson)
		{
			SoundLabelUtility::SaveSoundLabels(compJson, key, sounds);
		});
}

void EnemyMover::StartRuntime()
{
	mNavMeshAgent = mOwner->GetComponent<NavMeshAgent>();
}

void EnemyMover::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	// 移動中は進行方向を目標の向きにする。止まっている間は、ステートが指定した向きをそのまま使う。
	if (mNavMeshAgent)
	{
		LookAtDirection(mNavMeshAgent->GetMoveDirection());
	}
	UpdateTurn(deltaTime);
	// 移動速度は体の向きに応じて抑えるため、このフレームの旋回を終えてから決める。
	UpdateMoveState();
	UpdateWeaponDrag(deltaTime);
}



void EnemyMover::LookAtDirection(const Vector3& moveDirection)
{
	// UpdateTurnでDot値を角度の余弦として扱えるよう、水平な単位ベクトルで覚える。
	// 向きが定まらない指定では、それまでの目標を保ったまま旋回を続ける。
	Vector3 direction;
	if (!MathUtility::TryGetHorizontalDirection(moveDirection, direction))
	{
		return;
	}
	mDesiredDirection = direction;
	mHasDesiredDirection = true;
}

/**
 * @brief 前の移動の旋回目標が振りの途中まで残らないよう、体の向きをその場で決める
 * @details
 * - 追跡で予約した旋回を取り消す
 * - 段差の上に相手がいても体を傾けず、水平方向が決まるときだけ向き直る
 * @param direction 攻撃開始時の相手への方向
 */
void EnemyMover::FaceDirectionImmediately(const Vector3& direction)
{
	mHasDesiredDirection = false;
	Vector3 horizontal;
	if (mTransform && MathUtility::TryGetHorizontalDirection(direction, horizontal))
	{
		mTransform->LookAt(mTransform->GetWorldPosition() + horizontal);
	}
}

void EnemyMover::UpdateTurn(float deltaTime)
{
	if (!mTransform || !mHasDesiredDirection)
	{
		return;
	}

	Vector3 currentForward;
	// 真上や真下を向いていて水平の向きが定まらない場合は、回す基準が無いため目標へ直接向ける。
	if (!MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), currentForward))
	{
		mTransform->LookAt(mTransform->GetWorldPosition() + mDesiredDirection);
		mHasDesiredDirection = false;
		return;
	}

	// どちらも単位ベクトルなので、Dot値は現在の向きと目標の向きがなす角の余弦になる。
	// 誤差で範囲をわずかに超えるとacosがNaNを返すため、-1～1に収める。
	const float cosAngle = std::clamp(currentForward.Dot(mDesiredDirection), -1.0f, 1.0f);
	const float remainingAngle = std::acos(cosAngle);
	const float maxStepAngle = DirectX::XMConvertToRadians(mTurnSpeedDegrees) * deltaTime;

	// このフレームで回せる角度に収まるなら、行き過ぎないよう目標の向きちょうどに合わせて旋回を終える。
	if (remainingAngle <= maxStepAngle)
	{
		mTransform->LookAt(mTransform->GetWorldPosition() + mDesiredDirection);
		mHasDesiredDirection = false;
		return;
	}

	// 目標の向きから現在の向きに沿った成分を除き、現在の向きに直交する「回っていく側」の水平方向を求める。
	// 回転行列を使わずに済ませ、左右どちら回りが近いかの符号判定を不要にする。
	Vector3 turnSide = mDesiredDirection - currentForward * cosAngle;
	if (turnSide.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		// 真後ろへ向く場合は直交成分が残らず回る側が決まらないため、Cross積で求めた真横を回る側にする。
		turnSide = Vector3::Up.Cross(currentForward);
	}
	turnSide.Normalize();

	// 直交する2つの単位ベクトルをcosとsinで合成し、現在の向きを回る側へ上限の角度だけ回した向きを作る。
	const Vector3 steppedForward = currentForward * std::cos(maxStepAngle) + turnSide * std::sin(maxStepAngle);
	mTransform->LookAt(mTransform->GetWorldPosition() + steppedForward);
}

float EnemyMover::CalculateFacingSpeedScale() const
{
	if (!mTransform || !mNavMeshAgent)
	{
		return 1.0f;
	}

	// 後続のDot値を向きのずれの余弦として扱えるよう、どちらも水平な単位ベクトルにそろえる。
	// 止まっている、または向きが定まらない場合は比べる方向が無いため、速度を抑えない。
	Vector3 moveDirection;
	Vector3 currentForward;
	if (!MathUtility::TryGetHorizontalDirection(mNavMeshAgent->GetMoveDirection(), moveDirection) ||
		!MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), currentForward))
	{
		return 1.0f;
	}

	// Dot値は進行方向を向いていれば1、真横で0、後ろ向きで負になる。
	// 負を0に切り上げ、進行方向へ体が向くまではその場で旋回だけを行わせる。
	return std::clamp(currentForward.Dot(moveDirection), 0.0f, 1.0f);
}

void EnemyMover::Stop()
{
	if (mNavMeshAgent)
	{
		mNavMeshAgent->Stop();
	}
}

bool EnemyMover::HasPath() const
{
	return mNavMeshAgent && mNavMeshAgent->HasPath();
}

bool EnemyMover::HasArrived() const
{
	return mNavMeshAgent && mNavMeshAgent->HasArrived();
}

void EnemyMover::OnAnimationEvent(const AnimationEventInfo& info)
{
	if (info.animationEvent.name != FootstepEventName)
	{
		return;
	}
	EmitFootstep();
}

void EnemyMover::EmitFootstep()
{
	if (!mTransform)
	{
		return;
	}

	// 追跡中だけが走りで、聞こえる範囲の広い走りの足音にする。歩きと走りで敵の接近の気付きやすさが変わる。
	const bool isDashing = mCurrentMoveState == EnemyMoveState::Dash;
	const std::vector<SELabel>* candidates = &mWalkFootstepSounds;
	SELabel footstepLabel = SELabel::EnemyWalk;
	if (isDashing)
	{
		candidates = &mDashFootstepSounds;
		footstepLabel = SELabel::EnemyDash;
	}
	// 候補が1つも無い場合は選べないため、上で入れた既定の足音をそのまま鳴らす。
	if (!candidates->empty())
	{
		footstepLabel = SoundLabelUtility::ChooseSoundLabel(*candidates, mLastFootstepLabel);
	}

	// 音量倍率は指定せず、データベースで決めた基準音量のまま鳴らす。
	SoundEmitRequest footstep{};
	footstep.seLabel = footstepLabel;
	footstep.isFootstep = true;
	footstep.position = mTransform->GetWorldPosition();
	// 発生源を自分にし、自分の聴覚が自分の足音を物音として拾わないようにする。
	footstep.source = mOwner;
	SoundEventSystem::GetInstance().Emit(footstep);
	mLastFootstepLabel = footstep.seLabel;
}


void EnemyMover::UpdateWeaponDrag(float deltaTime)
{
	// NavMeshAgentは移動方向を単位化しているため、長さの2乗をepsilonと比べて停止中の微小値を除く。
	const bool isMoving = mNavMeshAgent &&
		mNavMeshAgent->GetMoveDirection().LengthSquared() > MathUtility::ZeroEpsilon;

	// 実移動が止まったら鉈音も止め、次の歩き出し・走り出しでは待たずに鳴らす。
	if (!isMoving)
	{
		mWeaponDragTimer = 0.0f;
		return;
	}

	// 歩行・走行の状態が変わった瞬間は間隔を戻し、速さに合う音へすぐ切り替える。
	if (mCurrentMoveState != mLastWeaponDragMoveState)
	{
		mWeaponDragTimer = 0.0f;
		mLastWeaponDragMoveState = mCurrentMoveState;
	}

	mWeaponDragTimer -= deltaTime;
	if (mWeaponDragTimer > 0.0f)
	{
		return;
	}

	EmitWeaponDrag();
	const float interval = mCurrentMoveState == EnemyMoveState::Dash
		? mDashWeaponDragInterval
		: mWalkWeaponDragInterval;
	// JSONやInspectorの値が範囲外でも、連続発音や長すぎる無音にならないよう再生間隔を制限する。
	mWeaponDragTimer = std::clamp(interval, 0.1f, 1.0f);
}

void EnemyMover::EmitWeaponDrag()
{
	if (!mTransform)
	{
		return;
	}

	const bool isDashing = mCurrentMoveState == EnemyMoveState::Dash;
	const std::vector<SELabel>* candidates = &mWalkWeaponDragSounds;
	if (isDashing)
	{
		candidates = &mDashWeaponDragSounds;
	}
	if (candidates->empty())
	{
		return;
	}

	SoundEmitRequest weaponDrag{};
	weaponDrag.seLabel = SoundLabelUtility::ChooseSoundLabel(*candidates, mLastWeaponDragLabel);
	weaponDrag.position = mTransform->GetWorldPosition();
	// JSONやInspectorの値が範囲外でも、データベースで決めた基準音量より大きくならないよう制限する。
	weaponDrag.volumeMultiplier = std::clamp(mWeaponDragVolume, 0.0f, 1.0f);
	// 足音と同じく発生元を設定し、鉈を持つ敵自身が自分の音を物音として拾わないようにする。
	weaponDrag.source = mOwner;
	SoundEventSystem::GetInstance().Emit(weaponDrag);
	mLastWeaponDragLabel = weaponDrag.seLabel;
}

/**
 * @brief 移動状態と体の向きから、このフレームの移動速度を決める
 */
void EnemyMover::UpdateMoveState()
{
	// 振り向いている途中は進行方向へ向くほど速くし、後ろ向きのまま滑るように進まないようにする。
	const float facingSpeedScale = CalculateFacingSpeedScale();

	switch (mCurrentMoveState)
	{
	case EnemyMoveState::Walk:
		 mNavMeshAgent->SetMoveSpeed(mEnemyWalkSpeed * facingSpeedScale);
		break;

	case EnemyMoveState::Dash:
		mNavMeshAgent->SetMoveSpeed(mEnemyDashSpeed * facingSpeedScale);
		break;

	default:
		mCurrentMoveState = EnemyMoveState::Walk;
		mNavMeshAgent->SetMoveSpeed(mEnemyWalkSpeed * facingSpeedScale);

		break;
	}
}

/**
 * @brief 目的地を指定する
 *
 * @param gameObject 目的地
 */
bool EnemyMover::SetDestination(GameObject* gameObject)
{
	if (!gameObject)
	{
		std::cerr << "EnemyMover: target is null." << std::endl;
		return false;
	}

	if (!mNavMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	mTargetTransform = gameObject->GetComponent<Transform>();
	if (!mTargetTransform)
	{
		std::cerr << "EnemyMover: target Transform not found." << std::endl;
		return false;
	}

	return mNavMeshAgent->SetDestination(mTargetTransform->GetWorldPosition());
}

bool EnemyMover::SetDestination(const DirectX::SimpleMath::Vector3& destination)
{
	if (!mNavMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	return mNavMeshAgent->SetDestination(destination);

}

bool EnemyMover::SetDestinationNear(const DirectX::SimpleMath::Vector3& position)
{
	if (!mNavMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	// 壁や天井で鳴った音の位置は床から大きく離れており、そのままではNavMeshの検索範囲に入らない。
	// 天井のすぐ上にある別の階の床へ吸着しないよう、音源の真下にある面を基準に経路を探す。
	const Physics::Ray floorRay{ position + Vector3::Up * RayStartHeight, Vector3::Down, MaximumFloorDistance };
	const Physics::RaycastHit floorHit = Physics::Raycast(floorRay, mOwner);

	// 真下に何も無い屋外などでは音源の位置のまま渡し、NavMesh側の広い検索へ任せる。
	const Vector3 target = floorHit.isHit ? floorRay.origin + floorRay.direction * floorHit.distance : position;
	return mNavMeshAgent->SetDestinationNear(target);
}
