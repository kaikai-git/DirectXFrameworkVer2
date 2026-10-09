#pragma once

#include "MeshRenderer.h"

/**
 * @brief 消灯時は通常のガラス、点灯時は照明に依存しない動く砂嵐を画面だけに描く
 */
class TelevisionScreenRenderer : public MeshRenderer
{
	DECLARE_COMPONENT(TelevisionScreenRenderer)

public:
	/**
	 * @brief 本体と共有しない描画設定と砂嵐の調整項目を登録する
	 * @param owner 画面メッシュを持つオブジェクト
	 * @param updateOrder 更新順序
	 */
	TelevisionScreenRenderer(GameObject* owner, const int& updateOrder = 0);
	void StartRuntime() override;
	/** @brief Play中だけ経過時間を進め、Pause・Editで砂嵐が勝手に動くことを防ぐ */
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief 電源が変化した時だけ時間をリセットし、再点灯を同じ開始状態にする
	 * @param poweredOn 点灯する場合true
	 */
	void SetPoweredOn(bool poweredOn);
	bool IsPoweredOn() const { return mIsPoweredOn; }
	float GetAnimationTime() const { return mAnimationTime; }

protected:
	bool BindDrawShader() override;

private:
	bool mIsPoweredOn = false;
	float mAnimationTime = 0.0f;
	float mBrightness = 0.75f;
	float mNoiseFramesPerSecond = 24.0f;
	bool mTriedCreateShader = false;
	Shader mScreenShader;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mScreenBuffer;
};
