#pragma once

#include "TimeCurve.h"
#include <SimpleMath.h>
#include <optional>
#include <vector>

/** @brief 手先のキーフレームをワールド空間へ変換するときに使う基準座標系 */
enum class HandMotionSpace
{
	Camera = 0	///< カメラのローカル座標で指定する。Prefab に保存する番号は固定する
};

/** @brief 手先の位置と回転を特定の時刻に指定するキーフレーム */
struct HandMotionKey
{
	float time = 0.0f;								///< カーブ適用後の開始からの秒数
	DirectX::SimpleMath::Vector3 position;			///< 基準座標系での手先の位置
	DirectX::SimpleMath::Vector3 rotation;			///< 基準座標系でのピッチ・ヨー・ロール（X・Y・Z、度）
};

/** @brief 手先の位置と回転を計算し、アイテムを使う時刻を判定するためのモーション定義 */
struct HandMotionDefinition
{
	HandMotionSpace space = HandMotionSpace::Camera;	///< キーフレームの基準座標系
	std::vector<HandMotionKey> keys;						///< 時刻の昇順に並んだ手先のキーフレーム
	std::optional<TimeCurve> curve;						///< 再生時間の進みをキーフレームの時刻へ変換するカーブ
	float useTime = 0.0f;								///< アイテムを使うカーブ適用後の秒数
};

/** @brief 手先のキーフレームの補間と、モーション中にアイテムを使う時刻の判定を行う */
namespace HandMotion
{
	/**
	 * @brief 経過時間に対応する手先の位置と回転を、定義の基準座標系で求める
	 * @param definition 評価する手先のモーション定義
	 * @param elapsed カーブ適用前の経過秒数。範囲外では両端のキーフレームを使う
	 * @param position 成功したときに書き込む手先の位置
	 * @param rotation 成功したときに書き込む手先の単位クォータニオン
	 * @return 定義と経過時間が有効で、手先の位置と回転を求められた場合は true
	 */
	bool TryEvaluate(const HandMotionDefinition& definition, float elapsed,
		DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Quaternion& rotation);

	/**
	 * @brief 手先のモーションが終了するまでの時間を取得する
	 * @param definition 時間を調べる手先のモーション定義
	 * @return 開始から最後のキーフレームまでの秒数。無効な定義では 0
	 */
	float GetDuration(const HandMotionDefinition& definition);

	/**
	 * @brief 使用時刻のポーズを評価するため、カーブ適用前の経過秒数を取得する
	 * @param definition 使用時刻と緩急を持つモーション定義
	 * @return 使用時刻へ最初に達する経過秒数。長さが0または無効なら0
	 */
	float GetUseElapsed(const HandMotionDefinition& definition);

	/**
	 * @brief 同じ再生の前回と今回の間に、アイテムを使う時刻へ達したかを調べる
	 * @param definition アイテムを使う時刻を含むモーション定義
	 * @param previousElapsed 前回のカーブ適用前の経過秒数。初回だけ nullopt
	 * @param elapsed 今回のカーブ適用前の経過秒数
	 * @return 有効な再生が前回より後から今回までに使用時刻へ達した場合は true。初回は時刻0も含む
	 */
	bool HasCrossedUseTime(const HandMotionDefinition& definition, std::optional<float> previousElapsed, float elapsed);
}
