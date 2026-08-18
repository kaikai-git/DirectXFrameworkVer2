#define NOMINMAX

#include "Physics.h"
#include "BoxCollider.h"
#include "Transform.h"
#include <DebugDraw.h>



Physics::RaycastHit Physics::Raycast(const Ray& ray, GameObject* owner, LayerMask adminLayerMask)
{
    RaycastHit result{};
    result.distance = ray.distance;

    if (ray.distance <= 0.0f || ray.direction.LengthSquared() <= 0.000001f)
    {
        return result;
    }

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

            //レイヤーマスク判定
            LayerMask objBit = (1u << static_cast<uint32_t>(obj->GetLayer()));
            if ((adminLayerMask & objBit) == 0) continue;  



            BoxCollider* collider = obj->GetComponent<BoxCollider>();
            if (!collider || !collider->GetEnable()) continue;

            Transform* transform = obj->GetComponent<Transform>();
            if (!transform) continue;

            // BoxColliderのローカル中心と半径を、Transformを考慮した
            // ワールド空間のAABBへ変換する。
            const Vector3 localHalf = collider->GetSize() * 0.5f;
            const Matrix& world = transform->GetWorldMatrix();
            const Vector3 worldCenter = Vector3::Transform(collider->GetCenter(), world);

            // 回転したBoxを包むAABBの各軸半径。
            // 行列の絶対値を使うことで、回転・拡縮の両方を反映する。
            const Vector3 worldHalf(
                std::fabs(world._11) * localHalf.x +
                std::fabs(world._21) * localHalf.y +
                std::fabs(world._31) * localHalf.z,

                std::fabs(world._12) * localHalf.x +
                std::fabs(world._22) * localHalf.y +
                std::fabs(world._32) * localHalf.z,

                std::fabs(world._13) * localHalf.x +
                std::fabs(world._23) * localHalf.y +
                std::fabs(world._33) * localHalf.z);

            const Vector3 min = worldCenter - worldHalf;
            const Vector3 max = worldCenter + worldHalf;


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

            if (intersects && tmin <= result.distance)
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


void Physics::DrawRay(
    Physics::Ray ray,
    DirectX::SimpleMath::Vector3 color,
    float duration)
{
    Vector3 direction = ray.direction;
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
