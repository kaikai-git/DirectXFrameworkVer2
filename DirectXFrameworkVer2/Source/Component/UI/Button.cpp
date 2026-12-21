#include "Button.h"
#include <functional>

#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "InputSystem.h"
#include "IPointerInput.h"
#include "RectTransform.h"
#include "SoundEventSystem.h"
#include "SoundManager.h"

#include <utility>

namespace
{
	/**
	 * @brief ゲーム音のイベント処理が止まるメニューからも操作音を鳴らせるようにする
	 * @param label 再生する効果音
	 * @param immediately trueならイベントの処理を待たずに再生する
	 */
	void PlayButtonSound(SELabel label, bool immediately)
	{
		if (immediately)
		{
			SoundManager::GetInstance().PlaySE(label);
			return;
		}

		SoundEmitRequest sound{};
		sound.seLabel = label;
		SoundEventSystem::GetInstance().Emit(sound);
	}
}

Button* Button::sSelectedButton = nullptr;

/**
 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
Button::Button(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("Interactable", "操作可能", mInteractable, PropertyFlags::Serialize);
	RegisterBoolProperty("PlaySoundImmediately", "操作音を直接鳴らす", mPlaySoundImmediately);
	RegisterColor4Property("NormalColor", "通常の色", mNormalColor);
	RegisterColor4Property("HoveredColor", "ホバー時の色", mHoveredColor);
	RegisterColor4Property("PressedColor", "押下時の色", mPressedColor);
	RegisterColor4Property("DisabledColor", "無効時の色", mDisabledColor);
	RegisterIntProperty("ClickCount", "クリック回数", mDebugClickCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterEnumProperty("State", "状態", mState,
		PropertyFlags::Debug | PropertyFlags::ReadOnly);

}

Button::~Button()
{
	//選択中のボタンが破棄された後に、無効なポインターが残るのを防ぐ
	if (sSelectedButton == this)
	{
		sSelectedButton = nullptr;
	}
}

void Button::StartRuntime()
{
	InitVisualState();
}

/** @brief ゲーム内ポーズ中に初めて表示したボタンも、所有する画像へ現在の表示色を反映できるようにする */
void Button::InitVisualState()
{
	//範囲判定は基底Componentが保持するRectTransformを使用する。
	mImage = mOwner->GetComponent<Image>();
	ApplyVisualState();
}

void Button::UpdateRuntime()
{
	if (!mUseUnscaledTime) UpdateInteraction();
}

/** @brief ゲームの開始処理が止まっている間に表示されたポーズボタンも操作できるようにする */
void Button::UpdateUnscaled()
{
	if (!mUseUnscaledTime) return;
	if (!mImage) InitVisualState();
	UpdateInteraction();
}

/** @brief 通常とポーズ用のボタンで、ポインター・決定入力と表示状態を同じ規則で扱う */
void Button::UpdateInteraction()
{
	//コンポーネントまたはボタンが無効なら入力を受け付けない
	if (!IsEnabled() || !mInteractable)
	{
		mPressedInside = false;
		SetState(ButtonState::Disabled);
		return;
	}

	//現在有効な入力システムから、マウス座標と対象ウィンドウの情報を取得する
	InputSystem* inputSystem = InputSystem::GetCurrent();
	const IPointerInput* pointer = inputSystem ? inputSystem->GetPointerInput() : nullptr;

	bool isPointerInside = false;
	if (mRectTransform && pointer && pointer->HasPointerFocus() &&
		pointer->GetPointerViewportWidth() > 0.0f && pointer->GetPointerViewportHeight() > 0.0f)
	{
		// RectTransformの画面上の範囲で当たり判定を行い、ImGui操作は背後のゲームUIへ渡さない。
		const UIRect rect = mRectTransform->ResolveRect(
			pointer->GetPointerViewportWidth(), pointer->GetPointerViewportHeight());
		const DirectX::XMFLOAT2& mousePosition = pointer->GetPointerPosition();
		const bool capturesMouse = ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse;
		isPointerInside = !capturesMouse && rect.Contains(mousePosition.x, mousePosition.y);
	}
	else
	{
		mPressedInside = false;
		mPointerWasInside = false;
		// 通常のUIは対象ウィンドウが無いときの挙動を維持する。ポーズUIの決定入力はマウス位置を必要としない。
		if (!mPlaySoundImmediately)
		{
			SetState(ButtonState::Normal);
			return;
		}
	}

	//マウスが新しくボタンへ入った瞬間だけ選択音を鳴らす
	if (isPointerInside && !mPointerWasInside)
	{
		SetSelected(true);
		PlayButtonSound(SELabel::Select, mPlaySoundImmediately);
	}
	mPointerWasInside = isPointerInside;

	//ボタン範囲内で押し始めたことを記録し、決定入力の対象にも設定する
	if (InputAction::Triggered(Action::UIClick) && isPointerInside)
	{
		mPressedInside = true;
		SetSelected(true);
	}

	//範囲内で押し始め、範囲内で離した場合だけマウスクリックを成立させる
	const bool pointerReleased = InputAction::Released(Action::UIClick);
	const bool pointerClicked = pointerReleased && mPressedInside && isPointerInside;
	if (pointerReleased)
	{
		mPressedInside = false;
	}

	//現在のマウス状態に合わせて表示状態を更新する
	if (mPressedInside && InputAction::Pressed(Action::UIClick))
	{
		SetState(ButtonState::Pressed);
	}
	else
	{
		//マウスが重なっている場合に加え、キーボード・ゲームパッドで
		//選択されている場合も選択中の色を表示する
		SetState(isPointerInside || IsSelected() ? ButtonState::Hovered : ButtonState::Normal);
	}

	//選択中のボタンでは、Enterやゲームパッドの決定操作でもクリックを成立させる
	const bool submitClicked = IsSelected() && InputAction::Triggered(Action::Decide);
	if (pointerClicked || submitClicked)
	{
		InvokeClick();
	}
}

void Button::AddOnClickListener(std::function<void()> listener)
{
	//空の関数は登録しない
	if (listener)
	{
		mOnClickListeners.emplace_back(std::move(listener));
	}
}

void Button::ClearOnClickListeners()
{
	mOnClickListeners.clear();
}

void Button::SetInteractable(bool interactable)
{
	mInteractable = interactable;

	//無効化時には押下中・選択中の状態を解除する
	if (!mInteractable)
	{
		mPressedInside = false;
		mPointerWasInside = false;
		if (IsSelected())
		{
			SetSelected(false);
		}
		SetState(ButtonState::Disabled);
	}
	else
	{
		SetState(ButtonState::Normal);
	}
}

void Button::SetSelected(bool selected)
{
	//新しいボタンを選択すると、共有ポインターがそのボタンを指す。
	//以前選択されていたボタンはIsSelected()が自動的にfalseになる。
	if (selected)
	{
		sSelectedButton = this;
	}
	else if (sSelectedButton == this)
	{
		sSelectedButton = nullptr;
	}
}

void Button::SetState(ButtonState state)
{
	//同じ状態ならImageの色を設定し直す必要がない
	if (mState == state)
	{
		return;
	}

	mState = state;
	ApplyVisualState();
}

void Button::ApplyVisualState()
{
	//Imageを持たない場合でも入力判定自体は行える
	if (!mImage)
	{
		return;
	}

	switch (mState)
	{
	case ButtonState::Normal:
		mImage->SetColor(mNormalColor);
		break;
	case ButtonState::Hovered:
		mImage->SetColor(mHoveredColor);
		break;
	case ButtonState::Pressed:
		mImage->SetColor(mPressedColor);
		break;
	case ButtonState::Disabled:
		mImage->SetColor(mDisabledColor);
		break;
	}
}

/** @brief シーン遷移などのクリック処理より先に、ボタンの入力先に合った経路で決定音を鳴らす */
void Button::InvokeClick()
{
	PlayButtonSound(SELabel::Decide, mPlaySoundImmediately);

	//動作確認用の回数を更新してから、登録順に処理を実行する
	++mDebugClickCount;
	for (const std::function<void()>& listener : mOnClickListeners)
	{
		if (listener)
		{
			listener();
		}
	}
}

/**
 * @brief 状態色の編集をImageへ反映し、ボタン選択の操作はSetterを経由する
 */
void Button::DebugComponent()
{
	const DirectX::SimpleMath::Color normalColor = mNormalColor;
	const DirectX::SimpleMath::Color hoveredColor = mHoveredColor;
	const DirectX::SimpleMath::Color pressedColor = mPressedColor;
	const DirectX::SimpleMath::Color disabledColor = mDisabledColor;
	Component::DebugComponent();
	// 編集された色を現在のボタン状態にも反映し、次の状態変更まで古い色が残るのを防ぐ。
	if (normalColor != mNormalColor || hoveredColor != mHoveredColor ||
		pressedColor != mPressedColor || disabledColor != mDisabledColor)
	{
		ApplyVisualState();
	}
	bool interactable = mInteractable;
	if (ImGui::Checkbox("操作可能", &interactable)) SetInteractable(interactable);
	bool selected = IsSelected();
	// 選択は設定値ではなく他のボタンにも影響する操作なのでSetterを経由する。
	if (ImGui::Checkbox("選択中", &selected)) SetSelected(selected);
}

/**
 * @brief 操作可否に応じた選択解除とImageの表示色更新を設定読込後に行う
 * @param compJson 読込元のComponent設定
 */
void Button::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 無効化時の選択解除など、色と操作状態の副作用を既存Setterで反映する。
	SetInteractable(mInteractable);
	ApplyVisualState();
}
