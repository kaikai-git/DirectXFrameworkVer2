#define NOMINMAX
#include "EnemyVision.h"
#include "Debugger.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include "Physics/Physics.h"
#include "Player/PlayerColliderMarker.h"
#include "Collider.h"
#include "Light/LightManager.h"
#include "Player/PlayerLightExposure.h"
#include "DebugDraw.h"

EnemyVision::EnemyVision(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
    componentName = "EnemyVision";
}

void EnemyVision::Start()
{
    mTransform = mOwner->GetComponent<Transform>();

    // 明示的に対象が設定されていない場合は、現在のシーンからPlayerを探す。
    if (!mTarget && SceneManager::GetInstance().GetCurrentScene())
    {
        mTarget = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");
    }

	GameObject* markerObject =
		SceneManager::GetInstance().GetCurrentScene()->FindGameObject("PlayerMarkerCollider");
	if (markerObject)
	{
		mPlayerColliderMarker = markerObject->GetComponent<PlayerColliderMarker>();
		mPlayerLightExposure = markerObject->GetComponent<PlayerLightExposure>();
	}
}

void EnemyVision::Update(float deltaTime)
{
	//照度計算はプレイヤー側で1度だけ行い、敵は計算済みの結果を参照する。
	mTargetIllumination = mPlayerLightExposure ? mPlayerLightExposure->GetIllumination(): 0.0f;

    mTargetVisibility = CalculateTargetVisibility();
    mCanSeeTarget = mTargetVisibility > 0.0f;

}

/**
 * @brief 指定した点が敵の視距離と視野角の内側にあるか(円錐内か）判定する
 * @param targetPosition 判定するワールド座標
 * @return 視野内ならtrue
 */
bool EnemyVision::IsPointInsideVision(const DirectX::SimpleMath::Vector3& targetPosition) const
{
    if (!mTransform)
    {
        return false;
    }

    DirectX::SimpleMath::Vector3 eyePosition = mTransform->GetWorldPosition()
        + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
    DirectX::SimpleMath::Vector3 toTarget = targetPosition - eyePosition;
	toTarget.y = 0.0f;

    //近すぎる場合は、以降の方向ベクトルを正規化できないため除外する。
    if (toTarget.LengthSquared() <= 0.000001f)
    {
        return false;
    }

    DirectX::SimpleMath::Vector3 enemyForward = mTransform->GetForward();
    enemyForward.y = 0.0f;

    if (enemyForward.LengthSquared() <= 0.000001f)
    {
        return false;
    }

    enemyForward.Normalize();

    //ViewDistanceは敵の正面軸に沿って届く最大距離として扱う。
    const float forwardDistance = enemyForward.Dot(toTarget);

    //後ろにいる、または視野距離を超えていたら除外
    if (forwardDistance <= 0.0f || forwardDistance > mViewDistance) 
    {
        return false;
    }

    toTarget.Normalize();

    const float halfAngleRadians = DirectX::XMConvertToRadians(mViewAngle * 0.5f);
    const float viewAngleDotThreshold = std::cos(halfAngleRadians);

    //視野角を判定
    return enemyForward.Dot(toTarget) >= viewAngleDotThreshold;
}

/**
 * @brief 視野内のマーカーまで遮蔽物がないかレイで判定する
 * @param markerPosition マーカーのワールド座標
 * @return マーカーを視認できる場合true
 */
bool EnemyVision::IsMarkerVisible(const DirectX::SimpleMath::Vector3& markerPosition) const
{
    if (!mTransform)
    {
        return false;
    }

    const DirectX::SimpleMath::Vector3 eyePosition = 
        mTransform->GetWorldPosition() + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
    const DirectX::SimpleMath::Vector3 toMarker = markerPosition - eyePosition;

    const float markerDistance = toMarker.Length();
    if (markerDistance <= 0.0001f)
    {
        return false;
    }

    Physics::Ray eyeRay{};
    eyeRay.origin = eyePosition;
    eyeRay.direction = toMarker;
    eyeRay.distance = markerDistance;

    const Physics::RaycastHit hit = Physics::Raycast(eyeRay, mOwner);
    const bool visible = !hit.isHit || 
        (hit.hitObject && hit.hitObject->GetTag() == Tag::PLAYER_MARKER);//マーカーとのみ判定をとる

    //レイのデバッグ描画
    Physics::DrawRay(eyeRay, visible ? DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f) 
        : DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f));

    return visible;
}

/**
 * @brief 全プレイヤーマーカーを判定し、見えている割合を計算する
 * @return 視認できている有効マーカーの割合（0.0～1.0）
 */
float EnemyVision::CalculateTargetVisibility()
{
    mVisibleMarkerCount = 0;        //敵から見えているマーカーの数
    mValidMarkerCount = 0;          //評価するマーカーの総数

    if (!mPlayerColliderMarker || !mTransform || !mTarget || !mTarget->GetActive() || mTarget == mOwner)
    {
        return 0.0f;
    }

    mPlayerColliderMarker->CollectCollider();
    const std::vector<Collider*>& markerColliders = mPlayerColliderMarker->GetMarkerColls();

    for (Collider* markerCollider : markerColliders)
    {
        GameObject* markerObject = markerCollider ? markerCollider->GetOwner() : nullptr;
        Transform* markerTransform = markerObject ? markerObject->GetComponent<Transform>() : nullptr;
        if (!markerCollider || !markerCollider->GetEnable() || !markerObject || !markerObject->GetActive() || !markerTransform)
        {
            continue;
        }

        ++mValidMarkerCount;
        const DirectX::SimpleMath::Vector3 markerPosition = markerTransform->GetWorldPosition();

        //距離・視野角判定を通過したマーカーだけレイ判定する (ブロードフェーズ）
        if (!IsPointInsideVision(markerPosition))
        {
            continue;
        }

        //マーカーにレイを飛ばし、障害物を確認　(ナローフェーズ）
        if (IsMarkerVisible(markerPosition))
        {
            ++mVisibleMarkerCount;
        }
    }

    if (mValidMarkerCount == 0)
    {
        return 0.0f;
    }

    return static_cast<float>(mVisibleMarkerCount) / static_cast<float>(mValidMarkerCount);
}

void EnemyVision::DrawDebug(Renderer* renderer)
{
    if (!renderer ||
        !mDrawVision ||
        !mTransform ||
        !Debugger::GetInstance().isDebug)
    {
        return;
    }

    const DirectX::SimpleMath::Vector3 eyePosition =
        mTransform->GetWorldPosition() +
        DirectX::SimpleMath::Vector3(
            0.0f,
            mEyeHeight,
            0.0f
        );

    DebugDraw::AddCone(
        eyePosition,
        mTransform->GetForward(),
        mViewDistance,
        mViewAngle,
        DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f),
        0.2f,
        mDebugSegmentCount);
}

void EnemyVision::DebugComponent()
{
    ImGui::DragFloat("View Distance", &mViewDistance, 0.1f, 0.1f, 100.0f);
    ImGui::DragFloat("View Angle", &mViewAngle, 1.0f, 1.0f, 179.0f);
    ImGui::DragFloat("Eye Height", &mEyeHeight, 0.05f, 0.0f, 20.0f);
    ImGui::Checkbox("Draw Vision", &mDrawVision);
    ImGui::Text("Can See Target: %s", mCanSeeTarget ? "true" : "false");
	ImGui::Text("Visible Markers: %d / %d", mVisibleMarkerCount, mValidMarkerCount);
	ImGui::ProgressBar(mTargetVisibility, ImVec2(-1.0f, 0.0f), "Visibility");

    //プレイヤーがどれくらいライトで照らされているかをデバッグ表示
	ImGui::Text("Target Illumination: %.3f", mTargetIllumination);
	ImGui::ProgressBar(mTargetIllumination,ImVec2(-1.0f, 0.0f),"Illumination");
}

void EnemyVision::LoadComponent(const nlohmann::json& compJson)
{
    mViewDistance = compJson.value("ViewDistance", mViewDistance);
    mViewAngle = compJson.value("ViewAngle", mViewAngle);
    mEyeHeight = compJson.value("EyeHeight", mEyeHeight);
    mDrawVision = compJson.value("DrawVision", mDrawVision);
}

nlohmann::json EnemyVision::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["ViewDistance"] = mViewDistance;
    compJson["ViewAngle"] = mViewAngle;
    compJson["EyeHeight"] = mEyeHeight;
    compJson["DrawVision"] = mDrawVision;
    return compJson;
}
