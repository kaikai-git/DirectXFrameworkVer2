#pragma once
#include "Component.h"
#include "IHoldInteracted.h"
#include "Physics/ITouchReceiver.h"
#include "Transform.h"
#include "GameObject/GameObjectReference.h"
#include "SoundTypes.h"
#include <vector>

class BoxCollider;

/**
 * @brief ドアの開閉を行う。開き具合によって音の軋みを出してNPCを誘導
 *
 * プレイヤーが掴んで回す操作と、体でぶつかって押し開ける操作の2通りで開閉できる。
 * 開き角度は配置したときの閉じた向きからの角度で持つため、ドアを任意の向きに置いても同じ設定で動く。
 * 回した先にプレイヤーや敵の体がある場合は、体へ食い込まないよう手前で止まる。
 */
class DoorBehaviour : public Component, public IHoldInteracted, public ITouchReceiver
{
	DECLARE_COMPONENT(DoorBehaviour)
public:
	DoorBehaviour(GameObject* owner, int updateOrder = 100);
	/** @brief 施錠中に破棄された場合も、戸口を通行止めにしたまま残さないようNavMeshへの通知を取り消す */
	~DoorBehaviour() override;

	/**
	 * @brief 配置された向きを閉じた向きとして覚え、開き角度を0から始める
	 *
	 * シーンには閉じた状態で置く前提のため、Play開始時の向きを開き角度の基準にする。
	 */
	void StartRuntime() override;

	/**
	 * @brief ドアの慣性回転を更新し、実際の回転に合わせて軋み音を切り替える
	 * @param deltaTime 前回の更新からの経過時間
	 */
	void UpdateRuntime(float deltaTime)override;

	void OnInteractStart(GameObject* interactor)override;
	void OnInteracting(GameObject* interactor)override;
	void OnInteractEnd(GameObject* interactor)override;

	/**
	 * @brief 体でぶつかられたとき、ぶつかった相手から遠ざかる向きへドアを回し始める
	 *
	 * 押し続けている間は毎フレーム呼ばれるため、そのたびに押す速さで回し直す。押すのをやめると惰性で止まる。
	 * 掴んで操作している間と施錠中は押されても動かない。
	 * @param touchEvent ぶつかった相手と、接触した瞬間の相手の位置
	 */
	void OnTouched(const TouchEvent& touchEvent) override;

	/**
	 * @brief 板で打ち付けられている間など、プレイヤーがドアを動かせない状態を切り替える
	 * @param isLocked 動かせないようにする場合true
	 */
	void SetLocked(bool isLocked);
	bool IsLocked() const { return mIsLocked; }

	/** @brief 閉じた向きからの開き角度（度）を取得する。正負は回した向きを表す */
	float GetOpenAngle() const { return mCurrentOpenAngle; }
	float GetMinOpenAngle() const { return mMinOpenAngle; }
	float GetMaxOpenAngle() const { return mMaxOpenAngle; }

	/**
	 * @brief 閉じているときの板の当たり判定の箱を、ワールド座標で求める
	 *
	 * 戸口の位置を表すため、ドアが開いていても閉じた向きの箱を返す。
	 * NavMeshで戸口を見分ける範囲と、敵が経路の先にあるドアを見つける判定に使う。
	 * @param outBox 閉じた向きの箱
	 * @return BoxColliderが無く箱を作れない場合はfalse
	 */
	bool TryGetClosedWorldBox(DirectX::BoundingOrientedBox& outBox) const;

	/**
	 * @brief 閉じた位置まで、指定した速さで一定に回して閉める
	 *
	 * 敵が通り抜けた後にドアを閉めるために使う。押す操作と違い惰性で行き過ぎないよう、閉じた位置でちょうど止める。
	 * 途中でプレイヤーに押されたり掴まれたりした場合と、体に当たって回せない場合は閉めるのをやめる。
	 * @param angularSpeed 閉める速さ[degree/sec]
	 */
	void RequestClose(float angularSpeed);
	/** @brief RequestCloseで閉めている途中か @return 閉めている途中ならtrue */
	bool IsClosingByRequest() const { return mRequestedCloseSpeed > 0.0f; }

	/**
	 * @brief 蝶番のワールド座標を取得する
	 *
	 * ドアは蝶番を中心に回るため、敵が閉める前に、板の回る範囲から離れたかを確かめるのに使う。
	 * @return 蝶番のGameObjectが設定されていればその位置、無ければドア自身の位置
	 */
	DirectX::SimpleMath::Vector3 GetHingePosition() const;

private:

	std::vector<SELabel> mCreakSounds = { SELabel::DoorCreakA, SELabel::DoorCreakB, SELabel::DoorCreakC };	//軋み音の候補。鳴らすたびにこの中から、直前と違う音を選ぶ
	GameObjectReference mHingeObject;
	bool mIsInteracting = false;
	bool mIsLocked = false;				//プレイヤーが動かせない状態か。封鎖するComponentが実行時に切り替える

	float mCurrentOpenAngle = 0.0f;		//閉じた向きからの開き角度[degree]
	float mGrabStartOpenAngle = 0.0f;
	float mAngularVelocity = 0.0f;		//現在の角速度[degree/sec]
	float mPreviousOpenAngle = 0.0f;	//前回の更新での開き角度。掴んでいる間の角速度を求めるために使う
	// 角速度の減衰量[degree/sec^2]。押すのをやめた後に惰性で回る角度は「速さ² ÷ (2 × 減衰量)」になる。
	// 小さいと少し触れただけで惰性で開き切ってしまうため、歩いて押した後の惰性が70度ほどで止まる値にしている。
	float mAngularDamping = 100.0f;
	float mMinOpenAngle = -90.0f;		//開き角度の下限[degree]。押された側の反対へ開くため、両側へ開けるよう負の値も許す
	float mMaxOpenAngle = 90.0f;		//開き角度の上限[degree]。壁に当たる向きがあるドアは、ドアごとに範囲を狭める
	float mPushAngularSpeed = 120.0f;	//基準の速さで体を押し当てている間に回す速さ[degree/sec]。押す勢いが分からない接触でもこの速さで回す
	// 回す速さがmPushAngularSpeedになる、押す側の速さ[world/sec]。プレイヤーの歩く速さにそろえ、歩いて押すと従来と同じ速さで開く。
	// これより速く当たるほど速く、遅く当たるほどゆっくり開く。
	float mPushReferenceSpeed = 18.0f;
	float mMaxPushAngularSpeed = 200.0f;	//勢いよく当たっても超えない回す速さ[degree/sec]。ダッシュで当たっても一瞬で開き切って不自然に見えないよう抑える
	// 閉じた位置へ吸い付かせる、閉じた向きからの角度の範囲[degree]。
	// 押して閉める場合も手で回す場合も、ぴったり0度に合わせるのは難しいため、この範囲に入ったら閉じたことにする。
	float mCloseSnapAngle = 5.0f;
	// 惰性で閉じる向きへ回っているとき、閉じた位置で止める上限の速さ[degree/sec]。
	// これより速いと閉じた位置を通り過ぎて反対側へ開くため、勢いよく押せば両側へ開ける。
	// 惰性で減速しきる直前のゆっくりした動きだけを閉じた位置で止め、押している最中の動きは止めない値にしている。
	float mCloseSnapSpeed = 15.0f;
	// 閉じた位置で止めた後、閉めた向きと同じ向きに押されても閉じたまま保つ時間[sec]。押されるたびに数え直す。
	// 押し閉めた直後もプレイヤーは押し続けているため、保たないと次のフレームで反対側へ押し開けてしまう。
	// 押すのをこの時間だけやめれば、同じ向きからでも普通に押し開けられる。
	float mCloseLatchDuration = 0.3f;
	float mCloseLatchTimer = 0.0f;		//閉じたまま保つ残り時間[sec]。0なら保っていない
	float mCloseLatchDirection = 0.0f;	//閉めたときに回っていた向き（+1か-1）。この向きへの押しを受け流す
	float mClosedYaw = 0.0f;			//閉じたときのワールドのY軸回転[degree]。Play開始時の向きを記録する
	float mRequestedCloseSpeed = 0.0f;	//RequestCloseで閉めている速さ[degree/sec]。0なら閉めていない
	bool mIsNavigationBlocked = false;	//施錠中として、NavMeshの戸口を通行止めにしているか

	DirectX::SimpleMath::Vector3 mGrabStartDirection = DirectX::SimpleMath::Vector3::Zero;

	Transform* mInteractorTransform = nullptr;
	std::optional<SELabel> mCurrentCreakLabel;	//再生中の軋み音。鳴らしていない間は空
	std::optional<SELabel> mLastCreakLabel;		//直前に鳴らした軋み音。まだ鳴らしていなければ空。回転を止めても覚えておき、次に同じ音が続かないようにする

	/**
	 * @brief ドアの回転中に軋み音を再生し、回転停止時にこのドアの音だけを止める
	 * @param isRotating 今回の更新でドアが実際に回転したか
	 */
	void UpdateCreakSound(bool isRotating);

	/**
	 * @brief 施錠状態に合わせて、NavMeshの戸口を通行止めにするか通れるようにする
	 *
	 * 板で塞がれたドアの戸口を敵の経路から外し、迂回させるために使う。
	 */
	void UpdateNavigationBlock();

	/**
	 * @brief RequestCloseで閉めている途中なら、このフレームの分だけ閉じた位置へ回す
	 * @param deltaTime 前回の更新からの経過時間
	 * @return 閉めている途中で、このフレームの回転を行った場合true
	 */
	bool UpdateRequestedClose(float deltaTime);

	/**
	 * @brief 体を押し当ててきた相手の勢いから、ドアを回す速さを求める
	 * @param pushSpeed 押した相手が進もうとしていた水平の速さ。0なら勢いが分からない
	 * @return 回す速さ[degree/sec]。勢いが分からない場合はmPushAngularSpeed
	 */
	float CalculatePushAngularSpeed(float pushSpeed) const;

	/**
	 * @brief 惰性で閉じる向きへゆっくり回っているとき、閉じた位置に届いたら0度で止める
	 * @param targetAngle このフレームに惰性で回ろうとしている開き角度[degree]
	 * @param angularVelocity 減速する前の、このフレームの角速度[degree/sec]
	 * @return 閉じた位置で止めた場合true。止めなかった場合は通常どおり惰性で回す
	 */
	bool TrySnapClosedWhileCoasting(float targetAngle, float angularVelocity);

	/**
	 * @brief 開き角度を指定した値へ変え、Transformへ反映する
	 *
	 * 角度は開く範囲に収める。回した先でプレイヤーや敵の体に重なる場合は回さない。
	 * @param openAngle 閉じた向きからの目標の開き角度[degree]
	 * @param ignoredObject 重なりを調べない相手。掴んでいるプレイヤー自身で回転が止まらないようにするために使う
	 * @return 目標の角度まで回せた場合はtrue。範囲の端で止めた、または体に当たって回さなかった場合はfalse
	 */
	bool TryRotateTo(float openAngle, const GameObject* ignoredObject = nullptr);

	/**
	 * @brief 指定した開き角度のときに、ドアの板がプレイヤーや敵の体に重なるか調べる
	 *
	 * ドアは閉じた状態でも枠や壁と接しているため、壁などとは比べず、体の形であるカプセルとだけ比べる。
	 * @param openAngle 調べる開き角度[degree]
	 * @param ignoredObject 調べない相手。子のColliderも除く
	 * @return 体に重なる場合はtrue
	 */
	bool OverlapsCharacter(float openAngle, const GameObject* ignoredObject) const;

	/**
	 * @brief 指定した開き角度のときのドアのワールド行列を求める
	 * @param openAngle 開き角度[degree]
	 * @return 今の位置と拡大率のまま、閉じた向きから開き角度だけ回したワールド行列
	 */
	DirectX::SimpleMath::Matrix CalculateWorldMatrix(float openAngle) const;
};

