#pragma once
#include <SimpleMath.h>
#include "GameObject.h"
#include <vector>

class Collider;


class Physics
{
public:

	/**
 * @brief 発射するレイの設定
 */
	struct Ray
	{
		DirectX::SimpleMath::Vector3 origin;	//発射位置
		DirectX::SimpleMath::Vector3 direction;	//発射方向
		float distance;	//レイの長さ
	};

	/**
	 * @brief レイの照射結果
	 */
	struct RaycastHit
	{
		bool isHit;								//当ったか
		float distance;							//発射位置からの距離
		GameObject* hitObject;					//当ったオブジェクト
	};

	/**
	 * @brief Collider同士の重なり判定結果
	 */
	struct CollisionHit
	{
		bool isHit = false;                 //重なっているColliderが見つかったか
		Collider* hitCollider = nullptr;    //重なった相手Collider
		GameObject* hitObject = nullptr;    //重なった相手ゲームオブジェクト
		DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero; //移動中に最初に衝突した位置
	};

	
	//static std::vector<DebugLine> s_DebugLines;
	static void DrawRay(
		Physics::Ray ray,
		DirectX::SimpleMath::Vector3 color,
		float duration = 0.0f);

	//static std::vector<LineRenderer*> m_debugRays;	//描画するレイ
	static RaycastHit Raycast(const Ray& ray, GameObject* owner = nullptr,LayerMask adminLayerMask = ALL_LAYER_MASK);
	static CollisionHit OverlapCollider(const Collider& collider, const DirectX::SimpleMath::Matrix& colliderWorldMatrix, GameObject* owner = nullptr, LayerMask layerMask = ALL_LAYER_MASK); //指定姿勢のColliderとシーン内Colliderの重なりを調べる
	static CollisionHit SweepCollider(const Collider& collider, const DirectX::SimpleMath::Matrix& startWorldMatrix, const DirectX::SimpleMath::Vector3& movement, GameObject* owner = nullptr, LayerMask layerMask = ALL_LAYER_MASK); //Colliderを移動させ、移動中に最初に衝突する位置を調べる
	//static void DrawRay(Ray3D ray, DirectX::SimpleMath::Vector3 color = DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f));	//始点から終点までレイを表示（デフォルトで赤色）
};

