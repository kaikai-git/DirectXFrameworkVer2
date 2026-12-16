#define NOMINMAX
#include "EnemyVision.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include "Physics/Physics.h"
#include "Physics/MathUtility.h"
#include "Player/PlayerColliderMarker.h"
#include "Collider.h"
#include "Light/LightManager.h"
#include "Player/PlayerLightExposure.h"
#include "DebugDraw.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
#include "Renderer.h"
#include "Enemy/EnemyAnimator.h"

namespace
{
	// 頭の正面を水平面へ落とした長さの2乗の下限。単位ベクトルの水平成分はcos(上下の角度)なので、
	// 約80度より真下・真上に近いと、わずかな首の揺れで水平の向きが大きく振れるため頭の向きを使わない。
	constexpr float MinHeadHorizontalLengthSquared = 0.03f;
}

/**
 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyVision::EnemyVision(GameObject* owner, int updateOrder)
    : Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("ViewDistance", "視界距離", mViewDistance, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("ViewAngle", "視野角", mViewAngle, 1.0f, 1.0f, 179.0f);
	RegisterFloatProperty("EyeHeight", "目の高さ", mEyeHeight, 0.05f, 0.0f, 20.0f);
	RegisterBoolProperty("DrawVision", "視界描画", mDrawVision);
	RegisterBoolProperty("CanSeeTarget", "対象視認中", mCanSeeTarget, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("VisibleMarkers", "見えているマーカー数", mVisibleMarkerCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("ValidMarkers", "有効なマーカー数", mValidMarkerCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);

}

/**
 * @brief 対象プレイヤーと、その階層に属する視覚判定用マーカーを解決する
 * 外部から対象を指定された場合も、その対象の子を使い、別のプレイヤーのマーカーを参照しない。
 */
void EnemyVision::StartRuntime()
{

    // 明示的に対象が設定されていない場合は、名前変更の影響を受けないTagでプレイヤーを探す。
    if (!mTarget && SceneManager::GetInstance().GetCurrentScene())
    {
        mTarget = SceneManager::GetInstance().GetCurrentScene()->FindGameObjectWithTag(Tag::Player);
    }
	if (!mTarget)
	{
		std::cerr << "EnemyVision: Player with Tag::PLAYER was not found." << std::endl;
		return;
	}

	//対象が外部指定された場合も、その子から探して視覚判定の対象をそろえる。
	if (PlayerColliderMarker* marker = mTarget->GetComponentInChildren<PlayerColliderMarker>())
	{
		mPlayerColliderMarker = marker;
		// 光の当たり具合はマーカーと同じ子に付いているため、見つけたマーカーの所有者から取る。
		mPlayerLightExposure = marker->GetOwner()->GetComponent<PlayerLightExposure>();
	}
	if (!mPlayerColliderMarker)
	{
		std::cerr << "EnemyVision: PlayerColliderMarker was not found among target children." << std::endl;
	}
}

void EnemyVision::UpdateRuntime()
{
	//照度計算はプレイヤー側で1度だけ行い、敵は計算済みの結果を参照する。
	mTargetIllumination = mPlayerLightExposure ? mPlayerLightExposure->GetIllumination(): 0.0f;

    mTargetVisibility = CalculateTargetVisibility();
    mCanSeeTarget = mTargetVisibility > 0.0f;

}

/**
 * @details
 * - 体の位置を基に目の位置と向きを用意し、頭の姿勢があればそちらを優先する
 * - 視野と同じ水平面の向きにそろえ、水平な向きが定まらなければ終了する
 */
bool EnemyVision::TryGetEyePose(EyePose& eye, bool useEvaluatedPlacement) const
{
    if (!mTransform)
    {
        return false;
    }

    eye.position = mTransform->GetWorldPosition() + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
    DirectX::SimpleMath::Vector3 lookDirection = mTransform->GetForward();

    DirectX::SimpleMath::Vector3 headPosition;
    DirectX::SimpleMath::Vector3 headForward;
    const auto* enemyAnimator = mOwner->GetComponent<EnemyAnimator>();
    if (enemyAnimator && enemyAnimator->TryGetHeadPose(headPosition, headForward, useEvaluatedPlacement))
    {
        //頭の高さが変わっても実際の顔から見えるよう、遮蔽を確かめるレイも頭から飛ばす。
        eye.position = headPosition;

        // 視野は水平面上で判定するため、頭の正面の水平成分だけを視線方向に使う。
        const DirectX::SimpleMath::Vector3 headHorizontal(headForward.x, 0.0f, headForward.z);
        if (headHorizontal.LengthSquared() > MinHeadHorizontalLengthSquared)
        {
            lookDirection = headHorizontal;
        }
    }

    // 後続のDot積を正面軸に沿った距離・視野角の余弦として扱えるよう、水平な単位ベクトルにそろえる。
    // 真上・真下を向いていて水平の向きが定まらない場合は、視野を作れないため失敗として返す。
    DirectX::SimpleMath::Vector3 horizontalLook;
    if (!MathUtility::TryGetHorizontalDirection(lookDirection, horizontalLook))
    {
        return false;
    }
    eye.forward = horizontalLook;
    return true;
}


bool EnemyVision::IsPointInsideVision(const EyePose& eye, const DirectX::SimpleMath::Vector3& targetPosition) const
{
    DirectX::SimpleMath::Vector3 toTarget = targetPosition - eye.position;
	toTarget.y = 0.0f;

    //近すぎる場合は、以降の方向ベクトルを正規化できないため除外する。
    if (toTarget.LengthSquared() <= MathUtility::ZeroEpsilon)
    {
        return false;
    }

    //ViewDistanceは顔の正面軸に沿って届く最大距離として扱う。
    const float forwardDistance = eye.forward.Dot(toTarget);

    //後ろにいる、または視野距離を超えていたら除外
    if (forwardDistance <= 0.0f || forwardDistance > mViewDistance) 
    {
        return false;
    }

    toTarget.Normalize();

    const float halfAngleRadians = DirectX::XMConvertToRadians(mViewAngle * 0.5f);
    const float viewAngleDotThreshold = std::cos(halfAngleRadians);

    //視野角を判定
    return eye.forward.Dot(toTarget) >= viewAngleDotThreshold;
}

/**
 * @brief 視野内のマーカーまで遮蔽物がないかレイで判定する
 * @param eye 視線の起点と向き
 * @param markerPosition マーカーのワールド座標
 * @return マーカーを視認できる場合true
 */
bool EnemyVision::IsMarkerVisible(const EyePose& eye, const DirectX::SimpleMath::Vector3& markerPosition) const
{
    const DirectX::SimpleMath::Vector3 eyePosition = eye.position;
    const DirectX::SimpleMath::Vector3 toMarker = markerPosition - eyePosition;

    const float markerDistance = toMarker.Length();
    if (markerDistance <= MathUtility::ZeroEpsilon)
    {
        return false;
    }

    Physics::Ray eyeRay{};
    eyeRay.origin = eyePosition;
    eyeRay.direction = toMarker;
    eyeRay.distance = markerDistance;

    const Physics::RaycastHit hit = Physics::Raycast(eyeRay, mOwner);
    // 立ち姿勢では検知マーカーより先にプレイヤー本体のカプセルへ当たるため、
    // 最初の衝突が対象プレイヤーなら、その外形が見えているものとして扱う。
    // 壁など別のオブジェクトが先に当たった場合は従来どおり視線を遮る。
    const bool visible = !hit.isHit ||
        (hit.hitObject && (hit.hitObject == mTarget || hit.hitObject->GetTag() == Tag::PlayerMarker));

    //レイのデバッグ描画
    Physics::DrawRay(eyeRay, visible ? DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f) 
        : DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f));

    return visible;
}

bool EnemyVision::HasLineOfSight(const EyePose& eye, const DirectX::SimpleMath::Vector3& targetPosition) const
{
    const DirectX::SimpleMath::Vector3 toTarget = targetPosition - eye.position;
    const float targetDistance = toTarget.Length();

    // 目の位置そのものは遮るものが無いため見えているとみなす。方向を正規化できない長さでもあるため、レイは飛ばさない。
    if (targetDistance <= MathUtility::ZeroEpsilon)
    {
        return true;
    }

    Physics::Ray eyeRay{};
    eyeRay.origin = eye.position;
    eyeRay.direction = toTarget;
    eyeRay.distance = targetDistance;

    // レイの長さを点までの距離にしているため、何かに当たれば点より手前で遮られている。
    // プレイヤーに当たった場合も、その奥の点は見えていないため遮られたものとして扱う。
    const Physics::RaycastHit hit = Physics::Raycast(eyeRay, mOwner);
    return !hit.isHit;
}

/**
 * @brief 全プレイヤーマーカーを判定し、見えている割合を計算する
 * @return 視認できている有効マーカーの割合（0.0～1.0）
 */
float EnemyVision::CalculateTargetVisibility()
{
    mVisibleMarkerCount = 0;        //敵から見えているマーカーの数
    mValidMarkerCount = 0;          //評価するマーカーの総数

    if (!mPlayerColliderMarker || !mTransform || !mTarget || !mTarget->IsActive() || mTarget == mOwner)
    {
        return 0.0f;
    }

    // 頭の姿勢はこのフレームの間変わらないため、マーカーごとに求め直さず1度だけ求める。
    EyePose eye;
    if (!TryGetEyePose(eye))
    {
        return 0.0f;
    }

    mPlayerColliderMarker->CollectCollider();
    const std::vector<Collider*>& markerColliders = mPlayerColliderMarker->GetMarkerColls();

    for (Collider* markerCollider : markerColliders)
    {
        GameObject* markerObject = markerCollider ? markerCollider->GetOwner() : nullptr;
        Transform* markerTransform = markerObject ? markerObject->GetComponent<Transform>() : nullptr;
        if (!markerCollider || !markerCollider->IsEnabled() || !markerObject || !markerObject->IsActive() || !markerTransform)
        {
            continue;
        }

        ++mValidMarkerCount;
        const DirectX::SimpleMath::Vector3 markerPosition = markerTransform->GetWorldPosition();

        //距離・視野角判定を通過したマーカーだけレイ判定する (ブロードフェーズ）
        if (!IsPointInsideVision(eye, markerPosition))
        {
            continue;
        }

        //マーカーにレイを飛ばし、障害物を確認　(ナローフェーズ）
        if (IsMarkerVisible(eye, markerPosition))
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
        !mTransform)
    {
        return;
    }

    // 自分が視点になっているビューでは、目の位置から広がるコーンが画面全体を覆って景色を隠すため描かない。
    // 敵視点でないときや、他の敵のコーンはそのまま描く。
    if (renderer->GetViewFilter().IsHidden(mOwner))
    {
        return;
    }

    // 判定と同じ視線で描き、首を振ったときにコーンも顔と一緒に振れることを画面で確かめられるようにする。
    EyePose eye;
    if (!TryGetEyePose(eye))
    {
        return;
    }

    // デバッグ設定で視覚によるプレイヤーの発見を無効にしている間は、視線の計算自体は続くため、
    // コーンを灰色にして、見えていてもAIが反応しない状態だと画面上で区別できるようにする。
    const DirectX::SimpleMath::Vector3 coneColor = EnemyPerceptionDebugSettings::IsPlayerVisionBlocked()
        ? DirectX::SimpleMath::Vector3(0.5f, 0.5f, 0.5f)
        : DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f);

    DebugDraw::AddCone(
        eye.position,
        eye.forward,
        mViewDistance,
        mViewAngle,
        coneColor,
        0.2f,
        mDebugSegmentCount);
}

void EnemyVision::DebugComponent()
{
	Component::DebugComponent();
	// Inspectorの値は無効化前の視線計算の結果なので、AIが実際には反応していないことを明示する。
	if (EnemyPerceptionDebugSettings::IsPlayerVisionBlocked())
	{
		ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "Player Vision Blocked (AI ignores this result)");
	}
	ImGui::ProgressBar(mTargetVisibility, ImVec2(-1.0f, 0.0f), "Visibility");
	// プレイヤーがどれくらいライトで照らされているかをデバッグ表示する。
	ImGui::Text("対象の照度: %.3f", mTargetIllumination);
	ImGui::ProgressBar(mTargetIllumination, ImVec2(-1.0f, 0.0f), "Illumination");
}
