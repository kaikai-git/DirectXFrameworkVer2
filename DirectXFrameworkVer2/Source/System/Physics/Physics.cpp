#include "Physics.h"
#include "CollisionMath.h"
#include "Collider.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "MeshCollider.h"
#include "Transform.h"
#include <DebugDraw.h>
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
    //owner自身と、その子孫オブジェクトを自己判定の対象から除外する。
    bool IsOwnerOrDescendant(GameObject* object, GameObject* owner)
    {
        if (!object || !owner)
        {
            return false;
        }

        for (GameObject* current = object; current; current = current->GetParent())
        {
            if (current == owner)
            {
                return true;
            }
        }

        return false;
    }
}


Physics::RaycastHit Physics::Raycast(const Ray& ray, GameObject* owner, LayerMask adminLayerMask)
{
    RaycastHit result{};
    result.distance = ray.distance;

    if (ray.distance <= 0.0f || ray.direction.LengthSquared() <= 0.000001f)
    {
        return result;
    }

    //シーン内のゲームオブジェクトからコライダーコンポーネントのあるものと判定をとる。
    if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
    {
        for (auto obj : scene->GetRawCurrentSceneGameObjects())
        {
            if (!obj)  {continue;}
            if (IsOwnerOrDescendant(obj, owner))continue; //自分自身と子孫なら処理しない
            if (!obj->GetActive()) continue;     

            //レイヤーマスク判定
            LayerMask objBit = (1u << static_cast<uint32_t>(obj->GetLayer()));
            if ((adminLayerMask & objBit) == 0) continue;  

            // 同じGameObjectに複数種類のColliderがある場合も、すべて判定する。
            for (const auto& component : obj->components)
            {
                Collider* collider = dynamic_cast<Collider*>(component.get());
                if (!collider || !collider->GetEnable())
                {
                    continue;
                }

                float hitDistance = 0.0f;
                if (collider->Raycast(ray, hitDistance) &&
                    hitDistance >= 0.0f &&
                    hitDistance <= result.distance)
                {
                    result.isHit = true;
                    result.distance = hitDistance;
                    result.hitObject = obj;
                }
            }
        }

    }

    return result;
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

	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene)
	{
		return result;
	}

	//BoxColliderをワールド座標のOBBへ変換
	const DirectX::BoundingOrientedBox movingWorldBox = movingBox->GetWorldBox(colliderWorldMatrix);


	for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
	{
		if (!object || !object->GetActive() || object == collider.GetOwner() || IsOwnerOrDescendant(object, owner))
		{
			continue;
		}

		const LayerMask objectLayer = 1u << static_cast<uint32_t>(object->GetLayer());
		if ((layerMask & objectLayer) == 0)
		{
			continue;
		}

		for (const auto& component : object->components)
		{
			Collider* targetCollider = dynamic_cast<Collider*>(component.get());
			if (!targetCollider || !targetCollider->GetEnable())
			{
				continue;
			}

			bool intersects = false;

			//BoxCollider同士の場合はOBB同士で判定
			if (const BoxCollider* targetBox = dynamic_cast<const BoxCollider*>(targetCollider))
			{
				Transform* targetTransform = object->GetComponent<Transform>();
				intersects = targetTransform && movingWorldBox.Intersects(targetBox->GetWorldBox(targetTransform->GetWorldMatrix()));
			}

			else if (const auto* targetCapsule = dynamic_cast<const CapsuleCollider*>(targetCollider))
			{
				DirectX::SimpleMath::Vector3 normal, position;
				intersects = object->GetComponent<Transform>() &&
					CollisionMath::CapsuleOverlapsBox(targetCapsule->GetWorldCapsule(), movingWorldBox, normal, position);
			}

			//BoxColliderとMeshColliderの場合は、MeshCollider側の判定を呼ぶ
			else if (const MeshCollider* targetMesh = dynamic_cast<const MeshCollider*>(targetCollider))
			{
				intersects = targetMesh->IntersectsBox(*movingBox, colliderWorldMatrix);
			}

			if (intersects)
			{
				result.isHit = true;
				result.hitCollider = targetCollider;
				result.hitObject = object;
				return result;
			}
		}
	}

	return result;
}

/// @brief Colliderを移動させたとき、移動区間の途中で衝突するかを調べる
Physics::CollisionHit Physics::SweepCollider(
	const Collider& collider,
	const DirectX::SimpleMath::Matrix& startWorldMatrix,
	const DirectX::SimpleMath::Vector3& movement,
	GameObject* owner,
	LayerMask layerMask)
{
	CollisionHit result{};
	if (const auto* movingCapsule = dynamic_cast<const CapsuleCollider*>(&collider))
	{
		const auto hit = CapsuleCast(movingCapsule->GetWorldCapsule(startWorldMatrix), movement,
			owner ? owner : collider.GetOwner(), layerMask);
		return {hit.isHit, hit.hitCollider, hit.hitObject, hit.position};
	}
	const BoxCollider* movingBox = dynamic_cast<const BoxCollider*>(&collider);
	const float movementDistance = movement.Length();
	if (!movingBox || movementDistance <= 0.000001f)
	{
		return result;
	}

	const DirectX::SimpleMath::Vector3 startPosition(startWorldMatrix._41, startWorldMatrix._42, startWorldMatrix._43);
	result = OverlapCollider(collider, startWorldMatrix, owner, layerMask);	//開始位置ですでに重なっているか確認
	if (result.isHit)
	{
		result.position = startPosition;
		return result;
	}

	//Colliderの最も短い辺の半分以下で区切り、高速移動時のすり抜けを抑える
	const float scaleX = DirectX::SimpleMath::Vector3(startWorldMatrix._11, startWorldMatrix._12, startWorldMatrix._13).Length();
	const float scaleY = DirectX::SimpleMath::Vector3(startWorldMatrix._21, startWorldMatrix._22, startWorldMatrix._23).Length();
	const float scaleZ = DirectX::SimpleMath::Vector3(startWorldMatrix._31, startWorldMatrix._32, startWorldMatrix._33).Length();
	const DirectX::SimpleMath::Vector3 worldSize(
		std::fabs(movingBox->GetSize().x * scaleX),
		std::fabs(movingBox->GetSize().y * scaleY),
		std::fabs(movingBox->GetSize().z * scaleZ));

	//1回に調べる移動距離を決める
	const float smallestSize = (std::min)(worldSize.x, (std::min)(worldSize.y, worldSize.z));
	const float maximumStepDistance = (std::max)(smallestSize * 0.5f, 0.01f);

	//移動経路を何分割するか計算
	const int substepCount = (std::max)(1, static_cast<int>(std::ceil(movementDistance / maximumStepDistance)));
	const DirectX::SimpleMath::Vector3 endPosition = startPosition + movement;

	DirectX::SimpleMath::Matrix testWorldMatrix = startWorldMatrix;
	DirectX::SimpleMath::Vector3 previousPosition = startPosition;
	for (int substepIndex = 1; substepIndex <= substepCount; ++substepIndex)
	{
		const float movementRate = static_cast<float>(substepIndex) / static_cast<float>(substepCount);

		//分割位置ごとにOverlapColliderを実行
		const DirectX::SimpleMath::Vector3 testPosition = DirectX::SimpleMath::Vector3::Lerp(startPosition, endPosition, movementRate);
		testWorldMatrix.Translation(testPosition);

		CollisionHit testHit = OverlapCollider(collider, testWorldMatrix, owner, layerMask);
		if (!testHit.isHit)
		{
			previousPosition = testPosition;
			continue;
		}

		//最初に重なった区間を二分探索し、衝突位置の誤差を小さくする
		DirectX::SimpleMath::Vector3 clearPosition = previousPosition;
		DirectX::SimpleMath::Vector3 collidedPosition = testPosition;
		for (int refinementIndex = 0; refinementIndex < 5; ++refinementIndex)
		{
			const DirectX::SimpleMath::Vector3 middlePosition = DirectX::SimpleMath::Vector3::Lerp(clearPosition, collidedPosition, 0.5f);
			testWorldMatrix.Translation(middlePosition);
			CollisionHit middleHit = OverlapCollider(collider, testWorldMatrix, owner, layerMask);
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

Physics::SweepHit Physics::CapsuleCast(
	const Capsule& capsule,
	const DirectX::SimpleMath::Vector3& movement,
	GameObject* owner,
	LayerMask layerMask)
{
	using namespace DirectX::SimpleMath;
	SweepHit result{};
	const float radius = (std::max)(capsule.radius, 0.0f);
	const float movementDistance = movement.Length();
	if (radius <= 0.0f)
	{
		return result;
	}

	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene)
	{
		return result;
	}

	Capsule startCapsule = capsule;
	startCapsule.radius = radius;

	// 指定位置のカプセルとシーン内Colliderの重なりを調べる。
	auto testAt = [&](float movementRate, SweepHit& outHit)
	{
		const Vector3 offset = movement * movementRate;
		Capsule testCapsule = startCapsule;
		testCapsule.bottom += offset;
		testCapsule.top += offset;

		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (!object || !object->GetActive() || IsOwnerOrDescendant(object, owner))
			{
				continue;
			}

			const LayerMask objectLayer = 1u << static_cast<uint32_t>(object->GetLayer());
			if ((layerMask & objectLayer) == 0)
			{
				continue;
			}

			for (const auto& component : object->components)
			{
				Collider* targetCollider = dynamic_cast<Collider*>(component.get());
				if (!targetCollider || !targetCollider->GetEnable())
				{
					continue;
				}

				Vector3 normal = Vector3::Zero;
				Vector3 position = Vector3::Zero;
				bool intersects = false;
				if (const BoxCollider* targetBox = dynamic_cast<const BoxCollider*>(targetCollider))
				{
					Transform* targetTransform = object->GetComponent<Transform>();
					if (targetTransform)
					{
						intersects = CollisionMath::CapsuleOverlapsBox(
							testCapsule,
							targetBox->GetWorldBox(targetTransform->GetWorldMatrix()),
							normal,
							position);
					}
				}
				else if (const auto* targetCapsule = dynamic_cast<const CapsuleCollider*>(targetCollider))
				{
					intersects = object->GetComponent<Transform>() && CollisionMath::CapsuleOverlapsCapsule(
						 testCapsule, targetCapsule->GetWorldCapsule(), normal, position);
				}
				else if (const MeshCollider* targetMesh = dynamic_cast<const MeshCollider*>(targetCollider))
				{
					intersects = targetMesh->IntersectsCapsule(
						testCapsule.bottom,
						testCapsule.top,
						testCapsule.radius,
						&normal,
						&position);
				}

				if (!intersects)
				{
					continue;
				}

				if (normal.LengthSquared() <= 0.000001f)
				{
					normal = movement * -1.0f;
					normal.Normalize();
				}
				// 開始時から接触している床や、壁に沿うだけの接線方向の
				// 接触は移動を阻害しない。進行方向へ食い込む面だけを返す。
				if (movementDistance > 0.000001f && normal.Dot(movement) >= -0.00001f)
				{
					continue;
				}

				outHit.isHit = true;
				outHit.distance = movementDistance * movementRate;
				outHit.hitCollider = targetCollider;
				outHit.hitObject = object;
				outHit.position = position;
				outHit.normal = normal;
				return true;
			}
		}

		return false;
	};

	SweepHit startHit{};
	if (testAt(0.0f, startHit))
	{
		return startHit;
	}
	if (movementDistance <= 0.000001f)
	{
		return result;
	}

	// 半径の1/4以下に区切って連続判定し、薄い柱や角を飛び越えないようにする。
	const float maximumStepDistance = (std::max)(radius * 0.25f, 0.01f);
	const int substepCount = (std::min)(
		256,
		(std::max)(1, static_cast<int>(std::ceil(movementDistance / maximumStepDistance))));
	float previousRate = 0.0f;
	for (int substepIndex = 1; substepIndex <= substepCount; ++substepIndex)
	{
		const float currentRate = static_cast<float>(substepIndex) / static_cast<float>(substepCount);
		SweepHit testHit{};
		if (!testAt(currentRate, testHit))
		{
			previousRate = currentRate;
			continue;
		}

		float clearRate = previousRate;
		float collidedRate = currentRate;
		for (int refinementIndex = 0; refinementIndex < 8; ++refinementIndex)
		{
			const float middleRate = (clearRate + collidedRate) * 0.5f;
			SweepHit middleHit{};
			if (testAt(middleRate, middleHit))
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





void Physics::DrawRay(
    Physics::Ray ray,
    DirectX::SimpleMath::Vector3 color,
    float duration)
{
    DirectX::SimpleMath::Vector3 direction = ray.direction;
    if (direction.LengthSquared() <= 0.000001f)
    {
        return;
    }
    direction.Normalize();

    DebugLine debugLine;
    debugLine.start = ray.origin;
    debugLine.end = ray.origin + direction * ray.distance;
    debugLine.color = color;
    DebugDraw::AddLine(debugLine, duration);
}
