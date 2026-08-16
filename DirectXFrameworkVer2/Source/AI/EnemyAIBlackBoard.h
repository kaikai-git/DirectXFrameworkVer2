#pragma once
#include <SimpleMath.h>

class GameObject;
/**
 * @brief AIが保持している情報を保有する
 */
class EnemyAIBlackBoard
{
public :
	EnemyAIBlackBoard();
	void Init();
	void ResetPerception();
	GameObject* player = nullptr;


    // 現在の知覚情報
    bool canSeePlayer = false;
    bool heardSound = false;

    // 判断材料
    float suspicion = 0.0f;
    float playerIllumination = 0.0f;

    // プレイヤーを最後に視認した位置
    DirectX::SimpleMath::Vector3 lastKnownPlayerPosition = DirectX::SimpleMath::Vector3::Zero;

    // 最後に聞こえた音の位置
    DirectX::SimpleMath::Vector3 lastHeardPosition =  DirectX::SimpleMath::Vector3::Zero;

    // 知覚してから経過した時間
    float timeSincePlayerSeen = 0.0f;
    float timeSinceSoundHeard = 0.0f;
};

