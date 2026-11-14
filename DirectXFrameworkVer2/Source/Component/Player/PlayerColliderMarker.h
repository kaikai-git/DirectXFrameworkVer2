#pragma once
#include "Component.h"

class Collider;
class PlayerMover;
class Transform;
/**
 * @brief 敵の視線判定に使用するマーカーコライダーを扱う
 *
 * 実行中は親のPlayerMoverのしゃがみ量に合わせて、子のマーカーを足元を基準に縮めた高さへ移す。
 * しゃがみ状態そのものはPlayerMoverだけが持ち、このクラスは毎回その値から位置を求め直す。
 */
class PlayerColliderMarker : public Component
{
	DECLARE_COMPONENT(PlayerColliderMarker)

private:
	/** @brief 立ち姿勢での配置を覚えておくマーカー */
	struct MarkerPose
	{
		Transform* transform = nullptr;	//位置を更新するマーカーのTransform
		DirectX::SimpleMath::Vector3 standingLocalPosition;	//立ち姿勢でのローカル座標。毎回ここから求め直し、誤差を蓄積させない
	};

	std::vector<Collider*>mChildCols;	//子オブジェクトのコライダー
	std::vector<MarkerPose> mMarkerPoses;	//実行開始時に記録した、各マーカーの立ち姿勢での配置
	PlayerMover* mPlayerMover = nullptr;	//しゃがみ量の参照先。実行開始前はnullのままにし、Edit中の配置を書き換えない
	float mFloorHeight = 0.0f;			//プレイヤー原点から見た足元の高さ。しゃがんでも変わらない

	/**
	 * @brief 現在のしゃがみ量に合わせて、各マーカーのローカル座標を立ち姿勢の配置から求め直す
	 *
	 * 足元から視点までの高さが立ち姿勢の何倍になったかを求め、各マーカーの足元からの高さを同じ比率で縮める。
	 * 頭に近いマーカーほど大きく下がり、足元に近いマーカーはほとんど動かないため、マーカー同士の上下関係と左右の配置を保てる。
	 */
	void ApplyCrouchPose();
public:
	const std::vector<Collider*>& GetMarkerColls() const { return mChildCols; }
	PlayerColliderMarker(GameObject* owner, const int& updateOrder = 1);
	/**
	 * @brief 子のマーカーのコライダーを回収し、現在のしゃがみ姿勢に合わせた位置へそろえる
	 *
	 * EnemyVisionとPlayerLightExposureは、この直後にマーカーのワールド座標を読む。
	 * GameObjectの更新順によってはこのコンポーネントのUpdateRuntimeより先に判定が走るため、
	 * 回収と同時に姿勢も反映し、判定側が常にPlayerMoverの現在の姿勢と一致した位置を参照できるようにする。
	 */
	void CollectCollider();
	/**
	 * @brief しゃがみ量を参照するPlayerMoverと足元の高さを求め、各マーカーの立ち姿勢での配置を記録する
	 *
	 * 記録するのはシーンから読み込んだ配置なので、実行中にマーカーを動かしても保存される初期配置とは競合しない。
	 */
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime) override;
};
