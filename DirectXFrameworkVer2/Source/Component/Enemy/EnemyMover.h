#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include "SoundTypes.h"
#include <random>
#include <string>
#include <vector>

class Transform;
class NavMeshAgent;

enum class EnemyMoveState
{
	Walk,
	Dash,
};

/**
 * @brief 敵の移動を扱うクラス
 *
 * 足音は、歩き・走りのクリップで足が床に着く時刻に置いたFootstepイベントを受け取って鳴らし、見た目の足運びと音をそろえる。
 * タイミングはアニメーションに任せ、どの音をどの大きさで鳴らすかは移動状態を知っているこのクラスが決める。
 */
class EnemyMover : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(EnemyMover)

private:
	NavMeshAgent* mNavMeshAgent = nullptr;
	EnemyMoveState mCurrentMoveState = EnemyMoveState::Walk;
	float mEnemyWalkSpeed = 3.0f;
	float mEnemyDashSpeed = 6.0f;
	//足音関係
	std::string mWalkFootstepSounds = "EnemyWalk";	//歩きの足音の候補。SEの名前をカンマで区切って並べ、鳴らすたびにこの中から選ぶ
	std::string mDashFootstepSounds = "EnemyDash";	//走りの足音の候補。書き方は歩きと同じ
	float mFootstepVolumeVariation = 0.15f;	//足音の音量を基準からこの割合まで下げる範囲で毎回ランダムに変え、同じ音の繰り返しに聞こえにくくする
	SELabel mLastFootstepLabel = SELabel::Max;	//直前に鳴らした足音。候補が複数ある場合に同じ音が続かないようにする
	std::mt19937 mRandom;	//足音の選択と音量の揺らぎに使う乱数
	Transform* mTargetTransform = nullptr;

	void UpdateMoveState();

	/**
	 * @brief 移動状態に応じた足音を候補からランダムに選び、音量を揺らして鳴らす
	 *
	 * 候補の名前を1つも鳴らせない場合も、足音が消えて敵の接近に気付けなくならないよう既定の足音を鳴らす。
	 */
	void EmitFootstep();

	/**
	 * @brief 候補の中から、直前と違う足音をランダムに選ぶ
	 * @param candidates 鳴らせる足音。空であってはならない
	 * @return 選んだ足音
	 */
	SELabel ChooseFootstepLabel(const std::vector<SELabel>& candidates);
public:

	EnemyMover(GameObject* owner, const int& updateOrder = 20);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;

	bool SetDestination(GameObject* gameObject);
	bool SetDestination(const DirectX::SimpleMath::Vector3& destination);
	/**
	 * @brief 音源のように床の上とは限らない地点の近くへ向かう
	 *
	 * 真下の面を基準に経路を探し、そこへ届かない場合も到達できる範囲でその近くまで進む。
	 * @param position 向かいたいワールド座標
	 * @return 経路を設定できた場合はtrue
	 */
	bool SetDestinationNear(const DirectX::SimpleMath::Vector3& position);
	void Stop();
	void LookAtDirection(const DirectX::SimpleMath::Vector3& direction);
	bool HasPath() const;
	bool HasArrived() const;
	/** @brief 経路探索に失敗した、または経路を失ったまま目的地へ到着していない状態か調べる */
	bool HasLostPath() const { return !HasPath() && !HasArrived(); }

	void SetMoveState(EnemyMoveState newState) { mCurrentMoveState = newState; }

	/**
	 * @brief Footstepイベントを受け取り、足音を鳴らす
	 *
	 * 足音の間隔はクリップに置いたイベントの時刻と再生速度で決まる。Footstepイベントを置いていないクリップの再生中は鳴らない。
	 * @param info 発火したイベント
	 */
	void OnAnimationEvent(const AnimationEventInfo& info) override;

};
