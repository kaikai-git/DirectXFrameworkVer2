#pragma once

#include <map>
#include <memory>
#include <string>

class SkeletalMesh;

/**
 * @brief IK やポーズ補正の対象をモデルのノード名に依存せず指定するため、部位と指の関節を区別する
 * @details .rig.json は各役割を数値で記録するため、番号は固定する。
 */
enum class HumanBone
{
	Hips = 0,	///< 骨盤を動かすボーン。
	Spine = 1,	///< 背骨を動かすボーン。
	Chest = 2,	///< 胸を動かすボーン。
	Neck = 3,	///< 首を動かすボーン。
	Head = 4,	///< 頭を動かすボーン。
	LeftShoulder = 5,	///< 左肩を動かすボーン。
	LeftUpperArm = 6,	///< 左上腕を動かすボーン。
	LeftLowerArm = 7,	///< 左前腕を動かすボーン。
	LeftLowerArmTwist = 8,	///< 左前腕のねじれを分散させるボーン。
	LeftHand = 9,	///< 左手を動かすボーン。
	RightShoulder = 10,	///< 右肩を動かすボーン。
	RightUpperArm = 11,	///< 右上腕を動かすボーン。
	RightLowerArm = 12,	///< 右前腕を動かすボーン。
	RightLowerArmTwist = 13,	///< 右前腕のねじれを分散させるボーン。
	RightHand = 14,	///< 右手を動かすボーン。

	LeftThumbProximal = 15,	///< 左手の親指の付け根を曲げるボーン。
	LeftThumbIntermediate = 16,	///< 左手の親指の中間を曲げるボーン。
	LeftThumbDistal = 17,	///< 左手の親指の先端を曲げるボーン。
	LeftIndexProximal = 18,	///< 左手の人差し指の付け根を曲げるボーン。
	LeftIndexIntermediate = 19,	///< 左手の人差し指の中間を曲げるボーン。
	LeftIndexDistal = 20,	///< 左手の人差し指の先端を曲げるボーン。
	LeftMiddleProximal = 21,	///< 左手の中指の付け根を曲げるボーン。
	LeftMiddleIntermediate = 22,	///< 左手の中指の中間を曲げるボーン。
	LeftMiddleDistal = 23,	///< 左手の中指の先端を曲げるボーン。
	LeftRingProximal = 24,	///< 左手の薬指の付け根を曲げるボーン。
	LeftRingIntermediate = 25,	///< 左手の薬指の中間を曲げるボーン。
	LeftRingDistal = 26,	///< 左手の薬指の先端を曲げるボーン。
	LeftLittleProximal = 27,	///< 左手の小指の付け根を曲げるボーン。
	LeftLittleIntermediate = 28,	///< 左手の小指の中間を曲げるボーン。
	LeftLittleDistal = 29,	///< 左手の小指の先端を曲げるボーン。

	RightThumbProximal = 30,	///< 右手の親指の付け根を曲げるボーン。
	RightThumbIntermediate = 31,	///< 右手の親指の中間を曲げるボーン。
	RightThumbDistal = 32,	///< 右手の親指の先端を曲げるボーン。
	RightIndexProximal = 33,	///< 右手の人差し指の付け根を曲げるボーン。
	RightIndexIntermediate = 34,	///< 右手の人差し指の中間を曲げるボーン。
	RightIndexDistal = 35,	///< 右手の人差し指の先端を曲げるボーン。
	RightMiddleProximal = 36,	///< 右手の中指の付け根を曲げるボーン。
	RightMiddleIntermediate = 37,	///< 右手の中指の中間を曲げるボーン。
	RightMiddleDistal = 38,	///< 右手の中指の先端を曲げるボーン。
	RightRingProximal = 39,	///< 右手の薬指の付け根を曲げるボーン。
	RightRingIntermediate = 40,	///< 右手の薬指の中間を曲げるボーン。
	RightRingDistal = 41,	///< 右手の薬指の先端を曲げるボーン。
	RightLittleProximal = 42,	///< 右手の小指の付け根を曲げるボーン。
	RightLittleIntermediate = 43,	///< 右手の小指の中間を曲げるボーン。
	RightLittleDistal = 44,	///< 右手の小指の先端を曲げるボーン。

	LeftUpperLeg = 45,	///< 左股関節を支点に太ももを動かすボーン。
	LeftLowerLeg = 46,	///< 左膝を支点にすねを動かすボーン。
	LeftFoot = 47,	///< 左足首を支点に足を動かすボーン。
	RightUpperLeg = 48,	///< 右股関節を支点に太ももを動かすボーン。
	RightLowerLeg = 49,	///< 右膝を支点にすねを動かすボーン。
	RightFoot = 50,	///< 右足首を支点に足を動かすボーン。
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
	 * @brief ボーンの役割からポーズ補正に使うノード番号を取得する
	 * @param mesh ポーズを計算するモデル
	 * @param bone モデル内で探すボーンの役割
	 * @return 対応するノード番号。未割り当ての場合やモデルにノードがない場合は -1
	 */
	int FindNodeIndex(const SkeletalMesh& mesh, HumanBone bone) const;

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
