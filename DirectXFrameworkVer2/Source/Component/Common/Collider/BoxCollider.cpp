#include "BoxCollider.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "GameObject.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>


BoxCollider::BoxCollider(GameObject* owner, const int& updateOrder)
	: Collider(owner, updateOrder)
{
	componentName = "BoxCollider";

}

void BoxCollider::Start()
{
    Collider::Start();
}

/**
 * @brief メッシュローカルBoundsの中心と寸法をBoxColliderの初期値にする
 *
 * TransformのScaleをCollider寸法へ混ぜず、後続のワールド変換へ任せることで、
 * 追加後にScaleを変更してもメッシュとの相対的な覆い方を保つ。
 * @param bounds メッシュローカル空間の境界
 */
void BoxCollider::FitToMeshBounds(const MeshBounds& bounds)
{
	const Vector3 boundsCenter = bounds.GetCenter();
	const Vector3 boundsSize = bounds.GetSize();
	SetCenter(boundsCenter.x, boundsCenter.y, boundsCenter.z);
	SetSize(boundsSize.x, boundsSize.y, boundsSize.z);
}



void BoxCollider::Update(float deltaTime)
{
}

void BoxCollider::DrawDebug(Renderer* renderer)
{
    if (!renderer || !isDrawDebug || !isEnabled || !Debugger::GetInstance().isDebug)
    {
        return;
    }

    Transform* transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
    if (!transform)
    {
        return;
    }

    DebugDraw::AddBox(
        center,
        size,
        transform->GetWolrdMatrix(),
        Vector3(0.0f, 1.0f, 0.0f));
}

bool BoxCollider::Raycast(const Physics::Ray& ray, float& outDistance) const
{
    outDistance = 0.0f;

    if (!mOwner || ray.distance <= 0.0f || ray.direction.LengthSquared() <= 0.000001f)
    {
        return false;
    }

    Transform* transform = mOwner->GetComponent<Transform>();
    if (!transform)
    {
        return false;
    }

    const Matrix& world = transform->GetWorldMatrix();
    if (std::fabs(world.Determinant()) <= 0.000001f)
    {
        return false;
    }

    Vector3 worldDirection = ray.direction;
    worldDirection.Normalize();

    // レイの始点と終点をBoxのローカル空間へ変換する。
    // これにより、Transformで回転・拡縮されたBoxも見た目どおりに判定できる。
    const Matrix inverseWorld = world.Invert();
    const Vector3 localRayOrigin = Vector3::Transform(ray.origin, inverseWorld);
    const Vector3 worldRayEnd = ray.origin + worldDirection * ray.distance;
    const Vector3 localRayEnd = Vector3::Transform(worldRayEnd, inverseWorld);
    const Vector3 localRayDirection = localRayEnd - localRayOrigin;

    const Vector3 localHalf(
        std::fabs(size.x) * 0.5f,
        std::fabs(size.y) * 0.5f,
        std::fabs(size.z) * 0.5f);
    const Vector3 localMin = center - localHalf;
    const Vector3 localMax = center + localHalf;

    // tはレイ全体を0～1で表し、0が始点、1が指定距離の終点となる。
    float tMin = 0.0f;
    float tMax = 1.0f;

    //レイとAABBの各方向のスラブが交差する区間を求める処理 短絡評価でXがfalseならそれ以降の処理はしない
    const bool intersects =
        UpdateRayAABBIntersectionInterval
        (
            localRayOrigin.x,
            localRayDirection.x,
            localMin.x,
            localMax.x,
            tMin,
            tMax
        ) &&
        UpdateRayAABBIntersectionInterval
        (
            localRayOrigin.y,
            localRayDirection.y,
            localMin.y,
            localMax.y,
            tMin,
            tMax
        ) &&
        UpdateRayAABBIntersectionInterval
        (
            localRayOrigin.z,
            localRayDirection.z,
            localMin.z,
            localMax.z,
            tMin,
            tMax
        );

    if (!intersects)
    {
        return false;
    }

    outDistance = ray.distance * tMin;
    return true;
}


bool BoxCollider::UpdateRayAABBIntersectionInterval(
    float rayOrigin,
    float rayDirection,
    float slabMin,
    float slabMax,
    float& tMin,
    float& tMax)
{

    // レイがこの軸方向へ進んでいる場合
    if (std::fabs(rayDirection) > 0.000001f)      //fabs 浮動小数点数の絶対値を求める関数 fabs( 3.5) → 3.5 fabs(-3.5) → 3.5 0除算回避
    {
        // // スラブの最小面・最大面に到達するtを求める
        float tx1 = (slabMin - rayOrigin) / rayDirection;
        float tx2 = (slabMax - rayOrigin) / rayDirection;

        const float tEnter = (std::min)(tx1, tx2);
        const float tExit = (std::max)(tx1, tx2);

        // X・Y・Zすべてに共通する区間変数へ更新
        tMin = (std::max)(tMin, tEnter);
        tMax = (std::min)(tMax, tExit);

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


void BoxCollider::SetSize(float x, float y, float z)
{
    size.x = std::fabs(x);
    size.y = std::fabs(y);
    size.z = std::fabs(z);
}

void BoxCollider::SetCenter(float x, float y, float z)
{
    center.x = x;
    center.y = y;
    center.z = z;
}

DirectX::BoundingOrientedBox BoxCollider::GetWorldBox() const
{
    Transform* transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
    return GetWorldBox(transform ? transform->GetWorldMatrix() : Matrix::Identity);
}

DirectX::BoundingOrientedBox BoxCollider::GetWorldBox(const Matrix& world) const
{
    const Vector3 halfSize = size * 0.5f;
    DirectX::BoundingOrientedBox localBox(
        DirectX::XMFLOAT3(center.x, center.y, center.z),
        DirectX::XMFLOAT3(std::fabs(halfSize.x), std::fabs(halfSize.y), std::fabs(halfSize.z)),
        DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
    DirectX::BoundingOrientedBox worldBox;
    localBox.Transform(worldBox, world);
    return worldBox;
}

/// <summary>
/// AABBの当たり判定
/// </summary>
/// <param name="targetBC">相手のBoxCollider</param>
void BoxCollider::HitCheckAABB(BoxCollider* targetBC)
{
    //判定チェックに使う自分側の値取得
    float minThisX = GetCenter().x - GetSize().x;
    float minThisY = GetCenter().y - GetSize().y;
    float minThisZ = GetCenter().z - GetSize().z;
    float maxThisX = GetCenter().x + GetSize().x;
    float maxThisY = GetCenter().y + GetSize().y;
    float maxThisZ = GetCenter().z + GetSize().z;

    //判定チェックに使う相手側の値取得
    float minTargetX = targetBC->GetCenter().x - targetBC->GetSize().x;
    float minTargetY = targetBC->GetCenter().y - targetBC->GetSize().y;
    float minTargetZ = targetBC->GetCenter().z - targetBC->GetSize().z;
    float maxTargetX = targetBC->GetCenter().x + targetBC->GetSize().x;
    float maxTargetY = targetBC->GetCenter().y + targetBC->GetSize().y;
    float maxTargetZ = targetBC->GetCenter().z + targetBC->GetSize().z;

    bool hitXAxis = ((minThisX <= maxTargetX) && (maxThisX >= minTargetX));
    bool hitYAxis = ((minThisY <= maxTargetY) && (maxThisY >= minTargetY));
    bool hitZAxis = ((minThisZ <= maxTargetZ) && (maxThisZ >= minTargetZ));

    if (hitXAxis && hitYAxis && hitZAxis)
    {
        std::cout << "Hit" << std::endl;
    }

}

/**
 * @brief JSONからBoxColliderの設定を読み込む
 *
 * JSON内の「Size」「Center」「DrawCollider」を読み込み、
 * コライダーの大きさ、中心位置、デバッグ描画の有効状態に反映する。
 *
 * @param[in] compJson BoxColliderの設定情報が格納されたJSON
 */
void BoxCollider::LoadComponent(const nlohmann::json& compJson)
{
	Collider::LoadComponent(compJson);

    //コライダーサイズ
    if (compJson.contains("Size"))
    {
        auto& sizeJson = compJson["Size"];
        SetSize(
            sizeJson.value("x", 1.0f),
            sizeJson.value("y", 1.0f),
            sizeJson.value("z", 1.0f));
    }
    //コライダーセンター
    if (compJson.contains("Center"))
    {
        auto& centerJson = compJson["Center"];
        center.x = centerJson.value("x", 0.0f);
        center.y = centerJson.value("y", 0.0f);
        center.z = centerJson.value("z", 0.0f);
    }

}



nlohmann::json BoxCollider::SaveComponent()
{
    nlohmann::json compJson = Collider::SaveComponent();

    // コライダーのサイズ
    compJson["Size"] = { {"x", size.x}, {"y", size.y}, {"z", size.z} };

    // コライダーのセンターオフセット
    compJson["Center"] = { {"x", center.x}, {"y", center.y}, {"z", center.z} };

    return compJson;
}

/**
 * @brief メッシュへの再フィットとローカル形状の手動編集をInspectorで行う
 */
void BoxCollider::DebugComponent()
{
	Collider::DebugComponent();

    //コライダーサイズの変更
    {
        float size[3] = { this->GetSize().x, this->GetSize().y, this->GetSize().z };

        if (ImGui::DragFloat3("Size##", size, 0.1f))
        {
            this->SetSize(size[0], size[1], size[2]);

        }
    }
   

    //センター位置の変更
    {
        float center[3] = { this->GetCenter().x, this->GetCenter().y, this->GetCenter().z };

        if (ImGui::DragFloat3("Center##", center, 0.1f))
        {
            this->SetCenter(center[0], center[1], center[2]);

        }
    }

    std::string checkboxLabel = "Draw Collider##";
    bool isDrawDebug = this->GetDrawCollider();
    if (ImGui::Checkbox(checkboxLabel.c_str(), &isDrawDebug))
    {
        this->SetDrawCollider(isDrawDebug);
    }

    
}

