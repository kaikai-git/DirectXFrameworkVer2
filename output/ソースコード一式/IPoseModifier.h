#pragma once

#include <SimpleMath.h>
#include <vector>

class HumanoidRig;
class SkeletalMesh;

/** @brief ポーズ補正を掛けるときに Animator が渡すモデルと計算時点の情報 */
struct PoseModifierContext
{
	std::vector<DirectX::SimpleMath::Matrix>& nodePose;	///< ノード空間からモデルのルート空間へ変換するボーン行列
	const SkeletalMesh& mesh;	///< ポーズを計算するモデル
	const HumanoidRig* rig;	///< モデルの保存済みのボーンマッピング。未設定なら nullptr
	DirectX::SimpleMath::Matrix modelToWorld;	///< 正面と配置の補正を含むモデルからワールドへの行列
	float deltaTime;	///< ポーズ計算に渡された経過時間（秒）
	bool isRuntime;	///< LateUpdateRuntime()でポーズを計算している場合は true
};

/** @brief クリップから計算したポーズに、IK などの補正を適用するインターフェース */
class IPoseModifier
{
public:
	virtual ~IPoseModifier() = default;
	/** @return 補正を掛ける順番。Animator は小さい値から掛ける */
	virtual int GetPoseModifierOrder() const = 0;
	/**
	 * @brief 計算中のポーズに、このコンポーネントの補正を適用する
	 * @param context 補正するポーズと、対応するモデルおよび配置
	 */
	virtual void ModifyPose(PoseModifierContext& context) = 0;
};

inline constexpr int LimbIKPoseModifierOrder = 100;	///< 腕の補正を掛ける順番
inline constexpr int FingerCurlPoseModifierOrder = 150;	///< 腕の IK の後に指のポーズを補正する順番
inline constexpr int LookAtIKPoseModifierOrder = 200;	///< 腕と指の補正後に首と頭を回すための順番
