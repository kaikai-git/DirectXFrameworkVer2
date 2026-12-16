#pragma once

#include "GameObjectReference.h"
#include <SimpleMath.h>

class Component;

/**
 * @brief 左右の腕に別々の補正を掛けるため、どちらの腕を補正するかを表す
 *
 */
enum class LimbRole
{
	LeftArm = 0,	///< 左腕を補正するときに選ぶ
	RightArm = 1	///< 右腕を補正するときに選ぶ
};

/**
 * @brief 同じ腕に複数の目標が指定されたときに、どの目標を使うかを決める優先度を表す
 *
 * 実行中に使い、優先度の値が大きい目標を先に調べる。
 */
enum class LimbIKPriority
{
	Hold = 0,	///< 物を持つ、手をつくなど、普段の手の位置を保つときに使う
	Use = 1,	///< 持ち物を使う動きに手を合わせるときに使う
	Staging = 2	///< 演出で手の動きを指定するときに使う
};

/**
 * @brief 腕の IK の目標を求めるため、指定された位置が何を基準にした値かを表す
 */
enum class LimbIKTargetSpace
{
	AnchorRelative,	///< 指定した GameObject の座標系で手先の位置と向きを指定する
	ClipHandOffset	///< クリップでの手首の位置から、ワールド空間でどれだけずらすかを指定する
};

/**
 * @brief 腕の位置を補正した後の手の向きを決めるため、どの回転を使うかを表す
 */
enum class LimbIKHandRotation
{
	KeepClip,	///< 手首の位置を補正しても、クリップでの手の向きを保つ
	MatchTarget	///< 基準の GameObject に対して指定した手先の目標の向きに近づける
};

/** @brief 腕のポーズを補正するため、手先の目標または手首のずれと、補正の強さや優先度をまとめる */
struct LimbIKRequest
{
	LimbIKPriority priority = LimbIKPriority::Hold;	///< 同じ腕に指定された目標から、どれを採用するかを決める優先度
	LimbIKTargetSpace space = LimbIKTargetSpace::AnchorRelative;	///< 手の位置を指定する座標の基準
	GameObjectReference anchor;	///< 位置と向きの基準。最終ポーズを計算するときに UUID から解決する
	DirectX::SimpleMath::Vector3 localPosition = DirectX::SimpleMath::Vector3::Zero;	///< anchor に指定した GameObject から見た手先の目標位置
	DirectX::SimpleMath::Quaternion localRotation = DirectX::SimpleMath::Quaternion::Identity;	///< anchor に指定した GameObject から見た手先の目標の向き
	DirectX::SimpleMath::Vector3 wristOffset = DirectX::SimpleMath::Vector3::Zero;	///< クリップの手首からのずれ（ワールド空間）
	LimbIKHandRotation handRotation = LimbIKHandRotation::KeepClip;	///< 手の向きに使う値の選択
	float weight = 1.0f;	///< クリップから目標へ近づける割合（0～1）
	const Component* requester = nullptr;	///< 目標を指定したコンポーネント。受け付け時にIDと表示名を記録する
};
