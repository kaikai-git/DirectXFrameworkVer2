#pragma once
#include "Component.h"
#include "IHoldInteracted.h"
#include "Transform.h"
#include "GameObject/GameObjectReference.h"
#include "SoundTypes.h"
#include <vector>
/**
 * @brief ドアの開閉を行う。開き具合によって音の軋みを出してNPCを誘導
 */
class DoorBehaviour : public Component, public IHoldInteracted
{
	DECLARE_COMPONENT(DoorBehaviour)
public:
	DoorBehaviour(GameObject* owner, int updateOrder = 100);
	/**
	 * @brief ドアの慣性回転を更新し、実際の回転に合わせて軋み音を切り替える
	 * @param deltaTime 前回の更新からの経過時間
	 */
	void UpdateRuntime(float deltaTime)override;

	void OnInteractStart(GameObject* interactor)override;
	void OnInteracting(GameObject* interactor)override;
	void OnInteractEnd(GameObject* interactor)override;

	/**
	 * @brief 板で打ち付けられている間など、プレイヤーがドアを動かせない状態を切り替える
	 * @param isLocked 動かせないようにする場合true
	 */
	void SetLocked(bool isLocked);
	bool IsLocked() const { return mIsLocked; }

private:

	std::vector<SELabel> mCreakSounds = { SELabel::DoorCrack, SELabel::DoorCrackB, SELabel::DoorCrackC };	//軋み音の候補。鳴らすたびにこの中から、直前と違う音を選ぶ
	GameObjectReference mHingeObject;
	bool mIsInteracting = false;
	bool mIsLocked = false;				//プレイヤーが動かせない状態か。封鎖するComponentが実行時に切り替える

	float mCurrentOpenAngle = 0.0f;
	float mGrabStartOpenAngle = 0.0f;
	float mAngularVelocity = 0.0f;		//現在の角速度
	float mPreviousOpenAngle = 0.0f;	//現在の角速度
	float mAngularDamping = 90.0f;		//角速度の減衰量[degree/sec^2]

	DirectX::SimpleMath::Vector3 mGrabStartDirection = DirectX::SimpleMath::Vector3::Zero;

	static constexpr float MaxOpenAngle = 180.0f;

	Transform* mInteractorTransform = nullptr;
	SELabel mCurrentCreakLabel = SELabel::Max;	//再生中の軋み音。鳴らしていない間はSELabel::Max
	SELabel mLastCreakLabel = SELabel::Max;		//直前に鳴らした軋み音。回転を止めても覚えておき、次に同じ音が続かないようにする

	/**
	 * @brief ドアの回転中に軋み音を再生し、回転停止時にこのドアの音だけを止める
	 * @param isRotating 今回の更新でドアが実際に回転したか
	 */
	void UpdateCreakSound(bool isRotating);
};

