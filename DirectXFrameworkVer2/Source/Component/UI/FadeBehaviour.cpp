#include "FadeBehaviour.h"
#include <functional>
#include "System/GameLoop/GameTime.h"
#include "GameObject.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	constexpr float MinimumFadeTimeSeconds = 0.01f;
}


/**
 * @brief 最後に要求されたフェード時間と実行中の確認値をInspector表示専用で登録する
 * @param owner 所有者
 * @param updateOrder 更新順
 */
FadeBehaviour::FadeBehaviour(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterBoolProperty("UseUnscaledTime", "実時間で進める", mUseUnscaledTime);
	RegisterFloatProperty(
		"LastRequestedFadeTime",
		"最後に頼まれたフェードの秒数",
		mFadeTime,
		0.05f,
		0.0f,
		0.0f,
		PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("Progress", "進捗", mProgressRate, 0.01f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);

	
}

void FadeBehaviour::StartRuntime()
{
	// シーン内のImageはすべて読み込み済みのため、既存のものを優先して重複を防ぐ。
	mImage = mOwner->GetComponent<Image>();
	if (!mImage)
	{
		mImage = mOwner->AddComponent<Image>();
	}

	mProgressRate = 0.0f;
	//フェード画像を透明な黒で初期化する。
	mImage->SetColor(DirectX::SimpleMath::Color(0.0f, 0.0f, 0.0f, 0.0f));
}

void FadeBehaviour::UpdateRuntime()
{
	if (!mUseUnscaledTime) UpdateFade(Time::GetDeltaTime());
}

void FadeBehaviour::UpdateUnscaled()
{
	if (mUseUnscaledTime) UpdateFade(Time::GetUnscaledDeltaTime());
}

/**
 * @brief 選択された時間で幕を進め、完全に暗転してから一度だけ完了を通知する
 * @param deltaTime 幕の進行に使う経過時間（秒）
 */
void FadeBehaviour::UpdateFade(float deltaTime)
{
	if (!mImage)
	{
		return;
	}

	if (!mIsFading)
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
	std::function<void()> onCompleted = std::move(mOnFadeCompleted);
	mOnFadeCompleted = {};
	// 完了コールバックから次のフェードを要求できるよう、先に実行中状態を解除する。
	mIsFading = false;
	if (onCompleted)
	{
		onCompleted();
	}
}

/**
 * @brief 指定時間でフェード処理を開始する
 *
 * @param onCompleted フェードが完了した時に呼ばれるコールバック関数
 * @param fadeType フェードの種類
 * @param fadeTime フェードにかける時間（秒）
 * @return フェードを開始できた場合true
 */
bool FadeBehaviour::RequestFade(std::function<void()> onCompleted, FadeType fadeType, float fadeTime)
{
	// ポーズパネル内で初めて表示した幕は、StartRuntimeを待たずに配置済みの画像を使う。
	if (mUseUnscaledTime && !mImage) mImage = mOwner->GetComponent<Image>();
	if (!mImage)
	{
		return false;
	}

	if (mIsFading)
	{
		return false;
	}

	// 進行率を時間で割るため、有限値かつ最小時間以上の値にそろえる。
	mFadeTime = std::isfinite(fadeTime)
		? (std::max)(fadeTime, MinimumFadeTimeSeconds)
		: MinimumFadeTimeSeconds;
	mIsFading = true;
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
