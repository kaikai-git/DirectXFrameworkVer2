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
EnemyMover::EnemyMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
	, mRandom(std::random_device{}())
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("WalkSpeed", "WalkSpeed", mEnemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("DashSpeed", "DashSpeed", mEnemyDashSpeed, 0.1f, 0.0f, 100.0f);
	RegisterStringProperty("WalkFootstepSounds", "Walk Footstep Sounds", mWalkFootstepSounds);
	RegisterStringProperty("DashFootstepSounds", "Dash Footstep Sounds", mDashFootstepSounds);
	RegisterFloatProperty("FootstepVolumeVariation", "Footstep Volume Variation", mFootstepVolumeVariation, 0.01f, 0.0f, 1.0f);
}

void EnemyMover::StartRuntime()
{
	mNavMeshAgent = mOwner->GetComponent<NavMeshAgent>();
}

void EnemyMover::UpdateRuntime(float deltaTime)
{
	UpdateMoveState();
	if (mNavMeshAgent)
	{
		LookAtDirection(mNavMeshAgent->GetMoveDirection());
	}
}



void EnemyMover::LookAtDirection(const Vector3& moveDirection)
{
	if (!mTransform)
	{
		return;
	}

	Vector3 direction = moveDirection;
	direction.y = 0.0f;

	if (direction.LengthSquared() <= 0.0001f)
	{
		return;
	}

	Vector3 currentPosition = mTransform->GetWorldPosition();

	Vector3 lookPosition = currentPosition + direction;

	mTransform->LookAt(lookPosition);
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
	footstep.seLabel = ChooseFootstepLabel(candidates);
	footstep.position = mTransform->GetWorldPosition();
	footstep.volumeMultiplier = volumeDistribution(mRandom);
	// 発生源を自分にし、自分の聴覚が自分の足音を物音として拾わないようにする。
	footstep.source = mOwner;
	SoundEventSystem::GetInstance().Emit(footstep);
	mLastFootstepLabel = footstep.seLabel;
}

SELabel EnemyMover::ChooseFootstepLabel(const std::vector<SELabel>& candidates)
{
	// 同じ音が続くと機械的に聞こえるため、候補が2つ以上あるときは直前に鳴らした音を除いてから選ぶ。
	std::vector<SELabel> choices;
	for (const SELabel label : candidates)
	{
		if (candidates.size() == 1 || label != mLastFootstepLabel)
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
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 */
void EnemyMover::UpdateMoveState()
{

	switch (mCurrentMoveState)
	{
	case EnemyMoveState::Walk:
		 mNavMeshAgent->SetMoveSpeed(mEnemyWalkSpeed);
		break;

	case EnemyMoveState::Dash:
		mNavMeshAgent->SetMoveSpeed(mEnemyDashSpeed);
		break;

	default:
		mCurrentMoveState = EnemyMoveState::Walk;
		mNavMeshAgent->SetMoveSpeed(mEnemyWalkSpeed);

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
