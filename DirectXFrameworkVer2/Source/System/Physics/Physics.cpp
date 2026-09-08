#include "Physics.h"
#include "Collider.h"
#include "BoxCollider.h"
#include "MeshCollider.h"
#include "Transform.h"
#include <DebugDraw.h>
#include <algorithm>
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
	 
	//BoxColliderのローカル座標上の箱を、ワールド座標上の回転付きBoxへ 変換する DirectXのOBB判定を使用
	DirectX::BoundingOrientedBox CreateWorldBox(const BoxCollider& collider, const DirectX::SimpleMath::Matrix& worldMatrix)
	{
		const DirectX::SimpleMath::Vector3 halfSize = collider.GetSize() * 0.5f;
		DirectX::BoundingOrientedBox localBox(
			DirectX::XMFLOAT3(collider.GetCenter().x, collider.GetCenter().y, collider.GetCenter().z),
			DirectX::XMFLOAT3(std::fabs(halfSize.x), std::fabs(halfSize.y), std::fabs(halfSize.z)),
			DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
		DirectX::BoundingOrientedBox worldBox;
		localBox.Transform(worldBox, worldMatrix);
		return worldBox;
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
 * 現在の実装では、判定を行う側として使えるのはBoxColliderだけ
 * @param collider
 * @param colliderWorldMatrix
 * @param owner
 * @param layerMask
 * @return 
 */
Physics::CollisionHit Physics::OverlapCollider(const Collider& collider, const DirectX::SimpleMath::Matrix& colliderWorldMatrix, GameObject* owner, LayerMask layerMask)
{
	CollisionHit result{};
	//引数で明示されたColliderは形状として使用する。所持中などで無効でも問い合わせ可能にする。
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
	const DirectX::BoundingOrientedBox movingWorldBox = CreateWorldBox(*movingBox, colliderWorldMatrix);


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
				intersects = targetTransform && movingWorldBox.Intersects(CreateWorldBox(*targetBox, targetTransform->GetWorldMatrix()));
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
