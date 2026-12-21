#pragma once
#include "Component.h"

/** @brief プレイヤーが掴まれた状態を管理し、操作を停止してジャンプスケアを開始する */
class PlayerCapture : public Component
{
	DECLARE_COMPONENT(PlayerCapture)

	bool mIsCaptured = false;

public:
	/**
	 * @brief プレイヤーの掴まれた状態を管理するコンポーネントを生成する
	 * @param owner プレイヤーのGameObject
	 */
	explicit PlayerCapture(GameObject* owner);

	void StartRuntime() override;

	/**
	 * @brief 最初にプレイヤーを掴んだ敵を基準にジャンプスケアを開始する
	 * @param captor プレイヤーを掴んだ敵
	 */
	void OnCaptured(GameObject& captor);

	bool IsCaptured() const { return mIsCaptured; }
};
