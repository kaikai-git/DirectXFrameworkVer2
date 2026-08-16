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
	mTargetIllumination = mPlayerLightExposure
		? mPlayerLightExposure->GetIllumination()
		: 0.0f;

    bool check1 = CanSee(mTarget);
    bool check2 = CanHitRayPlayert();

    mCanSeeTarget = check1 && check2;

    std::cout << mCanSeeTarget << std::endl;
}

/**
 * @brief 敵からプレイヤーが見えているかを判定
 *
 * 現状は遮蔽物高さを考慮しない
 * @param target
 * @return 
 */
bool EnemyVision::CanSee(GameObject* target) const
{
    if (!mTransform || !target || target == mOwner)
    {
        return false;
    }

    Transform* targetTransform = target->GetComponent<Transform>();
    if (!targetTransform)
    {
        return false;
    }

     DirectX::SimpleMath::Vector3 eyePosition =
        mTransform->GetWorldPosition() + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
     eyePosition.y = 0.0f;

     DirectX::SimpleMath::Vector3 targetPosition =
        targetTransform->GetWorldPosition() +
        DirectX::SimpleMath::Vector3(0.0f, mTargetHeight, 0.0f);
    targetPosition.y = 0.0f;

    DirectX::SimpleMath::Vector3 toTarget = targetPosition - eyePosition;
    const float distanceSquared = toTarget.LengthSquared();

    //近すぎる場合は、以降の方向ベクトルを正規化できないため除外する。
    if (distanceSquared <= 0.000001f)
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

    //ViewDistanceは、敵の正面軸に沿って届く最大距離として扱う。
    //これにより、ViewAngleを変更しても正面方向の到達距離は変化しない。
    const float forwardDistance = enemyForward.Dot(toTarget);
    if (forwardDistance <= 0.0f || forwardDistance > mViewDistance)
    {
        return false;
    }

    toTarget.Normalize();

    // 視野角の境界となる内積値を計算
    const float halfAngleRadians =DirectX::XMConvertToRadians(mViewAngle * 0.5f);
    const float viewAngleDotThreshold = std::cos(halfAngleRadians);

    // 実際の内積と境界値を比較
    const float actualDot = enemyForward.Dot(toTarget);   //対象が視野角内にいるか判定する
                                                         //enemyForward.Dot(toTarget)は、敵の前方と対象方向がどれくらい同じ方向を向いているかを表す
                                                        /* 内積 1.0  ：真正面
                                                           内積 0.707：正面から45度
                                                           内積 0.0  ：真横
                                                           内積 - 1.0 ：真後ろ*/
    return actualDot >= viewAngleDotThreshold;
}

/**
 * @brief 敵の視点からプレイヤーの複数箇所　頭　右手　左手のマーカーに向かってレイを飛ばす
 *ヒットすれば見えている判定を取る
 * 一旦プレイヤーの中心二だけ飛ばす
 * 一旦ヒットしただけで見つかる判定にするが後から変える
 * @return 
 */
bool EnemyVision::CanHitRayPlayert()const
{
    if (!mPlayerColliderMarker)
    {
        std::cout << "null mPlayerColliderMarker" << std::endl;
        return false;
    }

    mPlayerColliderMarker->CollectCollider();
    std::vector<Collider*>childCols = mPlayerColliderMarker->GetMarkerColls();

    for (const auto& col : childCols)
    {
        Physics::Ray eyeRay;

        DirectX::SimpleMath::Vector3 eyePosition = mTransform->GetWorldPosition() + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
        DirectX::SimpleMath::Vector3 reyDir = col->GetOwner()->GetComponent<Transform>()->GetWorldPosition() - eyePosition;

        eyeRay.origin = eyePosition;
        eyeRay.direction = reyDir;    //プレイヤーの指定のマーカー方向に飛ばす
        eyeRay.distance = mViewDistance;

        Physics::RaycastHit eyeRaycastHit = Physics::Raycast(eyeRay, mOwner);
        Physics::DrawRay(eyeRay, Vector3(1.0f, 0.0f, 0.0f));


        if (eyeRaycastHit.isHit)
        {
            std::cout << eyeRaycastHit.hitObject->GetName() << std::endl;

            if (eyeRaycastHit.hitObject->GetTag() == Tag::PLAYER_MARKER)
            {
                return true;

            }
        }
    }

    return false;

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
    ImGui::DragFloat("Target Height", &mTargetHeight, 0.05f, 0.0f, 20.0f);
    ImGui::Checkbox("Draw Vision", &mDrawVision);
    ImGui::Text("Can See Target: %s", mCanSeeTarget ? "true" : "false");

    //プレイヤーがどれくらいライトで照らされているかをデバッグ表示
	ImGui::Text("Target Illumination: %.3f", mTargetIllumination);
	ImGui::ProgressBar(mTargetIllumination,ImVec2(-1.0f, 0.0f),"Illumination");
}

void EnemyVision::LoadComponent(const nlohmann::json& compJson)
{
    mViewDistance = compJson.value("ViewDistance", mViewDistance);
    mViewAngle = compJson.value("ViewAngle", mViewAngle);
    mEyeHeight = compJson.value("EyeHeight", mEyeHeight);
    mTargetHeight = compJson.value("TargetHeight", mTargetHeight);
    mDrawVision = compJson.value("DrawVision", mDrawVision);
}

nlohmann::json EnemyVision::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["ViewDistance"] = mViewDistance;
    compJson["ViewAngle"] = mViewAngle;
    compJson["EyeHeight"] = mEyeHeight;
    compJson["TargetHeight"] = mTargetHeight;
    compJson["DrawVision"] = mDrawVision;
    return compJson;
}
