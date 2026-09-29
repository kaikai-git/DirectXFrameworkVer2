#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <string>

class Image;
class PlayerDetector;

/**
 * @brief プレイヤーが調べられる対象の有無に応じて、画面中央の画像を切り替える
 */
class InteractionCursor : public Component
{
	DECLARE_COMPONENT(InteractionCursor)

private:
	GameObjectReference mDetectorObject;		//PlayerDetectorを持つゲームオブジェクト
	PlayerDetector* mPlayerDetector = nullptr;	//正面に調べられる対象があるかを取得するためのコンポーネント
	Image* mImage = nullptr;					//画面中央へ表示する画像
	std::string mNormalImageKey = "cursor";	//通常時に表示する画像のアセットキー
	std::string mInteractImageKey = "interactCurusor";	//調べられる対象が正面にあるときの画像のアセットキー
	bool mShowingInteractCursor = false;		//現在インタラクト用画像を表示しているか

	void ResolveReferences();
	void ApplyCursorImage(bool canInteract);

public:
	InteractionCursor(GameObject* owner, const int& updateOrder = 101);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
