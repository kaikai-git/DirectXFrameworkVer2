#pragma once

#include "Component.h"
#include <SimpleMath.h>
#include <string>

class Animator;

/**
 * @brief プレイヤーの移動状態に合わせて全身モデルのモーションを選び、体を視点の後ろへ配置する
 *
 * 一人称で自分の頭が視界を塞がないよう、SkeletalMeshRendererのShadowOnlyMaterialには頭部のマテリアル（CaptiveではCaptiveHead）を指定する。
 */
class PlayerAnimator : public Component
{
	DECLARE_COMPONENT(PlayerAnimator)

public:

	PlayerAnimator(GameObject* owner, int updateOrder = 5);
	void StartEditor() override;
	void StartRuntime() override;
	void LoadComponent(const nlohmann::json& compJson) override;

	void UpdateRuntime() override;
	const std::string& GetCurrentAnimationKey() const { return mCurrentAnimationKey; }

private:
	/**
	 * @brief 保存済みのカプセル底面と立位の目線からモデルの縮尺を求め、待機ポーズから再生を始める
	 *
	 * Edit中も体が視点の位置に表示されるよう、StartEditorとStartRuntimeの両方から呼ぶ。
	 */
	void InitBody();
	/** @brief 移動を始めるフレームにFBXの読み込みで止まらないよう、使用する全クリップを共有キャッシュへ載せる */
	void PreloadAnimations();
	/**
	 * @brief 再生するクリップを選び、足運びを実際の移動距離に、しゃがみ遷移をカメラの高さに同期させる
	 * @param animator 全身モデルの再生を管理するコンポーネント
	 * @param localMove このフレームの水平移動量（プレイヤーのローカル空間）
	 * @param isDashing ダッシュ中なら true
	 * @param deltaTime フレームの経過秒数
	 * @return 歩行中と判定した場合はtrue
	 */
	bool UpdateMotion(Animator& animator, const DirectX::SimpleMath::Vector3& localMove, bool isDashing, float deltaTime);
	/** @brief 視点の少し後ろに目が来るよう、モデルだけの配置行列を求めてSkeletalMeshRendererへ渡す */
	void ApplyBodyPlacement();

	std::string mIdleAnimationKey = "Captive_Idle_v01";
	std::string mWalkAnimationKey = "Captive_Walk_v01";
	std::string mRunAnimationKey = "Captive_Run_v01";
	std::string mCrouchIdleAnimationKey = "Captive_CrouchIdle_v01";
	std::string mCrouchWalkAnimationKey = "Captive_CrouchWalk_v01";
	std::string mCrouchTransitionAnimationKey = "Captive_Lower_v01";	//立位からしゃがみまでの片道クリップ。立ち上がりは逆向きに読む
	std::string mCurrentAnimationKey;
	float mCrossFadeSeconds = 0.12f;	//モーションを切り替えるときに前のモーションから補間する秒数
	float mBodyScale = 1.0f;			//モデル単位をワールド単位へ直す縮尺。立位の視点の高さとモデルの目の高さから求める
	float mFloorHeight = 0.0f;			//プレイヤー原点から見た足元の高さ。しゃがんでも変わらない
	float mCrouchAmount = 0.0f;			//立位で0、しゃがみで1の姿勢進行率
	float mStridePhase = 0.0f;			//歩行クリップの進行率（0～1）。時間ではなく移動距離で進める
	float mBodyYaw = 0.0f;				//進行方向へ向けた腰のひねり（ラジアン）
};
