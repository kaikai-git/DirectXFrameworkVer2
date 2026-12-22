#pragma once
#include "Component.h"

class PlayerMover;
class FirstPersonCamera;
class CameraAnimation;

/** @brief プレイヤーが敵に掴まれたときの状態を管理する */
class PlayerCapture : public Component
{
	DECLARE_COMPONENT(PlayerCapture)

	bool mIsCaptured = false;		///<敵に捕まったか
	PlayerMover* mPlayerMover = nullptr;
	FirstPersonCamera* mFirstPersonCamera = nullptr;
	CameraAnimation* mCameraAnimation = nullptr;
public:
	/**
	 * @brief プレイヤーの掴まれた状態を管理するコンポーネントを生成する
	 * @param owner プレイヤーのGameObject
	 */
	explicit PlayerCapture(GameObject* owner);

	void StartRuntime() override;

	/**
	 * @brief 最初に敵に掴まれたときにプレイヤーの移動と視点操作を止め、ジャンプスケアを開始する
	 * @param enemy プレイヤーを掴んだ敵
	 */
	void OnCaptured(GameObject& enemy);

	bool IsCaptured() const { return mIsCaptured; }
};
