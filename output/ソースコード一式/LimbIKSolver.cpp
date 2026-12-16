#include "LimbIKSolver.h"
#include "SkeletalMesh.h"
#include "TwoBoneIK.h"

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief nodeがancestor自身か、その子孫かを親をたどって調べる
	 * @param mesh 階層を持つモデル
	 * @param ancestor 祖先の候補
	 * @param node 調べるノード
	 * @return ancestorの部分木に含まれる場合はtrue
	 */
	bool IsInSubtree(const SkeletalMesh& mesh, int ancestor, int node)
	{
		for (int current = node; current >= 0; current = mesh.GetParentNodeIndex(current))
		{
			if (current == ancestor)
			{
				return true;
			}
		}
		return false;
	}
}

/**
 * @details
 * - 前腕の子孫への二重回転を除き、各関節をワールド空間へ移して腕の回転を解く。
 * - 肩から順に回して手首を目標へ近づけ、ツイストボーンに前腕の回転を伝える。
 * - 手を元の向きへ戻すか、指定された向きへ回す。
 */
void LimbIKSolver::Apply(const SkeletalMesh& mesh, const Matrix& rootToWorld, std::vector<Matrix>& nodePose,
	const ArmNodes& arm, const Vector3& target, const Quaternion* rotation, float maxReachRatio)
{
	if (arm.upper < 0 || arm.lower < 0 || arm.hand < 0) return;

	int followerIndex = arm.twist;
	// 前腕の子孫には回転が親から伝わるため、二重に回さない。
	if (followerIndex >= 0 && IsInSubtree(mesh, arm.lower, followerIndex)) followerIndex = -1;

	// ワールド空間で求めた回転を後からボーン行列へ掛けるため、ルート空間へ戻す行列も用意する。
	const Matrix worldToRoot = rootToWorld.Invert();
	// 各ノードのボーン行列の平行移動成分は、そのノードの付け根の位置になる。
	const Vector3 shoulder = (nodePose[arm.upper] * rootToWorld).Translation();
	const Vector3 elbow = (nodePose[arm.lower] * rootToWorld).Translation();
	const Vector3 wrist = (nodePose[arm.hand] * rootToWorld).Translation();

	TwoBoneIKResult solved;
	if (!SolveTwoBoneIK(shoulder, elbow, wrist, target, maxReachRatio, solved))
	{
		return;
	}

	// IKの回転はワールド空間で求めてあるため、関節の位置を中心に回すワールドの変換を作り、
	// 「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直して、ボーン行列へ後から掛ける
	const auto rotateSubtree = [&](int nodeIndex, const Vector3& pivot, const Matrix& rotation)
		{
			// 関節を中心に回すため、関節を原点へ移してから回転し、元の位置へ戻す。
			const Matrix worldTransform = Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);
			mesh.TransformNodeSubtree(nodeIndex, rootToWorld * worldTransform * worldToRoot, nodePose);
		};

	// 肩を中心に上腕から先を回し、肘を新しい位置へ動かす。前腕・手・前腕と一緒に動くボーンも子孫として一緒に回る。
	rotateSubtree(arm.upper, shoulder, solved.upperRotation);

	// 新しい肘を中心に前腕から先を回し、手首を目標へ合わせる。
	rotateSubtree(arm.lower, solved.elbowPosition, solved.lowerRotation);
	// forearm_twist.Lのようなボーンは上腕の子で前腕の子ではないため、前腕の回転が伝わらない。
	// 前腕と同じ回転を掛けないと、そのボーンに付いた前腕のスキンがアニメーションの位置に残り、肘のあたりでメッシュが裂ける。
	if (followerIndex >= 0)
	{
		rotateSubtree(followerIndex, solved.elbowPosition, solved.lowerRotation);
	}

	// 手から先にも上腕と前腕の回転がそのまま伝わり、upperRotation * lowerRotation だけ傾いている。
	// 掌を家具の面に平らに付けたままにするため、手首を中心に逆の回転を掛け、アニメーションでのワールドの向きへ戻す。
	// 回転行列の逆行列は転置行列と等しいため、Invertより誤差の少ない転置を使う。
	const Matrix armRotation = solved.upperRotation * solved.lowerRotation;
	Matrix handCorrection = armRotation.Transpose();
	if (rotation)
	{
		Matrix handToWorld = nodePose[arm.hand] * rootToWorld;
		Vector3 scale;
		Vector3 position;
		Quaternion current;
		// モデルのスケールを取り除き、回転だけを目標のワールド回転に合わせる。
		if (handToWorld.Decompose(scale, current, position))
		{
			handCorrection = Matrix::CreateFromQuaternion(current).Transpose() * Matrix::CreateFromQuaternion(*rotation);
		}
	}
	rotateSubtree(arm.hand, solved.wristPosition, handCorrection);
}
