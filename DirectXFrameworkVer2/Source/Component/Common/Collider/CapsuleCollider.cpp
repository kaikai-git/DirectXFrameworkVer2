#include "CapsuleCollider.h"
#include "Physics/CollisionMath.h"
#include "GameObject.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
CapsuleCollider::CapsuleCollider(GameObject* owner, const int& updateOrder)
    : Collider(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("Radius", "Radius", radius, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("Height", "Height", height, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterVector3Property("Center", "Center", center, 0.1f);

}

void CapsuleCollider::StartRuntime()
{
    Collider::StartRuntime();
}


/**
 * @brief メッシュ全体を包むローカルY軸カプセルの初期寸法を求める
 *
 * XZ矩形の対角半分を半径に採用して角まで覆い、上下端を円柱部に含めるために
 * BoundsのY寸法へ両端分の半径を加えた全高を設定する。
 * @param bounds メッシュローカル空間の境界
 */
void CapsuleCollider::FitToMeshBounds(const MeshBounds& bounds)
{
    const Vector3 boundsSize = bounds.GetSize();
    const Vector3 boundsCenter = bounds.GetCenter();
    const float halfWidth = boundsSize.x * 0.5f;
    const float halfDepth = boundsSize.z * 0.5f;
    const float fittedRadius = std::sqrt(halfWidth * halfWidth + halfDepth * halfDepth);

    SetCenter(boundsCenter);
    SetRadius(fittedRadius);
    SetHeight(boundsSize.y + fittedRadius * 2.0f);
}

/**
 * @brief カプセルの半径を設定する
 * @param value 新しい半径
 */
void CapsuleCollider::SetRadius(float value)
{
    radius =  (std::max)(value, 0.0f);

    // 高さが半径の直径を下回ると、上下の半球が重なってカプセルの形状定義が崩れる。
    // 半径を後から大きく変更した場合も有効なカプセルを維持するため、高さを同時に引き上げる。
    height = (std::max)(height, radius * 2.0f);
}

/**
 * @brief カプセルの基準高さを設定する
 * @param value 上下の半球を含む全高
 */
void CapsuleCollider::SetHeight(float value)
{

    // 高さは上下の半球の直径以上でなければならない。
    // これを下回る値を許すと、円柱部分の長さが負になり、底面と上面の位置関係を一意に扱えない。
    height =  (std::max)(value, radius * 2.0f);
}

/**
 * @brief ローカル座標上の形状中心を設定する
 * @param x X座標
 * @param y Y座標
 * @param z Z座標
 */
void CapsuleCollider::SetCenter(float x, float y, float z)
{
    center = Vector3(x, y, z);
}

/**
 * @brief ローカル座標上の形状中心を設定する
 * @param x X座標
 * @param y Y座標
 * @param z Z座標
 */
void CapsuleCollider::SetCenter(Vector3 _center)
{
    center = _center;
}

/**
 * @brief 所有GameObjectのTransformを使ってワールド空間のカプセルを取得する
 * @return ワールド空間上のカプセル
 */
Physics::Capsule CapsuleCollider::GetWorldCapsule() const
{
    return GetWorldCapsule(mTransform ? mTransform->GetWorldMatrix() : Matrix::Identity);
}

/**
 * @brief 指定したワールド行列を使ってワールド空間のカプセルを取得する
 * @param world カプセルへ適用するワールド行列
 * @return ワールド空間上のカプセル
 */
Physics::Capsule CapsuleCollider::GetWorldCapsule(const Matrix& world) const
{
    // 通常はheightを使い、しゃがみなどの状態遷移中だけruntimeHeightを使う。
    // runtimeHeightは保存値を汚さずに、移動判定と描画へ同じ一時形状を渡すための値
    float activeHeight = 0.0f;  //今この瞬間に使うカプセルの高さ

    //しゃがみ中などで runtimeHeight が設定されている場合
    if (runtimeHeight >= 0.0f)
    {
        activeHeight = (std::max)(runtimeHeight, radius * 2.0f);
    }
    else
    {
        activeHeight = height;
    }

    // 高さを縮めるときに中心を下へ、伸ばすときに中心を上へ移動させることで、
    // カプセルの底面を基準位置に固定する。これにより、しゃがみ中に足元まで動いてしまうのを防ぐ。
    const Vector3 activeCenter = center + Vector3::Up * ((activeHeight - height) * 0.5f);

    // 全高は「中心線の長さ + 上下の半径」なので、中心線の片側の長さは高さの半分から半径を引いて求める。
    // 高さが直径と同じ場合は球になるため、負の長さを0に制限する。
    const float halfSegment = (std::max)(activeHeight * 0.5f - radius, 0.0f);

    // 非等方スケールでは本来カプセルが楕円体に変形するが、Physics::Capsuleの半径は1つしか持てない。
    // 最大軸の倍率を使うことで、変形後のカプセルが実際の形状より小さくなって判定をすり抜けるのを防ぐ。
    const float scale = (std::max)({world.Right().Length(), world.Up().Length(), world.Backward().Length()});
    Physics::Capsule result;

    // bottomとtopはカプセル全体の端点ではなく、上下の半球の中心を結ぶ円柱部分の中心線の両端を表す。
    // 先にローカル空間で中心線を作り、最後にワールド行列を適用することで、中心・回転・移動を同じ規則で反映する。
    result.bottom = Vector3::Transform(activeCenter - Vector3::Up * halfSegment, world);
    result.top = Vector3::Transform(activeCenter + Vector3::Up * halfSegment, world);
    result.radius = radius * scale;
    return result;
}

/**
 * @brief レイとカプセルの交差を判定する
 * @param ray 判定するレイ
 * @param outDistance レイ開始位置から最初の交点までの距離
 * @return レイがカプセルと交差した場合はtrue
 */
bool CapsuleCollider::Raycast(const Physics::Ray& ray, float& outDistance) const
{
    outDistance = 0.0f;

    // 所有者とTransformが存在しない場合はワールド形状を作れない。
    if (!mTransform || ray.distance <= 0.0f ||
        ray.direction.LengthSquared() <= 0.000001f)
    {
        return false;
    }

    return CollisionMath::RaycastCapsule(ray, GetWorldCapsule(), outDistance);
}
/**
 * @brief デバッグ表示が有効な場合にワールド空間のカプセルを描画する
 * @param renderer 描画に使用するRenderer
 */
void CapsuleCollider::DrawDebug(Renderer* renderer)
{
    if (!renderer || !isDrawDebug || !isEnabled || !Debugger::GetInstance().isDebug ||
        !mTransform) return;

    // 実際の当たり判定と同じ変換処理を通すことで、中心・実行時の高さ・スケールを含めた形状を可視化する。
    const auto capsule = GetWorldCapsule();
    const Vector3 color(0.0f, 1.0f, 0.0f);
    DebugDraw::AddCapsule(capsule.bottom, capsule.top, capsule.radius, color);
}

/**
 * @brief ImGuiからメッシュへの再フィットとカプセル形状・デバッグ表示の編集を行う
 */
void CapsuleCollider::DebugComponent()
{
    Collider::DebugComponent();
    // 半径と高さはsetterを通すことで、カプセルとして成立する最小寸法を常に維持する。
    float editedRadius = radius;
    float editedHeight = height;
    if (ImGui::DragFloat("Radius", &editedRadius, 0.05f, 0.0f, 100.0f))
    {
        const float previousHeight = height;
        SetRadius(editedRadius);
        GetProperties().NotifyUserEdited("Radius");
        if (height != previousHeight) GetProperties().NotifyUserEdited("Height");
    }
    if (ImGui::DragFloat("Height", &editedHeight, 0.1f, 0.0f, 100.0f))
    {
        SetHeight(editedHeight);
        GetProperties().NotifyUserEdited("Height");
    }
}

/**
 * @brief JSONからカプセルの設定を読み込む
 * @param compJson コンポーネント設定
 */
void CapsuleCollider::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 半径と高さはSetterを通し、球より低いカプセルを作らない。
	SetRadius(radius);
	SetHeight(height);
	// 実行時高さはシーンへ持ち越さず、保存されている基準高さから実行を開始する。
	runtimeHeight = -1.0f;
}

/** @brief 半径と高さを一括検証し適用途中のSetter補正を不要にする */
bool CapsuleCollider::ValidateProperties(const nlohmann::json& values, std::string& error) const
{
    const float finalRadius = values.value("Radius", radius);
    const float finalHeight = values.value("Height", height);
    if (finalRadius < 0 || finalHeight < finalRadius * 2)
    {
        error = "カプセルには非負半径と直径以上の高さが必要です";
        return false;
    }
    return true;
}

/** @brief 保存された基準寸法を適用した後にRuntime専用高さを初期状態へ戻す */
void CapsuleCollider::OnPropertiesApplied(const std::vector<std::string>& changedKeys, PropertyUpdateSource source)
{
    if (source != PropertyUpdateSource::Runtime) runtimeHeight = -1.0f;
}
