#pragma once

#include "Component.h"

class GameObject;
class Transform;
class PlayerColliderMarker;
class PlayerLightExposure;
class EnemyAnimator;
/**
 * @brief Tests whether a target is inside the enemy's view range and angle.
 */
class EnemyVision : public Component
{
	DECLARE_COMPONENT(EnemyVision)

private:
    /** @brief 視線の起点と向き */
    struct EyePose
    {
        DirectX::SimpleMath::Vector3 position;	//視線の起点（ワールド座標）
        DirectX::SimpleMath::Vector3 forward;	//水平面上の視線方向の単位ベクトル
    };

    GameObject* mTarget = nullptr;
    PlayerColliderMarker* mPlayerColliderMarker = nullptr;
	PlayerLightExposure* mPlayerLightExposure = nullptr;
	EnemyAnimator* mEnemyAnimator = nullptr;	//首を回した後の頭の姿勢を視線に使うために参照する
    float mViewDistance = 15.0f;    //視線の距離
    float mViewAngle = 90.0f;       //視野範囲
    float mEyeHeight = 1.6f;        //頭の姿勢が取れないとき（実行前・描画前・EnemyAnimatorが無い）に使う、足元からの視線の高さ
    bool mCanSeeTarget = false;
	float mTargetVisibility = 0.0f;   //視認できているマーカーの割合（0.0～1.0）
	int mVisibleMarkerCount = 0;      //遮蔽物に隠れず見えているマーカー数
	int mValidMarkerCount = 0;        //今回の判定に使用した有効なマーカー数
	float mTargetIllumination = 0.0f; //プレイヤー位置へ届いている照度（0.0～1.0）

    int mDebugSegmentCount = 32;
    bool mDrawVision = true;

	/**
	 * @brief 顔の位置と向きから視線を求める
	 *
	 * 首を回して振り向いた方向が見えるよう、体の正面ではなく頭のボーンの姿勢を使う。
	 * 頭の姿勢が取れない間は、体の正面とEyeHeightで代用する。
	 * @param eye 視線の格納先
	 * @return 水平面上の向きが定まらない場合はfalse
	 */
	bool TryCalculateEyePose(EyePose& eye) const;
	bool IsPointInsideVision(const EyePose& eye, const DirectX::SimpleMath::Vector3& targetPosition) const;
	bool IsMarkerVisible(const EyePose& eye, const DirectX::SimpleMath::Vector3& markerPosition) const;
	float CalculateTargetVisibility();

public:
    EnemyVision(GameObject* owner, const int& updateOrder = 30);

    void StartRuntime() override;
    void UpdateRuntime(float deltaTime) override;
    void DrawDebug(Renderer* renderer) override;
    DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
    void DebugComponent() override;

    void SetTarget(GameObject* target) { mTarget = target; }
    GameObject* GetTarget() const { return mTarget; }
    bool CanSeeTarget() const { return mCanSeeTarget; }
	float GetTargetVisibility() const { return mTargetVisibility; }
	float GetTargetIllumination() const { return mTargetIllumination; }
	float GetViewDistance() const { return mViewDistance; }
};
