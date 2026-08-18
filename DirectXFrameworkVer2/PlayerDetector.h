#pragma once
#include "Component.h"

//調査できるオブジェクトを検出するコンポーネント
class PlayerDetector :public Component
{
private:
	float mDetectRange = 5.0f;	//調査できる長さ
	GameObject* playerCam;
public:
	void OnInteract();
	PlayerDetector(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

