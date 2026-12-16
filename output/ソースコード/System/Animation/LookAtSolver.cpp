#include "LookAtSolver.h"
#include "Physics/MathUtility.h"
#include "SkeletalMesh.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief 単位ベクトルの水平面からの高さ角を求める
	 * @param direction 単位ベクトル
	 * @return 上向きを正とする角度（ラジアン）
	 */
	float CalculateElevationAngle(const Vector3& direction)
	{
		// 誤差で1をわずかに超えるとasinが不正値を返すため、定義域へ収める。
		return std::asin(std::clamp(direction.y, -1.0f, 1.0f));
	}

	/**
	 * @brief 目標方向を、体の正面を基準とした左右・上下の可動範囲内へ収める
	 * @details
	 * - 真上・真下が目標なら、左右の基準に体の正面を使う
	 * - 左右と上下の角度を制限し、制限後の角度から向きを組み立てる
	 * @param direction 目標方向の単位ベクトル
	 * @param bodyForward 体の正面の水平な単位ベクトル
	 * @param maxYaw 左右の最大角度（ラジアン）
	 * @param maxPitch 上下の最大角度（ラジアン）
	 * @return 可動範囲内へ収めた単位ベクトル
	 */
	Vector3 ClampLookDirection(const Vector3& direction, const Vector3& bodyForward, float maxYaw, float maxPitch)
	{
		Vector3 horizontal;
		// 真上・真下の目標は左右の向きが定まらないため、体の正面方向で上下だけを向く。
		if (!MathUtility::TryGetHorizontalDirection(direction, horizontal))
		{
			horizontal = bodyForward;
		}

		// 首が真後ろまで回ると不自然なため、体の正面からの角度を制限してから方向を組み立て直す。
		const float yaw = std::clamp(MathUtility::CalculateYawAngle(bodyForward, horizontal), -maxYaw, maxYaw);
		const float pitch = std::clamp(CalculateElevationAngle(direction), -maxPitch, maxPitch);
		const Vector3 clampedHorizontal = Vector3::TransformNormal(bodyForward, Matrix::CreateRotationY(yaw));
		return clampedHorizontal * std::cos(pitch) + Vector3::Up * std::sin(pitch);
	}

	/**
	 * @brief fromをtoへ近づける回転を、左右（ヨー）と上下（ピッチ）の回転だけで求める
	 * @details
	 * - どちらかの方向が真上・真下で、左右が定まらなければ単位行列を返す
	 * - 左右を合わせた後の視線から上下の回転軸を求め、左右から上下の順に回転を合成する
	 *
	 * 2方向間の最短回転をそのまま使うと、斜め上の目標などで頭が横に傾く（ロールが生じる）。
	 * 首の動きとして自然になるよう、上方向まわりで左右を合わせてから、視線の左右軸まわりで上下を合わせる。
	 * @param from 現在の向きの単位ベクトル
	 * @param to 目標の向きの単位ベクトル
	 * @param fraction 目標までの角度のうち回す割合（0～1）
	 * @return fromへ掛けるとtoへ近づくワールド空間の回転行列
	 */
	Matrix CalculateYawPitchRotation(const Vector3& from, const Vector3& to, float fraction)
	{
		Vector3 fromHorizontal;
		Vector3 toHorizontal;
		// 真上・真下を向いていると左右の向きが定まらず、回転が暴れるため回さない。
		if (!MathUtility::TryGetHorizontalDirection(from, fromHorizontal) || !MathUtility::TryGetHorizontalDirection(to, toHorizontal))
		{
			return Matrix::Identity;
		}

		const Matrix yawRotation =
			Matrix::CreateRotationY(MathUtility::CalculateYawAngle(fromHorizontal, toHorizontal) * fraction);

		// 上方向まわりの回転は高さ角を変えないため、ヨー回転後の視線の高さ角はfromのまま。
		// 水平な視線と上方向の外積は視線の左右軸になり、その軸まわりに回すと高さ角だけが変わる。
		const Vector3 yawedHorizontal = Vector3::TransformNormal(fromHorizontal, yawRotation);
		const Vector3 pitchAxis = yawedHorizontal.Cross(Vector3::Up);
		const float pitchAngle = (CalculateElevationAngle(to) - CalculateElevationAngle(from)) * fraction;
		const Matrix pitchRotation = Matrix::CreateFromAxisAngle(pitchAxis, pitchAngle);

		// 行ベクトルへ右から掛けるため、ヨーを先に、ピッチを後に適用する順で合成する。
		return yawRotation * pitchRotation;
	}
}

/**
 * @details
 * - 体の水平な正面が定まらなければ終了する。頭のボーンの正面をバインドポーズから求める。
 * - 頭から目標への方向に可動範囲と補間率を反映し、最終的な視線を求める。
 * - 首を回した後の視線を取り直し、残りの角度を頭で合わせる。
 */
void LookAtSolver::Apply(const SkeletalMesh& mesh, const Matrix& modelToWorld, std::vector<Matrix>& nodePose,
	int headIndex, int neckIndex, const Vector3& bodyDirection, const Vector3& target, float weight, const Limits& limits)
{
	Vector3 bodyForward;
	if (!MathUtility::TryGetHorizontalDirection(bodyDirection, bodyForward))
	{
		return;
	}

	// ボーン行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 目標位置や体の正面はワールド空間で与えられるため、回転の計算はワールド空間で行う。
	const Matrix rootToWorld = mesh.GetGlobalInverse() * modelToWorld;
	const Matrix worldToRoot = rootToWorld.Invert();

	const Vector3 headLocalForward = CalculateNodeLocalForward(mesh, headIndex, bodyForward, worldToRoot);

	// 首を回すと頭の位置と向きも変わるため、各ボーンを回すたびに最新のポーズから頭の視線を取り直す。
	const auto getHeadLook = [&](Vector3& position, Vector3& direction)
		{
			const Matrix headToWorld = nodePose[headIndex] * rootToWorld;
			position = headToWorld.Translation();
			// モデルのスケールが掛かっていても向きだけを比べられるよう、単位ベクトルにそろえる。
			direction = Vector3::TransformNormal(headLocalForward, headToWorld);
			direction.Normalize();
		};

	Vector3 headPosition;
	Vector3 animatedLook;
	getHeadLook(headPosition, animatedLook);

	Vector3 toTarget = target - headPosition;
	// 目標が頭とほぼ同じ位置では、向くべき方向が定まらない。
	if (toTarget.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return;
	}
	toTarget.Normalize();

	const Vector3 clampedTarget = ClampLookDirection(
		toTarget,
		bodyForward,
		DirectX::XMConvertToRadians(limits.maxYawDegrees),
		DirectX::XMConvertToRadians(limits.maxPitchDegrees));

	// 補間率を角度に掛け、0ではアニメーション本来の視線、1では目標を正確に向く視線を最終的な向きとする。
	// 向きの切り替えを呼び出し側が補間率で滑らかにできるよう、目標方向そのものではなくこの中間の向きを使う。
	const Vector3 desiredLook = Vector3::TransformNormal(
		animatedLook,
		CalculateYawPitchRotation(animatedLook, clampedTarget, weight));

	// 首と頭の動きが自然につながるよう、首を先に回してから頭で残りの角度を合わせる。
	// 各ボーンは残りの角度のうち自分の割合だけを回し、頭が残りをすべて受け持つことで最後に視線がdesiredLookと一致する。
	/** @brief 首から頭の順に回すため、各ボーンの番号と、そのボーンで回す角度の割合をまとめる */
	struct ChainBone
	{
		int nodeIndex;	///< 回転するボーンの番号。負の値はボーンがないことを表す
		float share;	///< 残りの角度のうち、このボーンが回る割合
	};
	const ChainBone chain[] =
	{
		{ neckIndex, std::clamp(limits.neckShare, 0.0f, 1.0f) },
		{ headIndex, 1.0f },
	};
	for (const ChainBone& bone : chain)
	{
		if (bone.nodeIndex < 0 || bone.share <= 0.0f)
		{
			continue;
		}

		Vector3 currentPosition;
		Vector3 currentLook;
		getHeadLook(currentPosition, currentLook);
		const Matrix rotation = CalculateYawPitchRotation(currentLook, desiredLook, bone.share);

		// ボーンの付け根を中心に回すため、付け根を原点へ移してから回転し、元の位置へ戻す。
		const Vector3 pivot = (nodePose[bone.nodeIndex] * rootToWorld).Translation();
		const Matrix worldRotation =
			Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);

		// ボーン行列へ後から掛けられるよう、ワールド空間の回転を「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直す。
		mesh.TransformNodeSubtree(bone.nodeIndex, rootToWorld * worldRotation * worldToRoot, nodePose);
	}
}

/**
 * @details
 * - 体の正面をモデルのルート空間へ戻す
 * - バインド時のノードの逆行列を掛け、ボーンの軸がモデルごとに異なっても正面を求められるようにする
 */
Vector3 LookAtSolver::CalculateNodeLocalForward(const SkeletalMesh& mesh, int nodeIndex, const Vector3& bodyForward, const Matrix& worldToRoot)
{
	const Vector3 bodyForwardInRoot = Vector3::TransformNormal(bodyForward, worldToRoot);
	return Vector3::TransformNormal(bodyForwardInRoot, mesh.GetBindNodeMatrix(nodeIndex).Invert());
}
