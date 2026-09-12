#include "CapsuleCollider.h"
#include "GameObject.h"
#include "Transform.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>
#include <limits>

using namespace DirectX::SimpleMath;

CapsuleCollider::CapsuleCollider(GameObject* owner, const int& updateOrder)
    : Collider(owner, updateOrder)
{
    componentName = "CapsuleCollider";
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
    Transform* transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
    return GetWorldCapsule(transform ? transform->GetWorldMatrix() : Matrix::Identity);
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

    // ワールド形状を作れない状態や、長さを持たないレイは判定対象にならない。
    if (!mOwner || !mOwner->GetComponent<Transform>() || ray.distance <= 0.0f ||
        ray.direction.LengthSquared() <= 0.000001f) return false;
    const Physics::Capsule capsule = GetWorldCapsule();
    if (capsule.radius <= 0.0f) return false;

    // 以降のtを実際の距離として扱えるよう、レイ方向を単位ベクトルにそろえる。
    Vector3 direction = ray.direction;
    direction.Normalize();

    const Vector3 axis = capsule.top - capsule.bottom;
    const Vector3 origin = ray.origin - capsule.bottom;
    const float lengthSquared = axis.LengthSquared();

    // レイ開始位置からカプセルの中心軸へ下ろした最近点を求める。
    // 最近点までの距離が半径以内なら、レイは開始時点ですでにカプセル内部にある。
    const float rate = lengthSquared > 0.000001f
        ? std::clamp(origin.Dot(axis) / lengthSquared, 0.0f, 1.0f) : 0.0f;
    if ((origin - axis * rate).LengthSquared() <= capsule.radius * capsule.radius) return true;

    float nearest = (std::numeric_limits<float>::max)();

    // カプセルの上下は球として扱えるため、レイと球の二次方程式を解いて交点を求める。
    // 判定した交点のうち、レイの正方向にある最も近いものだけを記録する。
    auto sphereHit = [&](const Vector3& sphereCenter)
    {
        const Vector3 offset = ray.origin - sphereCenter;
        const float b = offset.Dot(direction);
        const float discriminant = b * b - offset.LengthSquared() + capsule.radius * capsule.radius;

        // 判別式が負の場合は、レイと球の軌道が交差しない。
        if (discriminant >= 0.0f)
        {
            const float t = -b - std::sqrt(discriminant);
            if (t >= 0.0f) nearest = (std::min)(nearest, t);
        }
    };
    sphereHit(capsule.bottom);
    sphereHit(capsule.top);

    if (lengthSquared > 0.000001f)
    {
        // 中心軸を基準にした無限円柱との交差を二次方程式で求める。
        // その後、交点が有限な中心線の範囲内にあるかを確認し、円柱の延長部分を除外する。
        const float axisDirection = axis.Dot(direction);
        const float axisOrigin = axis.Dot(origin);
        const float a = lengthSquared - axisDirection * axisDirection;
        const float b = lengthSquared * origin.Dot(direction) - axisOrigin * axisDirection;
        const float c = lengthSquared * (origin.LengthSquared() - capsule.radius * capsule.radius) - axisOrigin * axisOrigin;
        const float discriminant = b * b - a * c;

        // aがほぼ0の場合はレイが中心軸と平行に近く、通常の円柱方程式として安定して解けない。
        if (a > 0.000001f && discriminant >= 0.0f)
        {
            const float t = (-b - std::sqrt(discriminant)) / a;
            const float alongAxis = axisOrigin + t * axisDirection;
            if (t >= 0.0f && alongAxis >= 0.0f && alongAxis <= lengthSquared)
                nearest = (std::min)(nearest, t);
        }
    }

    // nearestは単位方向のレイ上の距離なので、指定されたレイの長さを超える交点は無効にする。
    if (nearest > ray.distance) return false;
    outDistance = nearest;
    return true;
}

/**
 * @brief デバッグ表示が有効な場合にワールド空間のカプセルを描画する
 * @param renderer 描画に使用するRenderer
 */
void CapsuleCollider::DrawDebug(Renderer* renderer)
{
    if (!renderer || !isDrawDebug || !isEnabled || !Debugger::GetInstance().isDebug ||
        !mOwner || !mOwner->GetComponent<Transform>()) return;

    // 実際の当たり判定と同じ変換処理を通すことで、中心・実行時の高さ・スケールを含めた形状を可視化する。
    const auto capsule = GetWorldCapsule();
    const Vector3 color(0.0f, 1.0f, 0.0f);
    DebugDraw::AddCapsule(capsule.bottom, capsule.top, capsule.radius, color);
}

/**
 * @brief ImGuiからカプセル形状とデバッグ表示を編集する
 */
void CapsuleCollider::DebugComponent()
{
    // 半径と高さはsetterを通すことで、カプセルとして成立する最小寸法を常に維持する。
    float editedRadius = radius;
    float editedHeight = height;
    if (ImGui::DragFloat("Radius", &editedRadius, 0.05f, 0.0f, 100.0f)) SetRadius(editedRadius);
    if (ImGui::DragFloat("Height", &editedHeight, 0.1f, 0.0f, 100.0f)) SetHeight(editedHeight);

    ImGui::DragFloat3("Center", &center.x, 0.1f);
    ImGui::Checkbox("Draw Collider", &isDrawDebug);
}

/**
 * @brief JSONからカプセルの設定を読み込む
 * @param compJson コンポーネント設定
 */
void CapsuleCollider::LoadComponent(const nlohmann::json& compJson)
{
    Collider::LoadComponent(compJson);

    // 半径と高さはsetterで読み込むことで、JSONの値が不正でも有効なカプセル寸法に補正する。
    SetRadius(compJson.value("Radius", radius));
    SetHeight(compJson.value("Height", height));

    if (compJson.contains("Center"))
    {
        const auto& value = compJson["Center"];
        SetCenter(value.value("x", 0.0f), value.value("y", 0.0f), value.value("z", 0.0f));
    }

    // 実行時高さはシーンへ持ち越さず、保存されている基準高さから実行を開始する。
    runtimeHeight = -1.0f;
}

/**
 * @brief カプセルの設定をJSONへ保存する
 * @return コンポーネント設定
 */
nlohmann::json CapsuleCollider::SaveComponent()
{
    // Collider共通の設定を引き継いだうえで、カプセル固有の形状と表示設定を保存する。
    auto result = Collider::SaveComponent();
    result["Radius"] = radius;
    result["Height"] = height;
    result["Center"] = {{"x", center.x}, {"y", center.y}, {"z", center.z}};
    return result;
}
