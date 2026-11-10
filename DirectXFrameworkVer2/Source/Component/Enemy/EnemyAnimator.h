#pragma once
#include "Component.h"
#include <string>

class EnemyAIController;
class EnemyMover;
class SkeletalMeshRenderer;

/**
 * @brief 敵AIの状態と移動状況に応じてアニメーションを切り替える
 */
class EnemyAnimator : public Component
{
	DECLARE_COMPONENT(EnemyAnimator)

private:
	EnemyAIController* mEnemyAIController = nullptr;
	EnemyMover* mEnemyMover = nullptr;
	SkeletalMeshRenderer* mSkeletalMeshRenderer = nullptr;
	std::string mIdleAnimationKey = "Warden_Idle_v26";
	std::string mWalkAnimationKey = "Warden_Walk_v26";
	std::string mRunAnimationKey = "Warden_LongStride_v26";
	std::string mAttackAnimationKey = "Warden_Player_Overhead_v26";
	std::string mCookAnimationKey = "Warden_Kitchen_Work_Loop_v26";
	std::string mCurrentAnimationKey;
	float mPreviousCookTime = 0.0f; //前回調べた調理アニメーションの再生時刻。振り下ろしの時刻を通過したかの判定に使う
	bool mNextCutIsA = true; //次の振り下ろしでSE_CuttingAを鳴らすか。AとBを交互に鳴らす

	void UpdateAnimation();
	/** @brief AIが使用する全クリップをゲーム進行前にキャッシュへ読み込む */
	void PreloadAnimations();
	/**
	 * @brief 調理アニメーションで鉈がまな板に当たる時刻を通過したら、包丁の音を鳴らす
	 *
	 * フレームの区切りと振り下ろしの時刻が一致しなくても鳴らし漏れが無いよう、前回から今回までの再生時刻の間に入ったかで判定する。
	 */
	void EmitCookingCuts();

public:
	EnemyAnimator(GameObject* owner, const int& updateOrder = 50);
	void StartRuntime() override;
	void StartEditor() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	void UpdateRuntime(float deltaTime) override;
	const std::string& GetCurrentAnimationKey() const { return mCurrentAnimationKey; }
};
