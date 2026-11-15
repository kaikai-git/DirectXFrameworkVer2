#pragma once
#include <SimpleMath.h>
#include <algorithm>
#include "SoundTypes.h"

class GameObject;
/**
 * @brief AIが保持している情報を保有する
 */
class EnemyAIBlackBoard
{

private:
    // 判断材料
    float mSuspicion = 0.0f;             //疑念度　0~1の範囲　１になると追跡状態に移行
    float mPlayerIllumination = 0.0f;    //プレイヤーの照度　0~1の範囲　1に近いほどmSuspicionがすぐ上がる
    float mPlayerVisibility = 0.0f;      //視認できているプレイヤーマーカーの割合（0～1）
public :
	EnemyAIBlackBoard();
	void Init();
	void ResetPerception();
	GameObject* mPlayer = nullptr;


    // 現在の知覚情報
    bool mCanSeePlayer = false;
    bool mHeardSound = false;
    bool mWasTouched = false;           //このフレームに体へ物が当たったか

  
   
    float GetSuspicion() const { return mSuspicion; }
    float GetIllumination() const { return mPlayerIllumination; }
	float GetVisibility() const { return mPlayerVisibility; }
	bool IsPlayerDetected() const { return mSuspicion >= 1.0f; }
    void SetSuspicion(float suspicion) { mSuspicion = std::clamp(suspicion, 0.0f, 1.0f); }
    void SetIllumination(float illumination) { mPlayerIllumination = std::clamp(illumination, 0.0f, 1.0f); }
	void SetVisibility(float visibility) { mPlayerVisibility = std::clamp(visibility, 0.0f, 1.0f); }

    // プレイヤーを最後に視認した位置
    DirectX::SimpleMath::Vector3 mLastKnownPlayerPosition = DirectX::SimpleMath::Vector3::Zero;

    // 最後に聞こえた音の位置
    DirectX::SimpleMath::Vector3 mLastHeardPosition =  DirectX::SimpleMath::Vector3::Zero;

    // 最後に聞こえた音の種類。調理中のように、特定の音にだけ反応する状態が聞き分けに使う
    SELabel mLastHeardLabel = SELabel::Max;

    // 最後に体へ当たった物が飛んできた、敵から見た水平方向の単位ベクトル。向きを決められなかった場合はゼロ
    DirectX::SimpleMath::Vector3 mLastTouchDirection = DirectX::SimpleMath::Vector3::Zero;

    // 最後に体へ当たった物のワールド座標
    DirectX::SimpleMath::Vector3 mLastTouchPosition = DirectX::SimpleMath::Vector3::Zero;

    // 知覚してから経過した時間
    float mTimeSincePlayerSeen = 0.0f;
    float mTimeSinceSoundHeard = 0.0f;
    float mTimeSinceTouched = 0.0f;
};

