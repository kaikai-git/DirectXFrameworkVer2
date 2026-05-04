#pragma once
#include "Component.h"

/// <summary>
/// 当たり判定のコンポーネントクラス
/// </summary>
/// 
class Collider : public Component
{
private:

public:
	void Start()override;
	void Update(float deltaTime)override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
	void DebugComponent()override;
};

