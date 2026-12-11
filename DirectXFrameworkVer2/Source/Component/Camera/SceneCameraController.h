#pragma once

#include "Component.h"
#include <Windows.h>

class Transform;

/**
 * @brief UnityのSceneビューに近いフライカメラ操作を提供する
 *
 * 右マウスドラッグで回転、WASDで前後左右、Q/Eで上下、
 * Shiftを押している間は高速移動する。
 */
class SceneCameraController : public Component
{
	DECLARE_COMPONENT(SceneCameraController)

public:
    SceneCameraController(GameObject* owner, int updateOrder = 0);

    void StartRuntime() override;
    void UpdateUnscaled() override;
    void StartEditor() override;
    void UpdateEditor(float deltaTime) override;
    void DebugComponent() override;
    void SetAcceptInput(bool acceptInput);

	/**
	 * @brief シーンカメラを操作するボタン（マウスの右ボタン）が押されているかを返す
	 * @return 押されている場合はtrue。他のアプリを操作中の押下も含む
	 */
	static bool IsOperationButtonDown();

	/**
	 * @brief 現在の向きを保ったまま、指定した球が画面に収まる位置までカメラを移動する
	 * @param center 映したい範囲の中心のワールド座標
	 * @param radius 映したい範囲を包む球の半径
	 */
	void FocusOn(const DirectX::SimpleMath::Vector3& center, float radius);

	/**
	 * @brief 指定したワールド行列と同じ位置・向きへカメラを移動し、そこから操作を続けられるようにする
	 * @param worldMatrix 合わせる先のワールド行列。拡大率は無視する
	 */
	void MatchView(const DirectX::SimpleMath::Matrix& worldMatrix);

private:
	/** @brief シーンカメラの操作に必要なTransformと角度を開始状態に合わせる */
	void InitView();
	/**
	 * @brief キーとマウスの入力をシーンカメラの移動と回転へ反映する
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateViewInput(float deltaTime);
	/**
	 * @brief 同じGameObjectのカメラが、敵視点などで表示専用の視点に上書きされているかを返す
	 * @return 上書き中で、Transformを動かしても画面に反映されない場合はtrue
	 */
	bool IsShowingEnemyView() const;

    float mYaw = 0.0f;
    float mPitch = 0.0f;
    float mMoveSpeed = 8.0f;
    float mFastMultiplier = 4.0f;
    float mLookSensitivity = 0.15f;

    bool mIsRotating = false;
    bool mAcceptInput = false;
    POINT mMouseAnchor{};
};
