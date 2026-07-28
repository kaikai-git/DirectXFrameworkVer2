#pragma once

class GameObject;
/**
 * @brief AIが保持している情報を保有する
 */
class EnemyAIBlackBoard
{
public :
	EnemyAIBlackBoard();
	void Init();
	GameObject* target = nullptr;

};

