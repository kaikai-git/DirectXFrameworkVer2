#pragma once

#include <SimpleMath.h>
#include <vector>

class HumanoidRig;
class SkeletalMesh;

/** @brief 姿勢補正を掛けるときに Animator が渡すモデルと評価時点の情報 */
struct PoseModifierContext
{
	std::vector<DirectX::SimpleMath::Matrix>& nodePose;	///< ノード空間からモデルのルート空間へ変換する姿勢行列
	const SkeletalMesh& mesh;	///< 姿勢を評価するモデル
	const HumanoidRig* rig;	///< モデルの保存済みの骨対応表。未設定なら nullptr
	DirectX::SimpleMath::Matrix modelToWorld;	///< 正面と配置の補正を含むモデルからワールドへの行列
	float deltaTime;	///< 姿勢評価に渡された経過時間（秒）
	bool isRuntime;	///< Play の後更新で姿勢を評価している場合は true
};

/** @brief クリップから作った骨の姿勢に、追加の補正を掛けるコンポーネントの入口 */
class IPoseModifier
{
public:
	virtual ~IPoseModifier() = default;
	/** @return 補正を掛ける順番。Animator は小さい値から掛ける */
	virtual int GetPoseModifierOrder() const = 0;
	/**
	 * @brief 評価中の骨の姿勢へ、このコンポーネントが受け持つ補正を掛ける
	 * @param context 補正する姿勢と、対応するモデルおよび配置
	 */
	virtual void ModifyPose(PoseModifierContext& context) = 0;
};

inline constexpr int LimbIKPoseModifierOrder = 100;	///< 腕の補正を掛ける順番
inline constexpr int LookAtIKPoseModifierOrder = 200;	///< 腕の補正後に首と頭を回すための順番
