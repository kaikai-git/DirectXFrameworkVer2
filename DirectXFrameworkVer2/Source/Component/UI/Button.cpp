#include "Button.h"

#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "InputSystem.h"
#include "IPointerInput.h"
#include "RectTransform.h"
#include "SoundEventSystem.h"

#include <utility>

namespace
{
	//Inspectorへ現在の状態名を表示するため、enumを文字列へ変換する
	const char* ButtonStateToString(ButtonState state)
	{
		switch (state)
		{
		case ButtonState::NORMAL:
			return "Normal";
		case ButtonState::HOVERED:
			return "Hovered";
		case ButtonState::PRESSED:
			return "Pressed";
		case ButtonState::DISABLED:
			return "Disabled";
		default:
			return "Unknown";
		}
	}

	//JSONに保存されたRGBA配列をColorへ読み込む
	void LoadColor(
		const nlohmann::json& json,
		const char* key,
		DirectX::SimpleMath::Color& color)
	{
		if (!json.contains(key) || !json[key].is_array() || json[key].size() != 4)
		{
			return;
		}

		color.x = json[key][0].get<float>();
		color.y = json[key][1].get<float>();
		color.z = json[key][2].get<float>();
		color.w = json[key][3].get<float>();
	}

	//ColorをJSONへ保存できるRGBA配列に変換する
	nlohmann::json SaveColor(const DirectX::SimpleMath::Color& color)
	{
		return { color.x, color.y, color.z, color.w };
	}
}

Button* Button::sSelectedButton = nullptr;

Button::Button(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "Button";
}

Button::~Button()
{
	//選択中のボタンが破棄された後に、無効なポインターが残るのを防ぐ
	if (sSelectedButton == this)
	{
		sSelectedButton = nullptr;
	}
}

void Button::Start()
{
	//範囲判定にはRectTransform、状態に応じた色変更にはImageを使用する
	mRectTransform = mOwner ? mOwner->GetComponent<RectTransform>() : nullptr;
	mImage = mOwner ? mOwner->GetComponent<Image>() : nullptr;
	ApplyVisualState();
}

void Button::Update(float)
{
	//コンポーネントまたはボタンが無効なら入力を受け付けない
	if (!GetEnable() || !mInteractable)
	{
		mPressedInside = false;
		SetState(ButtonState::DISABLED);
		return;
	}

	//現在有効な入力システムから、マウス座標と対象ウィンドウの情報を取得する
	InputSystem* inputSystem = InputSystem::GetCurrent();
	const IPointerInput* pointer = inputSystem ? inputSystem->GetPointerInput() : nullptr;

	//入力対象ウィンドウや必要なコンポーネントがなければ通常状態へ戻す
	if (!mRectTransform || !pointer || !pointer->HasPointerFocus() ||
		pointer->GetPointerViewportWidth() <= 0.0f ||
		pointer->GetPointerViewportHeight() <= 0.0f)
	{
		mPressedInside = false;
		mPointerWasInside = false;
		SetState(ButtonState::NORMAL);
		return;
	}

	//RectTransformの画面上の範囲にマウスポインターが入っているか調べる
	const UIRect rect = mRectTransform->ResolveRect(
		pointer->GetPointerViewportWidth(),
		pointer->GetPointerViewportHeight());
	const DirectX::XMFLOAT2& mousePosition = pointer->GetPointerPosition();
	bool isPointerInside = rect.Contains(mousePosition.x, mousePosition.y);

	//ImGuiを操作中は、背後にあるゲームUIへマウス入力を渡さない
	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse)
	{
		isPointerInside = false;
	}

	//マウスが新しくボタンへ入った瞬間だけ選択音を鳴らす
	if (isPointerInside && !mPointerWasInside)
	{
		SetSelected(true);
		SoundEmitRequest selectSound{};
		selectSound.seLabel = SE_LABEL::SELECT;
		SoundEventSystem::GetInstance().Emit(selectSound);
	}
	mPointerWasInside = isPointerInside;

	//ボタン範囲内で押し始めたことを記録し、決定入力の対象にも設定する
	if (InputAction::Triggered(UI_CLICK) && isPointerInside)
	{
		mPressedInside = true;
		SetSelected(true);
	}

	//範囲内で押し始め、範囲内で離した場合だけマウスクリックを成立させる
	const bool pointerReleased = InputAction::Released(UI_CLICK);
	const bool pointerClicked = pointerReleased && mPressedInside && isPointerInside;
	if (pointerReleased)
	{
		mPressedInside = false;
	}

	//現在のマウス状態に合わせて表示状態を更新する
	if (mPressedInside && InputAction::Pressed(UI_CLICK))
	{
		SetState(ButtonState::PRESSED);
	}
	else
	{
		//マウスが重なっている場合に加え、キーボード・ゲームパッドで
		//選択されている場合も選択中の色を表示する
		SetState(isPointerInside || GetSelected() ? ButtonState::HOVERED : ButtonState::NORMAL);
	}

	//選択中のボタンでは、Enterやゲームパッドの決定操作でもクリックを成立させる
	const bool submitClicked = GetSelected() && InputAction::Triggered(DECIDE);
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
		if (GetSelected())
		{
			SetSelected(false);
		}
		SetState(ButtonState::DISABLED);
	}
	else
	{
		SetState(ButtonState::NORMAL);
	}
}

void Button::SetSelected(bool selected)
{
	//新しいボタンを選択すると、共有ポインターがそのボタンを指す。
	//以前選択されていたボタンはGetSelected()が自動的にfalseになる。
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
	case ButtonState::NORMAL:
		mImage->SetColor(mNormalColor);
		break;
	case ButtonState::HOVERED:
		mImage->SetColor(mHoveredColor);
		break;
	case ButtonState::PRESSED:
		mImage->SetColor(mPressedColor);
		break;
	case ButtonState::DISABLED:
		mImage->SetColor(mDisabledColor);
		break;
	}
}

void Button::InvokeClick()
{
	SoundEmitRequest decideSound{};
	decideSound.seLabel = SE_LABEL::DECIDE;
	SoundEventSystem::GetInstance().Emit(decideSound);

	//動作確認用の回数を更新してから、登録順に処理を実行する
	++mDebugClickCount;
	for (const auto& listener : mOnClickListeners)
	{
		if (listener)
		{
			listener();
		}
	}
}

void Button::DebugComponent()
{
	bool interactable = mInteractable;
	if (ImGui::Checkbox("Interactable", &interactable))
	{
		SetInteractable(interactable);
	}

	bool selected = GetSelected();
	if (ImGui::Checkbox("Selected", &selected))
	{
		SetSelected(selected);
	}

	bool colorChanged = false;
	colorChanged |= ImGui::ColorEdit4("Normal Color", &mNormalColor.x);
	colorChanged |= ImGui::ColorEdit4("Hovered Color", &mHoveredColor.x);
	colorChanged |= ImGui::ColorEdit4("Pressed Color", &mPressedColor.x);
	colorChanged |= ImGui::ColorEdit4("Disabled Color", &mDisabledColor.x);
	if (colorChanged)
	{
		ApplyVisualState();
	}

	ImGui::Text("State: %s", ButtonStateToString(mState));
	ImGui::Text("Click Count: %d", mDebugClickCount);
}

void Button::LoadComponent(const nlohmann::json& compJson)
{
	//状態ごとの表示色と、操作可能かどうかを復元する
	LoadColor(compJson, "NormalColor", mNormalColor);
	LoadColor(compJson, "HoveredColor", mHoveredColor);
	LoadColor(compJson, "PressedColor", mPressedColor);
	LoadColor(compJson, "DisabledColor", mDisabledColor);
	SetInteractable(compJson.value("Interactable", mInteractable));
}

nlohmann::json Button::SaveComponent()
{
	//実行時に登録されるmOnClickListenersとデバッグ用クリック回数は保存しない
	return
	{
		{ "Type", componentName },
		{ "Interactable", mInteractable },
		{ "NormalColor", SaveColor(mNormalColor) },
		{ "HoveredColor", SaveColor(mHoveredColor) },
		{ "PressedColor", SaveColor(mPressedColor) },
		{ "DisabledColor", SaveColor(mDisabledColor) }
	};
}
