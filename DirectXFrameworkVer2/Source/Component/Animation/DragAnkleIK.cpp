#include "DragAnkleIK.h"
#include "LimbIK.h"
#include "SkeletalMesh.h"
#include "System/Animation/HumanoidRig.h"
#include "System/Animation/LimbIKSolver.h"

DragAnkleIK::DragAnkleIK(GameObject* owner)
	: Component(owner)
{
	RegisterGameObjectProperty("Warden", "足首をつかむ敵", mWarden);
}

/**
 * @details
 * - 敵の左腕のIKから補正後の手先を取得し、未評価ならクリップの姿勢を保つ
 * - 女性のリグから右脚の各関節を取得し、割り当てが不足していればクリップの姿勢を保つ
 * - 敵の手のひらを目標に股関節と膝を曲げる
 */
void DragAnkleIK::ModifyPose(PoseModifierContext& context)
{
	GameObject* warden = mWarden.Get();
	if (!warden || !warden->IsActive() || !context.rig) return;
	const LimbIK* arm = LimbIK::Find(*warden, LimbRole::LeftArm);
	DirectX::SimpleMath::Matrix hand;
	if (!arm || !arm->TryGetEffectorWorldMatrix(hand)) return;

	// 腕と同じ2関節の構造なので、肩・肘・手首に股関節・膝・足首を対応させる。
	const SkeletalMesh& mesh = context.mesh;
	const LimbIKSolver::ArmNodes leg{
		context.rig->FindNodeIndex(mesh, HumanBone::RightUpperLeg),
		context.rig->FindNodeIndex(mesh, HumanBone::RightLowerLeg),
		context.rig->FindNodeIndex(mesh, HumanBone::RightFoot)
	};
	if (leg.upper < 0 || leg.lower < 0 || leg.hand < 0) return;
	// 敵の手先の基準点から手のひらまでの高さを引き、足首の中心を握る位置に合わせる。
	const DirectX::SimpleMath::Vector3 palm = hand.Translation() - DirectX::SimpleMath::Vector3::UnitY * 1.6f;
	// 2人のモデルの単位が異なるため、手の位置と脚の関節をワールド座標で照合する。
	// 歩行中に脚を伸ばし切って膝の向きが反転しないよう、脚の長さの99%まで伸ばす。
	LimbIKSolver::Apply(mesh, mesh.GetGlobalInverse() * context.modelToWorld, context.nodePose, leg, palm, nullptr, 0.99f);
}
