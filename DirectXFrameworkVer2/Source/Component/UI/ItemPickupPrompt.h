#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "InputSystem.h"
#include <string>

class Image;
class UIText;
class PlayerDetector;
class ItemComponent;

/** @brief 取得対象のアイテム名と、現在の操作デバイスに対応する取得キーを照準上へ表示する */
class ItemPickupPrompt : public Component
{
	DECLARE_COMPONENT(ItemPickupPrompt)

public:
	/**
	 * @brief 表示部品の参照とキー画像をInspector・JSONの設定対象にする
	 * @param owner 所有するUIオブジェクト
	 * @param updateOrder 検出処理後に表示を更新するための更新順序
	 */
	ItemPickupPrompt(GameObject* owner, const int& updateOrder = 102);
	/** @brief Edit用の配置確認表示を、Play開始時には対象未検出として隠す */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

private:
	GameObjectReference mDetectorObject;
	GameObjectReference mKeyIconObject;
	GameObjectReference mNameTextObject;
	GameObjectReference mBackgroundObject;
	GameObjectReference mMarkerObject;
	std::string mKeyboardIconKey = "prompt_key_f";
	std::string mGamepadIconKey = "prompt_pad_a";
	PlayerDetector* mPlayerDetector = nullptr;
	Image* mKeyIcon = nullptr;
	UIText* mNameText = nullptr;
	Image* mBackground = nullptr;
	Image* mMarker = nullptr;
	DeviceType mAppliedDevice = GAME_PAD;
	std::string mAppliedIconKey;
	bool mHasAppliedIcon = false;

	/** @brief 破棄済みの部品を使わないよう、現在のシーンから参照を取り直す */
	void ResolveReferences();
	/**
	 * @brief 取得処理と同じ対象から、まだ所持していないアイテムだけを選ぶ
	 * @return 取得操作を案内できるアイテム。対象が無ければnullptr
	 */
	ItemComponent* FindFocusedItem() const;
	/**
	 * @brief 制御用オブジェクトの更新を続けたまま、描画部品だけを表示・非表示にする
	 * @param visible 表示する場合true
	 */
	void SetVisible(bool visible);
	/** @brief デバイス・画像設定・表示先が変わった場合だけ画像を差し替える */
	void ApplyKeyIcon();
};
