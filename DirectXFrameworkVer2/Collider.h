#pragma once
#include "Component.h"

/// <summary>
/// 当たり判定の基底コンポーネントクラス
/// </summary>

class Collider : public Component
{
private:


protected:


public:
	Collider(GameObject* owner, const int& updateOrder);

	enum class ColliderShape
	{
		Box,
		Sphere
	};
	void Start()override;
	void Update(float deltaTime)override;
	void Draw(Renderer* renderer)override;

	//virtual ColliderShape GetShape() const = 0;
	//virtual bool Intersects(Collider* other) = 0;

	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
	void DebugComponent()override;
	
};

