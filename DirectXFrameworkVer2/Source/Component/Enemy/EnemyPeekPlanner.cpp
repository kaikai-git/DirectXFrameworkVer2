#include "EnemyPeekPlanner.h"
#include "DebugDraw.h"
#include "Debugger.h"
#include "NavigationSystem.h"
#include "PeekPointComponent.h"
#include "ResourceManager.h"
#include "Transform.h"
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
	// 床を探す深さ。いちばん高いクリップの手の高さの何倍まで下を探すか。
	// ちょうどの深さだと、手が届かないほど高い覗き場所で床が見つからず、「高さが合わない」ではなく「NavMeshの外」と誤って伝えてしまう。
	constexpr float FloorSearchDepthRatio = 1.5f;
	// NavMeshの面は床から少し浮いて作られるため、掌の真下の深さに足す余裕（ゲーム内の単位）。
	constexpr float FloorSearchMargin = 2.0f;

	constexpr float StandMarkerRadius = 2.0f;		//立ち位置を示す円の半径。Wardenの足元くらいの大きさ
	constexpr float StandFacingLineLength = 5.0f;	//立って向く方向を示す線の長さ
	constexpr float StandMarkerHeightOffset = 0.2f;	//床と重なってちらつかないよう、印を浮かせる高さ
	const Vector3 StandReadyColor(0.3f, 1.0f, 0.3f);	//立てる立ち位置の色
	const Vector3 StandBlockedColor(1.0f, 0.15f, 0.15f);	//立てない立ち位置の色
}

EnemyPeekPlanner::EnemyPeekPlanner(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterStringProperty("PeekHighAnimation", "Peek High Animation", mPeekHighClip.animationKey);
	RegisterVector3Property("PeekHighContactOffset", "Peek High Contact Offset (right/up/forward)", mPeekHighClip.contactOffset, 0.1f, -500.0f, 500.0f);
	RegisterFloatProperty("PeekHighMinPalmHeight", "Peek High Min Palm Height", mPeekHighClip.minPalmHeight, 0.1f, 0.0f, 500.0f);
	RegisterFloatProperty("PeekHighMaxPalmHeight", "Peek High Max Palm Height", mPeekHighClip.maxPalmHeight, 0.1f, 0.0f, 500.0f);
	RegisterStringProperty("PeekLowAnimation", "Peek Low Animation", mPeekLowClip.animationKey);
	RegisterVector3Property("PeekLowContactOffset", "Peek Low Contact Offset (right/up/forward)", mPeekLowClip.contactOffset, 0.1f, -500.0f, 500.0f);
	RegisterFloatProperty("PeekLowMinPalmHeight", "Peek Low Min Palm Height", mPeekLowClip.minPalmHeight, 0.1f, 0.0f, 500.0f);
	RegisterFloatProperty("PeekLowMaxPalmHeight", "Peek Low Max Palm Height", mPeekLowClip.maxPalmHeight, 0.1f, 0.0f, 500.0f);
}

//共通関数にするべきかも
void EnemyPeekPlanner::PreloadAnimations()
{
	auto& assets = AssetRegistry::GetInstance();
	for (const PeekClipSlot* slot : { &mPeekHighClip, &mPeekLowClip })
	{
		if (!slot->animationKey.empty())
		{
			ResourceManager::LoadAnimation(assets.GetModelPath(slot->animationKey));
		}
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
	// JSONを経由しない生成にも対応する。準備済みなら参照を取得するだけで済む。
	PreloadAnimations();
}

float EnemyPeekPlanner::GetModelToWorldScale() const
{
	if (!mTransform)
	{
		return 1.0f;
	}
	// ワールド行列の2行目は、モデルの上方向（Y軸）がワールドでどちらへどれだけ伸びるかを表すので、その長さが縦の縮尺になる。
	// 親の縮尺も含めた実際の大きさになるため、Wardenを何かの子にしても正しく測れる。
	const DirectX::SimpleMath::Matrix& world = mTransform->GetWorldMatrix();
	const float scale = Vector3(world._21, world._22, world._23).Length();
	// 縮尺0では長さが測れず、掌の高さを縮尺で割る計算も壊れるため、縮尺を掛けないものとして扱う。
	return scale > MathUtility::ZeroEpsilon ? scale : 1.0f;
}

bool EnemyPeekPlanner::TryPlanPeek(const PeekPointComponent& point, PeekPlan& plan) const
{
	plan = PeekPlan{};
	Vector3 facing;
	if (!point.IsUsable() || !point.TryGetFacingDirection(facing))
	{
		plan.status = PeekPlanStatus::PointUnusable;
		return false;
	}
	plan.facing = facing;

	// クリップが入っている枠だけを候補にする。床を探す深さは、候補の中でいちばん高く手をつけるクリップに合わせる。
	const PeekClipSlot* const slots[] = { &mPeekHighClip, &mPeekLowClip };
	const PeekClipSlot* referenceSlot = nullptr;
	float highestPalmHeight = 0.0f;
	for (const PeekClipSlot* slot : slots)
	{
		// 空の枠は、まだクリップが無いことを表すので候補にしない。
		if (slot->animationKey.empty())
		{
			continue;
		}
		if (!referenceSlot)
		{
			referenceSlot = slot;
		}
		highestPalmHeight = (std::max)(highestPalmHeight, slot->maxPalmHeight);
	}
	if (!referenceSlot)
	{
		plan.status = PeekPlanStatus::NoMatchingClip;
		return false;
	}

	const float scale = GetModelToWorldScale();
	const Vector3 palm = point.GetPalmPosition();
	// 上方向と水平な正面のCross積は、正面に対して右を向く水平な単位ベクトルになる（覗き場所の見る位置と同じ向きの決め方）。
	const Vector3 right = Vector3::Up.Cross(facing);
	// 接触オフセットは「足元から見て手をつく点がどこにあるか」なので、それを覗き場所の向きで回して掌の点から引くと足元になる。
	// 上の成分も引くので、床が見つからない場合もクリップの手の高さから見積もった床の高さになる。
	const auto calculateStandPosition = [&](const PeekClipSlot& slot)
		{
			return palm
				- right * (slot.contactOffset.x * scale)
				- Vector3::Up * (slot.contactOffset.y * scale)
				- facing * (slot.contactOffset.z * scale);
		};
	// クリップが違っても足元から手首までの水平な位置はほぼ同じなので、まず最初の候補で立ち位置の水平な位置を決めて床を探す。
	plan.standPosition = calculateStandPosition(*referenceSlot);

	const NavigationSystem& navigation = NavigationSystem::GetInstance();
	if (!navigation.IsReady())
	{
		plan.status = PeekPlanStatus::NoNavMesh;
		return false;
	}

	// 立ち位置の真下だけを、掌の高さから下へ探す。水平の範囲を狭くし、壁や家具の中の立ち位置で近くの床を拾わないようにする。
	// 下は手が届く高さより深くまで探し、高すぎる覗き場所でも床を見つけて「高さが合わない」と区別できるようにする。
	const float searchDepth = highestPalmHeight * scale * FloorSearchDepthRatio + FloorSearchMargin;
	const Vector3 searchCenter(plan.standPosition.x, palm.y - searchDepth * 0.5f, plan.standPosition.z);
	const Vector3 searchHalfExtents(StandOnNavMeshTolerance, searchDepth * 0.5f, StandOnNavMeshTolerance);
	Vector3 floorPoint;
	if (!navigation.FindNearestPointWithinExtents(searchCenter, searchHalfExtents, floorPoint))
	{
		plan.status = PeekPlanStatus::OutsideNavMesh;
		return false;
	}

	plan.standPosition.y = floorPoint.y;
	// クリップの高さの範囲と比べられるよう、ゲーム内の高さをモデルの単位へ戻す。
	plan.palmHeight = (palm.y - floorPoint.y) / scale;

	// 掌の高さが範囲に入るクリップのうち、手をつく高さ（接触オフセットの上）がいちばん近いものを選ぶ。
	// 近いほど腕のIKで動かす量が少なく、クリップの姿勢に近いまま手をつける。
	const PeekClipSlot* chosenSlot = nullptr;
	float smallestDifference = (std::numeric_limits<float>::max)();
	for (const PeekClipSlot* slot : slots)
	{
		// 空の枠と、高さの範囲から外れる枠は選ばない。
		if (slot->animationKey.empty() || plan.palmHeight < slot->minPalmHeight || plan.palmHeight > slot->maxPalmHeight)
		{
			continue;
		}
		const float difference = std::fabs(plan.palmHeight - slot->contactOffset.y);
		if (difference < smallestDifference)
		{
			smallestDifference = difference;
			chosenSlot = slot;
		}
	}
	if (!chosenSlot)
	{
		plan.status = PeekPlanStatus::NoMatchingClip;
		return false;
	}

	// 選んだクリップの接触オフセットで水平な位置を決め直す。床の高さは、真下を探した結果をそのまま使う。
	const Vector3 standPosition = calculateStandPosition(*chosenSlot);
	plan.standPosition = Vector3(standPosition.x, floorPoint.y, standPosition.z);
	plan.clip = *chosenSlot;
	plan.status = PeekPlanStatus::Ready;
	return true;
}

void EnemyPeekPlanner::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mTransform || !Debugger::GetInstance().mIsDebug)
	{
		return;
	}
	// NavMeshが無い間は床を調べられず、すべての立ち位置が赤になって紛らわしいため描かない。
	if (!NavigationSystem::GetInstance().IsReady())
	{
		return;
	}

	for (PeekPointComponent* point : PeekPointComponent::GetInstances())
	{
		PeekPlan plan;
		const bool isReady = TryPlanPeek(*point, plan);
		// 使えない覗き場所は、覗き場所自身が灰色で描いて知らせるので、立ち位置は描かない。
		if (plan.status == PeekPlanStatus::PointUnusable)
		{
			continue;
		}

		const Vector3 color = isReady ? StandReadyColor : StandBlockedColor;
		DebugDraw::AddCircle(plan.standPosition, StandMarkerRadius, color, 24, StandMarkerHeightOffset);
		// 立って向く方向と、どの覗き場所のための立ち位置かを、立ち位置から伸びる2本の線で示す。
		const Vector3 lineStart = plan.standPosition + Vector3::Up * StandMarkerHeightOffset;
		DebugDraw::AddLine({ lineStart, lineStart + plan.facing * StandFacingLineLength, color });
		DebugDraw::AddLine({ lineStart, point->GetPalmPosition(), color });
	}
}
