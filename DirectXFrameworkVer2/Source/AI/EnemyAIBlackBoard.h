#pragma once
#include <SimpleMath.h>
#include <algorithm>

class GameObject;
/**
 * @brief AIが保持している情報を保有する
 */
class EnemyAIBlackBoard
{

private:
    // 判断材料
    float suspicion = 0.0f;             //疑念度　0~1の範囲　１になると追跡状態に移行
    float playerIllumination = 0.0f;    //プレイヤーの照度　0~1の範囲　1に近いほどsuspicionがすぐ上がる
    float playerVisibility = 0.0f;      //視認できているプレイヤーマーカーの割合（0～1）
public :
	EnemyAIBlackBoard();
	void Init();
	void ResetPerception();
	GameObject* player = nullptr;


    // 現在の知覚情報
    bool canSeePlayer = false;
    bool heardSound = false;

  
   
    float GetSuspicion() const { return suspicion; }
    float GetIllumination() const { return playerIllumination; }
	float GetVisibility() const { return playerVisibility; }
	bool IsPlayerDetected() const { return suspicion >= 1.0f; }
    void SetSuspicion(float _suspicion) { suspicion = std::clamp(_suspicion, 0.0f, 1.0f); }
    void SetIllumination(float _illumination) { playerIllumination = std::clamp(_illumination, 0.0f, 1.0f); }
	void SetVisibility(float visibility) { playerVisibility = std::clamp(visibility, 0.0f, 1.0f); }

    // プレイヤーを最後に視認した位置
    DirectX::SimpleMath::Vector3 lastKnownPlayerPosition = DirectX::SimpleMath::Vector3::Zero;

    // 最後に聞こえた音の位置
    DirectX::SimpleMath::Vector3 lastHeardPosition =  DirectX::SimpleMath::Vector3::Zero;

    // 知覚してから経過した時間
    float timeSincePlayerSeen = 0.0f;
    float timeSinceSoundHeard = 0.0f;
};

