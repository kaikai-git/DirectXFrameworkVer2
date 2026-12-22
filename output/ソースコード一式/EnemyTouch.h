#pragma once
#include "Component.h"
#include "Physics/ITouchReceiver.h"

/**
 * @brief 敵の触覚を担う。何かと接触した時に
 * どこに接触したかを判定
 *
 * 接触は当てた側（投げられた瓶や、体を押し当てたプレイヤー）からOnTouchedで知らされる。
 * 聴覚と同じく、ここでは記録だけを行い、どう反応するかはEnemyAIControllerがBlackboardへ集約してステートが決める。
 */
class EnemyTouch : public Component, public ITouchReceiver
{
	DECLARE_COMPONENT(EnemyTouch)

private:
	bool mHasNewTouch = false; //Blackboardへまだ通知していない接触があるか

	//最後の接触で、敵から見て物が飛んできた水平方向の単位ベクトル。向きを決められなかった場合はゼロ
	DirectX::SimpleMath::Vector3 mLastTouchDirection = DirectX::SimpleMath::Vector3::Zero;
	//最後に接触した物のワールド座標
	DirectX::SimpleMath::Vector3 mLastTouchPosition = DirectX::SimpleMath::Vector3::Zero;
public:
	EnemyTouch(GameObject* owner, int updateOrder = 30);

	/**
	 * @brief 体に物が当たったことを記録し、物が飛んできた方向を求める
	 * @param touchEvent 当てた側が知らせる接触の位置と速度
	 */
	void OnTouched(const TouchEvent& touchEvent) override;

	/**
	 * @brief まだBlackboardへ渡していない接触があれば、飛んできた方向と接触位置を取り出す
	 * @param outDirection 敵から見て物が飛んできた水平方向の単位ベクトル。向きを決められなかった場合はゼロ
	 * @param outPosition 接触した物のワールド座標
	 * @return 新しい接触があった場合はtrue。取り出した接触は次の呼び出しでは返さない
	 */
	bool ConsumeLastTouch(DirectX::SimpleMath::Vector3& outDirection, DirectX::SimpleMath::Vector3& outPosition);
};
