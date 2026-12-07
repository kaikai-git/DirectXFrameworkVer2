#pragma once

#include <string>

/**
 * @brief 首と頭を目標へ向ける視線制御の設定
 */
struct LookAtSettings
{
	std::string neckNodeName = "neck";	///< 首のノード名。空の場合は頭だけを回す
	std::string headNodeName = "head";	///< 頭のノード名。このノードの正面を視線とみなす
	float neckShare = 0.4f;				///< 向きを変える角度のうち首が受け持つ割合（0～1）。残りを頭が受け持つ
	float maxYawDegrees = 70.0f;		///< 体の正面から左右へ向けられる最大角度
	float maxPitchDegrees = 40.0f;		///< 水平から上下へ向けられる最大角度
};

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
