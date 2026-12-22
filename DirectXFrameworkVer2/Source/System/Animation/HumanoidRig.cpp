#include "HumanoidRig.h"
#include "SkeletalMesh.h"
#include "Property/EnumUtility.h"
#include <nlohmann/json.hpp>
#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>

/** @brief ノード名とスケルトンの階層からボーンマッピングを推測するためのルールと判定をまとめる */
namespace
{
	using Bone = HumanBone;

	/**
	 * @brief 1つのボーンの役割に対し、モデル内のどのノードを割り当てるかを判断する条件
	 * @details 例えば左前腕のルールでは、左の印があり、部位名が「lowerarm」か「forearm」と一致するノードを集め、
	 * 左上腕に割り当てたノードが見つかれば、左前腕の候補ノードのうち、左上腕ノードの子孫だけを残す。
	 */
	struct BoneRule
	{
		Bone role;					///< このルールがモデル内のノードを探す対象の役割（例：左前腕）
		char side;					///< この役割が要求する左右の印。'l' は左、'r' は右、0 は左右の印なし
		std::string_view name;		///< モデルのノード名を小文字にし、左右の印と区切り記号を除いてから照合する部位名
		std::string_view alias;		///< この役割の部位名として name と同じように扱う別名。空なら別名なし
		std::optional<Bone> parent;	///< この役割のノードを絞り込むため、祖先として最初に探すボーンの役割
	};

	// 子の役割を調べるときに割り当て済みの祖先を使えるよう、祖先の役割を先に並べる。
	// 前腕とツイストボーンが上腕の下で兄弟になるモデルに対応するため、ツイストボーンの基準は上腕にする。
	constexpr BoneRule Rules[] = {
		{Bone::Hips, 0, "hips", "pelvis", {}},
		{Bone::Spine, 0, "spine", "", Bone::Hips},
		{Bone::Chest, 0, "chest", "", Bone::Spine},
		{Bone::Neck, 0, "neck", "", Bone::Chest},
		{Bone::Head, 0, "head", "", Bone::Neck},
		{Bone::LeftShoulder, 'l', "shoulder", "clavicle", Bone::Chest},
		{Bone::LeftUpperArm, 'l', "upperarm", "arm", Bone::LeftShoulder},
		{Bone::LeftLowerArm, 'l', "lowerarm", "forearm", Bone::LeftUpperArm},
		{Bone::LeftLowerArmTwist, 'l', "lowerarmtwist", "forearmtwist", Bone::LeftUpperArm},
		{Bone::LeftHand, 'l', "hand", "wrist", Bone::LeftLowerArm},
		{Bone::RightShoulder, 'r', "shoulder", "clavicle", Bone::Chest},
		{Bone::RightUpperArm, 'r', "upperarm", "arm", Bone::RightShoulder},
		{Bone::RightLowerArm, 'r', "lowerarm", "forearm", Bone::RightUpperArm},
		{Bone::RightLowerArmTwist, 'r', "lowerarmtwist", "forearmtwist", Bone::RightUpperArm},
		{Bone::RightHand, 'r', "hand", "wrist", Bone::RightLowerArm},

		// 指は手に近い関節から並べ、前の関節の子孫に候補を絞る。
		{Bone::LeftThumbProximal, 'l', "thumb", "", Bone::LeftHand},
		{Bone::LeftThumbIntermediate, 'l', "thumb2", "", Bone::LeftThumbProximal},
		{Bone::LeftThumbDistal, 'l', "thumb3", "", Bone::LeftThumbIntermediate},
		{Bone::LeftIndexProximal, 'l', "index", "", Bone::LeftHand},
		{Bone::LeftIndexIntermediate, 'l', "index2", "", Bone::LeftIndexProximal},
		{Bone::LeftIndexDistal, 'l', "index3", "", Bone::LeftIndexIntermediate},
		{Bone::LeftMiddleProximal, 'l', "middle", "", Bone::LeftHand},
		{Bone::LeftMiddleIntermediate, 'l', "middle2", "", Bone::LeftMiddleProximal},
		{Bone::LeftMiddleDistal, 'l', "middle3", "", Bone::LeftMiddleIntermediate},
		{Bone::LeftRingProximal, 'l', "ring", "", Bone::LeftHand},
		{Bone::LeftRingIntermediate, 'l', "ring2", "", Bone::LeftRingProximal},
		{Bone::LeftRingDistal, 'l', "ring3", "", Bone::LeftRingIntermediate},
		{Bone::LeftLittleProximal, 'l', "pinky", "little", Bone::LeftHand},
		{Bone::LeftLittleIntermediate, 'l', "pinky2", "little2", Bone::LeftLittleProximal},
		{Bone::LeftLittleDistal, 'l', "pinky3", "little3", Bone::LeftLittleIntermediate},
		{Bone::RightThumbProximal, 'r', "thumb", "", Bone::RightHand},
		{Bone::RightThumbIntermediate, 'r', "thumb2", "", Bone::RightThumbProximal},
		{Bone::RightThumbDistal, 'r', "thumb3", "", Bone::RightThumbIntermediate},
		{Bone::RightIndexProximal, 'r', "index", "", Bone::RightHand},
		{Bone::RightIndexIntermediate, 'r', "index2", "", Bone::RightIndexProximal},
		{Bone::RightIndexDistal, 'r', "index3", "", Bone::RightIndexIntermediate},
		{Bone::RightMiddleProximal, 'r', "middle", "", Bone::RightHand},
		{Bone::RightMiddleIntermediate, 'r', "middle2", "", Bone::RightMiddleProximal},
		{Bone::RightMiddleDistal, 'r', "middle3", "", Bone::RightMiddleIntermediate},
		{Bone::RightRingProximal, 'r', "ring", "", Bone::RightHand},
		{Bone::RightRingIntermediate, 'r', "ring2", "", Bone::RightRingProximal},
		{Bone::RightRingDistal, 'r', "ring3", "", Bone::RightRingIntermediate},
		{Bone::RightLittleProximal, 'r', "pinky", "little", Bone::RightHand},
		{Bone::RightLittleIntermediate, 'r', "pinky2", "little2", Bone::RightLittleProximal},
		{Bone::RightLittleDistal, 'r', "pinky3", "little3", Bone::RightLittleIntermediate},

		{Bone::LeftUpperLeg, 'l', "upperleg", "thigh", Bone::Hips},
		{Bone::LeftLowerLeg, 'l', "lowerleg", "shin", Bone::LeftUpperLeg},
		{Bone::LeftFoot, 'l', "foot", "ankle", Bone::LeftLowerLeg},
		{Bone::RightUpperLeg, 'r', "upperleg", "thigh", Bone::Hips},
		{Bone::RightLowerLeg, 'r', "lowerleg", "shin", Bone::RightUpperLeg},
		{Bone::RightFoot, 'r', "foot", "ankle", Bone::RightLowerLeg},
	};

	/**
	 * @brief モデルのノード名から左右の印を取り除き、印が示す側を返す
	 * @param name 小文字に変換済みのノード名のコピー。見つけた左右の印をこの文字列から削る
	 * @return 左なら 'l'、右なら 'r'、対応する印が見つからなければ 0
	 * @details
	 * - ノード名の先頭と末尾から left・right を探し、見つかればその単語を取り除いて左右を返す。
	 * - それでも三つからなった場合は末尾が .l・_l・.r・_r なら、その接尾辞を取り除いて左右を返す。
	 * - ノード名に対応する印がなければ 0 を返す。
	 */
	char ExtractSide(std::string& name)
	{
		//ボーン名の先頭または末尾にある left・`right` を削除し、左右の識別情報として 'l' または 'r' を返す
		for (const std::string_view word : {"left", "right"})
		{
			if (name.starts_with(word)) { name.erase(0, word.size()); return word.front(); }
			if (name.ends_with(word)) { name.erase(name.size() - word.size()); return word.front(); }
		}

		//name が2文字以上あり、末尾が .l、_l、.r、_r のいずれかであるかを判定
		if ((name.ends_with(".l") || name.ends_with("_l") ||
			name.ends_with(".r") || name.ends_with("_r")))
		{
			// forearm.l のような名前では、部位名の比較に使う forearm を残すため、区切り記号も一緒に削る。
			const char side = name.back();
			name.resize(name.size() - 2);
			return side;
		}
		// 左右の印がない名前は、頭や首など左右の指定がない役割の候補になる。
		return 0;
	}

	/**
	 * @brief 対象の役割に割り当てる候補ノードが、期待する祖先の子孫かを判定する
	 * @param mesh 候補ノードと祖先ノードを含むモデル
	 * @param node 対象の役割に割り当てる候補のノード番号
	 * @param parent 祖先の役割に割り当て済みのノード番号。基準となる祖先が未特定なら -1
	 * @return 候補ノードが parent の子孫である場合、または parent が未特定の場合に true
	 * @details
	 * - 祖先の役割に対応するノードが未特定なら、候補ノードを残す。
	 * - 候補ノードの直上から親を順にたどり、途中に parent があるかを調べる。
	 */
	bool MatchesBranch(const SkeletalMesh& mesh, int node, int parent)
	{
		// 絞り込みの基準になる祖先ノードが未特定なら、ノード名が一致した候補をそのまま残す。
		if (parent < 0) return true;
		// 候補ノードと基準の祖先ノードの間に、ほかのノードが挟まるモデルにも対応する。
		for (int index = mesh.GetParentNodeIndex(node); index >= 0; index = mesh.GetParentNodeIndex(index))
		{
			if (index == parent) return true;
		}
		return false;
	}
}

const std::string* HumanoidRig::FindNodeName(HumanBone bone) const
{
	// 呼び出し元が未割り当てを判別できるよう、ボーンマッピングに登録がない役割には nullptr を返す。
	const auto it = mNodeNames.find(bone);
	return it == mNodeNames.end() ? nullptr : &it->second;
}

/**
 * @details
 * - ボーンマッピングに役割が未登録なら、ノードを検索せずに -1 を返す
 * - 登録された名前を使って対象モデルのノード番号を調べる
 */
int HumanoidRig::FindNodeIndex(const SkeletalMesh& mesh, HumanBone bone) const
{
	const std::string* name = FindNodeName(bone);
	if (!name) return -1;
	return mesh.FindNodeIndex(*name);
}

void HumanoidRig::SetNodeName(HumanBone bone, std::string nodeName)
{
	// 空のノード名は割り当てを解除する指定として扱い、ボーンマッピングには空の割り当てを残さない。
	if (nodeName.empty()) ClearNodeName(bone);
	else mNodeNames[bone] = std::move(nodeName);
}

void HumanoidRig::ClearNodeName(HumanBone bone)
{
	// 解除した役割が .rig.json に書き出されないよう、ボーンマッピングから役割とノード名の組を取り除く。
	mNodeNames.erase(bone);
}

std::string HumanoidRig::MakeFilePath(const std::string& modelPath)
{
	// モデルのパスが未指定なら、ボーンマッピングのパスも未指定として空文字列を返す。
	if (modelPath.empty()) return {};
	return std::filesystem::path(modelPath).replace_extension(".rig.json").generic_string();
}

/**
 * @details
 * - モデルの全ノードを調べ、左右の印と部位名がルールに合うノードを、その役割に割り当てる候補として集める。
 * - 役割ごとにルールの親をたどり、割り当て済みの祖先ノードが見つかった場合は、その子孫に候補を絞る。
 * - 候補が1つに絞れ、元のノード名もモデル内で一意なら、その役割に元のノード名を登録する。
 */
HumanoidRig HumanoidRig::Guess(const SkeletalMesh& mesh)
{
	std::map<Bone, std::vector<int>> candidates;
	std::map<std::string, int> nameCounts;
	for (int node = 0; node < mesh.GetNodeCount(); ++node)
	{
		std::string name = mesh.GetNodeName(node);
		// 登録に使う元のノード名がモデル内で重複していないか、名前の加工前に出現数を数える。
		++nameCounts[name];
		std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		// .l や _r の区切り記号は左右の判定に必要なため、部位名から区切り記号を消す前に左右を取り出す。
		const char side = ExtractSide(name);

		//erase_if は指定した条件を満たす要素をコンテナから蹴ぅ
		std::erase_if(name, [](char c) { return c == '_' || c == '.' || c == '-'; });

		if (name.empty()) continue;
		for (const BoneRule& rule : Rules)
		{

			//左右が一致し、部位名が name か alias のどちらかに一致するかを確認
			if (side == rule.side && (name == rule.name || name == rule.alias))
			{
				//条件に合えば、その役割の候補リストに今のノードの番号を追加
				candidates[rule.role].push_back(node);
			}
		}
	}
	HumanoidRig result;

	// 祖先側の役割から順に調べ、担当するノードを一意に特定できた役割をボーンマッピングに登録する。
	for (const BoneRule& rule : Rules)
	{
		// 直接の親に当たる役割が未割り当てでも候補を絞れるよう、登録済みの祖先の役割を近い順に探す。
		int parent = -1;

		for (std::optional<Bone> role = rule.parent; role; role = Rules[static_cast<int>(*role)].parent)
		{
			if (const std::string* name = result.FindNodeName(*role))
			{
				parent = mesh.FindNodeIndex(*name);
				break;
			}
		}
		std::vector<int>& nodes = candidates[rule.role];
		std::erase_if(nodes, [&](int node) { return !MatchesBranch(mesh, node, parent); });

		// 候補ノードが複数残る場合にどれかを任意に選ばないよう、1つに確定した役割だけ登録に進む。
		if (nodes.size() != 1) continue;
		const std::string& name = mesh.GetNodeName(nodes.front());

		// ボーンマッピングはノード名を保存するため、モデル内の別のノードにも同じ名前があれば登録を見送る。
		if (nameCounts.at(name) == 1) result.SetNodeName(rule.role, name);
	}
	return result;
}

/**
 * @details
 * - .rig.json を開き、版番号と割り当ての配列を確認する。対応する形式でなければ false を返す。
 * - 各行の役割番号とノード名を検証し、役割が重複していなければ読み込み用のボーンマッピングに登録する。
 * - すべての行を読み込んだら、このオブジェクトが保持するボーンマッピングを置き換える。
 */
bool HumanoidRig::Load(const std::string& filePath)
{
	std::ifstream input(filePath);
	if (!input) return false;
	try
	{
		const nlohmann::json root = nlohmann::json::parse(input);
		const nlohmann::json& version = root.at("Version");
		const nlohmann::json& rows = root.at("Bones");
		if (!version.is_number_integer() || version != 1 || !rows.is_array()) return false;
		// 途中の行が不正でも使用中のボーンマッピングに影響しないよう、ファイルの割り当ては別のボーンマッピングに読み込む。
		HumanoidRig loaded;
		for (const nlohmann::json& row : rows)
		{
			const nlohmann::json& role = row.at("Role");
			const nlohmann::json& name = row.at("NodeName");
			if (!role.is_number_integer() || !name.is_string() || name.get_ref<const std::string&>().empty()) return false;
			// 上限の役割を手書きすると役割を足したときに直し忘れるため、HumanBone に定義された番号かどうかで判定する。
			const std::optional<Bone> bone = EnumUtility::TryFromSavedValue<Bone>(role.get<long long>());
			if (!bone) return false;
			// 同じ役割を表す行が複数あると、どのノード名を採用すべきか決められないため読み込みを中止する。
			if (loaded.FindNodeName(*bone)) return false;
			loaded.SetNodeName(*bone, name.get<std::string>());
		}
		mNodeNames.swap(loaded.mNodeNames);
		return true;
	}
	catch (const nlohmann::json::exception&)
	{
		return false;
	}
}

/**
 * @details
 * - このボーンマッピングに登録済みの役割番号とノード名を JSON に変換する。
 * - 保存先と同じフォルダーにある一時ファイルに JSON を書き出す。
 * - 書き込みが完了したら保存先を差し替える。失敗したら一時ファイルを削除して false を返す。
 */
bool HumanoidRig::Save(const std::string& filePath) const
{
	if (filePath.empty()) return false;
	nlohmann::json rows = nlohmann::json::array();
	for (const auto& [role, name] : mNodeNames)
		rows.push_back({{"Role", static_cast<int>(role)}, {"NodeName", name}});
	const nlohmann::json root = {{"Version", 1}, {"Bones", std::move(rows)}};
	// ノード名を JSON に変換できない場合に備えて、ファイルを作る前に JSON 全体を文字列にする。
	std::string contents;
	try { contents = root.dump(4); }
	catch (const nlohmann::json::exception&) { return false; }

	// 書き込み途中の失敗で既存のボーンマッピングを失わないよう、保存先と同じフォルダーに一時ファイルを作る。
	const std::filesystem::path target(filePath);
	const std::filesystem::path directory = target.has_parent_path() ? target.parent_path() : std::filesystem::path(".");
	wchar_t temporary[MAX_PATH]{};
	if (!GetTempFileNameW(directory.c_str(), L"rig", 0, temporary)) return false;
	std::ofstream output{std::filesystem::path(temporary)};
	output << contents << '\n';
	output.close();
	// 一時ファイルを閉じるまでの書き込みが成功した場合だけ、保存先のボーンマッピングを差し替える。
	if (output && MoveFileExW(temporary, target.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
	DeleteFileW(temporary);
	return false;
}
