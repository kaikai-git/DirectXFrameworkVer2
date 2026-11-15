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
 * 鉈の引きずり音は実際の歩行・走行移動を見て状態別の間隔で鳴らし、アニメーション切替時にも途切れないようにする。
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
	std::string mWalkFootstepSounds = "EnemyFootstep01,EnemyFootstep02,EnemyFootstep03,EnemyFootstep04";	//歩きの足音の候補。SEの名前をカンマで区切って並べ、鳴らすたびにこの中から選ぶ
	std::string mDashFootstepSounds = "EnemyFootstep05,EnemyFootstep06,EnemyFootstep07,EnemyFootstep08";	//走りの足音の候補。書き方は歩きと同じ
	std::string mWalkWeaponDragSounds = "EnemyWeaponDrag01,EnemyWeaponDrag02,EnemyWeaponDrag03,EnemyWeaponDrag04,EnemyWeaponDrag05,EnemyWeaponDrag06,EnemyWeaponDrag07";	//歩行時の鉈の引きずり音の候補
	std::string mDashWeaponDragSounds = "EnemyWeaponDrag01,EnemyWeaponDrag02,EnemyWeaponDrag03,EnemyWeaponDrag04,EnemyWeaponDrag05,EnemyWeaponDrag06,EnemyWeaponDrag07";	//走行時の鉈の引きずり音の候補
	float mWalkWeaponDragInterval = 0.6f;	//歩行時に鉈音を鳴らす間隔
	float mDashWeaponDragInterval = 0.45f;	//走行時は動きが速いため、鉈音の間隔を短くする
	float mWalkWeaponDragVolume = 0.85f;	//歩行時の鉈音の音量倍率
	float mDashWeaponDragVolume = 1.0f;	//走行時は接近に気付きやすいよう鉈音を強める
	float mFootstepVolumeVariation = 0.15f;	//足音の音量を基準からこの割合まで下げる範囲で毎回ランダムに変え、同じ音の繰り返しに聞こえにくくする
	SELabel mLastFootstepLabel = SELabel::Max;	//直前に鳴らした足音。候補が複数ある場合に同じ音が続かないようにする
	SELabel mLastWeaponDragLabel = SELabel::Max;	//直前に鳴らした鉈の音。同じ音が続かないようにする
	EnemyMoveState mLastWeaponDragMoveState = EnemyMoveState::Walk;	//鉈音の間隔を移動状態の切替時にリセットするための直前の状態
	float mWeaponDragTimer = 0.0f;	//移動状態に合わせて鉈音を鳴らすための残り時間
	std::mt19937 mRandom;	//足音の選択と音量の揺らぎに使う乱数
	Transform* mTargetTransform = nullptr;
	//旋回関係
	float mTurnSpeedDegrees = 180.0f;	//体の向きを変える速さ（度/秒）。背後の物音や視界の端での発見に対して、振り向き終えるまでの猶予をプレイヤーへ与える
	DirectX::SimpleMath::Vector3 mDesiredDirection = DirectX::SimpleMath::Vector3::Zero;	//向き終えたい水平方向の単位ベクトル。mHasDesiredDirectionがtrueの間だけ有効
	bool mHasDesiredDirection = false;	//向き終えていない目標の向きがあるか

	void UpdateMoveState();

	/**
	 * @brief 目標の向きへ、旋回速度を上限として体を回す
	 *
	 * 目標の向きに届いたら目標を手放し、次にLookAtDirectionが呼ばれるまで向きを変えない。
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateTurn(float deltaTime);

	/**
	 * @brief 体の向きと進行方向のずれに応じた、移動速度の倍率を求める
	 *
	 * 旋回に時間がかかるようになったため、振り向き終える前に進むと後ろ向きや横向きのまま滑って見える。
	 * 進行方向を向くほど速く、真横より後ろを向いている間は止まるようにする。
	 * @return 移動速度へ掛ける倍率（0.0～1.0）
	 */
	float CalculateFacingSpeedScale() const;

	/**
	 * @brief 移動状態に応じた足音を鳴らす
	 *
	 * 候補の名前を1つも鳴らせない場合も、足音が消えて敵の接近に気付けなくならないよう既定の足音を鳴らす。
	 */
	void EmitFootstep();
	/**
	 * @brief 実際に移動している間、状態別の間隔と音量で鉈の音を鳴らす
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateWeaponDrag(float deltaTime);
	/**
	 * @brief 現在の移動状態に合う鉈の音候補を選び、敵の位置から発生する音として送る
	 */
	void EmitWeaponDrag();

	/**
	 * @brief 候補の中から、直前と違う音をランダムに選ぶ
	 * @param candidates 鳴らせる音。空であってはならない
	 * @param lastLabel 直前に鳴らした音
	 * @return 選んだ音
	 */
	SELabel ChooseSoundLabel(const std::vector<SELabel>& candidates, SELabel lastLabel);
public:

	EnemyMover(GameObject* owner, int updateOrder = 20);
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
	/**
	 * @brief 体を向けたい方向を指定する
	 *
	 * 呼んだ時点では向きを変えず、以降の更新で旋回速度を上限に少しずつ向ける。
	 * 向き終える前に別の方向を指定した場合は、新しい方向へ向け直す。
	 * @param direction 向けたい方向。水平成分だけを使い、長さは問わない
	 */
	void LookAtDirection(const DirectX::SimpleMath::Vector3& direction);
	/** @brief LookAtDirectionで指定した向きへ、まだ向き終えていないか調べる */
	bool IsTurning() const { return mHasDesiredDirection; }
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
