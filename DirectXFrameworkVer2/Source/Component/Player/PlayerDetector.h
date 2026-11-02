#pragma once
#include "Component.h"
#include <SimpleMath.h>

class GameObject;
class Transform;

//調査できるオブジェクトを検出するコンポーネント
class PlayerDetector :public Component
{
	DECLARE_COMPONENT(PlayerDetector)

private:
	// 壁に少し埋め込まれた調査対象でも、表面付近の壁を遮蔽物と見なさない距離
	static constexpr float OcclusionTolerance = 0.05f;

	float mDetectRange = 20.0f;	//調査できる長さ
	GameObject* mPlayerCam = nullptr;
	bool mCanInteract = false;	//現在カメラ正面に調査できる対象があるか
public:
	void OnInteract();
	//カメラ前方にある調査可能なゲームオブジェクトを返す
	GameObject* FindInteractableObject() const;
	bool CanInteract() const { return mCanInteract; }

	/**
	 * @brief 調査レイの始点となるプレイヤーカメラのTransformを返す
	 * @return カメラのTransform。StartRuntime前やカメラが無い場合はnullptr
	 */
	Transform* GetViewTransform() const;

	/**
	 * @brief 調査操作を受け付けられる状態かを返す
	 * @return Componentと所有者が有効で、プレイヤー操作中の場合はtrue
	 */
	bool IsInteractionAvailable() const;

	/**
	 * @brief プレイヤーカメラから、対象が距離内にあり遮られずに見えているかを判定する
	 * @param target 判定する対象。そのColliderは遮蔽物として扱わない
	 * @param targetPosition レイを向けるワールド座標
	 * @param maxDistance 見えていると判定する最大距離
	 * @return 見えている場合はtrue
	 */
	bool IsTargetInView(const GameObject* target, const DirectX::SimpleMath::Vector3& targetPosition, float maxDistance) const;

	PlayerDetector(GameObject* owner, const int& updateOrder = 1);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;
};
