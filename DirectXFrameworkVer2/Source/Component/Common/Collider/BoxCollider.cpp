#include "BoxCollider.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "GameObject.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>


/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
BoxCollider::BoxCollider(GameObject* owner, const int& updateOrder)
	: Collider(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterVector3Property("Size", "Size", size, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterVector3Property("Center", "Center", center, 0.1f);


}

void BoxCollider::StartRuntime()
{
    Collider::StartRuntime();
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



void BoxCollider::UpdateRuntime(float deltaTime)
{
}

void BoxCollider::DrawDebug(Renderer* renderer)
{
    if (!renderer || !isDrawDebug || !isEnabled || !Debugger::GetInstance().isDebug)
    {
        return;
    }

    if (!mTransform)
    {
        return;
    }

    DebugDraw::AddBox(
        center,
        size,
        mTransform->GetWolrdMatrix(),
        Vector3(0.0f, 1.0f, 0.0f));
}

bool BoxCollider::Raycast(const Physics::Ray& ray, float& outDistance) const
{
    outDistance = 0.0f;

    if (!mOwner || ray.distance <= 0.0f || ray.direction.LengthSquared() <= 0.000001f)
    {
        return false;
    }

    if (!mTransform)
    {
        return false;
    }

    const Matrix& world = mTransform->GetWorldMatrix();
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
    return GetWorldBox(mTransform ? mTransform->GetWorldMatrix() : Matrix::Identity);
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
	Component::LoadComponent(compJson);
	// 描画・衝突計算が参照する寸法を、従来と同じSetterで正にそろえる。
	SetSize(size.x, size.y, size.z);
}



/**
 * @brief メッシュへの再フィットとローカル形状の手動編集をInspectorで行う
 */
void BoxCollider::DebugComponent()
{
	Collider::DebugComponent();
	// 符号付きの入力も既存Setterで寸法の絶対値へ変換する。
	auto editedSize = size;
	if (ImGui::DragFloat3("Size", &editedSize.x, 0.1f))
	{
		SetSize(editedSize.x, editedSize.y, editedSize.z);
		GetProperties().NotifyUserEdited("Size");
	}
}

/** @brief 寸法の最終値を検証しReloadでの暗黙の符号補正を避ける */
bool BoxCollider::ValidateProperties(const nlohmann::json& values, std::string& error) const
{
    if (!values.contains("Size")) return true;
    const auto& value = values["Size"];
    const float x = value.is_array() ? value[0].get<float>() : value.at("x").get<float>();
    const float y = value.is_array() ? value[1].get<float>() : value.at("y").get<float>();
    const float z = value.is_array() ? value[2].get<float>() : value.at("z").get<float>();
    if (x < 0 || y < 0 || z < 0) { error = "Box寸法は負にできません"; return false; }
    return true;
}
