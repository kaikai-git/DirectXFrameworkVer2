#include "ControlGuide.h"
#include "System/GameLoop/GameTime.h"

#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "InputSystem.h"
#include "UIText.h"

/** @brief 操作ガイドに表示する操作名とデバイス別のキー名をまとめる */
namespace
{
	// 3つの文字列は同じ行数・同じ順番で並べ、行ごとに操作名とキーが横に並ぶようにする。
	// 1行目は見出しなので、キーの列は空行にしておく。
	constexpr const char* LabelColumnText =
		"操作方法\n"
		"移動\n"
		"視点\n"
		"ダッシュ\n"
		"しゃがみ\n"
		"のぞき込み\n"
		"調べる\n"
		"使用・投げる\n"
		"瓶を構える\n"
		"アイテム切替\n"
		"点火・消火";

	constexpr const char* KeyboardKeyColumnText =
		"\n"
		"W A S D\n"
		"マウス\n"
		"Shift（長押し）\n"
		"C\n"
		"Q / E\n"
		"F\n"
		"左クリック\n"
		"右クリック（長押し）\n"
		"ホイール\n"
		"L";

	constexpr const char* GamepadKeyColumnText =
		"\n"
		"左スティック\n"
		"右スティック\n"
		"左スティック押し込み\n"
		"右スティック押し込み\n"
		"LB / RB\n"
		"A\n"
		"X / RT\n"
		"LT（長押し）\n"
		"十字キー 左右\n"
		"十字キー 上";
}

ControlGuide::ControlGuide(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("BackgroundObject", "背景オブジェクト", mBackgroundObject);
	RegisterGameObjectProperty("LabelTextObject", "操作名テキストオブジェクト", mLabelTextObject);
	RegisterGameObjectProperty("KeyTextObject", "キーテキストオブジェクト", mKeyTextObject);
	RegisterEnumProperty("VisibleActionMap", "表示する操作マップ", mVisibleActionMap);
}

void ControlGuide::StartRuntime()
{
	ResolveReferences();
	if (mLabelText)
	{
		mLabelText->SetText(LabelColumnText);
	}
	mAppliedVisible.reset();
}

void ControlGuide::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	(void)deltaTime;

	const bool isVisible = InputAction::GetCurrentActionMap() == mVisibleActionMap;
	if (mAppliedVisible != isVisible)
	{
		ApplyVisible(isVisible);
		mAppliedVisible = isVisible;
	}
	if (!isVisible || !mKeyText)
	{
		return;
	}

	// 最後に触ったデバイスのキーを示す。SetTextは同じ文章なら何もしないため、
	// デバイスが切り替わったフレームだけ文字テクスチャが作り直される。
	const bool isGamepad = InputSystem::GetActiveDevice() == DeviceType::GamePad;
	mKeyText->SetText(isGamepad ? GamepadKeyColumnText : KeyboardKeyColumnText);
}

void ControlGuide::ResolveReferences()
{
	GameObject* backgroundObject = mBackgroundObject.Get();
	mBackground = backgroundObject ? backgroundObject->GetComponent<Image>() : nullptr;
	GameObject* labelTextObject = mLabelTextObject.Get();
	mLabelText = labelTextObject ? labelTextObject->GetComponent<UIText>() : nullptr;
	GameObject* keyTextObject = mKeyTextObject.Get();
	mKeyText = keyTextObject ? keyTextObject->GetComponent<UIText>() : nullptr;
}

void ControlGuide::ApplyVisible(bool isVisible)
{
	if (mBackground)
	{
		mBackground->SetEnabled(isVisible);
	}
	if (mLabelText)
	{
		mLabelText->SetEnabled(isVisible);
	}
	if (mKeyText)
	{
		mKeyText->SetEnabled(isVisible);
	}
}
