
#include "TwoBoneIK.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief fromの向きをtoの向きへ重ねる、最も小さい回転を求める
	 * @param from 回す前の向き。長さは問わない
	 * @param to 回した後の向き。長さは問わない
	 * @param fallbackAxis fromとtoが正反対で回す軸が定まらないときに使う軸。fromに垂直な向きを渡す
	 * @return fromへ右から掛けるとtoの向きになる回転行列。向きが定まらない場合は単位行列
	 */
	Matrix CreateRotationBetween(const Vector3& from, const Vector3& to, const Vector3& fallbackAxis)
	{
		Vector3 fromDirection = from;
		Vector3 toDirection = to;
		// 長さがほぼ無いベクトルは正規化すると誤差が拡大されて向きが信用できないため、回さない。
		if (fromDirection.LengthSquared() <= MathUtility::ZeroEpsilon || toDirection.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			return Matrix::Identity;
		}
		// 後続のCross積の長さを角度の正弦、Dot積を余弦として扱えるよう、単位ベクトルにそろえる。
		fromDirection.Normalize();
		toDirection.Normalize();

		// 2方向のCross積は両方に垂直なので回転軸になり、その長さとDot積から、atan2で0～πの回転角が求まる。
		const Vector3 axis = fromDirection.Cross(toDirection);
		const float sinAngle = axis.Length();
		const float cosAngle = fromDirection.Dot(toDirection);
		if (sinAngle <= MathUtility::ZeroEpsilon)
		{
			// 同じ向きなら回す必要が無い。
			if (cosAngle > 0.0f)
			{
				return Matrix::Identity;
			}

			// 正反対の向きでは、fromに垂直などの軸で半回転しても重なるため、Cross積から軸が決まらない。
			// 腕が曲がる面から外れないよう、呼び出し側が渡した面の法線を軸にする。
			Vector3 halfTurnAxis = fallbackAxis;
			if (halfTurnAxis.LengthSquared() <= MathUtility::ZeroEpsilon)
			{
				return Matrix::Identity;
			}
			halfTurnAxis.Normalize();
			return Matrix::CreateFromAxisAngle(halfTurnAxis, DirectX::XM_PI);
		}

		// SimpleMathの軸回転は、軸を「from×to」にして正の角度で回すと、行ベクトルのfromがtoへ向かう。
		return Matrix::CreateFromAxisAngle(axis / sinAngle, std::atan2(sinAngle, cosAngle));
	}
}

/**
 *
 * 肩・新しい肘・手首の三角形は、3辺（上腕・前腕・肩から目標まで）の長さが決まっているため、余弦定理で肘の位置が1つの円に絞られる。
 * その円の上で、アニメーションの肘と同じ側にある点を選ぶことで、肘が逆向きに折れずにアニメーションのポーズに近いまま手首だけが動く。
 */
bool SolveTwoBoneIK(
	const Vector3& shoulder,
	const Vector3& elbow,
	const Vector3& wrist,
	const Vector3& target,
	float maxReachRatio,
	TwoBoneIKResult& result)
{
	// 解けなかった場合にそのまま使ってもポーズが変わらないよう、回転なし・アニメーションの位置で初期化しておく。
	result = TwoBoneIKResult{};
	result.elbowPosition = elbow;
	result.wristPosition = wrist;

	if (!MathUtility::IsFinite(shoulder) || !MathUtility::IsFinite(elbow) ||
		!MathUtility::IsFinite(wrist) || !MathUtility::IsFinite(target))
	{
		return false;
	}

	const Vector3 upperBone = elbow - shoulder;			//肩からひじへのベクトル
	const Vector3 lowerBone = wrist - elbow;			//ひじから手首へのベクトル
	const float upperLength = upperBone.Length();
	const float lowerLength = lowerBone.Length();

	// 長さの無いボーンは向きを持たず、余弦定理の分母にもなるため解けない。
	if (upperLength <= MathUtility::ZeroEpsilon || lowerLength <= MathUtility::ZeroEpsilon)
	{
		return false;
	}

	const Vector3 toTarget = target - shoulder;			//手首を置く位置も肘の位置も肩から目標へ向かう線を基準にして組み立てるため肩から目標へのベクトルを求める
	const float targetDistance = toTarget.Length();
	// 目標が肩と重なると、腕を伸ばす向きが決まらない。
	if (targetDistance <= MathUtility::ZeroEpsilon)
	{
		return false;
	}
	const Vector3 targetDirection = toTarget / targetDistance;		//長さを1にする

	// 腕を伸ばし切る直前は肘の向きが急に変わって不自然に見えるため、伸ばしてよい長さを割合で抑える。
	const float reachRatio = std::clamp(MathUtility::FiniteOr(maxReachRatio, 1.0f), 0.0f, 1.0f);
	const float maxDistance = (upperLength + lowerLength) * reachRatio;

	// 肩から手首までが上腕と前腕の長さの差より短いと、腕を完全に折りたたんでも届かず、三角形が作れない。
	// 上限が下限を下回る極端な割合では、三角形が作れる下限を優先する。
	const float minDistance = std::fabs(upperLength - lowerLength);

	//割合が極端に小さいと、上限が下限を下回ることがあるのでmaxでclampの動作を保障
	const float solvedDistance = std::clamp(targetDistance, minDistance, (std::max)(minDistance, maxDistance));

	// 割合が0で上腕と前腕が同じ長さだと、腕を折りたたみ切った手首の位置が肩に重なる。
	// 肩から手首までの距離が0では、余弦定理の分母が0になって肘の位置が定まらないため、解けない扱いにする。
	// 届いたかの判定より前で返し、結果を初期化したままの状態に保つ。
	if (solvedDistance <= MathUtility::ZeroEpsilon)
	{
		return false;
	}

	//目標まで届いているかを判定
	result.isClamped = std::fabs(solvedDistance - targetDistance) > MathUtility::ZeroEpsilon;

	//手首を置く位置を決定 (肩から目標への向きに、収めた距離だけ進んだ点
	const Vector3 solvedWrist = shoulder + targetDirection * solvedDistance;

	// アニメーションの上腕から肩から目標の向きの成分を除くと、肘がその線からどちら側へ出ているかが残る
	// 新しい肘も同じ側へ出せば、肘が反対側へ折れず、アニメーションに近い曲げ方になる。
	Vector3 bendDirection = upperBone - targetDirection * upperBone.Dot(targetDirection);
	if (bendDirection.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		// 肘がちょうど肩kから目標の線上にあると、出ている側が分からない。
		// その場合は、アニメーションの上腕と前腕が作る面の中で、線に垂直な向きへ曲げる。
		// 面の法線（上腕×前腕）と線の向きのCross積は、面の中にあって線に垂直なベクトルになる。
		const Vector3 armPlaneNormal = upperBone.Cross(lowerBone);
		bendDirection = armPlaneNormal.Cross(targetDirection);
		// 腕がまっすぐ伸びたまま目標と一直線に並ぶと面も定まらず、どちらへ曲げるべきか判断できない。
		if (bendDirection.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			return false;
		}
	}
	// 後で肘までの横方向の距離を掛けて位置にするため、長さ1にそろえる。
	bendDirection.Normalize();

	// 余弦定理：肩から肘までをL1、肘から手首までをL2、肩から手首までをdとすると、
	// 肘から「肩から手首」の線へ下ろした垂線の足は、肩から a = (L1² - L2² + d²) / (2d) の位置にあり、
	// 線から肘までの距離は h = √(L1² - a²) になる。
	const float upperLengthSquared = upperLength * upperLength;
	const float alongDistance =
		(upperLengthSquared - lowerLength * lowerLength + solvedDistance * solvedDistance) / (2.0f * solvedDistance);
	// 腕を折りたたみ切った・伸ばし切った境目では、誤差で根号の中がわずかに負になりNaNになるため、0で止める。
	const float sideDistance = std::sqrt((std::max)(upperLengthSquared - alongDistance * alongDistance, 0.0f));

	//ひじの位置を求める
	const Vector3 solvedElbow = shoulder + targetDirection * alongDistance + bendDirection * sideDistance;

	// 肘を曲げる面の法線。上腕や前腕が正反対へ向き直るときの半回転の軸に使い、腕が面から外れて回らないようにする。
	const Vector3 bendPlaneNormal = targetDirection.Cross(bendDirection);

	// 肩を中心に上腕を回し、肘を新しい位置へ動かす。前腕と手首も子として一緒に回る。
	result.upperRotation = CreateRotationBetween(upperBone, solvedElbow - shoulder, bendPlaneNormal);

	// 上腕を回した後の手首の位置から、新しい肘を中心に前腕を回して手首を目標へ向ける。
	// 新しい肘から目標までの距離は余弦定理で前腕の長さに合わせてあるため、向きを合わせるだけで手首が目標に重なる。
	const Vector3 rotatedWrist = shoulder + Vector3::TransformNormal(wrist - shoulder, result.upperRotation);
	result.lowerRotation = CreateRotationBetween(rotatedWrist - solvedElbow, solvedWrist - solvedElbow, bendPlaneNormal);

	result.elbowPosition = solvedElbow;
	result.wristPosition = solvedWrist;
	return true;
}
