#pragma once

#include "Component.h"
#include "Mapping.h"
#include "GameObject/GameObjectReference.h"
#include <optional>

class Image;
class UIText;

/**
 * @brief ゲーム中、画面の隅に操作方法の一覧を常に表示する
 *
 * 操作名の列と押すキーの列を別々のUITextで描き、キーの列だけを操作中のデバイスに合わせて差し替える。
 * 列を分けているのは、等幅でない文字が混ざってもキーの書き出し位置を縦にそろえるため。
 * 一覧の内容はInputAction::Initの割り当てを案内するものなので、割り当てを変えた時はこちらの文言も合わせる。
 */
class ControlGuide : public Component
{
	DECLARE_COMPONENT(ControlGuide)

public:

	ControlGuide(GameObject* owner, int updateOrder = 100);
	/** @brief 表示部品を取得し、操作名の列を書き込む。キーの列は最初のUpdateで決める */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

private:
	GameObjectReference mBackgroundObject;	//一覧の下地を描くImageのオブジェクト
	GameObjectReference mLabelTextObject;	//操作名の列を描くUITextのオブジェクト
	GameObjectReference mKeyTextObject;		//キーの列を描くUITextのオブジェクト
	// この操作の割り当て中だけ一覧を見せる。カットシーンやゲームオーバーなどUI操作へ切り替わった間は、
	// 一覧のキーを押してもキャラクターは動かないため隠しておく。
	ActionMap mVisibleActionMap = ActionMap::Player;

	Image* mBackground = nullptr;
	UIText* mLabelText = nullptr;
	UIText* mKeyText = nullptr;
	// 前回反映した表示状態。毎フレーム同じ値を設定し直さないよう、変わった時だけ部品へ反映する。
	// Play開始直後は必ず反映させるため、未反映をstd::nulloptで表す。
	std::optional<bool> mAppliedVisible;

	/** @brief 参照先のオブジェクトから表示部品を取得する */
	void ResolveReferences();
	/**
	 * @brief 一覧を構成する部品の有効状態をまとめて切り替える
	 * @param isVisible 表示するならtrue
	 */
	void ApplyVisible(bool isVisible);
};
