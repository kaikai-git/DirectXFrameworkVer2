#pragma once
#include "Component.h"
#include "Physics/Physics.h"
struct MeshBounds;
/// <summary>
/// 当たり判定の基底コンポーネントクラス
/// </summary>

class Collider : public Component
{
private:
	/**
	 * @brief モデル差し替え後も現在のメッシュからフィット用Boundsを取得する
	 * @return 所有者のStaticMeshが保持する有効なBounds。取得できない場合はnullptr
	 */
	const MeshBounds* GetMeshBoundsForFit() const;

protected:
	bool isDrawDebug = true;	//コライダー描画
	/**
	 * @brief 形状Colliderが必要に応じてメッシュ境界を初期寸法へ反映する
	 * @param bounds メッシュローカル空間の境界
	 */
	virtual void FitToMeshBounds(const MeshBounds& bounds);


public:
	Collider(GameObject* owner, const int& updateOrder);

	enum class ColliderShape
	{
		Box,
		Capsule,
		Sphere,
		Mesh
	};
	void Start()override;
	void Update(float deltaTime)override;
	void Draw(Renderer* renderer)override;
	virtual ColliderShape GetShape() const = 0;
	virtual bool Raycast(const Physics::Ray& ray, float& outDistance) const = 0;	//各コライダーのレイとの判定
	bool GetDrawCollider()const { return isDrawDebug; }
	void SetDrawCollider(bool _isDrawDebug) { isDrawDebug = _isDrawDebug; }

	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
	void DebugComponent()override;
	
};

