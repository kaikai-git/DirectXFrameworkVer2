#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/** @brief 再生の進みと、その時点で表示するクリップ内の位置を結び付ける点
* {0.60f, 0.35f} は「再生時間が60%に達したとき、元のモーションの35%地点の姿勢を表示するということ
*/
struct TimeCurveKey
{
	float playbackProgress;	///< カーブ適用前の再生時間の割合（0〜1）
	float clipProgress;		///< 表示する姿勢のクリップ内の位置（0〜1）
};

/** @brief 再生時間とアニメーションの位置を相互に変換する単調な折れ線 */
class TimeCurve
{
public:
	/**
	 * @brief 両端と各区間を検証し、逆引きできる折れ線だけを作る
	 * @param keys 再生時間の割合の順に並べたキー
	 * @param error 検証に失敗した理由
	 * @return 有効なカーブ。空のキー列は等速を表す
	 */
	static std::optional<TimeCurve> Create(std::vector<TimeCurveKey> keys, std::string& error)
	{
		error.clear();
		if (!keys.empty())
		{
			//最初が (0, 0)、最後が (1, 1) かを確認
			if (keys.front().playbackProgress != 0 || keys.front().clipProgress != 0 ||
				keys.back().playbackProgress != 1 || keys.back().clipProgress != 1)
				error = "最初の点を (0, 0)、最後の点を (1, 1) にしてください。";

			for (size_t i = 1; error.empty() && i < keys.size(); ++i)
			{
				if (!std::isfinite(keys[i].playbackProgress) || !std::isfinite(keys[i].clipProgress) ||
					keys[i].playbackProgress <= keys[i - 1].playbackProgress ||
					keys[i].clipProgress < keys[i - 1].clipProgress)
					error = "各点には有限の数値を指定してください。"
						"Input は前の点より大きく、Output は前の点以上にしてください。";
			}
		}
		// 検証に失敗した場合は、空の結果を返す。
		if (!error.empty()) return std::nullopt;

		return TimeCurve(std::move(keys));
	}

	/** @brief カーブ適用前の再生時間の割合からクリップ内の位置の割合を求める */
	float Evaluate(float playbackProgress) const
	{
		return Interpolate(playbackProgress, GetPlaybackProgress, GetClipProgress);
	}
	/** @brief クリップ内の位置の割合から再生時間の割合を求める。平らな部分は左端を採る */
	float InverseEvaluate(float clipProgress) const
	{
		return Interpolate(clipProgress, GetClipProgress, GetPlaybackProgress);
	}
	const std::vector<TimeCurveKey>& GetKeys() const { return mKeys; }

private:
	explicit TimeCurve(std::vector<TimeCurveKey> keys) : mKeys(std::move(keys)) {}

	/** @brief キーから片方の軸の値を取り出す関数。Interpolate にどの軸で探し、どの軸で答えるかを伝える */
	using KeyValueGetter = std::function<float(const TimeCurveKey&)>;
	static float GetPlaybackProgress(const TimeCurveKey& key) { return key.playbackProgress; }
	static float GetClipProgress(const TimeCurveKey& key) { return key.clipProgress; }

	/**
	 * @brief 探す軸で最初に値に達する区間を選び、答える軸の値を線形補間する
	 * @details
	 * - 値を0〜1に収め、キーが空なら等速としてそのまま返す
	 * - 探す軸の値が初めて value 以上になるキーを二分探索で見つける
	 * - そのキーが先頭か、値がキーにぴったり重なる場合は、そのキーの答える軸の値を返す
	 * - それ以外は左隣のキーとの区間で何割の所かを求め、答える軸で同じ割合だけ進んだ値を返す
	 * @param value 探す軸の値（0〜1）
	 * @param getFrom キーから探す軸の値を取り出す関数
	 * @param getTo キーから答える軸の値を取り出す関数
	 * @return 答える軸の値（0〜1）
	 */
	float Interpolate(float value, const KeyValueGetter& getFrom, const KeyValueGetter& getTo) const
	{
		value = std::clamp(value, 0.0f, 1.0f);

		//キーが空なら等速（y＝x の直線）なのでそのままの値を返す
		if (mKeys.empty()) return value;

		//探す軸の値が初めて value 以上になるキーを探し、それを right にする
		// キーが小さい順に並んでいることを使い、範囲を半分ずつ絞り込む二分探索で探す
		//std::lower_bound は、小さい順に並んだ範囲から指定した値以上になる最初の要素を探す
		//最後のキーは Create で必ず (1, 1) にしてあり value は1以下なので、right が end() になることはない
		const auto right = std::lower_bound(mKeys.begin(), mKeys.end(), value,
			[&getFrom](const TimeCurveKey& key, float x) { return getFrom(key) < x; });

		if (right == mKeys.begin() || getFrom(*right) == value) return getTo(*right);
		const auto& left = *(right - 1);

		//区間の中で、左端から何割進んだ所かを求める 0.8で　左端が0.6 右が1なら　0.5になる
		const float fraction = (value - getFrom(left)) / (getFrom(*right) - getFrom(left));
		return std::lerp(getTo(left), getTo(*right), fraction);
	}
	std::vector<TimeCurveKey> mKeys;	///< 再生時間の割合が小さい順に並べた検証済みの点。空なら等速再生。
};
