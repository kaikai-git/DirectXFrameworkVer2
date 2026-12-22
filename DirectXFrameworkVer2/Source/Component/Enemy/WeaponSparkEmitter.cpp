#include "WeaponSparkEmitter.h"
#include "System/GameLoop/GameTime.h"
#include "Animation/Animator.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"
#include "Physics/MathUtility.h"
#include "Physics/Physics.h"
#include "Physics/RandomUtility.h"
#include "Render/Particle/ParticleEffectLibrary.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <imgui.h>
#include <iostream>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	// 刃は床へわずかに食い込むことがあり（Wardenの引きずり歩きでは約0.15単位）、その位置からでは床を見逃すため、この高さだけ上からレイを飛ばす。
	constexpr float RayStartHeight = 2.0f;
	// 腕との境目で手首にも引っ張られる頂点は刃の形から外れるため、鉈のボーンだけでほぼ動く頂点に限る。
	constexpr float BladeVertexMinimumWeight = 0.99f;
	// 処理落ちで経過時間が長いフレームでも、1フレームに大量の火花が塊で出ないよう、1フレームに出す数の上限とする。
	constexpr int MaxSparksPerFrame = 24;
	// 光のにじみも同じ理由で1フレームに出す数を抑える。重ねても明るさが足されるだけで見た目は変わらない。
	constexpr int MaxGlowsPerFrame = 4;
	// 光のにじみは寿命が短く数も少ないため、上限を大きく取る必要は無い。
	constexpr std::size_t GlowCapacity = 32;
	// 同時に存在できる火花の数の上限。Inspectorの誤入力で巨大な領域を確保しないようにする。
	constexpr int MaxSparkCapacity = 4096;
	// 刃先がこれより速く動いたフレームは、ワープやモーションの瞬間的な切り替えによる移動とみなし、こすった距離に数えない。
	constexpr float MaxPlausibleTipSpeed = 200.0f;
	// 接点の確認用に表示する球の半径（ワールド単位）。
	constexpr float DebugContactRadius = 0.3f;
	// 光のにじみを床から持ち上げる量の、最大の半径に対する割合。
	// 床に置いたままだと、ビルボードの下半分が床に隠れて最も明るい中心も縁に来てしまうため、中心が床の少し上に見えるよう浮かせる。
	constexpr float GlowLiftRatio = 0.3f;
}

WeaponSparkEmitter::WeaponSparkEmitter(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
	, mSparks(static_cast<std::size_t>(mMaxSparks))
	, mGlows(GlowCapacity)
{
	RegisterStringProperty("BladeNode", "刃のボーン", mBladeNodeName);
	RegisterFloatProperty("ContactHeight", "接地判定の高さ", mContactHeight, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("MinDragSpeed", "火花が出る最低速度", mMinDragSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("SparksPerDistance", "火花の発生数 (/距離)", mSparksPerDistance, 0.05f, 0.0f, 20.0f);
	RegisterFloatProperty("UpwardBias", "上方向の偏り", mUpwardBias, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("BackwardBias", "後方向の偏り", mBackwardBias, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("GlowRate", "光の発生数 (/秒)", mGlowRate, 1.0f, 0.0f, 240.0f);
	RegisterIntProperty("MaxSparks", "最大火花数", mMaxSparks, 1.0f, 1, MaxSparkCapacity);
	// 設定名はInspectorでは一覧から選ばせるため、保存だけを登録して文字列の入力欄は出さない。
	RegisterStringProperty("SparkEffect", "火花エフェクト", mSparkEffectName, PropertyFlags::Serialize);
	RegisterStringProperty("GlowEffect", "光エフェクト", mGlowEffectName, PropertyFlags::Serialize);
	RegisterBoolProperty("DrawContact", "接触点描画", mDrawContact);
	const PropertyFlags readOnly = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	RegisterBoolProperty("IsTouchingFloor", "接地中", mIsTouchingFloor, readOnly);
	RegisterIntProperty("SparkCount", "火花数", mDebugSparkCount, 1.0f, 0, 0, readOnly);
}

void WeaponSparkEmitter::StartRuntime()
{
	// 前回のPlayから設定やモデルが変わっていても、古い頂点を使い続けないよう読み込み直させる。
	mLoadedMesh = nullptr;
	EnsureEffects();
	mSparks.Clear();
	mGlows.Clear();
	mHasPreviousContact = false;
	mHasContactPoint = false;
	mIsTouchingFloor = false;
	mEmitBudget = 0.0f;
	mGlowBudget = 0.0f;
	mDebugSparkCount = 0;
}

void WeaponSparkEmitter::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();

	EnsureEffects();
	// 新しいパーティクルより先に既存のパーティクルを動かし、出たフレームのパーティクルが1フレーム分進んだ位置から始まらないようにする。
	mSparks.Update(deltaTime);
	mGlows.Update(deltaTime);

	Vector3 contactPoint;
	float floorHeight = 0.0f;
	mHasContactPoint = UpdateContact(contactPoint, floorHeight);
	// モデルや計算済みのボーンが無く、刃の位置と向きが取れない間は、移動量の基準も捨てる。
	// 古い接点を残すと、次にポーズが取れたフレームでその間の移動をまとめてこすったとみなしてしまう。
	if (!mHasContactPoint)
	{
		mHasPreviousContact = false;
		mEmitBudget = 0.0f;
		mGlowBudget = 0.0f;
		mDebugSparkCount = static_cast<int>(mSparks.GetParticles().size());
		return;
	}
	mLastContactPoint = contactPoint;

	bool isDragging = false;
	if (mHasPreviousContact && mIsTouchingFloor)
	{
		// 床をこする量として見るのは床に沿った動きだけなので、高さの変化は除く。
		Vector3 horizontalMove = contactPoint - mPreviousContactPoint;
		horizontalMove.y = 0.0f;
		const float distance = horizontalMove.Length();
		const float minDragSpeed = (std::max)(MathUtility::FiniteOr(mMinDragSpeed, 0.0f), 0.0f);
		// 立ち止まって呼吸で刃がわずかに揺れる程度では火花を出さず、ワープのような不自然に大きな移動も数えない。
		if (distance > MathUtility::ZeroEpsilon &&
			distance >= minDragSpeed * deltaTime &&
			distance <= MaxPlausibleTipSpeed * deltaTime)
		{
			// 刃が床へ食い込んでいても、火花と光は床の上から出す。
			const Vector3 origin(contactPoint.x, (std::max)(contactPoint.y, floorHeight), contactPoint.z);
			EmitSparks(origin, floorHeight, horizontalMove, deltaTime);
			isDragging = true;
		}
	}
	// こすっていない間に端数を持ち越すと、次に床へ触れた瞬間に溜まった分がまとめて出るため捨てる。
	// 出ている光のにじみは寿命が短いため、新しく出さなければすぐに消える。
	if (!isDragging)
	{
		mEmitBudget = 0.0f;
		mGlowBudget = 0.0f;
	}

	mPreviousContactPoint = contactPoint;
	mHasPreviousContact = true;
	mDebugSparkCount = static_cast<int>(mSparks.GetParticles().size());
}

void WeaponSparkEmitter::EnsureEffects()
{
	ParticleEffectLibrary& library = ParticleEffectLibrary::GetInstance();
	if (!mSparkEffect || mSparkEffectName != mLoadedSparkEffectName)
	{
		mLoadedSparkEffectName = mSparkEffectName;
		mSparkEffect = library.Get(mSparkEffectName);
		mSparks.SetEffect(mSparkEffect);
	}
	if (!mGlowEffect || mGlowEffectName != mLoadedGlowEffectName)
	{
		mLoadedGlowEffectName = mGlowEffectName;
		mGlowEffect = library.Get(mGlowEffectName);
		mGlows.SetEffect(mGlowEffect);
	}
	const std::size_t capacity = static_cast<std::size_t>(std::clamp(mMaxSparks, 1, MaxSparkCapacity));
	if (mSparks.GetCapacity() != capacity)
	{
		mSparks.SetCapacity(capacity);
	}
}

/**
 * @details
 * - モデルと刃のボーンが同じなら前回の頂点を使う
 * - 変わっていれば、指定したボーンに追従する頂点を集め直す
 */
bool WeaponSparkEmitter::EnsureBladeVertices(const SkeletalMesh& mesh)
{
	if (&mesh != mLoadedMesh || mBladeNodeName != mLoadedNodeName)
	{
		mLoadedMesh = &mesh;
		mLoadedNodeName = mBladeNodeName;
		// 見つからない場合も読み込み直すまで同じ結果になるため、警告はモデルかノード名が変わったときだけ出す。
		if (!mesh.CollectNodeVertexPositions(mBladeNodeName, BladeVertexMinimumWeight, mBladePositions))
		{
			std::cerr << "WeaponSparkEmitter: no vertices are bound to blade node '" << mBladeNodeName << "'." << std::endl;
		}
	}
	return !mBladePositions.empty();
}

/**
 * @details
 * - 描画するモデルの頂点と、そのモデルのポーズを計算した Animator のボーンがそろっていなければ終了する
 * - 刃の頂点をワールド空間へ移して、一番低い点を選ぶ
 * - 接点から床までを調べ、届く範囲に床があれば接地として記録する
 */
bool WeaponSparkEmitter::UpdateContact(Vector3& contactPoint, float& floorHeight)
{
	mIsTouchingFloor = false;
	const Animator* animator = mOwner->GetComponent<Animator>();
	const SkeletalMeshRenderer* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!animator || !renderer || !renderer->IsPoseSourceOf(*animator)) return false;

	const SkeletalMesh* mesh = renderer->GetMesh();
	Matrix nodeToWorld;
	if (!mesh || !EnsureBladeVertices(*mesh) ||
		!animator->TryGetNodeWorldMatrix(mBladeNodeName, nodeToWorld) ||
		!TryFindLowestPoint(mBladePositions, nodeToWorld, contactPoint))
	{
		return false;
	}

	// 接点より上の始点から、接点のさらに下へしきい値の分だけ届くレイにする。
	// こうすると当たった時点で「床が接点からしきい値以内にある」ことが分かり、高さを別に比べる必要が無い。
	// 刃が床へ食い込んでいる場合も、始点が床より上にあるため床の面に当たる。
	const float contactHeight = (std::max)(MathUtility::FiniteOr(mContactHeight, 0.0f), 0.0f);
	const Physics::Ray floorRay{ contactPoint + Vector3::Up * RayStartHeight, Vector3::Down, RayStartHeight + contactHeight };
	const Physics::RaycastHit floorHit = Physics::Raycast(floorRay, mOwner);
	if (floorHit.isHit)
	{
		floorHeight = floorRay.origin.y - floorHit.distance;
		mIsTouchingFloor = true;
	}
	return true;
}

void WeaponSparkEmitter::EmitSparks(const Vector3& origin, float floorHeight, const Vector3& horizontalMove, float deltaTime)
{
	const float distance = horizontalMove.Length();
	// 呼び出し側で長さがほぼ0の移動を除いているため、ここで割っても発散せず水平な単位ベクトルになる。
	const Vector3 dragDirection = horizontalMove / distance;

	// 引きずった刃の火花は一定の間隔では出ず途切れ途切れに散るため、距離に掛ける数を毎フレーム0～2倍の乱数で揺らす。
	// 乱数の平均は1なので、長い距離で見れば1単位あたりSparksPerDistance個になる。
	const float sparksPerDistance = (std::max)(MathUtility::FiniteOr(mSparksPerDistance, 0.0f), 0.0f);
	mEmitBudget += distance * sparksPerDistance * RandomUtility::Float01() * 2.0f;
	const int sparkCount = (std::min)(static_cast<int>(mEmitBudget), MaxSparksPerFrame);
	// 上限で出せなかった分は捨て、処理落ちの後に何フレームも多く出し続けないようにする。
	mEmitBudget = (std::min)(mEmitBudget - static_cast<float>(sparkCount), 1.0f);

	const Vector3 sparkDirection = CalculateSparkDirection(
		dragDirection,
		(std::max)(MathUtility::FiniteOr(mUpwardBias, 0.0f), 0.0f),
		(std::max)(MathUtility::FiniteOr(mBackwardBias, 0.0f), 0.0f));
	for (int index = 0; index < sparkCount; ++index)
	{
		// このフレームに刃先が通った線分上へ散らし、フレームレートが低くても火花が1点から塊で出ないようにする。
		const Vector3 position = origin - horizontalMove * RandomUtility::Float01();
		mSparks.Emit(position, sparkDirection, floorHeight);
	}

	// 光のにじみは削れている間ずっと接点に重ねるため、距離ではなく時間に比例して出す。
	// 大きさの異なる短い寿命の光が入れ替わり続けることで、明るさと大きさが揺らめいて見える。
	mGlowBudget += (std::max)(MathUtility::FiniteOr(mGlowRate, 0.0f), 0.0f) * deltaTime;
	const int glowCount = (std::min)(static_cast<int>(mGlowBudget), MaxGlowsPerFrame);
	mGlowBudget = (std::min)(mGlowBudget - static_cast<float>(glowCount), 1.0f);
	const float glowLift = mGlowEffect ? mGlowEffect->maxSize * 0.5f * GlowLiftRatio : 0.0f;
	for (int index = 0; index < glowCount; ++index)
	{
		mGlows.Emit(origin + Vector3::Up * glowLift, Vector3::Up);
	}
}

bool WeaponSparkEmitter::TryFindLowestPoint(const std::vector<Vector3>& nodePositions, const Matrix& nodeToWorld, Vector3& lowestPoint)
{
	if (nodePositions.empty())
	{
		return false;
	}

	float lowestHeight = FLT_MAX;
	for (const Vector3& nodePosition : nodePositions)
	{
		const Vector3 worldPosition = Vector3::Transform(nodePosition, nodeToWorld);
		if (worldPosition.y < lowestHeight)
		{
			lowestHeight = worldPosition.y;
			lowestPoint = worldPosition;
		}
	}
	return true;
}

Vector3 WeaponSparkEmitter::CalculateSparkDirection(const Vector3& dragDirection, float upwardBias, float backwardBias)
{
	// 床から跳ね上がる上向きを軸に、刃の後ろへ尾を引く成分を足し合わせる。
	// 強さの比が軸の傾きになるため、合計してから正規化して速さと切り離す。
	Vector3 direction = Vector3::Up * upwardBias - dragDirection * backwardBias;
	if (direction.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return Vector3::Up;
	}
	direction.Normalize();
	return direction;
}

void WeaponSparkEmitter::DrawTransparent(Renderer* renderer)
{
	if (!IsEnabled())
	{
		return;
	}
	mGlows.Draw(renderer);
	mSparks.Draw(renderer);
}

void WeaponSparkEmitter::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mDrawContact || !mHasContactPoint)
	{
		return;
	}
	// 床をこすっている間は橙、刃が床から離れている間は灰色にし、ContactHeightの調整結果を画面で確かめられるようにする。
	const Vector3 color = mIsTouchingFloor ? Vector3(1.0f, 0.5f, 0.0f) : Vector3(0.5f, 0.5f, 0.5f);
	DebugDraw::AddSphere(mLastContactPoint, DebugContactRadius, color, 12);
}

void WeaponSparkEmitter::DebugComponent()
{
	Component::DebugComponent();

	ImGui::SeparatorText("パーティクル");
	mSparkEditor.Draw("火花エフェクト", mSparkEffectName);
	mGlowEditor.Draw("光エフェクト", mGlowEffectName);
}
