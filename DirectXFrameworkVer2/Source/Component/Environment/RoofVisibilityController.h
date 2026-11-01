#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"

/**
 * @brief 編集中に隠している屋根を、Play開始時に表示する
 * 非表示のGameObject自身は開始処理が呼ばれないため、有効な親などへ追加してRoofObjectに屋根を指定する。
 * Stop時はシーンのスナップショット復元によって編集時の表示状態へ戻る。
 */
class RoofVisibilityController : public Component
{
	DECLARE_COMPONENT(RoofVisibilityController)

public:
	/**
	 * @brief 表示対象の屋根参照をInspectorとシーン保存の対象に登録する
	 * @param owner 屋根の表示を制御する有効なGameObject
	 * @param updateOrder 更新順序
	 */
	RoofVisibilityController(GameObject* owner, const int& updateOrder = 100);

	/** @brief 編集時の非表示状態にかかわらず、参照先の屋根をPlay開始時に有効化する */
	void StartRuntime() override;

private:
	GameObjectReference mRoofObject;
};
