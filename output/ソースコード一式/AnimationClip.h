#pragma once

#include <SimpleMath.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class AnimationEventTable;

/**
 * @brief FBXから読み込んだ1つのアニメーションクリップ
 * */
struct AnimationClip
{
	/** @brief 平行移動または拡縮のアニメーションキー */
	struct VectorKey
	{
		double time = 0.0;	///< キー時刻（tick）
		DirectX::SimpleMath::Vector3 value = DirectX::SimpleMath::Vector3::Zero;	///< キー値
	};

	/** @brief 回転のアニメーションキー */
	struct QuaternionKey
	{
		double time = 0.0;	///< キー時刻（tick）
		DirectX::SimpleMath::Quaternion value = DirectX::SimpleMath::Quaternion::Identity;	///< 回転値
	};

	/** @brief 1ノード分のアニメーションチャンネル */
	struct Channel
	{
		std::vector<VectorKey> positions;
		std::vector<QuaternionKey> rotations;
		std::vector<VectorKey> scales;
	};

	std::string key;	///< 登録に使うファイルのstem。FBX内のテイク名とは異なることがある
	std::string name;	///< クリップ名
	double durationTicks = 0.0;	///< クリップの長さ（tick）
	double ticksPerSecond = 25.0;	///< 1秒当たりのtick数
	std::unordered_map<std::string, Channel> channels;	///< ノード名別チャンネル
	/// クリップに置いたイベント。キーデータと違いエディターで編集するため、共有されたconstのクリップからも書き換えられる別オブジェクトとして持つ。
	/// ResourceManager経由で読み込んだクリップでは常に存在し、テスト用に組み立てたクリップなどではnullptr
	std::shared_ptr<AnimationEventTable> events;

	/** @return 再生可能なデータを保持している場合はtrue */
	bool IsValid() const { return durationTicks > 0.0 && !channels.empty(); }
	/** @return クリップの長さ（秒） */
	double GetDurationSeconds() const { return durationTicks / ticksPerSecond; }
};
