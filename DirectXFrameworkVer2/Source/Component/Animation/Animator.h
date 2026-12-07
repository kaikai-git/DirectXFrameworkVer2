#pragma once

#include "AnimationBlender.h"
#include "Component.h"

/** @brief 同じオブジェクトのモデルで再生するクリップ、時刻、クロスフェードを管理する */
class Animator : public Component
{
	DECLARE_COMPONENT(Animator)

public:
	explicit Animator(GameObject* owner);
	void UpdateRuntime() override;
	void UpdateEditor(float deltaTime) override;
	void DebugComponent() override;
	nlohmann::json SaveComponent() override;
	void LoadComponent(const nlohmann::json& data) override;

	void SetAnimation(const std::string& key, float speed = 1.0f);
	void BlendToAnimation(const std::string& key, float duration, float speed = 1.0f);
	void SetAnimationPhase(float phase);
	void SetAnimationSpeed(float speed) { mBlender.SetSpeed(speed); }
	void SetLoop(bool loop) { mLoop = loop; }
	void SetPlaying(bool playing);
	void Play() { SetPlaying(true); }
	void Pause() { SetPlaying(false); }

	static std::shared_ptr<const AnimationClip> LoadAnimationClip(const std::string& key);
	const AnimationBlender& GetBlender() const { return mBlender; }
	float GetPlaybackSpeed() const { return mPlaybackSpeed; }
	bool IsPlaying() const { return mPlaying; }
	bool IsLooping() const { return mLoop; }

private:
	void InvalidatePose(bool updateSkin);
	AnimationBlender mBlender;       ///< 再生中の時刻とフェード元を含むトラック
	std::string mAnimationKey;       ///< 保存とInspectorで選択したクリップの登録名
	float mPlaybackSpeed = 1.0f;     ///< 全トラックに共通の再生倍率
	bool mPlaying = true;            ///< 通常更新でクリップの時刻を進めるか
	bool mLoop = true;               ///< 現在のクリップを先頭へ折り返すか
	float mDebugCrossFadeSeconds = 0.2f; ///< Inspectorで切り替えを確認するときの補間秒数
};
