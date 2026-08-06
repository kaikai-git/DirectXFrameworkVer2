#define NOMINMAX

#include "Physics.h"
#include "BoxCollider.h"
#include "Transform.h"
#include <DebugDraw.h>

Physics::RaycastHit Physics::Raycast(const Ray& ray, GameObject* owner)
{
    RaycastHit result;
    result.isHit = false;
    result.distance = ray.distance;
    result.hitObject = nullptr;

    // 方向は正規化する
    DirectX::SimpleMath::Vector3 dir = ray.direction;
    dir.Normalize();

    //シーン内のゲームオブジェクトからコライダーコンポーネントのあるものと判定をとる。
    if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
    {
        for (auto obj : scene->GetRawCurrentSceneGameObjects())
        {
            if (!obj)  {continue;}
            if (obj == owner)continue;          //自分自身なら処理しない
            if (!obj->GetActive()) continue;     

            BoxCollider* collider = obj->GetComponent<BoxCollider>();
            if (!collider || !collider->GetEnable()) continue;

            Transform* transform = obj->GetComponent<Transform>();
            if (!transform) continue;

            // AABB を取得（左下と右上）
            Vector3 size = collider->GetSize();

            DirectX::SimpleMath::Vector3 min;
            float halfX = (transform->GetWorldPosition().x * size.x) / 2;
            float halfY = (transform->GetWorldPosition().y * size.y) / 2;
            float halfZ = (transform->GetWorldPosition().z * size.z) / 2;


            min.x = transform->GetWorldPosition().x - halfX;
            min.y = transform->GetWorldPosition().y - halfY;
            min.z = transform->GetWorldPosition().z - halfZ;


            DirectX::SimpleMath::Vector3 max;
            max.x = transform->GetWorldPosition().x + halfX;
            max.y = transform->GetWorldPosition().y + halfY;
            max.z = transform->GetWorldPosition().z + halfZ;


            float tmin = 0.0f;              //スラブに入る時間
            float tmax = result.distance;   //スラブから出時間

            //レイとAABBの各方向のスラブが交差する区間を求める処理 短絡評価でXがfalseならそれ以降の処理はしない
            const bool intersects =
                UpdateRayAABBIntersectionInterval
                (
                    ray.origin.x,
                    dir.x,
                    min.x,
                    max.x,
                    tmin,
                    tmax
                ) &&
                UpdateRayAABBIntersectionInterval
                (
                    ray.origin.y,
                    dir.y,
                    min.y,
                    max.y,
                    tmin,
                    tmax
                ) &&
                UpdateRayAABBIntersectionInterval
                (
                    ray.origin.z,
                    dir.z,
                    min.z,
                    max.z,
                    tmin,
                    tmax
                );

            if (intersects)
            {
                result.isHit = true;
                result.distance = tmin;
                result.hitObject = obj;
            }
        }

    }

    return result;
}



bool Physics::UpdateRayAABBIntersectionInterval(
    const float rayOrigin,
    const float rayDirection,
    const float slabMin,
    const float slabMax,
    float& tMin,
    float& tMax)
{

    // レイがこの軸方向へ進んでいる場合
    if (fabs(rayDirection) > 0.0001f)      //fabs 浮動小数点数の絶対値を求める関数 fabs( 3.5) → 3.5 fabs(-3.5) → 3.5 0除算回避
    {
        // // スラブの最小面・最大面に到達するtを求める
        float tx1 = (slabMin - rayOrigin) / rayDirection;
        float tx2 = (slabMax - rayOrigin) / rayDirection;

        float t_enter = std::min(tx1, tx2);
        float t_exit = std::max(tx1, tx2);

        // X・Y・Zすべてに共通する区間変数へ更新
        tMin = std::max(tMin, t_enter);
        tMax = std::min(tMax, t_exit);

        // 共通区間が残っていれば交差可能
        return tMin <= tMax;
    }

    // レイがこの軸に平行な場合、
    // 開始位置がスラブ内ならこの軸では問題ない
    else
    {
        // レイがX軸に平行 → origin.x が min/max の間に無い場合は外れ
        return (rayOrigin >= slabMin && rayOrigin <= slabMax);
    }
}


void Physics::DrawRay(Physics::Ray ray, DirectX::SimpleMath::Vector3 color)
{
       //軽量化版
    DebugLine debugLine;
    debugLine.start = ray.origin;
    debugLine.end = ray.origin + ray.direction * ray.distance;
    debugLine.color = color;
    DebugDraw::AddLine(debugLine);
}
