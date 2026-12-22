#pragma once
#include "Component.h"
#include <UI/Image.h>
#include <functional>


enum class FadeType
{
	None,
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
	FadeBehaviour(GameObject* owner, int updateOrder = 100);
	~FadeBehaviour() = default;

	void StartRuntime()override;


	void UpdateRuntime() override;
	void UpdateUnscaled() override;



	/**
	 * @brief 指定された時間でフェードを開始し、完了時にコールバックを呼び出す
	 * @param onCompleted フェード完了時に呼び出す処理
	 * @param fadeType フェードの種類
	 * @param fadeTime フェードにかける時間（秒）
	 * @return フェードを開始できた場合true
	 */
	bool RequestFade(std::function<void()> onCompleted, FadeType fadeType, float fadeTime);

private:
	void UpdateFade(float deltaTime);

	bool mUseUnscaledTime = false;
	bool mIsFading = false;		// フェード中かどうか
	Image* mImage = nullptr;	// フェード用の黒い幕として使う画像
	float mFadeTime = 0.0f;		// 最後に要求されたフェード時間（秒）
	float mProgressRate = 0.0f;	// フェードの進行率（0.0～1.0）
	std::function<void()> mOnFadeCompleted;	// 黒画面に到達した時のシーン遷移処理

	DirectX::SimpleMath::Color mStartColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f);	// フェード開始時の色

	DirectX::SimpleMath::Color mEndColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f);	// フェード終了時の色


};
