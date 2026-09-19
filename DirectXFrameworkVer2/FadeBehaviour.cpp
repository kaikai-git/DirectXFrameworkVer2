#include "FadeBehaviour.h"
#include "GameObject.h"

#include <algorithm>
#include <cmath>
#include <utility>


void FadeBehaviour::Start()
{
	mImage = mOwner ? mOwner->GetComponent<Image>() : nullptr;
	mProgressRate = 0.0f;
	if (mImage)
	{
		//フェード画像を透明な黒で初期化する。
		mImage->SetColor(DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void FadeBehaviour::Update(float deltaTime)
{
	if (!mImage)
	{
		return;
	}

	// フレーム時間の変動で進行率が1を越えても、透明度が許容範囲を外れないようにする。
	mProgressRate = std::clamp(mProgressRate + deltaTime / mFadeTime, 0.0f,1.0f);

	DirectX::SimpleMath::Color currentColor = DirectX::SimpleMath::Color::Lerp(mStartColor, mEndColor, mProgressRate);
	mImage->SetColor(currentColor);

	if (mProgressRate < 1.0f)
	{
		return;
	}

	// 完全にフェードを完了した後に一度だけ処理を呼び、同じコールバックの再実行を防ぐ。
	auto onCompleted = std::move(mOnFadeCompleted);
	mOnFadeCompleted = {};
	if (onCompleted)
	{
		onCompleted();
	}
}

/**
 * @brief フェード処理を開始する
 *
 * @param onCompleted	フェードが完了した時に呼ばれるコールバック関数
 * @param fadeType		フェードの種類
 * @return 
 */
bool FadeBehaviour::BeginFadeOut(std::function<void()> onCompleted, FadeType fadeType)
{
	if (!mImage)
	{
		return false;
	}

	mProgressRate = 0.0f;
	mOnFadeCompleted = std::move(onCompleted);

	// フェードの種類に応じて開始色と終了色を設定する
	if(fadeType == FadeType::FadeOut)
	{
		mStartColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f);
		mImage->SetColor(mStartColor);
		mEndColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 1.0f);
	}
	else if(fadeType == FadeType::FadeIn)
	{
		mStartColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 1.0f);
		mImage->SetColor(mStartColor);
		mEndColor = DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f);
	}
	
	return true;
}

void FadeBehaviour::SetFadeTime(float fadeTime)
{
	mFadeTime =  (std::max)(fadeTime, 0.0f);
}

/**
 * @brief JSONに保存されたフェード時間を読み込む
 * @param compJson FadeBehaviourの設定データ
 */
void FadeBehaviour::LoadComponent(const nlohmann::json& compJson)
{
	SetFadeTime(compJson.value("FadeTime", mFadeTime));
}

/**
 * @brief FadeBehaviourの設定をJSON形式で返す
 * @return 保存するコンポーネント設定
 */
nlohmann::json FadeBehaviour::SaveComponent()
{
	return
	{
		{ "Type", componentName },
		{ "FadeTime", mFadeTime }
	};
}

