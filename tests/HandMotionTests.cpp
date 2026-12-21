#include "System/Animation/HandMotion.h"
#include "TestSupport.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;

/** @brief 手先のトランスフォームの補間と使用時刻を検証するテストをまとめる */
namespace
{
	constexpr float Tolerance = 1.0e-4f;
	constexpr float NotANumber = std::numeric_limits<float>::quiet_NaN();
	constexpr float Infinity = std::numeric_limits<float>::infinity();

	/**
	 * @brief 等速再生時の手先の補間と使用時刻を調べるための定義を作る
	 * @return 開始と2秒後の位置とヨーを持つモーション定義
	 */
	HandMotionDefinition MakeMotion()
	{
		HandMotionDefinition motion;
		motion.keys = {
			{0.0f, {2.0f, 4.0f, 6.0f}, Vector3::Zero},
			{2.0f, {10.0f, -4.0f, 2.0f}, {0.0f, 120.0f, 0.0f}},
		};
		motion.useTime = 1.0f;
		return motion;
	}

	/**
	 * @brief 補間用の検証済みカーブを作る
	 * @param keys カーブのキー
	 * @return 検証に成功したカーブ
	 * @details
	 * - カーブの検証結果を確認し、失敗理由があればテストに出す。
	 * - 検証済みのカーブをテストに渡す。
	 */
	TimeCurve MakeCurve(const std::vector<TimeCurveKey>& keys)
	{
		std::string error;
		const std::optional<TimeCurve> curve = TimeCurve::Create(keys, error);
		Require(curve.has_value(), error);
		return *curve;
	}

	/**
	 * @brief 指定時刻の位置、前方向、クォータニオンの長さを照合する
	 * @param motion 補間するモーション
	 * @param elapsed カーブ適用前の経過秒数
	 * @param expectedPosition 期待する手先の位置
	 * @param expectedForward 期待する手先の前方向
	 * @param label 失敗時に出す検証項目名
	 * @details
	 * - 指定時刻にモーションを評価する。
	 * - 位置と単位クォータニオンを検証し、回転後の前方向を期待値と比べる。
	 */
	void RequireSample(const HandMotionDefinition& motion, float elapsed,
		const Vector3& expectedPosition, const Vector3& expectedForward, const std::string& label)
	{
		Vector3 position;
		Quaternion rotation;
		Require(HandMotion::TryEvaluate(motion, elapsed, position, rotation), label + ": evaluate");
		Require((position - expectedPosition).Length() <= Tolerance, label + ": position");
		Require(std::abs(rotation.Length() - 1.0f) <= Tolerance, label + ": unit quaternion");
		// q と -q は同じ回転なので、成分の符号に依存しないよう前方向を比べる。
		const Vector3 forward = Vector3::Transform(Vector3::UnitZ, rotation);
		Require((forward - expectedForward).Length() <= Tolerance, label + ": forward");
	}

	/**
	 * @brief キー間の位置と回転が経過時間の割合で補間されることを確かめる
	 * @details
	 * - 始点より前、途中、終点より後をサンプリングする。
	 * - キーを途中に追加し、各区間とキーに一致する時刻を確かめる。
	 * - 位置の差が float の範囲を超える場合も、補間値が有限になることを確かめる。
	 */
	void TestSampleKeys()
	{
		HandMotionDefinition motion = MakeMotion();
		const float rootThreeOverTwo = std::sqrt(3.0f) * 0.5f;
		Require(HandMotion::GetDuration(motion) == 2.0f, "Duration is the last key time");
		RequireSample(motion, -1.0f, {2.0f, 4.0f, 6.0f}, Vector3::UnitZ, "Clamp to the first key");
		RequireSample(motion, 0.5f, {4.0f, 2.0f, 5.0f}, {0.5f, 0.0f, rootThreeOverTwo},
			"Quarter position and quarter rotation angle");
		RequireSample(motion, 3.0f, {10.0f, -4.0f, 2.0f}, {rootThreeOverTwo, 0.0f, -0.5f},
			"Clamp to the last key");

		motion.keys.insert(motion.keys.begin() + 1, {0.5f, {20.0f, 14.0f, 10.0f}, Vector3::Zero});
		RequireSample(motion, 0.5f, {20.0f, 14.0f, 10.0f}, Vector3::UnitZ, "Exact middle key");
		RequireSample(motion, 1.25f, {15.0f, 5.0f, 6.0f}, {rootThreeOverTwo, 0.0f, 0.5f},
			"Fraction within the second segment");

		const float largest = (std::numeric_limits<float>::max)();
		motion = MakeMotion();
		motion.keys.front().position = {-largest, 0.0f, 0.0f};
		motion.keys.back().position = {largest, 0.0f, 0.0f};
		RequireSample(motion, 1.0f, Vector3::Zero, {rootThreeOverTwo, 0.0f, 0.5f},
			"Interpolate large finite positions without overflow");
	}

	/**
	 * @brief 短い回転経路と、単一キーの各軸の回転を確かめる
	 * @details
	 * - 角度が180度をまたぐキーを評価して、180度付近を経由することを確かめる。
	 * - 時刻0の単一キーで、XYZの角度の適用順とクォータニオンの長さを確かめる。
	 * - 先頭キーが時刻0より後にある場合に、そのキーまで位置と向きを保持することを確かめる。
	 * - 角度が大きな有限値でも、同じ向きを表す回転を求めることを確かめる。
	 */
	void TestSampleRotation()
	{
		HandMotionDefinition motion = MakeMotion();
		motion.keys.front().rotation.y = 170.0f;
		motion.keys.back().rotation.y = -170.0f;
		RequireSample(motion, 1.0f, {6.0f, 0.0f, 4.0f}, {0.0f, 0.0f, -1.0f},
			"Quaternion interpolation takes the shortest path");

		motion.keys = {{0.0f, {2.0f, 4.0f, 6.0f}, {20.0f, 35.0f, -15.0f}}};
		motion.useTime = 0.0f;
		// アイテムの手先の回転と同じく、保存値の Y、X、Z をヨー、ピッチ、ロールとして適用する。
		const Quaternion expected = Quaternion::CreateFromYawPitchRoll(DirectX::XMConvertToRadians(35.0f),
			DirectX::XMConvertToRadians(20.0f), DirectX::XMConvertToRadians(-15.0f));
		Vector3 position;
		Quaternion rotation;
		Require(HandMotion::GetDuration(motion) == 0.0f &&
			HandMotion::TryEvaluate(motion, 1.0f, position, rotation), "A single key at zero can be sampled");
		Require(position == motion.keys.front().position, "A single key holds its position");
		Require(std::abs(rotation.Length() - 1.0f) <= Tolerance, "Single key returns a unit quaternion");
		Require(std::abs(rotation.Dot(expected)) >= 1.0f - Tolerance, "Key rotation uses yaw, pitch, roll in degrees");

		motion.keys.front().time = 0.5f;
		motion.keys.emplace_back(2.0f, Vector3::Zero, Vector3::Zero);
		RequireSample(motion, 0.1f, {2.0f, 4.0f, 6.0f}, Vector3::Transform(Vector3::UnitZ, expected),
			"Hold a delayed first key");

		// 360 度の整数倍なら、大きな有限値でも元の前方向に戻る。
		motion.keys.front().rotation = {0.0f, std::ldexp(360.0f, 90), 0.0f};
		RequireSample(motion, 0.5f, {2.0f, 4.0f, 6.0f}, Vector3::UnitZ, "Wrap a large finite angle");
	}

	/**
	 * @brief カーブ適用後の秒でサンプリングし、平坦な区間で手先が止まることを確かめる
	 * @details
	 * - 緩急のあるカーブで、経過0.5秒がモーションの1秒になることを確かめる。
	 * - 平坦な区間の別の時刻でも同じ位置と向きになることを確かめる。
	 */
	void TestTimeCurve()
	{
		HandMotionDefinition motion = MakeMotion();
		motion.curve = MakeCurve({{0.0f, 0.0f}, {0.25f, 0.5f}, {0.75f, 0.5f}, {1.0f, 1.0f}});
		const Vector3 expectedForward(std::sqrt(3.0f) * 0.5f, 0.0f, 0.5f);
		RequireSample(motion, 0.5f, {6.0f, 0.0f, 4.0f}, expectedForward, "Curve maps elapsed time to key time");
		RequireSample(motion, 1.25f, {6.0f, 0.0f, 4.0f}, expectedForward, "Flat curve section holds the transform");
	}

	/**
	 * @brief 不正なモーションが時間と出力に反映されないことを確かめる
	 * @param motion 不正な定義
	 * @param label 不正な項目の名前
	 * @details
	 * - 評価が失敗し、位置と回転の出力に書き込まれないことを確かめる。
	 * - 長さと使用時刻の判定にも不正な定義が使われないことを確かめる。
	 */
	void RequireInvalid(const HandMotionDefinition& motion, const std::string& label)
	{
		Vector3 position = Vector3::UnitX;
		Quaternion rotation = Quaternion::Identity;
		Require(!HandMotion::TryEvaluate(motion, 1.0f, position, rotation), label + ": reject evaluation");
		Require(position == Vector3::UnitX && rotation == Quaternion::Identity, label + ": preserve outputs");
		Require(HandMotion::GetDuration(motion) == 0.0f, label + ": reject duration");
		Require(!HandMotion::HasCrossedUseTime(motion, std::nullopt, 2.0f), label + ": reject use");
	}

	/**
	 * @brief キー、使用時刻、経過時間の検証条件を確かめる
	 * @details
	 * - キーの不足や順序の違反、各値が有限でない場合を試す。
	 * - 使用時刻がモーションの範囲外の場合と、未対応の座標空間を試す。
	 * - 定義が有効でも、有限でない経過時間は評価しないことを確かめる。
	 */
	void TestInvalidInputs()
	{
		RequireInvalid({}, "Empty keys");
		const HandMotionDefinition valid = MakeMotion();
		HandMotionDefinition invalid = valid;
		invalid.keys.insert(invalid.keys.begin() + 1, invalid.keys.front());
		RequireInvalid(invalid, "Duplicate key times");
		invalid = valid;
		invalid.keys.insert(invalid.keys.begin() + 1, {3.0f, Vector3::Zero, Vector3::Zero});
		RequireInvalid(invalid, "Unsorted key times");
		invalid = valid;
		invalid.keys.front().time = -0.25f;
		RequireInvalid(invalid, "Negative key time");
		invalid = valid;
		invalid.keys.back().time = Infinity;
		RequireInvalid(invalid, "Infinite key time");
		invalid = valid;
		invalid.keys.back().position.x = Infinity;
		RequireInvalid(invalid, "Infinite position");
		invalid = valid;
		invalid.keys.front().rotation.z = NotANumber;
		RequireInvalid(invalid, "NaN rotation");
		invalid = valid;
		invalid.space = static_cast<HandMotionSpace>(1);
		RequireInvalid(invalid, "Unsupported space");
		for (const float useTime : {-0.1f, 2.1f, NotANumber, Infinity})
		{
			invalid = valid;
			invalid.useTime = useTime;
			RequireInvalid(invalid, "Invalid use time");
		}
		for (const float elapsed : {NotANumber, Infinity, -Infinity})
		{
			Vector3 position = Vector3::UnitX;
			Quaternion rotation = Quaternion::Identity;
			Require(!HandMotion::TryEvaluate(valid, elapsed, position, rotation), "Reject nonfinite elapsed time");
			Require(position == Vector3::UnitX && rotation == Quaternion::Identity, "Preserve outputs for nonfinite elapsed time");
			Require(!HandMotion::HasCrossedUseTime(valid, 0.0f, elapsed), "Reject nonfinite current elapsed time");
			Require(!HandMotion::HasCrossedUseTime(valid, elapsed, 2.0f), "Reject nonfinite previous elapsed time");
		}
	}

	/**
	 * @brief 使用時刻を最初に通過したときだけ通知する範囲を確かめる
	 * @details
	 * - 初回の時刻0と、通常のキー区間の右端に届いたときの判定を確かめる。
	 * - 停止、巻き戻し、終点を越えるフレームでの判定を確かめる。
	 * - カーブの平坦な区間に入った時刻で検出し、その後は重複しないことを確かめる。
	 */
	void TestUseTime()
	{
		HandMotionDefinition motion = MakeMotion();
		Require(!HandMotion::HasCrossedUseTime(motion, std::nullopt, 0.0f), "First sample before use");
		Require(HandMotion::HasCrossedUseTime(motion, 0.5f, 1.0f), "Use at the inclusive current endpoint");
		Require(!HandMotion::HasCrossedUseTime(motion, 1.0f, 1.25f), "Exclude the previous endpoint");
		Require(!HandMotion::HasCrossedUseTime(motion, 1.0f, 1.0f), "A paused sample does not use twice");
		Require(!HandMotion::HasCrossedUseTime(motion, 1.25f, 0.5f), "Rewinding does not use");
		Require(!HandMotion::HasCrossedUseTime(motion, -0.25f, 2.0f), "Reject negative previous elapsed time");
		Require(!HandMotion::HasCrossedUseTime(motion, std::nullopt, -0.25f), "Reject negative current elapsed time");
		Require(HandMotion::HasCrossedUseTime(motion, std::nullopt, 1.25f), "A first step can skip past the use time");

		motion.useTime = 0.0f;
		motion.curve = MakeCurve({{0.0f, 0.0f}, {0.25f, 0.0f}, {1.0f, 1.0f}});
		Require(HandMotion::HasCrossedUseTime(motion, std::nullopt, 0.0f), "Use at time zero on the first sample");
		Require(!HandMotion::HasCrossedUseTime(motion, 0.0f, 0.25f), "Do not repeat during a flat start");

		motion.useTime = 1.0f;
		motion.curve = MakeCurve({{0.0f, 0.0f}, {0.25f, 0.5f}, {0.75f, 0.5f}, {1.0f, 1.0f}});
		Require(std::abs(HandMotion::GetUseElapsed(motion) - 0.5f) <= Tolerance, "Use pose must sample the first elapsed time reaching the flat section");
		Require(HandMotion::HasCrossedUseTime(motion, 0.25f, 0.5f), "Use when the curved time reaches the flat section");
		Require(!HandMotion::HasCrossedUseTime(motion, 0.5f, 1.25f), "Do not repeat in the flat section");
		Require(!HandMotion::HasCrossedUseTime(motion, 1.25f, 1.75f), "Do not repeat when leaving the flat section");

		motion.useTime = 2.0f;
		motion.curve.reset();
		Require(HandMotion::HasCrossedUseTime(motion, 1.5f, 3.0f), "Use at the final key when elapsed time overshoots");
		Require(!HandMotion::HasCrossedUseTime(motion, 2.0f, 3.0f), "Do not repeat at the clamped end");
		motion.curve = MakeCurve({{0.0f, 0.0f}, {0.75f, 1.0f}, {1.0f, 1.0f}});
		Require(HandMotion::HasCrossedUseTime(motion, 1.25f, 1.5f), "Use when a flat end first reaches the final key");
		Require(!HandMotion::HasCrossedUseTime(motion, 1.5f, 2.5f), "Do not repeat through a flat end");
	}
}

/**
 * @brief 手先のモーションの評価と使用時刻の判定をテストする
 * @return すべて成功した場合は0
 * @details
 * - 正常なキーとカーブ、および不正な定義をテストする。
 * - 使用時刻の境界をテストし、失敗した場合は項目名を出す。
 */
int main()
{
	try
	{
		TestSampleKeys();
		TestSampleRotation();
		TestTimeCurve();
		TestInvalidInputs();
		TestUseTime();
		std::cout << "PASS: hand motion key sampling, quaternion interpolation, time curves, invalid inputs and use-time boundaries\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
