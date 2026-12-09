#pragma once

#include <map>
#include <memory>
#include <string>

class SkeletalMesh;

/** @brief 「頭」「左前腕」など、人型モデルのボーンが担当する役割
 * @details .rig.json は各役割を数値で記録するため、既存の番号は固定する。
 */
enum class HumanBone
{
	Hips = 0, Spine = 1, Chest = 2, Neck = 3, Head = 4,
	LeftShoulder = 5, LeftUpperArm = 6, LeftLowerArm = 7, LeftLowerArmTwist = 8, LeftHand = 9,
	RightShoulder = 10, RightUpperArm = 11, RightLowerArm = 12, RightLowerArmTwist = 13, RightHand = 14,
};

/** @brief 1つの人型モデルについて、ボーンの役割とモデル内のノード名を対応付ける
 * @details 例えば Warden では、左前腕を表す HumanBone::LeftLowerArm に「forearm.L」を登録する。
 */
class HumanoidRig
{
public:
	/**
	 * @brief 指定したボーンの役割に、このボーンマッピングが登録しているノード名を取得する
	 * @param bone モデル内のノード名を知りたい役割
	 * @return ボーンマッピングが保持するノード名へのポインタ。役割が未登録なら nullptr
	 */
	const std::string* FindNodeName(HumanBone bone) const;

	/**
	 * @brief 指定した役割と、モデルのノード階層でそのボーンを表す名前を対応付ける
	 * @param bone 左前腕など、ボーンに割り当てる役割。登録済みならこの役割に対応する名前を置き換える
	 * @param nodeName そのボーンを表すノードの元の名前（例：forearm.L）。空文字列を渡すと bone の登録を解除する
	 */
	void SetNodeName(HumanBone bone, std::string nodeName);

	/**
	 * @brief このボーンマッピングから、指定したボーンの役割とノード名の組を取り除く
	 * @param bone 登録を解除する役割
	 */
	void ClearNodeName(HumanBone bone);

	/**
	 * @brief .rig.json に記録された役割とノード名の組で、このボーンマッピングを置き換える
	 * @param filePath 読み込む .rig.json のパス
	 * @return 全件を読み込めたら true。失敗したら false を返し、呼び出し前のボーンマッピングを保つ
	 */
	bool Load(const std::string& filePath);
	/**
	 * @brief このボーンマッピングに登録されている役割とノード名の組を .rig.json に保存する
	 * @param filePath 書き出す .rig.json のパス
	 * @return 指定したファイルへの保存に成功したら true
	 */
	bool Save(const std::string& filePath) const;
	/**
	 * @brief モデルの拡張子を .rig.json に置き換え、ボーンマッピングのパスを求める
	 * @param modelPath モデルファイルのパス（例：assets/Captive.fbx）
	 * @return モデルと同じフォルダーのパス（例：assets/Captive.rig.json）。modelPath が空なら空文字列
	 */
	static std::string MakeFilePath(const std::string& modelPath);
	/**
	 * @brief モデル内のどのノードが頭や前腕などの役割を担当するか、ノード名と親子関係から推測する
	 * @param mesh ノード名とノード同士の親子関係を調べるスケルタルモデル
	 * @return 担当するノードを1つに絞れた役割と、そのノードの元の名前を登録したボーンマッピング
	 */
	static HumanoidRig Guess(const SkeletalMesh& mesh);
	/** @return このボーンマッピングに登録したボーンの役割とノード名の組 */
	const std::map<HumanBone, std::string>& GetAssignments() const { return mNodeNames; }

private:
	std::map<HumanBone, std::string> mNodeNames;	///< ボーンの役割ごとに登録したモデル内の元のノード名
};

/** @brief モデルに対応する .rig.json を確認した結果 */
enum class HumanoidRigFileStatus
{
	Missing,	///< ファイルがなく、モデルから得た推測候補を表示する
	Loaded,		///< ファイルの役割とノード名の組を読み込んだ
	Failed,		///< ファイルを読み込めず、モデルから得た推測候補を表示する
};

/** @brief モデルを使う Animator と Inspector が共有するボーンマッピングと読み込み結果 */
struct HumanoidRigAsset
{
	std::string filePath;						///< モデルの横に置く .rig.json のパス
	HumanoidRigFileStatus status;				///< ボーンマッピングファイルの読み込み結果
	std::shared_ptr<const HumanoidRig> rig;		///< モデルから引ける保存済みの割り当て、または Inspector に出す推測候補
	std::map<HumanBone, std::string> unresolvedNodes;	///< 保存済みの役割のうち、モデル内で一意に特定できなかったノード名
};
