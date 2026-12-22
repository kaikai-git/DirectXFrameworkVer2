#pragma once

#include "Component.h"
#include <SimpleMath.h>

#include <cstddef>
#include <functional>
#include <vector>

class Image;
class RectTransform;

//ボタンの見た目と入力受付状態
enum class ButtonState
{
	Normal,	//通常状態
	Hovered,	//マウスポインターがボタン上にある状態
	Pressed,	//ボタン上でマウスボタンを押している状態
	Disabled,	//操作を受け付けない状態
};

//RectTransformの範囲に対する入力判定と、Imageの表示状態を管理するUIボタン
class Button : public Component
{
	DECLARE_COMPONENT(Button)

private:
	//キーボード・ゲームパッドで決定操作を行う対象。
	//すべてのButtonで1つの選択状態を共有する。
	static Button* sSelectedButton;

	//同じGameObjectが所有するImageへの非所有ポインター
	Image* mImage = nullptr;

	//現在のボタン状態
	ButtonState mState = ButtonState::Normal;

	//falseの場合は入力を処理せず、Disabled表示にする
	bool mInteractable = true;
	bool mPlaySoundImmediately = false;
	bool mUseUnscaledTime = false;

	//ボタン範囲内で押し始めたかを記録する。
	//範囲外で押してからボタン上で離した操作をクリックにしないために使用する。
	bool mPressedInside = false;
	bool mPointerWasInside = false;	//前フレームもマウスポインターがボタン内にあったか

	//Inspectorでクリック動作を確認するための回数
	int mDebugClickCount = 0;

	//状態ごとにImageへ適用する表示色
	DirectX::SimpleMath::Color mNormalColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	DirectX::SimpleMath::Color mHoveredColor = { 0.85f, 0.85f, 0.85f, 1.0f };
	DirectX::SimpleMath::Color mPressedColor = { 0.65f, 0.65f, 0.65f, 1.0f };
	DirectX::SimpleMath::Color mDisabledColor = { 0.5f, 0.5f, 0.5f, 0.5f };

	//クリック成立時に順番に呼び出す処理。実行時だけ保持し、JSONには保存しない。
	std::vector<std::function<void()>> mOnClickListeners;
	void InitVisualState();
	void UpdateInteraction();

	//状態変更時だけ見た目を更新する
	void SetState(ButtonState state);

	//現在の状態に対応する色をImageへ設定する
	void ApplyVisualState();

	//登録されているクリック処理を呼び出す
	void InvokeClick();

public:
	Button(GameObject* owner, int updateOrder = 200);
	~Button() override;

	//RectTransformとImageを同じGameObjectから取得する
	void StartRuntime() override;

	//マウスと決定入力を調べ、ボタン状態とクリックを更新する
	void UpdateRuntime() override;
	void UpdateUnscaled() override;
	void SetUseUnscaledTime(bool useUnscaledTime) { mUseUnscaledTime = useUnscaledTime; }

	//Inspector表示とJSON入出力
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;

	//クリック成立時に呼び出す処理を追加・解除する
	void AddOnClickListener(std::function<void()> listener);
	void ClearOnClickListeners();

	//ボタンの入力受付を切り替える
	void SetInteractable(bool interactable);
	bool IsInteractable() const { return mInteractable; }
	ButtonState GetState() const { return mState; }

	//キーボード・ゲームパッドの決定入力を受け取るボタンを設定する
	void SetSelected(bool selected);
	bool IsSelected() const { return sSelectedButton == this; }
};
