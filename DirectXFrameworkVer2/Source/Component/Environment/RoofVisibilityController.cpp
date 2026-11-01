#include "RoofVisibilityController.h"

#include "GameObject.h"

RoofVisibilityController::RoofVisibilityController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("RoofObject", "Roof Object", mRoofObject);
}

void RoofVisibilityController::StartRuntime()
{
	// GameObjectは無効なComponentにも開始処理を呼ぶため、無効設定時は屋根の表示を変えない。
	if (!GetEnable())
	{
		return;
	}

	if (GameObject* roof = mRoofObject.Get())
	{
		roof->SetActive(true);
	}
}
