#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <string>

class Image;
class PlayerDetector;
class RectTransform;

/**
 * @brief プレイヤーが調べられる対象の有無に応じて、画面中央の画像と大きさを切り替える
 */
class InteractionCursor : public Component
{
	DECLARE_COMPONENT(InteractionCursor)

private:
	GameObjectReference mDetectorObject;		//PlayerDetectorを持つゲームオブジェクト
	PlayerDetector* mPlayerDetector = nullptr;	//正面に調べられる対象があるかを取得するためのコンポーネント
	Image* mImage = nullptr;					//画面中央へ表示する画像
	RectTransform* mRectTransform = nullptr;	//状態ごとに画像の大きさを切り替えるためのRectTransform
	std::string mNormalImageKey = "cursor";	//通常時に表示する画像のアセットキー
	std::string mInteractImageKey = "interactCurusor";	//調べられる対象が正面にあるときの画像のアセットキー
	float mNormalSize = 9.6f;		//通常時の丸の一辺の大きさ。照準の邪魔にならない小さな点にする
	float mInteractSize = 24.0f;	//調べられるときの輪の一辺の大きさ。細い輪の線がつぶれず、合図だと分かる大きさにする
	bool mShowingInteractCursor = false;		//現在インタラクト用画像を表示しているか

	void ResolveReferences();
	/**
	 * @brief 調べられる対象の有無に合わせて、中央の画像と大きさを切り替える
	 * @param canInteract 調べられる対象が正面にあるか
	 * @param force 表示中の状態と同じでも反映し直す場合はtrue。開始時や設定を変えたときに使う
	 */
	void ApplyCursorImage(bool canInteract, bool force = false);

public:
	InteractionCursor(GameObject* owner, const int& updateOrder = 101);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
