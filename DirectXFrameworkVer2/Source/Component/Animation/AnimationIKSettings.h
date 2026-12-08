#pragma once

#include <string>

/**
 * @brief 肩・肘・手首の2本の骨で、手首を目標へ合わせる腕のIKの設定
 *
 * 既定値はWardenの左腕の骨の名前。
 */
struct LimbIKSettings
{
	std::string upperNodeName = "upper_arm.L";	///< 上腕のノード名。付け根（肩）を中心に上腕から先を回す
	std::string lowerNodeName = "forearm.L";	///< 前腕のノード名。付け根（肘）を中心に前腕から先を回す
	std::string endNodeName = "hand.L";			///< 手のノード名。付け根（手首）を目標へ合わせる
	std::string elbowFollowerNodeName = "forearm_twist.L";	///< 前腕と同じ回転を掛ける、前腕の子孫ではない骨。空の場合は使わない
	float maxReachRatio = 0.97f;	///< 上腕と前腕の長さの合計に対して、肩から手首までを伸ばしてよい割合（0～1）
};
