#pragma once
#include "Component.h"

/**
 * @brief 敵が巡回で立ち寄る地点。空のGameObjectに付けてシーンへ配置する
 *
 * 地点の位置と、到着後に向く方向は所有GameObjectのTransformで決める。
 * どの敵がどの順番で回るかは敵側のPatrolRouteComponentが持つため、1つの地点を複数の敵の経路で共有できる。
 * 到着時のアニメーションや行動など、地点ごとの設定を増やす場合はこのComponentのPropertyとして追加する。
 * 巡回ステートは地点をこのComponent経由で参照しているので、追加した設定をそのまま読める。
 */
class PatrolPointComponent : public Component
{
	DECLARE_COMPONENT(PatrolPointComponent)

private:
	float mWaitTime = 2.0f;			//到着してから次の地点へ向かうまで待つ時間（秒）
	bool mIsPatrolEnabled = true;	//巡回地点として使うか。falseの間は経路に登録されていても飛ばされる

public:
	PatrolPointComponent(GameObject* owner, int updateOrder = 100);

	float GetWaitTime() const { return mWaitTime; }
	bool IsPatrolEnabled() const { return mIsPatrolEnabled; }
	void SetPatrolEnabled(bool isEnabled) { mIsPatrolEnabled = isEnabled; }

	/**
	 * @brief 今この地点を巡回の目的地にしてよいか調べる
	 *
	 * 地点を一時的に外す方法は、巡回の設定・Componentの無効化・GameObjectの非アクティブ化の3通りあるため、まとめて判定する。
	 * @return 巡回に使う設定で、ComponentとGameObjectが有効かつ破棄予定でない場合はtrue
	 */
	bool IsUsable() const;

	/** @brief 巡回の目的地にするワールド座標を取得する */
	DirectX::SimpleMath::Vector3 GetPosition() const;
	/** @brief 到着した敵が向く、地点の正面方向を取得する */
	DirectX::SimpleMath::Vector3 GetFacingDirection() const;

	/**
	 * @brief 地点の位置と正面方向を示すマーカーを描く
	 *
	 * どのビューに出すかは、デバッグ描画のAIカテゴリの設定に従う。
	 * どの経路にも登録していない地点も配置を確かめられるよう、地点自身が描く。
	 * 番号と順路の線は順番を知っているPatrolRouteComponentが描く。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
};
