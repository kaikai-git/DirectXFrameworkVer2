#pragma once
#include <SimpleMath.h>
#include "GameObject.h"
#include <vector>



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

	
	//static std::vector<DebugLine> s_DebugLines;
	static void DrawRay(
		Physics::Ray ray,
		DirectX::SimpleMath::Vector3 color,
		float duration = 0.0f);

	//static std::vector<LineRenderer*> m_debugRays;	//描画するレイ
	static RaycastHit Raycast(const Ray& ray, GameObject* owner = nullptr,LayerMask adminLayerMask = ALL_LAYER_MASK);
	//static void DrawRay(Ray3D ray, DirectX::SimpleMath::Vector3 color = DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f));	//始点から終点までレイを表示（デフォルトで赤色）
private:
	static bool UpdateRayAABBIntersectionInterval(const float rayOrigin,const float rayDirection,const float slabMin,const float slabMax, float& tMin, float& tMax);
	//レイとAABBの格方向スラブについて、交差区間を更新する
};

