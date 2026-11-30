#include "EnemyPeekPlanner.h"
#include "DebugDraw.h"
#include "NavigationSystem.h"
#include "PeekPointComponent.h"
#include "ResourceManager.h"
#include "Transform.h"
#include "Asset/AssetPreloadUtility.h"
#include "Asset/AssetRegistry.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>
#include <limits>

using DirectX::SimpleMath::Vector3;

namespace
{
	// 立ち位置の真下でNavMeshを探す水平の範囲（ゲーム内の単位）。計算した立ち位置とNavMeshの面のわずかなずれだけを許す。
	// これより広くすると、壁や家具の中の立ち位置でも、近くのNavMeshが見つかって立てると判定してしまう。
	constexpr float StandOnNavMeshTolerance = 1.0f;
	// 立ち位置の高さ（敵の足元の高さ）から上下にどこまでNavMeshの面を探すか（ゲーム内の単位）。
	// NavMeshの面は実際の床から少しずれて作られるため、そのずれだけを許す。広げすぎると、家具の上など別の高さの面を拾ってしまう。
	constexpr float StandHeightTolerance = 2.0f;
	constexpr float StandMarkerRadius = 2.0f;		//立ち位置を示す円の半径。Wardenの足元くらいの大きさ
	constexpr float StandFacingLineLength = 5.0f;	//立って向く方向を示す線の長さ
	constexpr float StandMarkerHeightOffset = 0.2f;	//床と重なってちらつかないよう、印を浮かせる高さ
	const Vector3 StandReadyColor(0.3f, 1.0f, 0.3f);		//立てる立ち位置の色
	const Vector3 StandBlockedColor(1.0f, 0.15f, 0.15f);	//立てない立ち位置の色
}

EnemyPeekPlanner::EnemyPeekPlanner(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 高い家具用（v40：高さ1.306 mの壁に手をつく）。接触オフセットと高さの範囲はクリップを測った値（モデルの単位）。
	// 低い家具用は、クリップができるまで空にしておき、選ばれないようにする。
	// 手の動きの時刻もv40を測った値で、手を伸ばし始める0.55秒・置く1.35秒・離し始める3.93秒・戻し終える4.65秒。
	// プロパティの登録より前に入れ、Inspectorと保存の既定値にする。
	GetClipSlot(PeekClipHeight::High) = { "Warden_Ledge_Peek_v40", Vector3(-17.0f, 130.6f, 40.0f), 114.0f, 140.0f, 0.55f, 1.35f, 3.93f, 4.65f };

	// どの枠も同じ項目を持つため、枠の種類ごとにまとめて登録する。
	// キーは保存済みのシーンと同じ"PeekHighAnimation"などになるよう、enumの名前から作る。
	for (const PeekClipHeight height : EnumUtility::GetValues<PeekClipHeight>())
	{
		const std::string name = EnumUtility::GetName(height);
		PeekClipSlot& slot = GetClipSlot(height);
		RegisterStringProperty("Peek" + name + "Animation", "Peek " + name + " Animation", slot.animationKey);
		RegisterVector3Property("Peek" + name + "ContactOffset", "Peek " + name + " Contact Offset (right/up/forward)", slot.contactOffset, 0.1f, -500.0f, 500.0f);
		RegisterFloatProperty("Peek" + name + "MinPalmHeight", "Peek " + name + " Min Palm Height", slot.minPalmHeight, 0.1f, 0.0f, 500.0f);
		RegisterFloatProperty("Peek" + name + "MaxPalmHeight", "Peek " + name + " Max Palm Height", slot.maxPalmHeight, 0.1f, 0.0f, 500.0f);
		RegisterFloatProperty("Peek" + name + "ReachStartTime", "Peek " + name + " Reach Start Time", slot.reachStartTime, 0.01f, 0.0f, 30.0f);
		RegisterFloatProperty("Peek" + name + "ContactTime", "Peek " + name + " Contact Time", slot.contactTime, 0.01f, 0.0f, 30.0f);
		RegisterFloatProperty("Peek" + name + "ReleaseTime", "Peek " + name + " Release Time", slot.releaseTime, 0.01f, 0.0f, 30.0f);
		RegisterFloatProperty("Peek" + name + "ReturnTime", "Peek " + name + " Return Time", slot.returnTime, 0.01f, 0.0f, 30.0f);
	}
}

void EnemyPeekPlanner::PreloadAnimations()
{
	for (const PeekClipSlot& slot : mPeekClips)
	{
		AssetPreloadUtility::PreloadAnimation(slot.animationKey);
	}
}

void EnemyPeekPlanner::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 読み込んだクリップ名で準備し直す。既定のクリップから差し替えた場合も、覗き込みの開始時に読み込まずに済む。
	PreloadAnimations();
}

void EnemyPeekPlanner::StartEditor()
{
	// エディターで新しく付けた場合も、Play開始前に既定のクリップを準備する。
	PreloadAnimations();
}

void EnemyPeekPlanner::StartRuntime()
{
	// JSONを経由しない生成にも一応対応する。準備済みなら参照を取得するだけで済む。
	PreloadAnimations();
}

float EnemyPeekPlanner::GetModelToWorldScale() const
{
	if (!mTransform)
	{
		return 1.0f;
	}
	// 覗き込みで比べるのは手の高さなので、モデルの上方向（Y軸）の拡大率を縦の縮尺として使う。
	// ワールド行列から測るので親の縮尺も含めた実際の大きさになり、Wardenを何かの子にしても正しく測れる。
	const float scale = MathUtility::GetAxisScales(mTransform->GetWorldMatrix()).y;
	// 縮尺0では長さが測れず、掌の高さを縮尺で割る計算も壊れるため、縮尺を掛けないものとして扱う。
	if (scale <= MathUtility::ZeroEpsilon)
	{
		return 1.0f;
	}
	return scale;
}

bool EnemyPeekPlanner::TryPlanPeek(const PeekPointComponent& point, PeekPlan& plan) const
{
	plan = PeekPlan{};
	Vector3 facing;

	//覗き場所が使用できるか判定
	if (!point.IsUsable() || !point.TryGetFacingDirection(facing))
	{
		plan.status = PeekPlanStatus::PointUnusable;
		return false;
	}
	plan.facing = facing;	//ポイントから得られた向きを取得

	// UIのGameObjectに付けられた場合などTransformが無いと足元の高さが測れないため、計画を立てない。
	// デバッグ表示にも出さないよう、理由は既定のPointUnusableのままにする。
	if (!mTransform)
	{
		return false;
	}

	const float scale = GetModelToWorldScale();
	const Vector3 palm = point.GetPalmPosition();
	plan.palmPosition = palm;
	// 向きは上で取れているので見る位置も必ず決まるが、決まらなかった場合は掌の点を見ておく。
	if (!point.TryGetLookPosition(plan.lookPosition))
	{
		plan.lookPosition = palm;
	}
	// 床の高さには敵の今の足元の高さを使う。
	// 段差や2階のように床の高さが場所ごとに違うステージを作る場合は、立ち位置の真下の床を探す形に戻す直す必要がある。
	const float floorHeight = mTransform->GetWorldPosition().y;

	// クリップの高さの範囲と比べられるよう、ゲーム内の高さをモデルの単位へ戻す。
	plan.palmHeight = (palm.y - floorHeight) / scale;

	// 上方向と水平な正面のCross積は、正面に対して右を向く水平な単位ベクトルになる。
	const Vector3 right = Vector3::Up.Cross(facing);

	//手を付く位置から逆算して足元の位置を求める
	const auto calculateStandPosition = [&](const PeekClipSlot& slot)
		{
			// 接触オフセットの右・前の成分を覗き場所の向きで回して掌の点から引くと、足元の水平な位置になる。
			// 高さは床の高さが分かっているので、接触オフセットの上の成分からは求めない。
			const Vector3 standPosition = palm
				- right * (slot.contactOffset.x * scale)
				- facing * (slot.contactOffset.z * scale);
			return Vector3(standPosition.x, floorHeight, standPosition.z);
		};

	// 掌の高さが範囲に入るクリップのうち、手をつく高さ（接触オフセットのy)がいちばん近いものを選ぶ。
	// 近いほど腕のIKで動かす量が少なく、クリップの姿勢に近いまま手をつける。
	const PeekClipSlot* firstSlot = nullptr;
	const PeekClipSlot* chosenSlot = nullptr;
	float smallestDifference = (std::numeric_limits<float>::max)();
	for (const PeekClipSlot& slot : mPeekClips)
	{
		// 空の枠は、まだクリップが無いことを表すので候補にしない。
		if (slot.animationKey.empty())
		{
			continue;
		}
		// 高さに合うクリップが無いときも、デバッグ表示で立ち位置の目安を出せるよう、クリップの入った最初の枠を覚えておく。
		if (!firstSlot)
		{
			firstSlot = &slot;
		}
		// 高さの範囲から外れる枠は選ばない。
		if (plan.palmHeight < slot.minPalmHeight || plan.palmHeight > slot.maxPalmHeight)
		{
			continue;
		}
		const float difference = std::fabs(plan.palmHeight - slot.contactOffset.y);
		if (difference < smallestDifference)
		{
			smallestDifference = difference;
			chosenSlot = &slot;
		}
	}
	if (!chosenSlot)
	{
		// どの枠にもクリップが無い場合は、立ち位置の目安も出せない。
		if (firstSlot)
		{
			plan.standPosition = calculateStandPosition(*firstSlot);
		}
		plan.status = PeekPlanStatus::NoMatchingClip;
		return false;
	}
	plan.standPosition = calculateStandPosition(*chosenSlot);

	//NavMeshが用意できているか確認
	const NavigationSystem& navigation = NavigationSystem::GetInstance();
	if (!navigation.IsReady())
	{
		plan.status = PeekPlanStatus::NoNavMesh;
		return false;
	}

	// 選んだクリップの立ち位置に、敵が立てる（歩ける床がある）かをNavMeshで調べる。
	// 水平の範囲を狭くし、壁や家具の中の立ち位置で近くの床を拾わないようにする。
	// 上下は足元の高さのまわりだけを探し、NavMeshの面と床のわずかなずれだけを許す。
	const Vector3 searchHalfExtents(StandOnNavMeshTolerance, StandHeightTolerance, StandOnNavMeshTolerance);
	Vector3 navMeshPoint;
	if (!navigation.FindNearestPointWithinExtents(plan.standPosition, searchHalfExtents, navMeshPoint))
	{
		plan.status = PeekPlanStatus::OutsideNavMesh;
		return false;
	}

	plan.clip = *chosenSlot;
	plan.status = PeekPlanStatus::Ready;
	return true;
}

bool EnemyPeekPlanner::TryFindPeekForDestination(const Vector3& destination, PeekPointComponent*& point, PeekPlan& plan) const
{
	point = nullptr;
	float nearestDistanceSquared = (std::numeric_limits<float>::max)();
	for (PeekPointComponent* candidate : PeekPointComponent::GetInstances())
	{
		Vector3 lookPosition;
		// 使えない覗き場所と、見る位置が決まらない覗き場所は、行き先を確かめられないので候補にしない。
		if (!candidate->IsUsable() || !candidate->TryGetLookPosition(lookPosition))
		{
			continue;
		}

		// 反応する範囲は「見る位置からの水平距離」で決めてあるため、高さの差は比べない。
		// 行き先はNavMeshの面の高さ、見る位置は家具の陰の床より上にあり、高さをそろえないと範囲に入らなくなる。
		Vector3 toDestination = destination - lookPosition;
		toDestination.y = 0.0f;
		const float distanceSquared = toDestination.LengthSquared();
		const float triggerRadius = candidate->GetTriggerRadius();
		if (distanceSquared > triggerRadius * triggerRadius || distanceSquared >= nearestDistanceSquared)
		{
			continue;
		}

		// 範囲に入っていても、立ち位置に立てない・高さに合うクリップが無い覗き場所は使えない。
		PeekPlan candidatePlan;
		if (!TryPlanPeek(*candidate, candidatePlan))
		{
			continue;
		}

		nearestDistanceSquared = distanceSquared;
		point = candidate;
		plan = candidatePlan;
	}
	return point != nullptr;
}

float EnemyPeekPlanner::GetPeekDuration(const PeekPlan& plan) const
{
	// 先読みでキャッシュに入れてあるため、ここではファイルを読まずに参照を取得するだけで済む。
	const std::shared_ptr<const AnimationClip> clip =
		ResourceManager::LoadAnimation(AssetRegistry::GetInstance().GetModelPath(plan.clip.animationKey));
	if (!clip)
	{
		return plan.clip.returnTime;
	}
	return static_cast<float>(clip->GetDurationSeconds());
}

float EnemyPeekPlanner::CalculateContactWeight(const PeekClipSlot& clip, float clipTime)
{
	// 手が家具へ向かう途中は、手を置く時刻に効かせ切るよう、伸ばし始めからの進み具合で割合を上げる。
	// 時刻の設定が逆転していて区間の長さが0以下なら、割らずにその区間を飛ばす。
	if (clipTime < clip.contactTime)
	{
		const float reachDuration = clip.contactTime - clip.reachStartTime;
		if (reachDuration <= MathUtility::ZeroEpsilon)
		{
			return 0.0f;
		}
		return MathUtility::SmoothStep((clipTime - clip.reachStartTime) / reachDuration);
	}

	// 手を置いている間は、掌の点に合わせ切る。
	if (clipTime <= clip.releaseTime)
	{
		return 1.0f;
	}

	// 手を戻す途中は、戻し終える時刻にアニメーションの腕へ戻り切るよう割合を下げる。
	const float returnDuration = clip.returnTime - clip.releaseTime;
	if (returnDuration <= MathUtility::ZeroEpsilon)
	{
		return 0.0f;
	}
	return 1.0f - MathUtility::SmoothStep((clipTime - clip.releaseTime) / returnDuration);
}

Vector3 EnemyPeekPlanner::CalculateWristCorrection(const PeekPlan& plan) const
{
	if (!mTransform)
	{
		return Vector3::Zero;
	}

	// クリップの手をつく点は「足元から見た右・上・前」なので、今の足元と体の向きで回してワールドの点に直す。
	// 体の向きが水平に定まらない（真上・真下を向いている）ことは無いが、その場合は計画の向きを使う。
	Vector3 forward;
	if (!MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), forward))
	{
		forward = plan.facing;
	}
	// 上方向と水平な正面のCross積は、正面に対して右を向く水平な単位ベクトルになる。
	const Vector3 right = Vector3::Up.Cross(forward);
	const float scale = GetModelToWorldScale();
	const Vector3 clipContact = mTransform->GetWorldPosition()
		+ right * (plan.clip.contactOffset.x * scale)
		+ Vector3::Up * (plan.clip.contactOffset.y * scale)
		+ forward * (plan.clip.contactOffset.z * scale);

	// クリップが手をつく点から掌の点までのずれ。家具の高さとクリップの手をつく高さの差が、主に上下のずれとして出る。
	return plan.palmPosition - clipContact;
}

void EnemyPeekPlanner::DrawDebug(Renderer* renderer)
{
	// NavMeshが無い間は立ち位置に立てるかを調べられず、すべての立ち位置が赤になって紛らわしいため描かない。
	if (!NavigationSystem::GetInstance().IsReady())
	{
		return;
	}

	for (PeekPointComponent* point : PeekPointComponent::GetInstances())
	{
		PeekPlan plan;
		const bool isReady = TryPlanPeek(*point, plan);

		// 使えない覗き場所は、立ち位置は描かない。
		if (plan.status == PeekPlanStatus::PointUnusable)
		{
			continue;
		}

		// 立てる立ち位置は緑、立てない立ち位置（NavMeshの外・高さに合うクリップが無い）は赤で描き分ける。
		Vector3 color = StandBlockedColor;
		if (isReady)
		{
			color = StandReadyColor;
		}

		// 立ち位置の円：Wardenが覗き込むときに足を置く位置。大きさはWardenの足元くらい
		DebugDraw::AddCircle(plan.standPosition, StandMarkerRadius, color, 24, StandMarkerHeightOffset);

		// 2本の線は、円と同じだけ浮かせた立ち位置の中心から伸ばし、床と重なってちらつかないようにする。
		const Vector3 lineStart = plan.standPosition + Vector3::Up * StandMarkerHeightOffset;
		// 短い線：立ち位置でWardenが向く方向（覗き場所の正面）。家具の方を向いて立つかを確かめるためのもの。
		DebugDraw::AddLine({ lineStart, lineStart + plan.facing * StandFacingLineLength, color });
		// 長い線：立ち位置から、左手をつく掌の点まで。1つの家具に覗き場所が複数あるとき、どの覗き場所のための立ち位置かを見分けるためのもの。
		DebugDraw::AddLine({ lineStart, point->GetPalmPosition(), color });
	}
}
