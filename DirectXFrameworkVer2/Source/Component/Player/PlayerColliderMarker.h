#pragma once
#include "Component.h"
#include <string>
#include <unordered_map>
#include <vector>

class Collider;
class PlayerMover;
class Transform;
/**
 * @brief 敵の視線判定に使用するマーカーコライダーを扱う
 */
class PlayerColliderMarker : public Component
{
	DECLARE_COMPONENT(PlayerColliderMarker)

private:
	std::vector<Collider*>mChildCols;	//子オブジェクトのコライダー
	//実行開始時に記録した、各マーカーの立ち姿勢でのローカル座標。毎回ここから求め直し、誤差を蓄積させない
	//キーはマーカーのGameObjectのUUID。実行中に削除されたマーカーと同じアドレスへ別の子が作られても取り違えないよう、ポインタでは対応付けない
	std::unordered_map<std::string, DirectX::SimpleMath::Vector3> mStandingLocalPositions;
	PlayerMover* mPlayerMover = nullptr;	//しゃがみ量の参照先。実行開始前はnullのままにし、Edit中の配置を書き換えない
	float mFloorHeight = 0.0f;			//プレイヤー原点から見た足元の高さ。しゃがんでも変わらない

	/**
	 * @brief 現在のしゃがみ量に合わせて、各マーカーのローカル座標を立ち姿勢の配置から求め直す
	 */
	void ApplyCrouchPose();
public:
	const std::vector<Collider*>& GetMarkerColls() const { return mChildCols; }
	PlayerColliderMarker(GameObject* owner, const int& updateOrder = 1);
	/**
	 * @brief 子のマーカーのコライダーを回収し、現在のしゃがみ姿勢に合わせた位置へそろえ
	 */
	void CollectCollider();
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime) override;
};
