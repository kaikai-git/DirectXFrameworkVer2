#pragma once

#include <SimpleMath.h>
#include "SoundTypes.h"
#include <optional>

class GameObject;


/**
 * @brief ゲームに影響する,その瞬間に発生した1回の音音のデータ（減衰等を行う）
 */
struct SoundEmitRequest
{
	DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;	//音源の位置
	std::optional<SELabel> seLabel;											//鳴らすSE。空なら何も鳴らさない
	float volumeMultiplier = 1.0f;												//データベースの基準音量へ掛ける倍率
	GameObject* source = nullptr;
	bool isFootstep = false; // 敵とプレイヤーで同じ床材判定を使う
};
