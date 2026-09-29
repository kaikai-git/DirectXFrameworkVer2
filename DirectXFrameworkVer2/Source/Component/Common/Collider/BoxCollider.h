#pragma once
#include "Collider.h"
#include <DirectXCollision.h>

using namespace DirectX::SimpleMath;
/// <summary>
/// Boxコライダークラス
/// </summary>
class BoxCollider : public Collider
{
	DECLARE_COMPONENT(BoxCollider)


private:
	void FitToMeshBounds(const MeshBounds& bounds) override;
	Vector3 size = Vector3(1.0f, 1.0f, 1.0f);	//コライダーの大きさ
	Vector3 center = Vector3(0.0f,0.0f,0.0f);	//コライダーの中心位置
	static bool UpdateRayAABBIntersectionInterval(float rayOrigin, float rayDirection, float slabMin, float slabMax, float& tMin, float& tMax);	//レイとAABBの各方向のスラブについて、交差区間を更新する

public:
	BoxCollider(GameObject* owner, const int& updateOrder = 1);


	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;
	void DrawDebug(Renderer* renderer)override;
	ColliderShape GetShape() const override { return ColliderShape::Box; }
	bool Raycast(const Physics::Ray& ray, float& outDistance)const override;

	void SetSize(float x, float y, float z);

	//bool Intersects(Collider* other) override;
	//ColliderShape GetShape() const override { return ColliderShape::Box; }
	void SetCenter(float x, float y,float z);

	Vector3 GetSize()const { return size; }
	Vector3 GetCenter()const { return center; }

	/// <summary>
	/// 所有者のTransformを使って、ワールド空間のボックスを取得する
	/// </summary>
	/// <returns>ワールド空間へ変換されたボックス</returns>
	DirectX::BoundingOrientedBox GetWorldBox() const;

	/// <summary>
	/// 指定したワールド行列で、ローカルのボックスを変換する
	/// </summary>
	/// <param name="world">ボックスを変換するワールド行列</param>
	/// <returns>ワールド空間へ変換されたボックス</returns>
	DirectX::BoundingOrientedBox GetWorldBox(const DirectX::SimpleMath::Matrix& world) const;

	void HitCheckAABB(BoxCollider* targetBC);
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	void DebugComponent()override;
    bool ValidateProperties(const nlohmann::json& values, std::string& error) const override;

};
