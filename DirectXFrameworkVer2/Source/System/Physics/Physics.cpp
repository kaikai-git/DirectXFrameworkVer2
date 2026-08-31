#include "Physics.h"
#include "Collider.h"
#include <DebugDraw.h>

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
