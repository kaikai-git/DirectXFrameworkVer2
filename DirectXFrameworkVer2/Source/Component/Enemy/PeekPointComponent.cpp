#include "PeekPointComponent.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "IBreakable.h"
#include "Physics/MathUtility.h"
#include "Transform.h"

using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr float PalmMarkerRadius = 0.6f;	//掌の点を示す円の半径
	constexpr float LookMarkerRadius = 0.8f;	//見る位置を示す球の半径
	constexpr float FacingLineLength = 4.0f;	//Wardenが向く方向を示す線の長さ
	// 天板と同じ高さに描くと面と重なってちらつくため、少し浮かせる。
	constexpr float MarkerHeightOffset = 0.1f;
}

std::vector<PeekPointComponent*> PeekPointComponent::sInstances;

PeekPointComponent::PeekPointComponent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	sInstances.push_back(this);

	RegisterVector3Property("LookOffset", "Look Offset (right/up/forward)", mLookOffset, 0.1f, -100.0f, 100.0f);
	RegisterFloatProperty("TriggerRadius", "Trigger Radius", mTriggerRadius, 0.1f, 0.0f, 200.0f);
	RegisterBoolProperty("PeekEnabled", "Use For Peek", mIsPeekEnabled);
}

PeekPointComponent::~PeekPointComponent()
{
	std::erase(sInstances, this);
}

bool PeekPointComponent::IsUsable() const
{
	if (!mIsPeekEnabled || !mIsEnabled || !mOwner || !mOwner->IsActive() || mOwner->IsDestroyed())
	{
		return false;
	}

	// 向きが定まらないと、立ち位置も見る位置も決められない。
	Vector3 facing;
	if (!TryGetFacingDirection(facing))
	{
		return false;
	}

	// 壊せる家具は壊れた後も元のGameObjectが残るため、覗き場所の親をたどって家具を見つけ、まだ壊れていないかを尋ねる。
	const IBreakable* breakable = IBreakable::Find(mOwner);
	return !breakable || breakable->CanBreak();
}

Vector3 PeekPointComponent::GetPalmPosition() const
{
	return mTransform ? mTransform->GetWorldPosition() : Vector3::Zero;
}

bool PeekPointComponent::TryGetFacingDirection(Vector3& facing) const
{
	if (!mTransform)
	{
		return false;
	}
	//床に立つため、立つ向きは水平でなければならない。覗き場所を少し傾けて置いても困らないよう、上下の成分を除いてから長さを1にする
	return MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), facing);
}

bool PeekPointComponent::TryGetLookPosition(Vector3& lookPosition) const
{
	Vector3 forward;
	if (!TryGetFacingDirection(forward))
	{
		return false;
	}

	// 上方向と水平な正面のCross積は、正面に対して右を向く水平な単位ベクトルになる（Y上・Z前の左手系でX右）。
	const Vector3 right = Vector3::Up.Cross(forward);

	// 子のTransformのローカル座標は家具の拡大率を受けるため、ローカル座標でずらすと家具ごとに距離が変わってしまう。
	// 拡大率を使わず、水平な向きの右・上・前の単位ベクトルでずらし、どの家具でもゲーム内の同じ長さになるようにする。
	lookPosition = GetPalmPosition() + right * mLookOffset.x + Vector3::Up * mLookOffset.y + forward * mLookOffset.z;
	return true;
}

void PeekPointComponent::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mTransform)
	{
		return;
	}

	// 使える覗き場所は橙、使えない覗き場所は灰色にし、外れていることを配置中に見分けられるようにする。
	// 反応する範囲の円は、掌の点の小さな円と同じ色だと、どちらの円が何を表すのか見分けにくい。
	// AIのほかの表示（巡回の水色・緑・橙、聴覚の黄）とも重ならない紫にし、使えないときは掌の点の灰色より暗くする。
	const bool isUsable = IsUsable();
	Vector3 color(0.5f, 0.5f, 0.5f);
	Vector3 triggerColor(0.3f, 0.3f, 0.3f);
	if (isUsable)
	{
		color = Vector3(1.0f, 0.6f, 0.1f);
		triggerColor = Vector3(0.75f, 0.35f, 1.0f);
	}

	// 掌の点の小さな円：Wardenが左の掌を置く点（このGameObjectの位置）。16は円を描く線分の数。
	const Vector3 palm = GetPalmPosition();
	DebugDraw::AddCircle(palm, PalmMarkerRadius, color, 16, MarkerHeightOffset);

	Vector3 forward;
	Vector3 look;
	// 向きが定まらない覗き場所は、見る位置も決まらないため掌の点だけを描く。
	if (!TryGetFacingDirection(forward) || !TryGetLookPosition(look))
	{
		return;
	}

	// 掌の点から伸びる短い線：Wardenが立って向く方向（このGameObjectの正面を水平にしたもの）。
	// 掌の点の円と同じだけ浮かせ、天板と重なってちらつかないようにする。
	const Vector3 lineStart = palm + Vector3::Up * MarkerHeightOffset;
	DebugDraw::AddLine({ lineStart, lineStart + forward * FacingLineLength, color });

	// 掌の点から見る位置への線：どの覗き場所がどこを確かめるのかを結んで示す。
	DebugDraw::AddLine({ palm, look, color });
	// 見る位置の球：覗き込んだときにWardenが確かめる位置（掌の点からLookOffsetだけずらした点）。12は球を描く線分の数。
	DebugDraw::AddSphere(look, LookMarkerRadius, color, 12);

	// 見る位置を中心にした大きな円（紫）：捜索の行き先がこの円に入ると、ここで覗き込む。
	// 判定は水平距離なので、見る位置の高さに水平な円で描く。32は円を描く線分の数。
	DebugDraw::AddCircle(look, mTriggerRadius, triggerColor, 32, 0.0f);
}
