#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include "SoundTypes.h"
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
	float mEnemyDashSpeed = 40.0f;
	//足音関係
	//音の候補は読み込み時にSELabelへ直して持ち、鳴らすたびに名前を解析し直さずに済むようにする
	std::vector<SELabel> mWalkFootstepSounds = { SELabel::EnemyFootstep01, SELabel::EnemyFootstep02, SELabel::EnemyFootstep03, SELabel::EnemyFootstep04 };	//歩きの足音の候補。鳴らすたびにこの中から選ぶ
	std::vector<SELabel> mDashFootstepSounds = { SELabel::EnemyFootstep05, SELabel::EnemyFootstep06, SELabel::EnemyFootstep07, SELabel::EnemyFootstep08 };	//走りの足音の候補
	std::vector<SELabel> mWalkWeaponDragSounds = { SELabel::EnemyWeaponDrag01, SELabel::EnemyWeaponDrag02, SELabel::EnemyWeaponDrag03, SELabel::EnemyWeaponDrag04, SELabel::EnemyWeaponDrag05, SELabel::EnemyWeaponDrag06, SELabel::EnemyWeaponDrag07 };	//歩行時の鉈の引きずり音の候補
	std::vector<SELabel> mDashWeaponDragSounds = { SELabel::EnemyWeaponDrag01, SELabel::EnemyWeaponDrag02, SELabel::EnemyWeaponDrag03, SELabel::EnemyWeaponDrag04, SELabel::EnemyWeaponDrag05, SELabel::EnemyWeaponDrag06, SELabel::EnemyWeaponDrag07 };	//走行時の鉈の引きずり音の候補
	float mWalkWeaponDragInterval = 0.6f;	//歩行時に鉈音を鳴らす間隔
	float mDashWeaponDragInterval = 0.45f;	//走行時は動きが速いため、鉈音の間隔を短くする
	float mWeaponDragVolume = 1.0f;	//鉈音の音量倍率。歩行と走行で共通にし、速さの違いは鳴らす間隔だけで表す
	std::optional<SELabel> mLastFootstepLabel;	//直前に鳴らした足音。まだ鳴らしていなければ空。候補が複数ある場合に同じ音が続かないようにする
	std::optional<SELabel> mLastWeaponDragLabel;	//直前に鳴らした鉈の音。まだ鳴らしていなければ空。同じ音が続かないようにする
	EnemyMoveState mLastWeaponDragMoveState = EnemyMoveState::Walk;	//鉈音の間隔を移動状態の切替時にリセットするための直前の状態
	float mWeaponDragTimer = 0.0f;	//移動状態に合わせて鉈音を鳴らすための残り時間
	Transform* mTargetTransform = nullptr;
	//旋回関係
	float mTurnSpeedDegrees = 180.0f;	//体の向きを変える速さ（度/秒）。背後の物音や視界の端での発見に対して、振り向き終えるまでの猶予をプレイヤーへ与える
	DirectX::SimpleMath::Vector3 mDesiredDirection = DirectX::SimpleMath::Vector3::Zero;	//向き終えたい水平方向の単位ベクトル。mHasDesiredDirectionがtrueの間だけ有効
	bool mHasDesiredDirection = false;	//向き終えていない目標の向きがあるか

	void UpdateMoveState();

	/**
	 * @brief 音の候補の一覧を、Inspectorで編集できJSONへ保存されるPropertyとして登録する
	 *
	 * 歩き・走りの足音と鉈音の4つの一覧を同じ手順で登録するためにまとめている。
	 * @param key JSONのキー
	 * @param label Inspectorに表示する名前
	 * @param sounds 登録する候補の一覧。このコンポーネントのメンバであること
	 */
	void RegisterSoundListProperty(const char* key, const char* label, std::vector<SELabel>& sounds);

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
	 * 候補が1つも無い場合も、足音が消えて敵の接近に気付けなくならないよう既定の足音を鳴らす。
	 */
	void EmitFootstep();
	/**
	 * @brief 実際に移動している間、状態別の間隔で鉈の音を鳴らす
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateWeaponDrag(float deltaTime);
	/**
	 * @brief 現在の移動状態に合う鉈の音候補を選び、敵の位置から発生する音として送る
	 */
	void EmitWeaponDrag();
public:

	EnemyMover(GameObject* owner, int updateOrder = 20);
	void StartRuntime()override;
	void UpdateRuntime()override;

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

	/** @brief 追跡中の旋回を終え、攻撃開始時に水平の向きを確定する
	 * @param direction 向く方向。水平成分がない場合は現在の向きを保つ
	 */
	void FaceDirectionImmediately(const DirectX::SimpleMath::Vector3& direction);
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
