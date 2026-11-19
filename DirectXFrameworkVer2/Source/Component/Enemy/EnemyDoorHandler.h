#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include <vector>

class NavMeshAgent;
class EnemyMover;
class EnemyAIController;
class DoorBehaviour;
class CapsuleCollider;

/**
 * @brief 敵の経路の先にある閉じたドアを開け、巡回中は通った後に閉める
 *
 * ドアには巡回・調査・捜索・追跡のどの状態でも出くわすため、AIのステートではなく移動に割り込む形で扱う。
 * 経路を保ったままNavMeshAgentを一時停止し、ドアを開け終えたら続きから歩かせる。
 * ドアを開ける力は、プレイヤーが体で押すのと同じ接触の通知で伝えるため、開く速さや軋み音もプレイヤーが押した場合と同じになる。
 * 板で塞がれたドアの戸口はNavMeshで通行止めになっているので通常は経路に入らないが、
 * 経路を作った後に塞がれた場合は経路を探し直させる。
 */
class EnemyDoorHandler : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(EnemyDoorHandler)
public:
	/** @brief ドアに対して行っている動作 */
	enum class DoorAction
	{
		None,		// ドアを扱っていない。普段どおり経路を進む
		Opening,	// 立ち止まって経路の先のドアを開けている
		Closing,	// 通り抜けたドアの方を向いて閉めている
	};

	/**
	 * @brief ドアを見つけたり開け閉めしたりする距離や速さを、Inspectorと保存の対象に登録する
	 * @param owner 所有するGameObject。NavMeshAgent・EnemyMover・EnemyAIControllerを持つ敵を想定する
	 * @param updateOrder 更新順序。NavMeshAgentが動く前に一時停止させるため、それより先に更新する
	 */
	EnemyDoorHandler(GameObject* owner, int updateOrder = 5);
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief ドアを開けるアニメーションのDoorPushイベントで、ドアを押し始める
	 *
	 * 手がドアに触れる瞬間に合わせて押すために使う。イベントが無いクリップでは、一定時間後に押す。
	 * @param info 発火したイベント
	 */
	void OnAnimationEvent(const AnimationEventInfo& info) override;

	/** @brief 今ドアに対して行っている動作 @return 動作の種類 */
	DoorAction GetDoorAction() const { return mDoorAction; }
	/** @brief 追跡中のように、勢いよくドアを開けているか @return 勢いよく開けている場合true */
	bool IsRushing() const { return mIsRushing; }

	/** @brief アニメーションのイベントでドアを押し始める合図にするイベント名 */
	static constexpr const char* DoorPushEventName = "DoorPush";

private:
	NavMeshAgent* mNavMeshAgent = nullptr;
	EnemyMover* mEnemyMover = nullptr;
	EnemyAIController* mEnemyAIController = nullptr;
	CapsuleCollider* mBodyCollider = nullptr;	// 敵の体。閉める板が体に当たらない距離を、体の太さを含めて求めるために使う
	std::vector<DoorBehaviour*> mDoors;	// シーン内のドア。Play開始時に集める

	DoorAction mDoorAction = DoorAction::None;
	DoorBehaviour* mTargetDoor = nullptr;	// 開けている、または閉めているドア
	float mActionTime = 0.0f;				// 今の動作を始めてからの時間
	bool mIsRushing = false;				// 勢いよく開けているか
	bool mIsPushRequested = false;			// アニメーションのイベントで押す合図を受けたか
	bool mHasStartedPush = false;			// ドアを押し始めたか
	float mPushTime = 0.0f;					// 押し始めてからの時間
	bool mIsCloseRequested = false;			// 閉めている途中のドアへ閉める指示を出したか

	DoorBehaviour* mDoorToClose = nullptr;	// 巡回中に開けた、通り抜けた後に閉めるドア
	float mStartSide = 0.0f;				// 開け始めたときに、敵がドアのどちら側にいたか（+1か-1）
	float mRepathCooldown = 0.0f;			// 塞がれたドアのために経路を探し直した後、次に探し直せるまでの時間

	// 設定
	float mDetectDistance = 15.0f;		// 経路に沿ってこの距離以内に閉じたドアがあれば、立ち止まって開ける[world]
	float mPassableAngle = 70.0f;		// この角度以上開いていれば、通れるものとして開けない[degree]
	float mClosedAngle = 10.0f;			// この角度未満なら閉じているとみなす。閉じていたドアを開けた場合だけ、後で閉める[degree]
	float mPushDelay = 0.6f;			// DoorPushイベントが無いクリップで、立ち止まってから押し始めるまでの時間[sec]
	float mRushPushDelay = 0.2f;		// 勢いよく開ける場合の、押し始めるまでの時間[sec]
	float mPushDuration = 0.5f;			// ドアを押し続ける時間[sec]。押した後はドアの惰性で開き切る
	float mPushSpeed = 18.0f;			// 普段ドアを押す勢い[world/sec]。プレイヤーが歩いて押すのと同じ速さで開ける
	float mRushPushSpeed = 40.0f;		// 勢いよく開ける場合の押す勢い[world/sec]。プレイヤーのダッシュと同じ
	float mOpenTimeout = 3.0f;			// 開け終わらなくても、経路の続きを歩き出すまでの時間[sec]
	float mCloseMargin = 4.0f;			// ドアの回る範囲から、体の太さに加えてさらにこれだけ離れてから閉める[world]。敵の体に板が当たって止まらないようにする
	float mCloseTurnTime = 0.6f;		// 振り返ってから閉め始めるまでの時間[sec]
	float mCloseAngularSpeed = 90.0f;	// ドアを閉める速さ[degree/sec]
	float mCloseTimeout = 3.0f;			// 閉め終わらなくても、経路の続きを歩き出すまでの時間[sec]
	float mRepathInterval = 1.0f;		// 塞がれたドアのために経路を探し直す最短の間隔[sec]

	/** @brief 経路の先にドアが無いか調べ、閉じたドアがあれば開け始める */
	void TryStartOpening();

	/**
	 * @brief ドアを押して開け、通れるまで開いたら経路の続きを歩かせる
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateOpening(float deltaTime);

	/** @brief 巡回中に開けたドアを通り抜けて、十分離れたら閉め始める */
	void TryStartClosing();

	/**
	 * @brief ドアの方を向いて閉め、閉め終えたら経路の続きを歩かせる
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateClosing(float deltaTime);

	/** @brief 開け閉めを終えて、止めていた移動を再開する */
	void FinishAction();

	/**
	 * @brief 経路の先で最初に横切るドアを探す
	 * @param outDistance 経路に沿ったドアまでの距離
	 * @return 見つかったドア。経路が無い、または近くにドアが無ければnullptr
	 */
	DoorBehaviour* FindDoorOnPath(float& outDistance) const;

	/**
	 * @brief ドアの閉じた位置の板に対して、指定した位置がどちら側にあるかを求める
	 * @param door 調べるドア
	 * @param position 調べる位置
	 * @return 板の面の法線方向への符号付きの距離。箱を作れない場合は0
	 */
	static float CalculateSideDistance(const DoorBehaviour& door, const DirectX::SimpleMath::Vector3& position);

	/** @brief 体の向きをドアの中心へ向ける */
	void FaceDoor(const DoorBehaviour& door);
};
