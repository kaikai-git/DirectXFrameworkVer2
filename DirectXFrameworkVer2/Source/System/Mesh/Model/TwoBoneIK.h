#pragma once

#include <SimpleMath.h>

/**
 * @brief SolveTwoBoneIKの計算結果
 *
 * 使う側は、上腕から先へ肩を中心にupperRotationを掛け、続けて前腕から先へelbowPositionを中心にlowerRotationを掛ける。
 * 手首から先が受ける回転は upperRotation * lowerRotation になる。
 */
struct TwoBoneIKResult
{
	DirectX::SimpleMath::Matrix upperRotation = DirectX::SimpleMath::Matrix::Identity;	///< 肩を中心に上腕から先を回す回転
	DirectX::SimpleMath::Matrix lowerRotation = DirectX::SimpleMath::Matrix::Identity;	///< 上腕を回した後、新しい肘を中心に前腕から先を回す回転
	DirectX::SimpleMath::Vector3 elbowPosition;	///< 解いた後の肘の位置。lowerRotationの回転の中心
	DirectX::SimpleMath::Vector3 wristPosition;	///< 解いた後の手首の位置。届かない場合は目標より手前になる
	bool isClamped = false;	///< 目標が遠すぎる・近すぎるため、届く範囲まで距離を詰めたか
};

/**
 * @brief 肩・肘・手首の2本のボーンで、手首を目標へ届かせる回転を求める（Two Bone IK）
 *
 * ボーンの長さは変えず、肘を曲げる側はアニメーションの肘と同じ側に保つ。
 * モデルやボーンの名前には依存しない計算だけなので、単体テストで結果を確かめられる。
 * 位置はすべて同じ空間（通常はワールド空間）で渡す。
 * @param shoulder アニメーションでの肩（上腕の付け根）の位置
 * @param elbow アニメーションでの肘（前腕の付け根）の位置
 * @param wrist アニメーションでの手首の位置
 * @param target 手首を届かせたい位置
 * @param maxReachRatio 上腕と前腕の長さの合計に対して、肩から手首までを伸ばしてよい割合（0～1）
 * @param result 計算結果の格納先。falseを返す場合は、回転なし・アニメーションの位置のままの値が入る
 * @return ボーンの長さが無い、目標や手首を置く位置が肩と重なる（割合0で上腕と前腕が同じ長さの場合など）、値が有限でないなどで向きが定まらず、解けなかった場合はfalse
 */
bool SolveTwoBoneIK(
	const DirectX::SimpleMath::Vector3& shoulder,
	const DirectX::SimpleMath::Vector3& elbow,
	const DirectX::SimpleMath::Vector3& wrist,
	const DirectX::SimpleMath::Vector3& target,
	float maxReachRatio,
	TwoBoneIKResult& result);
