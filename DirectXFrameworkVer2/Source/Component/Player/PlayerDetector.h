#pragma once
#include "Component.h"

class GameObject;

//調査できるオブジェクトを検出するコンポーネント
class PlayerDetector :public Component
{
	DECLARE_COMPONENT(PlayerDetector)

private:
	float mDetectRange = 5.0f;	//調査できる長さ
	GameObject* playerCam;
	bool mCanInteract = false;	//現在カメラ正面に調査できる対象があるか
public:
	void OnInteract();
	//カメラ前方にある調査可能なゲームオブジェクトを返す
	GameObject* FindInteractableObject() const;
	bool CanInteract() const { return mCanInteract; }
	PlayerDetector(GameObject* owner, const int& updateOrder = 1);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;
};
