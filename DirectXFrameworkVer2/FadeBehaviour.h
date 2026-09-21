#pragma once
#include "Component.h"
#include <UI/Image.h>
#include <functional>


enum class FadeType
{
	NONE,
	FadeOut,
	FadeIn
};
/**
 * @brief フェードを行うコンポーネント
 */
class FadeBehaviour :public Component
{
	DECLARE_COMPONENT(FadeBehaviour)

public :
	FadeBehaviour(GameObject* owner, const int& updateOrder = 100) : Component(owner, updateOrder)
	{
	}
	~FadeBehaviour() = default;
	
	void Start()override;

	
	void Update(float deltaTime) override;
	void DebugComponent() override;
	
	void LoadComponent(const nlohmann::json& compJson) override;
	
	nlohmann::json SaveComponent() override;
	
	bool BeginFadeOut(std::function<void()> onCompleted, FadeType fadeType);

	void SetFadeTime(float fadeTime);
private:
	bool isFading = false;		// フェード中かどうか
	Image* mImage = nullptr;	// フェード用の黒い幕として使う画像
	float mFadeTime = 1.5f;		// 透明から不透明へ変化する時間（秒）
	float mProgressRate = 0.0f;	// フェードの進行率（0.0～1.0）
	std::function<void()> mOnFadeCompleted;	// 黒画面に到達した時のシーン遷移処理

	DirectX::SimpleMath::Color mStartColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f);	// フェード開始時の色

	DirectX::SimpleMath::Color mEndColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f);	// フェード終了時の色


};

