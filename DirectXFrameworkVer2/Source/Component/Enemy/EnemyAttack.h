#pragma once
#include "Component.h"

class GameObject;
class Transform;
/**
 * @brief 敵の攻撃範囲、威力、攻撃時間とダメージ適用を管理する
 */
class EnemyAttack : public Component
{
	DECLARE_COMPONENT(EnemyAttack)

private:
	float mAttackRange = 3.0f;							//攻撃範囲（水平距離）
	float mAttackHeightRange = 15.0f;					//攻撃できる足元の高さの差。段差や階段の上下は許し、床を挟んだ別の階は除く
	float mHitTiming = 64.0f / 60.0f;							//攻撃ステートに入って攻撃判定が出る時間
	float mAttackDuration = 2.5f;						//ステートを抜ける時間
	std::string mHitBloodEffectName = "BloodSplatter";	//攻撃が当たったときに飛び散る血しぶきのパーティクル設定の名前
	int mHitBloodCount = 40;							//攻撃が当たったときに出す血しぶきの粒の数
	std::string mHitMistEffectName = "BloodMist";		//血しぶきと一緒に広がる、細かい血の霧のパーティクル設定の名前
	int mHitMistCount = 6;								//攻撃が当たったときに出す血の霧の粒の数

	/**
	 * @brief 攻撃が当たったプレイヤーの視界に、血しぶきと血の霧を出す
	 *
	 * 一人称視点のプレイヤーは自分の体が見えないため、傷口の位置から出しても画面に映らない。
	 * 視点（子のカメラ）を基準に、敵の方向へ少し離れた目線の少し下から噴き上げ、斬られたことが画面で分かるようにする。
	 * @param target 攻撃が当たったプレイヤー
	 */
	void SpawnHitBlood(GameObject* target) const;

public:
	EnemyAttack(GameObject* owner, int updateOrder = 35);
	void StartRuntime()override;
	/**
	 * @brief 対象が攻撃の届く範囲にいるか調べる
	 *
	 * Transformの原点の高さはキャラクターごとに異なる（プレイヤーは足元より目線に近い）ため、
	 * 原点同士の3D距離ではなく、水平距離と足元の高さの差を分けて判定する。
	 * @param target 攻撃対象
	 * @return 水平距離がAttackRange以内で、足元の高さの差がAttackHeightRange以内ならtrue
	 */
	bool IsTargetInRange(GameObject* target) const;
	bool TryHit(GameObject* target) const;
	float GetHitTiming() const { return mHitTiming; }
	float GetAttackDuration() const { return mAttackDuration; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
};
