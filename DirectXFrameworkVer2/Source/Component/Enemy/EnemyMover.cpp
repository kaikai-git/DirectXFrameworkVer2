#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"
#include "NavMeshAgent.h"
#include "Physics/Physics.h"
#include "SoundEventSystem.h"
#include <algorithm>
#include <cctype>
#include <string_view>

namespace
{
	// 床で鳴った音は基点が床へわずかに食い込むことがあり、その位置からでは床を見逃すため、この高さだけ上からレイを飛ばす。
	constexpr float RayStartHeight = 1.0f;
	// 音源の真下の床を探す距離の上限。高い天井で鳴った音でも真下の床まで届くよう、十分に長くとる。
	constexpr float MaximumFloorDistance = 500.0f;
	// これより短い水平ベクトルは向きが定まらないものとして扱う。長さの2乗と比べる。
	constexpr float DirectionEpsilon = 0.0001f;

	/**
	 * @brief カンマ区切りのSEの名前を、鳴らせるSEの一覧へ直す
	 *
	 * Inspectorで手入力するため、名前の前後の空白は無視する。存在しない名前は鳴らせないので除く。
	 * @param names SEの名前をカンマで区切った文字列
	 * @return 鳴らせるSEの一覧
	 */
	std::vector<SELabel> ParseSoundLabels(const std::string& names)
	{
		std::vector<SELabel> labels;
		size_t start = 0;
		while (start <= names.size())
		{
			const size_t end = (std::min)(names.find(',', start), names.size());
			std::string_view name(names.data() + start, end - start);
			while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front())))
			{
				name.remove_prefix(1);
			}
			while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back())))
			{
				name.remove_suffix(1);
			}

			const SELabel label = FindSELabel(name);
			if (label != SELabel::Max)
			{
				labels.push_back(label);
			}
			start = end + 1;
		}
		return labels;
	}
}

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyMover::EnemyMover(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
	, mRandom(std::random_device{}())
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("WalkSpeed", "WalkSpeed", mEnemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("DashSpeed", "DashSpeed", mEnemyDashSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("TurnSpeed", "Turn Speed", mTurnSpeedDegrees, 1.0f, 0.0f, 1440.0f);
	RegisterStringProperty("WalkFootstepSounds", "Walk Footstep Sounds", mWalkFootstepSounds);
	RegisterStringProperty("DashFootstepSounds", "Dash Footstep Sounds", mDashFootstepSounds);
	RegisterStringProperty("WalkWeaponDragSounds", "Walk Weapon Drag Sounds", mWalkWeaponDragSounds);
	RegisterStringProperty("DashWeaponDragSounds", "Dash Weapon Drag Sounds", mDashWeaponDragSounds);
	RegisterFloatProperty("WalkWeaponDragInterval", "Walk Weapon Drag Interval", mWalkWeaponDragInterval, 0.05f, 0.1f, 2.0f);
	RegisterFloatProperty("DashWeaponDragInterval", "Dash Weapon Drag Interval", mDashWeaponDragInterval, 0.05f, 0.1f, 2.0f);
	RegisterFloatProperty("WalkWeaponDragVolume", "Walk Weapon Drag Volume", mWalkWeaponDragVolume, 0.05f, 0.0f, 1.0f);
	RegisterFloatProperty("DashWeaponDragVolume", "Dash Weapon Drag Volume", mDashWeaponDragVolume, 0.05f, 0.0f, 1.0f);
	RegisterFloatProperty("FootstepVolumeVariation", "Footstep Volume Variation", mFootstepVolumeVariation, 0.01f, 0.0f, 1.0f);
}

void EnemyMover::StartRuntime()
{
	mNavMeshAgent = mOwner->GetComponent<NavMeshAgent>();
}

void EnemyMover::UpdateRuntime(float deltaTime)
{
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
	Vector3 direction = moveDirection;
	direction.y = 0.0f;

	// 向きが定まらない指定では、それまでの目標を保ったまま旋回を続ける。
	if (direction.LengthSquared() <= DirectionEpsilon)
	{
		return;
	}

	// UpdateTurnでDot値を角度の余弦として扱えるよう、単位ベクトルで覚える。
	direction.Normalize();
	mDesiredDirection = direction;
	mHasDesiredDirection = true;
}

void EnemyMover::UpdateTurn(float deltaTime)
{
	if (!mTransform || !mHasDesiredDirection)
	{
		return;
	}

	Vector3 currentForward = mTransform->GetForward();
	currentForward.y = 0.0f;
	// 真上や真下を向いていて水平の向きが定まらない場合は、回す基準が無いため目標へ直接向ける。
	if (currentForward.LengthSquared() <= DirectionEpsilon)
	{
		mTransform->LookAt(mTransform->GetWorldPosition() + mDesiredDirection);
		mHasDesiredDirection = false;
		return;
	}
	currentForward.Normalize();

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
	if (turnSide.LengthSquared() <= DirectionEpsilon)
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

	Vector3 moveDirection = mNavMeshAgent->GetMoveDirection();
	moveDirection.y = 0.0f;
	Vector3 currentForward = mTransform->GetForward();
	currentForward.y = 0.0f;
	// 止まっている、または向きが定まらない場合は比べる方向が無いため、速度を抑えない。
	if (moveDirection.LengthSquared() <= DirectionEpsilon || currentForward.LengthSquared() <= DirectionEpsilon)
	{
		return 1.0f;
	}
	// 後続のDot値を向きのずれの余弦として扱えるよう、どちらも単位ベクトルにそろえる。
	moveDirection.Normalize();
	currentForward.Normalize();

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
	std::vector<SELabel> candidates = ParseSoundLabels(isDashing ? mDashFootstepSounds : mWalkFootstepSounds);
	if (candidates.empty())
	{
		candidates.push_back(isDashing ? SELabel::EnemyDash : SELabel::EnemyWalk);
	}

	// 音量は下げる方向にだけ揺らし、データベースで決めた基準音量より大きくならないようにする。
	const float variation = std::clamp(mFootstepVolumeVariation, 0.0f, 1.0f);
	std::uniform_real_distribution<float> volumeDistribution(1.0f - variation, 1.0f);

	SoundEmitRequest footstep{};
	footstep.seLabel = ChooseSoundLabel(candidates, mLastFootstepLabel);
	footstep.position = mTransform->GetWorldPosition();
	footstep.volumeMultiplier = volumeDistribution(mRandom);
	// 発生源を自分にし、自分の聴覚が自分の足音を物音として拾わないようにする。
	footstep.source = mOwner;
	SoundEventSystem::GetInstance().Emit(footstep);
	mLastFootstepLabel = footstep.seLabel;
}


void EnemyMover::UpdateWeaponDrag(float deltaTime)
{
	// NavMeshAgentは移動方向を単位化しているため、長さの2乗をepsilonと比べて停止中の微小値を除く。
	const bool isMoving = mNavMeshAgent &&
		mNavMeshAgent->GetMoveDirection().LengthSquared() > DirectionEpsilon;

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
	mWeaponDragTimer = std::clamp(interval, 0.1f, 2.0f);
}

void EnemyMover::EmitWeaponDrag()
{
	if (!mTransform)
	{
		return;
	}

	const bool isDashing = mCurrentMoveState == EnemyMoveState::Dash;
	const std::vector<SELabel> candidates = ParseSoundLabels(
		isDashing ? mDashWeaponDragSounds : mWalkWeaponDragSounds);
	if (candidates.empty())
	{
		return;
	}

	SoundEmitRequest weaponDrag{};
	weaponDrag.seLabel = ChooseSoundLabel(candidates, mLastWeaponDragLabel);
	weaponDrag.position = mTransform->GetWorldPosition();
	const float variation = std::clamp(mFootstepVolumeVariation, 0.0f, 1.0f);
	std::uniform_real_distribution<float> volumeDistribution(1.0f - variation, 1.0f);
	const float stateVolume = std::clamp(
		isDashing ? mDashWeaponDragVolume : mWalkWeaponDragVolume,
		0.0f,
		1.0f);
	weaponDrag.volumeMultiplier = stateVolume * volumeDistribution(mRandom);
	// 足音と同じく発生元を設定し、鉈を持つ敵自身が自分の音を物音として拾わないようにする。
	weaponDrag.source = mOwner;
	SoundEventSystem::GetInstance().Emit(weaponDrag);
	mLastWeaponDragLabel = weaponDrag.seLabel;
}

SELabel EnemyMover::ChooseSoundLabel(const std::vector<SELabel>& candidates, SELabel lastLabel)
{
	// 同じ素材が続くと機械的に聞こえるため、候補が2つ以上あるときは直前に鳴らした音を除いてから選ぶ。
	std::vector<SELabel> choices;
	for (const SELabel label : candidates)
	{
		if (candidates.size() == 1 || label != lastLabel)
		{
			choices.push_back(label);
		}
	}
	// 候補がすべて直前と同じ音だった場合は、除くと選べなくなるため元の候補から選ぶ。
	if (choices.empty())
	{
		choices = candidates;
	}

	std::uniform_int_distribution<size_t> distribution(0, choices.size() - 1);
	return choices[distribution(mRandom)];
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
