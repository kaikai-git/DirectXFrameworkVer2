#include "FadeBehaviour.h"
#include "GameObject.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	constexpr float MinimumFadeTimeSeconds = 0.01f;
}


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

	if (!isFading)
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

void FadeBehaviour::DebugComponent()
{
	float fadeTime = mFadeTime;
	if (ImGui::DragFloat("Fade Duration (sec)", &fadeTime, 0.05f, MinimumFadeTimeSeconds, 10.0f, "%.2f"))
	{
		SetFadeTime(fadeTime);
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

	if (isFading)return false;

	isFading = true;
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

/**
 * @brief フェード所要時間を設定し、時間差分の除算がゼロにならない下限を保証する
 * @param fadeTime フェードにかける時間（秒）
 */
void FadeBehaviour::SetFadeTime(float fadeTime)
{
	// 進行率の計算で時間を除算するため、0秒を許すと無限値が発生する。
	mFadeTime = (std::max)(fadeTime, MinimumFadeTimeSeconds);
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
