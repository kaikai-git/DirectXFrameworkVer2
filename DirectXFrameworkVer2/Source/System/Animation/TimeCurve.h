#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/** @brief 入力は等速で進む再生時間の割合、出力はその瞬間に表示するクリップの割合 */
struct TimeCurveKey
{
	float input;
	float output;
};

/** @brief 再生時間とアニメーションの位置を相互に変換する単調な折れ線 */
class TimeCurve
{
public:
	/**
	 * @brief 両端と各区間を検証し、逆引きできる折れ線だけを作る
	 * @param keys 入力時刻の順に並べたキー
	 * @param error 検証に失敗した理由
	 * @return 有効なカーブ。空のキー列は等速を表す
	 */
	static std::optional<TimeCurve> Create(std::vector<TimeCurveKey> keys, std::string& error)
	{
		error.clear();
		if (!keys.empty())
		{
			if (keys.front().input != 0 || keys.front().output != 0 ||
				keys.back().input != 1 || keys.back().output != 1)
				error = "TimeCurve endpoints must be (0,0) and (1,1)";
			for (size_t i = 1; error.empty() && i < keys.size(); ++i)
			{
				if (!std::isfinite(keys[i].input) || !std::isfinite(keys[i].output) ||
					keys[i].input <= keys[i-1].input || keys[i].output < keys[i-1].output)
					error = "TimeCurve keys must be finite and ordered";
			}
		}
		if (!error.empty()) return std::nullopt;
		return TimeCurve(std::move(keys));
	}

	/** @brief 経過時間の割合からクリップ内の位置を求める */
	float Evaluate(float progress) const { return Interpolate(progress, &TimeCurveKey::input, &TimeCurveKey::output); }
	/** @brief シークした位置から再生を再開する入力を求める。平らな部分は左端を採る */
	float InverseEvaluate(float phase) const { return Interpolate(phase, &TimeCurveKey::output, &TimeCurveKey::input); }
	const std::vector<TimeCurveKey>& GetKeys() const { return mKeys; }

private:
	explicit TimeCurve(std::vector<TimeCurveKey> keys) : mKeys(std::move(keys)) {}
	using Axis = float TimeCurveKey::*;
	/** @brief 指定軸で最初に値に達する区間を選び、もう一方の軸を線形補間する */
	float Interpolate(float value, Axis from, Axis to) const
	{
		value = std::clamp(value, 0.0f, 1.0f);
		if (mKeys.empty()) return value;
		const auto right = std::lower_bound(mKeys.begin(), mKeys.end(), value,
			[from](const TimeCurveKey& key, float x) { return key.*from < x; });
		if (right == mKeys.end()) return mKeys.back().*to;
		if (right == mKeys.begin() || (*right).*from == value) return (*right).*to;
		const auto& left = *(right - 1);
		const float fraction = (value - left.*from) / ((*right).*from - left.*from);
		return std::lerp(left.*to, (*right).*to, fraction);
	}
	std::vector<TimeCurveKey> mKeys;
};
