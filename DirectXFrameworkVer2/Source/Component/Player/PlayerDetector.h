#pragma once
#include "Component.h"
#include "Physics/Physics.h"
#include <SimpleMath.h>

class GameObject;
class Transform;
class IInteractionMarker;

//調査できるオブジェクトを検出するコンポーネント
class PlayerDetector :public Component
{
	DECLARE_COMPONENT(PlayerDetector)

private:
	// 壁に少し埋め込まれた調査対象でも、表面付近の壁を遮蔽物と見なさない距離
	static constexpr float OcclusionTolerance = 0.05f;

	float mDetectRange = 20.0f;	//調査できる長さ
	// 照準が少し外れていても調査対象を拾う、レイの周囲の距離（ワールド単位）。0で補正しない
	float mAimAssistRadius = 1.5f;
	GameObject* mPlayerCam = nullptr;
	bool mCanInteract = false;	//現在カメラ正面に調査できる対象があるか

	/**
	 * @brief 調査レイが直接当たった対象を、調査できて遮られていない場合に返す
	 * @param detectRay カメラ正面へ飛ばす調査レイ
	 * @return 照準の中心にある調査対象。無ければnullptr
	 */
	GameObject* FindAimedObject(const Physics::Ray& detectRay) const;

	/**
	 * @brief 調査レイの周囲mAimAssistRadius以内にある対象から、照準の中心に最も近いものを返す
	 * @param detectRay カメラ正面へ飛ばす調査レイ
	 * @return 補正で選んだ調査対象。無ければnullptr
	 */
	GameObject* FindAimAssistedObject(const Physics::Ray& detectRay) const;
public:
	void OnInteract();
	/**
	 * @brief カメラ前方にある調査可能なゲームオブジェクトを返す
	 *
	 * 照準の中心で当たっている対象を優先し、無ければレイの周囲mAimAssistRadius以内の対象から選ぶ。
	 * 取得案内やマーカーもこの結果を使うため、補正で選んだ対象にも案内が表示される。
	 * @return 調査できる対象。射程外・壁越し・該当なしの場合はnullptr
	 */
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

	/**
	 * @brief 白い円と調べる操作の案内を出す設定を、対象のComponentから探す
	 *
	 * GameObject::GetComponentはComponentの派生型しか探せないため、インターフェースはここで探す。
	 * @param object 調べる対象
	 * @return 見つかったインターフェース。対象がnullptr、または案内を出さない対象の場合はnullptr
	 */
	static IInteractionMarker* FindInteractionMarker(const GameObject* object);

	PlayerDetector(GameObject* owner, const int& updateOrder = 1);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;
};
