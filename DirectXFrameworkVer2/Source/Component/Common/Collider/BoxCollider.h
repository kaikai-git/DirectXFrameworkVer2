#pragma once
#include "Collider.h"

using namespace DirectX::SimpleMath;
/// <summary>
/// Boxコライダークラス
/// </summary>
class BoxCollider : public Collider
{

private:
	Vector3 size = Vector3(1.0f, 1.0f, 1.0f);	//コライダーの大きさ
	Vector3 center = Vector3(0.0f,0.0f,0.0f);	//コライダーの中心位置
	static bool UpdateRayAABBIntersectionInterval(float rayOrigin, float rayDirection, float slabMin, float slabMax, float& tMin, float& tMax);	//レイとAABBの各方向のスラブについて、交差区間を更新する

public:
	BoxCollider(GameObject* owner, const int& updateOrder = 1);


	void Start()override;
	void Update(float deltaTime)override;
	void DrawDebug(Renderer* renderer)override;
	bool Raycast(const Physics::Ray& ray, float& outDistance)const override;

	void SetSize(float x, float y, float z);

	//bool Intersects(Collider* other) override;
	//ColliderShape GetShape() const override { return ColliderShape::Box; }
	void SetCenter(float x, float y,float z);

	Vector3 GetSize()const { return size; }
	Vector3 GetCenter()const { return center; }

	void HitCheckAABB(BoxCollider* targetBC);
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存
	void DebugComponent()override;

};

