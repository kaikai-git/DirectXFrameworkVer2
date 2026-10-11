#include "Physics.h"
#include "CollisionMath.h"
#include "Collider.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Component/Common/Collider/MeshCollider.h"
#include "Transform.h"
#include "PhysicsQuery.h"
#include <DebugDraw.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
using namespace DirectX::SimpleMath;

namespace
{
    // 長さと長さの二乗は用途が異なるため、従来同値だった閾値も別名で管理する。
    constexpr float DirectionLengthSquaredEpsilon = 0.000001f;
    constexpr float MinimumSweepMovement = 0.000001f;
    // 浅いメッシュ重なりを押し出し対象から外し、誤差による位置補正を防ぐ。
    constexpr float MeshPenetrationEpsilon = 0.0001f;
    // 接線方向の接触と、候補の寄与率がほぼ同じ場合を区別して扱う。
    constexpr float ContactApproachEpsilon = 0.0001f;
    constexpr float ContactSelectionEpsilon = 0.000001f;
    // 小さな形状で分割幅が極小になることを防ぎつつ、形状の大きさに応じて経路を調べる。
    constexpr float MinimumSweepStepDistance = 0.01f;
    constexpr float BoxSweepStepFraction = 0.5f;
    constexpr float CapsuleSweepStepFraction = 0.25f;
    // 衝突位置の探索精度と処理量を、形状ごとの従来の回数に保つ。
    constexpr int BoxSweepRefinementCount = 5;
    constexpr int CapsuleSweepRefinementCount = 8;
    constexpr int MaxCapsuleSweepSubsteps = 256;

    /**
     * @brief カプセルと相手の形状の組み合わせを選び、接触法線と接触位置を取得する
     * @param capsule 判定するワールド空間のカプセル
     * @param targetCollider 接触を調べる相手Collider
     * @param targetTransform シーン走査で取得した相手のTransform。Boxのワールド姿勢に使用する
     * @param outNormal 形状判定が返す接触法線の出力先
     * @param outPosition 形状判定が返す接触位置の出力先
     * @return 対応する形状との重なりが見つかった場合はtrue
     */
    bool TestCapsuleOverlap(const Physics::Capsule& capsule, const Collider& targetCollider,
        Transform& targetTransform, Vector3& outNormal, Vector3& outPosition)
    {
        // 形状ごとの既存の座標取得経路を維持し、仮想姿勢とメッシュ内部の姿勢を混同しない。
        if (const auto* targetBox = dynamic_cast<const BoxCollider*>(&targetCollider))
        {
            return CollisionMath::CapsuleOverlapsBox(capsule,
                targetBox->GetWorldBox(targetTransform.GetWorldMatrix()), outNormal, outPosition);
        }
        if (const auto* targetCapsule = dynamic_cast<const CapsuleCollider*>(&targetCollider))
        {
            return CollisionMath::CapsuleOverlapsCapsule(capsule,
                targetCapsule->GetWorldCapsule(), outNormal, outPosition);
        }
        if (const auto* targetMesh = dynamic_cast<const MeshCollider*>(&targetCollider))
        {
            return targetMesh->IntersectsCapsule(capsule.bottom, capsule.top, capsule.radius,
                &outNormal, &outPosition);
        }
        return false;
    }

    /**
     * @brief 移動割合で指定した位置からシーンを調べ、最も移動を妨げる接触を選ぶ
     * @param startCapsule 半径を検証済みの移動開始カプセル
     * @param movement 要求された移動量
     * @param movementDistance CapsuleCastで求めた移動距離
     * @param owner 自己階層として判定から除外するGameObject
     * @param layerMask 衝突判定対象のレイヤー
     * @param movementRate 開始位置から終了位置までの移動割合
     * @param outHit 接触候補が見つかった場合に更新する結果
     * @return 移動を妨げる接触、または静止時の重なりが見つかった場合はtrue
     */
    bool TestCapsuleAt(const Physics::Capsule& startCapsule, const Vector3& movement,
        float movementDistance, GameObject* owner, LayerMask layerMask,
        float movementRate, Physics::SweepHit& outHit)
    {
        // 始点形状を直接変更せず、中心線の両端に同じ変位を与えてサンプル位置へ移す。
        const Vector3 offset = movement * movementRate;
        Physics::Capsule testCapsule = startCapsule;
        testCapsule.bottom += offset;
        testCapsule.top += offset;
        const float movementLengthSquared = movement.LengthSquared();
        // 移動距離によらず接触の妨げる割合を比較するため、方向だけを単位長にそろえる。
        const Vector3 movementDirection = movementLengthSquared > DirectionLengthSquaredEpsilon
            ? movement / std::sqrt(movementLengthSquared) : Vector3::Zero;
        float bestApproach = -FLT_MAX;
        bool foundCandidate = false;

        PhysicsQueryFilter filter{ owner, nullptr, layerMask };
        TraversePhysicsColliders(filter, [&](Collider* targetCollider, GameObject* object, Transform* targetTransform)
        {
            Vector3 normal = Vector3::Zero;
            Vector3 position = Vector3::Zero;
            const bool intersects = TestCapsuleOverlap(testCapsule, *targetCollider,
                *targetTransform, normal, position);

            if (!intersects)
            {
                return true;
            }

            if (normal.LengthSquared() <= DirectionLengthSquaredEpsilon)
            {
                // 完全に同心のCapsuleなどは接触法線を幾何的に決められない。
                // OverlapColliderでは結果だけが必要なため、固定軸を使用する。
                normal = movementLengthSquared > DirectionLengthSquaredEpsilon
                    ? movementDirection * -1.0f : Vector3::Up;
            }
            // 形状ごとの法線の長さが候補の優先順位に影響しないよう、単位法線で比較する。
            normal.Normalize();

            // 開始時から接触している床や、壁に沿うだけの接線方向の
            // 接触は移動を阻害しない。移動方向への寄与率で判定することで、
            // ダッシュ距離に応じて判定の閾値が変わらないようにする。
            const float approach = movementLengthSquared > DirectionLengthSquaredEpsilon
                ? -normal.Dot(movementDirection) : 0.0f;
            if (movementLengthSquared > DirectionLengthSquaredEpsilon && approach <= ContactApproachEpsilon)
            {
                return true;
            }

            // 同じサンプル位置で複数Colliderに接触した場合は、
            // 最も移動を妨げる法線を優先する。同程度の寄与率なら先に見つかった候補を維持する。
            if (foundCandidate && approach <= bestApproach + ContactSelectionEpsilon)
            {
                return true;
            }
            foundCandidate = true;
            bestApproach = approach;
            outHit.isHit = true;
            outHit.distance = movementDistance * movementRate;
            outHit.hitCollider = targetCollider;
            outHit.hitObject = object;
            outHit.position = position;
            outHit.normal = normal;
            return true;
        });

        return foundCandidate;
    }

    /**
     * @brief Boxの大きさに応じて経路を分割し、最初に重なる区間を二分探索する
     * @param collider 移動判定を行うBoxCollider
     * @param startWorldMatrix 移動開始時の位置・回転・スケールを表すワールド行列
     * @param movement 要求された移動量
     * @param owner 自己階層として判定から除外するGameObject
     * @param layerMask 衝突判定対象のレイヤー
     * @return 最初に重なったColliderと、探索で確定したBoxの位置
     */
    Physics::CollisionHit SweepBox(const BoxCollider& collider, const Matrix& startWorldMatrix,
        const Vector3& movement, GameObject* owner, LayerMask layerMask)
    {
        Physics::CollisionHit result{};
        const float movementDistance = movement.Length();
        // Boxの静止Sweepは従来どおり問い合わせを省略し、静止Overlapとは区別する。
        if (movementDistance <= MinimumSweepMovement)
        {
            return result;
        }

        const DirectX::SimpleMath::Vector3 startPosition(startWorldMatrix._41, startWorldMatrix._42, startWorldMatrix._43);
        result = Physics::OverlapCollider(collider, startWorldMatrix, owner, layerMask);    //開始位置ですでに重なっているか確認
        if (result.isHit)
        {
            result.position = startPosition;
            return result;
        }

        // 行列の基底ベクトル長から拡縮を取得し、ワールド空間の最短辺を分割幅の基準にする。
        // Colliderの最も短い辺の半分を基準に区切り、高速移動時のすり抜けを抑える。
        const float scaleX = DirectX::SimpleMath::Vector3(startWorldMatrix._11, startWorldMatrix._12, startWorldMatrix._13).Length();
        const float scaleY = DirectX::SimpleMath::Vector3(startWorldMatrix._21, startWorldMatrix._22, startWorldMatrix._23).Length();
        const float scaleZ = DirectX::SimpleMath::Vector3(startWorldMatrix._31, startWorldMatrix._32, startWorldMatrix._33).Length();
        const DirectX::SimpleMath::Vector3 worldSize(
            std::fabs(collider.GetSize().x * scaleX),
            std::fabs(collider.GetSize().y * scaleY),
            std::fabs(collider.GetSize().z * scaleZ));

        // 最短辺が極小でも分割数が過大にならないよう、分割幅に従来の下限を設ける。
        const float smallestSize = (std::min)(worldSize.x, (std::min)(worldSize.y, worldSize.z));
        const float maximumStepDistance = (std::max)(smallestSize * BoxSweepStepFraction, MinimumSweepStepDistance);

        //移動経路を何分割するか計算
        const int substepCount = (std::max)(1, static_cast<int>(std::ceil(movementDistance / maximumStepDistance)));
        const DirectX::SimpleMath::Vector3 endPosition = startPosition + movement;

        DirectX::SimpleMath::Matrix testWorldMatrix = startWorldMatrix;
        DirectX::SimpleMath::Vector3 previousPosition = startPosition;
        for (int substepIndex = 1; substepIndex <= substepCount; ++substepIndex)
        {
            const float movementRate = static_cast<float>(substepIndex) / static_cast<float>(substepCount);

            // 姿勢を変えずに位置だけを補間し、経路上で最初に重なる区間を探す。
            const DirectX::SimpleMath::Vector3 testPosition = DirectX::SimpleMath::Vector3::Lerp(startPosition, endPosition, movementRate);
            testWorldMatrix.Translation(testPosition);

            Physics::CollisionHit testHit = Physics::OverlapCollider(collider, testWorldMatrix, owner, layerMask);
            if (!testHit.isHit)
            {
                // 次の区間の非接触側を保持し、この区間では二分探索せず先へ進む。
                previousPosition = testPosition;
                continue;
            }

            //最初に重なった区間を二分探索し、衝突位置の誤差を小さくする
            DirectX::SimpleMath::Vector3 clearPosition = previousPosition;
            DirectX::SimpleMath::Vector3 collidedPosition = testPosition;
            for (int refinementIndex = 0; refinementIndex < BoxSweepRefinementCount; ++refinementIndex)
            {
                const DirectX::SimpleMath::Vector3 middlePosition = DirectX::SimpleMath::Vector3::Lerp(clearPosition, collidedPosition, 0.5f);
                testWorldMatrix.Translation(middlePosition);
                Physics::CollisionHit middleHit = Physics::OverlapCollider(collider, testWorldMatrix, owner, layerMask);
                if (middleHit.isHit)
                {
                    collidedPosition = middlePosition;
                    testHit = middleHit;
                }
                else
                {
                    clearPosition = middlePosition;
                }
            }

            testHit.position = collidedPosition;
            return testHit;
        }

        return result;
    }
}

/**
 * @brief 2つのColliderの重なりを解消する方向と深さを求める
 * @param first 押し出し方向を求めるCollider
 * @param firstWorld firstのワールド行列
 * @param second 衝突相手のCollider
 * @param secondWorld secondのワールド行列
 * @return 重なりの有無、押し出し方向、深さを含む結果
 */
Physics::PenetrationHit Physics::ComputePenetration(const Collider& first,
    const DirectX::SimpleMath::Matrix& firstWorld, const Collider& second,
    const DirectX::SimpleMath::Matrix& secondWorld)
{
    PenetrationHit result{};
    // 同一インスタンス同士は形状が重なっているように見えても自己衝突として扱わない。
    if (&first == &second) return result;

    // 形状ごとの最近点計算はCollisionMathへ委譲し、ここではColliderの組み合わせだけを選ぶ。
    const auto* capsuleA = dynamic_cast<const CapsuleCollider*>(&first);
    const auto* capsuleB = dynamic_cast<const CapsuleCollider*>(&second);
    const auto* boxA = dynamic_cast<const BoxCollider*>(&first);
    const auto* boxB = dynamic_cast<const BoxCollider*>(&second);
    if (capsuleA && capsuleB)
        result.isOverlapping = CollisionMath::CapsuleCapsulePenetration(
            capsuleA->GetWorldCapsule(firstWorld), capsuleB->GetWorldCapsule(secondWorld),
            result.direction, result.depth);
    else if (capsuleA && boxB)
        result.isOverlapping = CollisionMath::CapsuleBoxPenetration(
            capsuleA->GetWorldCapsule(firstWorld), boxB->GetWorldBox(secondWorld),
            result.direction, result.depth);
    else if (capsuleA)
    {
        if (const auto* meshB = dynamic_cast<const MeshCollider*>(&second))
        {
            Vector3 normal = Vector3::Zero;
            Vector3 position = Vector3::Zero;
            float depth = 0.0f;
            const Physics::Capsule worldCapsule = capsuleA->GetWorldCapsule(firstWorld);
            if (meshB->IntersectsCapsule(worldCapsule.bottom, worldCapsule.top,
                worldCapsule.radius, &normal, &position, &depth) && depth > MeshPenetrationEpsilon)
            {
                result.isOverlapping = true;
                result.direction = normal;
                result.depth = depth;
            }
        }
    }
    else if (boxA && capsuleB)
    {
        result.isOverlapping = CollisionMath::CapsuleBoxPenetration(
            capsuleB->GetWorldCapsule(secondWorld), boxA->GetWorldBox(firstWorld),
            result.direction, result.depth);
        // Capsule対Boxで得た方向はCapsule側を押し出す向きなので、引数順に合わせて反転する。
        result.direction = -result.direction;
    }
    if (result.isOverlapping) result.hitCollider = &second;
    return result;
}

/**
 * @brief シーン内のColliderへレイを照射し、最も近い衝突を返す
 * @param ray 発射するレイ
 * @param owner 自己衝突判定から除外するGameObject
 * @param adminLayerMask 衝突判定対象のレイヤー
 * @return 最も近いColliderとの衝突結果
 */
Physics::RaycastHit Physics::Raycast(const Ray& ray, GameObject* owner, LayerMask adminLayerMask)
{
    RaycastHit result{};
    result.distance = ray.distance;

    if (ray.distance <= 0.0f || ray.direction.LengthSquared() <= DirectionLengthSquaredEpsilon)
    {
        return result;
    }

    PhysicsQueryFilter filter{ owner, nullptr, adminLayerMask };
    TraversePhysicsColliders(filter, [&](Collider* collider, GameObject* object, Transform*)
    {
        // 各Colliderのレイ判定結果から、Raycast側で最短距離だけを採用する。
        float hitDistance = 0.0f;
        if (collider->Raycast(ray, hitDistance) &&
            hitDistance >= 0.0f &&
            hitDistance <= result.distance)
        {
            result.isHit = true;
            result.distance = hitDistance;
            result.hitObject = object;
        }
        return true;
    });

    return result;
}

bool Physics::IsOccluded(const Ray& ray, GameObject* owner, const GameObject* target, float tolerance)
{
    // このエンジンにはトリガー用のColliderが無く、移動を遮るものは視線も遮るため、全レイヤーを遮蔽物とする。
    const RaycastHit hit = Raycast(ray, owner);
    if (!hit.isHit || !hit.hitObject)
    {
        return false;
    }

    // 対象自身や子のColliderに最初に当たった場合は、対象まで視線が通っている。
    for (const GameObject* current = hit.hitObject; current; current = current->GetParent())
    {
        if (current == target)
        {
            return false;
        }
    }

    // 壁に少し埋め込まれたスイッチなどでは、対象の表面とほぼ同じ距離で壁の面に当たる。
    // その面まで遮蔽とすると調査できなくなるため、対象の手前tolerance以内のヒットは無視する。
    return hit.distance < ray.distance - tolerance;
}

/**
 * @brief 指定された姿勢のColliderと、現在のシーンに存在するColliderとの重なりを調べる
 * 判定を行う側としてBoxColliderとCapsuleColliderを使用できる
 * @param collider 判定する側のCollider
 * @param colliderWorldMatrix 判定する側のワールド行列
 * @param owner 判定から除外する所有者
 * @param layerMask 判定対象にするレイヤー
 * @return 衝突結果
 */
Physics::CollisionHit Physics::OverlapCollider(const Collider& collider, const DirectX::SimpleMath::Matrix& colliderWorldMatrix, GameObject* owner, LayerMask layerMask)
{
	CollisionHit result{};
	//引数で明示されたColliderは形状として使用する。所持中などで無効でも問い合わせ可能にする。
	if (const auto* movingCapsule = dynamic_cast<const CapsuleCollider*>(&collider))
	{
		const auto hit = CapsuleCast(movingCapsule->GetWorldCapsule(colliderWorldMatrix),
			DirectX::SimpleMath::Vector3::Zero, owner ? owner : collider.GetOwner(), layerMask);
		return {hit.isHit, hit.hitCollider, hit.hitObject, hit.position};
	}
	const BoxCollider* movingBox = dynamic_cast<const BoxCollider*>(&collider);
	if (!movingBox)
	{
		return result;
	}

	//BoxColliderをワールド座標のOBBへ変換
	const DirectX::BoundingOrientedBox movingWorldBox = movingBox->GetWorldBox(colliderWorldMatrix);

	PhysicsQueryFilter filter{ owner, collider.GetOwner(), layerMask };
	TraversePhysicsColliders(filter, [&](Collider* targetCollider, GameObject* object, Transform*)
	{
		bool intersects = false;

		//BoxCollider同士の場合はOBB同士で判定
		if (const auto* targetBox = dynamic_cast<const BoxCollider*>(targetCollider))
		{
			intersects = movingWorldBox.Intersects(targetBox->GetWorldBox(
				object->GetComponent<Transform>()->GetWorldMatrix()));
		}
		else if (const auto* targetCapsule = dynamic_cast<const CapsuleCollider*>(targetCollider))
		{
			DirectX::SimpleMath::Vector3 normal, position;
			intersects = CollisionMath::CapsuleOverlapsBox(
				targetCapsule->GetWorldCapsule(), movingWorldBox, normal, position);
		}
		//BoxColliderとMeshColliderの場合は、MeshCollider側の判定を呼ぶ
		else if (const auto* targetMesh = dynamic_cast<const MeshCollider*>(targetCollider))
		{
			intersects = targetMesh->IntersectsBox(*movingBox, colliderWorldMatrix);
		}

		if (!intersects)
		{
			return true;
		}
		result.isHit = true;
		result.hitCollider = targetCollider;
		result.hitObject = object;
		return false;
	});

	return result;
}

/**
 * @brief Colliderを移動させたとき、移動区間の途中で衝突するかを調べる
 * @param collider 移動判定を行うCollider
 * @param startWorldMatrix 移動開始時のワールド行列
 * @param movement 移動量
 * @param owner 自己衝突判定から除外するGameObject
 * @param layerMask 衝突判定対象のレイヤー
 * @return 移動区間中の最初の衝突結果
 */
Physics::CollisionHit Physics::SweepCollider(
	const Collider& collider,
	const DirectX::SimpleMath::Matrix& startWorldMatrix,
	const DirectX::SimpleMath::Vector3& movement,
	GameObject* owner,
	LayerMask layerMask)
{
    if (const auto* movingCapsule = dynamic_cast<const CapsuleCollider*>(&collider))
    {
        const auto hit = CapsuleCast(movingCapsule->GetWorldCapsule(startWorldMatrix), movement,
            owner ? owner : collider.GetOwner(), layerMask);
        return {hit.isHit, hit.hitCollider, hit.hitObject, hit.position};
    }
    if (const auto* movingBox = dynamic_cast<const BoxCollider*>(&collider))
    {
        return SweepBox(*movingBox, startWorldMatrix, movement, owner, layerMask);
    }
    return {};
}

/**
 * @brief 指定したカプセルを移動させ、最初に接触するColliderを返す
 * @param capsule 移動開始時のワールド空間カプセル
 * @param movement 移動量
 * @param owner 自己衝突判定から除外するGameObject
 * @param layerMask 衝突判定対象のレイヤー
 * @return 移動区間中の最初の接触結果
 */
Physics::SweepHit Physics::CapsuleCast(
	const Capsule& capsule,
	const DirectX::SimpleMath::Vector3& movement,
	GameObject* owner,
	LayerMask layerMask)
{
	SweepHit result{};
	const float radius = (std::max)(capsule.radius, 0.0f);
	const float movementDistance = movement.Length();
	if (radius <= 0.0f)
	{
		return result;
	}

	Capsule startCapsule = capsule;
	startCapsule.radius = radius;


	SweepHit startHit{};
	if (TestCapsuleAt(startCapsule, movement, movementDistance, owner, layerMask, 0.0f, startHit))
	{
		return startHit;
	}
	if (movementDistance <= MinimumSweepMovement)
	{
		return result;
	}

	// 半径の1/4以下に区切って連続判定し、薄い柱や角を飛び越えないようにする。
	const float maximumStepDistance = (std::max)(radius * CapsuleSweepStepFraction, MinimumSweepStepDistance);
	const int substepCount = (std::min)(
		MaxCapsuleSweepSubsteps,
		(std::max)(1, static_cast<int>(std::ceil(movementDistance / maximumStepDistance))));
	float previousRate = 0.0f;
	for (int substepIndex = 1; substepIndex <= substepCount; ++substepIndex)
	{
		const float currentRate = static_cast<float>(substepIndex) / static_cast<float>(substepCount);
		SweepHit testHit{};
		if (!TestCapsuleAt(startCapsule, movement, movementDistance, owner, layerMask, currentRate, testHit))
		{
			// 次に接触した区間を絞り込めるよう、最後に接触しなかった割合を保持する。
			previousRate = currentRate;
			continue;
		}

		float clearRate = previousRate;
		float collidedRate = currentRate;
		// 最初に接触した区間を二分探索し、接触距離の誤差を抑える。
		for (int refinementIndex = 0; refinementIndex < CapsuleSweepRefinementCount; ++refinementIndex)
		{
			const float middleRate = (clearRate + collidedRate) * 0.5f;
			SweepHit middleHit{};
			if (TestCapsuleAt(startCapsule, movement, movementDistance, owner, layerMask, middleRate, middleHit))
			{
				collidedRate = middleRate;
				testHit = middleHit;
			}
			else
			{
				clearRate = middleRate;
			}
		}

		testHit.distance = movementDistance * collidedRate;
		return testHit;
	}

	result.distance = movementDistance;
	return result;
}



/**
 * @brief レイの向きと指定距離を使ってデバッグ線を登録する
 * @param ray 描画するレイの始点・向き・距離
 * @param color デバッグ線の色
 * @param duration デバッグ線を表示する秒数
 */
void Physics::DrawRay(
    Physics::Ray ray,
    DirectX::SimpleMath::Vector3 color,
    float duration)
{
    DirectX::SimpleMath::Vector3 direction = ray.direction;
    if (direction.LengthSquared() <= DirectionLengthSquaredEpsilon)
    {
        return;
    }
    // 入力方向の長さにかかわらず、指定したレイ距離と描画線の長さを一致させる。
    direction.Normalize();

    DebugLine debugLine;
    debugLine.start = ray.origin;
    debugLine.end = ray.origin + direction * ray.distance;
    debugLine.color = color;
    DebugDraw::AddLine(debugLine, duration);
}
