#include "TwoBoneIK.h"
#include "Physics/MathUtility.h"
#include "TestSupport.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <string>

using namespace DirectX::SimpleMath;

namespace
{
	// 位置はメートル単位なので、floatの誤差が積み重なっても0.1 mm以内なら同じ位置とみなす。
	constexpr float PositionTolerance = 1.0e-4f;

	// 回転行列の各要素は-1～1の値なので、位置と同じ大きさの誤差を許す。
	constexpr float RotationTolerance = 1.0e-4f;

	// 有限でない目標や割合を渡したときの扱いを確かめるための値。
	constexpr float NotANumber = std::numeric_limits<float>::quiet_NaN();

	// Wardenの覗き込みクリップ（Warden_Ledge_Peek_v39）で、左手を壁についている間の肩・肘・手首。
	// 実際に使う腕の長さと曲がり具合で確かめるため、Blenderで測ったメートル単位の値をそのまま使う。
	// Blenderの軸（Zが上）のままだが、IKの計算は軸の向きに依存しない。
	const Vector3 PeekShoulder(-0.293f, -0.511f, 1.469f);
	const Vector3 PeekElbow(-0.083f, -0.306f, 1.415f);
	const Vector3 PeekWrist(0.166f, -0.396f, 1.343f);

	// 覗き込みで使う予定の割合。伸ばし切る直前に肘の向きが急に変わるのを避けるため、1より少し小さくする。
	constexpr float PeekReachRatio = 0.97f;

	/**
	 * @brief 2つの位置が誤差の範囲で一致するか調べる
	 * @param actual 計算結果
	 * @param expected 期待値
	 * @return 距離が許容誤差以内ならtrue
	 */
	bool IsNear(const Vector3& actual, const Vector3& expected)
	{
		return (actual - expected).Length() <= PositionTolerance;
	}

	/**
	 * @brief 回転行列が誤差の範囲で単位行列（回転なし）か調べる
	 * @param rotation 調べる回転行列
	 * @return すべての要素が許容誤差以内ならtrue
	 */
	bool IsNearIdentity(const Matrix& rotation)
	{
		for (int row = 0; row < 4; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				if (std::fabs(rotation.m[row][column] - Matrix::Identity.m[row][column]) > RotationTolerance)
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * @brief 行列の要素がすべて有限か調べる
	 * @param matrix 調べる行列
	 * @return NaNや無限大を含まなければtrue
	 */
	bool IsFiniteMatrix(const Matrix& matrix)
	{
		for (int row = 0; row < 4; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				if (!std::isfinite(matrix.m[row][column]))
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * @brief ベクトルから、ある線に沿った成分を取り除き、線に垂直な成分だけを返す
	 * @param vector 元のベクトル
	 * @param lineDirection 線の向き。長さ1で渡す
	 * @return 線に垂直な成分
	 */
	Vector3 RemoveAlongLine(const Vector3& vector, const Vector3& lineDirection)
	{
		// lineDirectionが長さ1なので、Dot積がそのまま線に沿った成分の長さになる。
		return vector - lineDirection * vector.Dot(lineDirection);
	}

	/**
	 * @brief 計算結果の回転を、TwoBoneIKResultの説明どおりの順で元のボーンへ掛ける
	 *
	 * 手順3でボーンへ掛けるときと同じ掛け方をして、回転だけから肘と手首が正しい位置へ来るかを確かめるために使う。
	 * @param shoulder アニメーションでの肩の位置
	 * @param elbow アニメーションでの肘の位置
	 * @param wrist アニメーションでの手首の位置
	 * @param result SolveTwoBoneIKの計算結果
	 * @param movedElbow 上腕を回した後の肘の位置の格納先
	 * @param movedWrist 前腕まで回した後の手首の位置の格納先
	 */
	void ApplyRotations(
		const Vector3& shoulder,
		const Vector3& elbow,
		const Vector3& wrist,
		const TwoBoneIKResult& result,
		Vector3& movedElbow,
		Vector3& movedWrist)
	{
		// 回転行列は原点を中心に回すため、肩からの相対位置にして回し、肩の位置を足して戻す。
		// 上腕から先にある肘と手首は、どちらもupperRotationで一緒に回る。
		movedElbow = shoulder + Vector3::TransformNormal(elbow - shoulder, result.upperRotation);
		const Vector3 wristAfterUpper = shoulder + Vector3::TransformNormal(wrist - shoulder, result.upperRotation);

		// 前腕から先の手首は、新しい肘を中心にlowerRotationで回る。
		// 説明どおり回転の中心にはelbowPositionを使い、上で回した肘と一致するかは呼び出し側で確かめる。
		movedWrist = result.elbowPosition +
			Vector3::TransformNormal(wristAfterUpper - result.elbowPosition, result.lowerRotation);
	}

	/**
	 * @brief 解けた結果の回転をボーンへ掛けたとき、ボーンの長さが保たれ、結果の位置と一致するかを確かめる
	 * @param shoulder アニメーションでの肩の位置
	 * @param elbow アニメーションでの肘の位置
	 * @param wrist アニメーションでの手首の位置
	 * @param result SolveTwoBoneIKがtrueを返したときの計算結果
	 * @param label 失敗時のメッセージに付ける場面の名前
	 */
	void RequireConsistentPose(
		const Vector3& shoulder,
		const Vector3& elbow,
		const Vector3& wrist,
		const TwoBoneIKResult& result,
		const std::string& label)
	{
		Require(IsFiniteMatrix(result.upperRotation) && IsFiniteMatrix(result.lowerRotation) &&
			MathUtility::IsFinite(result.elbowPosition) && MathUtility::IsFinite(result.wristPosition),
			label + ": the result must be finite");

		Vector3 movedElbow;
		Vector3 movedWrist;
		ApplyRotations(shoulder, elbow, wrist, result, movedElbow, movedWrist);

		// 回転はボーンの向きだけを変えるため、掛けた後も上腕と前腕の長さは元のままでなければならない。
		const float upperLength = (elbow - shoulder).Length();
		const float lowerLength = (wrist - elbow).Length();
		Require(std::fabs((movedElbow - shoulder).Length() - upperLength) <= PositionTolerance,
			label + ": the upper arm must keep its length");
		Require(std::fabs((movedWrist - movedElbow).Length() - lowerLength) <= PositionTolerance,
			label + ": the forearm must keep its length");

		// ボーンへ掛けるのは位置ではなく回転なので、回転から求めた位置が結果の位置とずれると、表示される腕が目標から外れる。
		Require(IsNear(movedElbow, result.elbowPosition), label + ": the upper rotation must move the elbow to elbowPosition");
		Require(IsNear(movedWrist, result.wristPosition), label + ": the lower rotation must move the wrist to wristPosition");
	}

	/**
	 * @brief 解けなかった結果が、回転なし・アニメーションの位置のままになっているかを確かめる
	 *
	 * 呼び出し側は、失敗しても結果をそのままボーンへ掛けてポーズが変わらないことを前提にできる必要がある。
	 * @param result SolveTwoBoneIKがfalseを返したときの計算結果
	 * @param elbow アニメーションでの肘の位置
	 * @param wrist アニメーションでの手首の位置
	 * @param label 失敗時のメッセージに付ける場面の名前
	 */
	void RequireUntouchedResult(
		const TwoBoneIKResult& result,
		const Vector3& elbow,
		const Vector3& wrist,
		const std::string& label)
	{
		Require(result.upperRotation == Matrix::Identity && result.lowerRotation == Matrix::Identity,
			label + ": a failed solve must not rotate the arm");
		Require(result.elbowPosition == elbow && result.wristPosition == wrist,
			label + ": a failed solve must keep the animated positions");
		Require(!result.isClamped, label + ": a failed solve must not report clamping");
	}

	/**
	 * @brief 上腕と前腕の長さの合計を求める
	 * @param shoulder 肩の位置
	 * @param elbow 肘の位置
	 * @param wrist 手首の位置
	 * @return 腕を伸ばし切ったときの肩から手首までの距離
	 */
	float CalculateArmLength(const Vector3& shoulder, const Vector3& elbow, const Vector3& wrist)
	{
		return (elbow - shoulder).Length() + (wrist - elbow).Length();
	}

	/** @brief 届く目標なら、ボーンの長さを保ったまま手首が目標に重なることを確かめる */
	void TestReachableTargets()
	{
		// 天板の高さに合わせて手を上下させる場面と、手をつく位置が横にずれる場面。
		// v39の腕は、下へは約16.6 cmまで、伸ばしてよい長さを超えずに届く。
		const Vector3 offsets[] = {
			Vector3(0.0f, 0.0f, -0.10f),
			Vector3(0.0f, 0.0f, 0.10f),
			Vector3(0.03f, -0.04f, 0.0f),
		};
		for (const Vector3& offset : offsets)
		{
			const Vector3 target = PeekWrist + offset;
			TwoBoneIKResult result;
			Require(SolveTwoBoneIK(PeekShoulder, PeekElbow, PeekWrist, target, PeekReachRatio, result),
				"A reachable target must be solved");
			RequireConsistentPose(PeekShoulder, PeekElbow, PeekWrist, result, "Reachable target");
			Require(!result.isClamped, "A reachable target must not be clamped");
			Require(IsNear(result.wristPosition, target), "The wrist must reach a reachable target");
		}
	}

	/**
	 * @brief 目標が今の手首と同じなら、腕のポーズを変えないことを確かめる
	 *
	 * IKを効かせ始めた瞬間に腕が跳ねないよう、目標がアニメーションの手首と一致するときは回転が無い必要がある。
	 */
	void TestCurrentWristKeepsPose()
	{
		TwoBoneIKResult result;
		Require(SolveTwoBoneIK(PeekShoulder, PeekElbow, PeekWrist, PeekWrist, PeekReachRatio, result),
			"The current wrist must be solved");
		Require(!result.isClamped, "The current wrist must not be clamped");
		Require(IsNear(result.elbowPosition, PeekElbow), "The elbow must stay when the target is the current wrist");
		Require(IsNear(result.wristPosition, PeekWrist), "The wrist must stay when the target is the current wrist");
		Require(IsNearIdentity(result.upperRotation) && IsNearIdentity(result.lowerRotation),
			"No rotation is needed when the target is the current wrist");
	}

	/**
	 * @brief 手首を動かしても、肘がアニメーションと同じ側へ出たままになることを確かめる
	 *
	 * 肘の候補は肩から手首の線を軸にした円の上に並ぶため、側を選び間違えると肘が逆に折れて見える。
	 */
	void TestElbowStaysOnAnimationSide()
	{
		const Vector3 target = PeekWrist + Vector3(0.0f, 0.0f, -0.10f);
		TwoBoneIKResult result;
		Require(SolveTwoBoneIK(PeekShoulder, PeekElbow, PeekWrist, target, PeekReachRatio, result),
			"The lowered wrist must be solved");

		// 線に沿った成分をDot積で取り除けるよう、肩から解いた手首への向きを長さ1にする。
		Vector3 lineDirection = result.wristPosition - PeekShoulder;
		lineDirection.Normalize();

		// 線に沿った成分を除くと、肘が線からどちら側へ出ているかだけが残る。
		// 解く前と後でその向きどうしのDot積が正なら、肘は同じ側にある。
		const Vector3 animationSide = RemoveAlongLine(PeekElbow - PeekShoulder, lineDirection);
		const Vector3 solvedSide = RemoveAlongLine(result.elbowPosition - PeekShoulder, lineDirection);
		Require(animationSide.Dot(solvedSide) > 0.0f, "The elbow must bend to the same side as the animation");
	}

	/** @brief 届かない遠くの目標では、伸ばしてよい長さまで目標の方向へ伸ばして止まることを確かめる */
	void TestFarTargetIsClamped()
	{
		// 高さ0.70 mの机のように、v39の手の位置から60 cm下は腕だけでは届かない。
		const Vector3 target = PeekWrist + Vector3(0.0f, 0.0f, -0.60f);
		TwoBoneIKResult result;
		Require(SolveTwoBoneIK(PeekShoulder, PeekElbow, PeekWrist, target, PeekReachRatio, result),
			"A far target must be solved up to the reach limit");
		RequireConsistentPose(PeekShoulder, PeekElbow, PeekWrist, result, "Far target");
		Require(result.isClamped, "A far target must be clamped");

		const float maxDistance = CalculateArmLength(PeekShoulder, PeekElbow, PeekWrist) * PeekReachRatio;
		Require(std::fabs((result.wristPosition - PeekShoulder).Length() - maxDistance) <= PositionTolerance,
			"A far target must stop at maxReachRatio of the arm length");

		// 届かなくても目標の方向へは伸ばすため、肩から見た手首の向きは目標の向きと一致する。
		// 距離の違いを除いて向きだけを比べるよう、どちらも長さ1にそろえる。
		Vector3 targetDirection = target - PeekShoulder;
		targetDirection.Normalize();
		Vector3 wristDirection = result.wristPosition - PeekShoulder;
		wristDirection.Normalize();
		Require(IsNear(wristDirection, targetDirection), "A clamped wrist must stay in the direction of the target");
	}

	/** @brief 腕を折りたたんでも届かない近すぎる目標では、三角形が作れる最短の距離で止まることを確かめる */
	void TestNearTargetIsClamped()
	{
		// 上腕1.0・前腕0.4の腕は、折りたたみ切っても肩から手首までが0.6より短くならない。
		const Vector3 shoulder(0.0f, 0.0f, 0.0f);
		const Vector3 elbow(1.0f, 0.0f, 0.0f);
		const Vector3 wrist(1.0f, 0.4f, 0.0f);
		const Vector3 target(0.1f, 0.05f, 0.0f);
		TwoBoneIKResult result;
		Require(SolveTwoBoneIK(shoulder, elbow, wrist, target, PeekReachRatio, result),
			"A near target must be solved up to the folded distance");
		RequireConsistentPose(shoulder, elbow, wrist, result, "Near target");
		Require(result.isClamped, "A near target must be clamped");

		const float foldedDistance = (elbow - shoulder).Length() - (wrist - elbow).Length();
		Require(std::fabs((result.wristPosition - shoulder).Length() - foldedDistance) <= PositionTolerance,
			"A near target must stop at the folded distance");
	}

	/** @brief 1を超える割合や有限でない割合は1として扱い、ボーンより長く伸ばさないことを確かめる */
	void TestOutOfRangeReachRatio()
	{
		const Vector3 target = PeekWrist + Vector3(0.0f, 0.0f, -0.60f);
		const float armLength = CalculateArmLength(PeekShoulder, PeekElbow, PeekWrist);
		const float ratios[] = { 2.0f, NotANumber };
		for (const float ratio : ratios)
		{
			TwoBoneIKResult result;
			Require(SolveTwoBoneIK(PeekShoulder, PeekElbow, PeekWrist, target, ratio, result),
				"An out-of-range ratio must still be solved");
			RequireConsistentPose(PeekShoulder, PeekElbow, PeekWrist, result, "Out-of-range ratio");
			Require(std::fabs((result.wristPosition - PeekShoulder).Length() - armLength) <= PositionTolerance,
				"An out-of-range ratio must stretch the arm only up to its full length");
		}
	}

	/**
	 * @brief 肘が肩から目標の線の上にあるときも、腕の面の中で前腕のある側へ肘を出すことを確かめる
	 *
	 * 線から見た肘の向きが無いため、腕の面の法線と線の向きのCross積で曲げる向きを決める、別の求め方を通る場面になる。
	 */
	void TestElbowOnTargetLine()
	{
		// XY平面の上の腕。肘も目標も肩の真下にあるため、肘が肩から目標の線に乗る。
		const Vector3 shoulder(0.0f, 0.0f, 0.0f);
		const Vector3 elbow(0.0f, -1.0f, 0.0f);
		const Vector3 wrist(0.5f, -1.5f, 0.0f);
		const Vector3 target(0.0f, -1.5f, 0.0f);
		TwoBoneIKResult result;
		Require(SolveTwoBoneIK(shoulder, elbow, wrist, target, PeekReachRatio, result),
			"An elbow on the target line must be solved");
		RequireConsistentPose(shoulder, elbow, wrist, result, "Elbow on the target line");
		Require(IsNear(result.wristPosition, target), "The wrist must reach the target when the elbow is on the line");

		// 腕の面（XY平面）から外れずに曲がり、前腕が伸びていた+X側へ肘が出る。
		Require(std::fabs(result.elbowPosition.z) <= PositionTolerance, "The elbow must stay in the arm plane");
		Require(result.elbowPosition.x > 0.0f, "The elbow must bend toward the side of the forearm");
	}

	/** @brief 向きが定まらない入力ではfalseを返し、結果がアニメーションのポーズのままになることを確かめる */
	void TestUnsolvableInputs()
	{
		struct UnsolvableCase
		{
			const char* label;
			Vector3 shoulder;
			Vector3 elbow;
			Vector3 wrist;
			Vector3 target;
		};
		const UnsolvableCase cases[] = {
			{ "Target at the shoulder", PeekShoulder, PeekElbow, PeekWrist, PeekShoulder },
			{ "Zero-length upper arm", PeekShoulder, PeekShoulder, PeekWrist, PeekWrist },
			{ "Zero-length forearm", PeekShoulder, PeekElbow, PeekElbow, PeekWrist },
			{ "Non-finite target", PeekShoulder, PeekElbow, PeekWrist, Vector3(NotANumber, 0.0f, 0.0f) },
			// 腕がまっすぐ伸びたまま目標と一直線に並ぶと、腕の面も定まらず、肘を曲げる向きが決まらない。
			{ "Straight arm in line with the target", Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 0.0f, 0.0f), Vector3(2.0f, 0.0f, 0.0f), Vector3(1.5f, 0.0f, 0.0f) },
		};
		for (const UnsolvableCase& unsolvable : cases)
		{
			TwoBoneIKResult result;
			Require(!SolveTwoBoneIK(unsolvable.shoulder, unsolvable.elbow, unsolvable.wrist, unsolvable.target, PeekReachRatio, result),
				std::string(unsolvable.label) + ": must not be solved");
			RequireUntouchedResult(result, unsolvable.elbow, unsolvable.wrist, unsolvable.label);
		}
	}

	/**
	 * @brief 乱数で作った多数の腕と目標で、解けた結果がいつもボーンの長さを保ち、目標へ届くことを確かめる
	 *
	 * 手で選んだ配置だけでは、肘が線に近い・腕がほぼまっすぐなど、誤差が出やすい配置を見落とすため。
	 * 失敗したときに同じ配置で調べ直せるよう、乱数の種は固定する。
	 */
	void TestRandomArms()
	{
		constexpr int CaseCount = 20000;
		std::mt19937 random(12345);
		std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);
		const auto randomVector = [&]()
			{
				return Vector3(distribution(random), distribution(random), distribution(random));
			};

		int solvedCount = 0;
		for (int index = 0; index < CaseCount; ++index)
		{
			const Vector3 shoulder = randomVector();
			const Vector3 elbow = shoulder + randomVector();
			const Vector3 wrist = elbow + randomVector();
			// 近すぎて折りたたんでも届かない目標と、遠すぎて届かない目標も含まれるよう、腕の長さと同じくらいの範囲から選ぶ。
			const Vector3 target = shoulder + randomVector() * 1.5f;
			const std::string label = "Random arm " + std::to_string(index);

			TwoBoneIKResult result;
			if (!SolveTwoBoneIK(shoulder, elbow, wrist, target, PeekReachRatio, result))
			{
				// 解けなかった配置では、結果が元のポーズのままであることだけを確かめ、位置の確認は行わない。
				RequireUntouchedResult(result, elbow, wrist, label);
				continue;
			}
			++solvedCount;
			RequireConsistentPose(shoulder, elbow, wrist, result, label);

			// 距離を詰めた場合は目標に届かないのが正しいため、届いたかは詰めなかった場合だけ確かめる。
			if (!result.isClamped)
			{
				Require(IsNear(result.wristPosition, target), label + ": the wrist must reach the target");
			}
		}

		// 解けないのはボーンの長さが無い・一直線に並ぶなどの特殊な配置だけなので、乱数の配置はほぼすべて解ける。
		Require(solvedCount >= CaseCount * 99 / 100, "Almost every random arm must be solved");
	}

	/**
	 * @brief 伸ばしてよい割合が0のときの扱いを確かめる
	 *
	 * 割合0では手首を肩へできるだけ寄せることになる。上腕と前腕が同じ長さだと手首が肩に重なり、
	 * 余弦定理の分母（肩から手首までの距離）が0になって肘の位置が定まらないため、解けない扱いにする必要がある。
	 * 長さが違えば、腕を折りたたみ切った位置で解ける。
	 */
	void TestZeroReachRatio()
	{
		const Vector3 shoulder(0.0f, 0.0f, 0.0f);
		const Vector3 elbow(1.0f, 0.0f, 0.0f);
		const Vector3 target(0.5f, 0.5f, 0.0f);

		// 上腕と前腕がどちらも1.0なので、折りたたみ切ると手首が肩に重なる。
		const Vector3 equalWrist(1.0f, 1.0f, 0.0f);
		TwoBoneIKResult result;
		Require(!SolveTwoBoneIK(shoulder, elbow, equalWrist, target, 0.0f, result),
			"Zero ratio with equal bones must not be solved");
		RequireUntouchedResult(result, elbow, equalWrist, "Zero ratio with equal bones");

		// 前腕が0.5なら、折りたたみ切っても手首は肩から0.5離れるため、三角形が作れる。
		const Vector3 shortWrist(1.0f, 0.5f, 0.0f);
		Require(SolveTwoBoneIK(shoulder, elbow, shortWrist, target, 0.0f, result),
			"Zero ratio with unequal bones must be solved at the folded distance");
		RequireConsistentPose(shoulder, elbow, shortWrist, result, "Zero ratio with unequal bones");
		Require(result.isClamped, "Zero ratio must clamp the target distance");

		const float foldedDistance = (elbow - shoulder).Length() - (shortWrist - elbow).Length();
		Require(std::fabs((result.wristPosition - shoulder).Length() - foldedDistance) <= PositionTolerance,
			"Zero ratio must fold the arm completely");
	}
}

/**
 * @brief Two Bone IKの計算結果を、ボーンへ回転を掛けた位置で検証する
 * @return すべて成功した場合は0
 */
int main()
{
	try
	{
		TestReachableTargets();
		TestCurrentWristKeepsPose();
		TestElbowStaysOnAnimationSide();
		TestFarTargetIsClamped();
		TestNearTargetIsClamped();
		TestOutOfRangeReachRatio();
		TestElbowOnTargetLine();
		TestUnsolvableInputs();
		TestRandomArms();
		TestZeroReachRatio();

		std::cout << "PASS: reachable targets, current wrist, elbow side, far and near clamping, out-of-range ratio, "
			"elbow on the target line, unsolvable inputs, random arms, zero ratio\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
