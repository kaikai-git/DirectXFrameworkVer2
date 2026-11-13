#pragma once

#include "Component.h"
#include "DeviceKeyIcon.h"
#include "GameObject/GameObjectReference.h"
#include <string>

class Image;
class UIText;
class PlayerDetector;
class IHoldProgressTarget;

/**
 * @brief 長押しで進められる対象を狙っている間、残量の輪・押し続けるキー・HOLDの文字・対象名を照準の周りへ表示する
 *
 * どのキーを押し続ければよいか分かるよう、輪の中央に現在の操作デバイスに対応するキー画像を出す。
 * 描画は参照先のImageとUITextで行い、このComponentは表示内容だけを更新する。
 */
class HoldProgressPrompt : public Component
{
	DECLARE_COMPONENT(HoldProgressPrompt)

public:

	HoldProgressPrompt(GameObject* owner, const int& updateOrder = 100);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

	bool IsVisible() const { return mIsVisible; }

private:
	GameObjectReference mDetectorObject;		//調査判定を持つプレイヤー。未設定ならTagで探す
	GameObjectReference mRingObject;			//残量の輪を描くImageのオブジェクト
	GameObjectReference mHoldTextObject;		//HOLDの文字を描くUITextのオブジェクト
	GameObjectReference mNameTextObject;		//対象名を描くUITextのオブジェクト
	GameObjectReference mKeyIconObject;			//押し続けるキーの画像を描くImageのオブジェクト
	// 長押しは調べる操作（Action::Interact）で行うため、その割り当てと同じキーの画像を指定する
	std::string mKeyboardIconKey = "prompt_key_f";
	std::string mGamepadIconKey = "prompt_pad_a";

	PlayerDetector* mPlayerDetector = nullptr;
	Image* mRing = nullptr;
	UIText* mHoldText = nullptr;
	UIText* mNameText = nullptr;
	Image* mKeyIcon = nullptr;
	DeviceKeyIcon mKeyIconApplier;				//操作デバイスに合わせてキー画像を差し替える
	bool mIsVisible = false;					//案内を表示しているか

	void ResolveReferences();
	/**
	 * @brief 調査と同じ判定で狙っている対象から、今長押しで進められるものを選ぶ
	 * @return 案内を表示できる対象。無ければnullptr
	 */
	const IHoldProgressTarget* FindFocusedTarget() const;
	/**
	 * @brief 制御用オブジェクトの更新を続けたまま、描画部品だけを表示・非表示にする
	 * @param visible 表示する場合true
	 */
	void SetVisible(bool visible);
};
