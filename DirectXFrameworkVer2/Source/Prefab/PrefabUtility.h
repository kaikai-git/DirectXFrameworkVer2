#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class GameObject;

namespace PrefabUtility
{
	/** @brief 一覧で表示する名前と、ファイルやシーンから参照する保存用IDをまとめる */
	struct PrefabListEntry
	{
		std::string id;
		std::string displayName;

		const std::string& GetLabel() const { return displayName.empty() ? id : displayName; }
	};

	/**
	 * @brief パスの逸脱や文字化けを防ぐため、プレハブ名に使える文字を検証する
	 * @param name 拡張子を除いたプレハブ名
	 * @return 半角英数字・_・-のみで構成されていればtrue
	 */
	bool IsValidPrefabName(const std::string& name);

	/**
	 * @brief JSON内の文字列値を完全一致する対応表に従って再帰的に置き換える
	 * @param json 置き換え対象のJSON
	 * @param replaceMap 元の文字列と置き換え先の対応表
	 */
	void ReplaceStringsInJson(nlohmann::json& json, const std::unordered_map<std::string, std::string>& replaceMap);

	/**
	 * @brief LocalIdとシーンUUIDの対応表を使い、階層内の参照を保って生成する
	 * @param prefabJson ルートを先頭に置いたプレハブJSON
	 * @param localToScene LocalIdから生成先UUIDへの対応表
	 * @param prefabName 元になったプレハブ名
	 * @return 生成したルート。不正なJSONならnullptr
	 */
	GameObject* InstantiateWithUUIDMap(const nlohmann::json& prefabJson, const std::unordered_map<std::string, std::string>& localToScene, const std::string& prefabName);

	/**
	 * @brief ルート以下を保存形式へ変換し、階層外への参照を除く
	 * @param root 保存する階層のルート
	 * @return ルートを先頭にしたプレハブJSON。rootが無ければ空のJSON
	 */
	nlohmann::json BuildPrefabJson(GameObject* root);

	/**
	 * @brief 各LocalIdへ新しいUUIDを割り当ててプレハブを生成する
	 * @param prefabJson プレハブJSON
	 * @param prefabName 元になったプレハブ名
	 * @return 生成したルート。不正なJSONならnullptr
	 */
	GameObject* InstantiatePrefabJson(const nlohmann::json& prefabJson, const std::string& prefabName);

	/**
	 * @brief 保存元の階層をプレハブのインスタンスとして紐付ける
	 * @param root 紐付ける階層のルート
	 * @param name プレハブ名
	 */
	void LinkToPrefab(GameObject* root, const std::string& name);

	/**
	 * @brief JSONを作らずに保存階層へ入れ子プレハブが含まれるか調べる
	 * @param root 保存する階層のルート
	 * @return 祖先またはルート以外の子孫にPrefabInstanceが無ければtrue
	 */
	bool CanSaveAsPrefab(GameObject* root);

	/**
	 * @brief Edit中にインスタンスを置き換え、ルートの設定と既存UUIDを引き継ぐ
	 * @param instanceRoot 更新するインスタンスのルート
	 * @param prefabJson 反映するプレハブJSON
	 * @return 新しいルート。更新できない場合はnullptr
	 */
	GameObject* UpdateInstanceFromJson(GameObject* instanceRoot, const nlohmann::json& prefabJson);

	/**
	 * @brief 現在のシーンにある同名プレハブのインスタンスを探す
	 * @param prefabName 対象のプレハブ名
	 * @return 破棄予定ではないインスタンスのルート一覧
	 */
	std::vector<GameObject*> FindInstances(const std::string& prefabName);

	/**
	 * @brief 自分から祖先へたどり、所属する最も近いインスタンスのルートを探す
	 * @param object 調べるGameObject
	 * @return 所属するルート。無ければnullptr
	 */
	GameObject* FindInstanceRoot(GameObject* object);

	/**
	 * @brief 同名プレハブの全インスタンスをJSONの内容に置き換える
	 * @param prefabName 対象のプレハブ名
	 * @param prefabJson 反映するプレハブJSON
	 * @return 更新後のルート一覧
	 */
	std::vector<GameObject*> UpdateAllInstancesFromJson(const std::string& prefabName, const nlohmann::json& prefabJson);

	/**
	 * @brief インスタンスに記録された名前のプレハブファイルから更新する
	 * @param instanceRoot 更新するインスタンスのルート
	 * @return 更新後のルート。更新できない場合はnullptr
	 */
	GameObject* UpdateInstance(GameObject* instanceRoot);

	/**
	 * @brief 保存済みプレハブの全インスタンスをファイルの内容に置き換える
	 * @param prefabName 対象のプレハブ名
	 * @return 更新後のルート一覧
	 */
	std::vector<GameObject*> UpdateAllInstances(const std::string& prefabName);

	/**
	 * @brief プレハブJSONをJson/Prefabsへ保存する
	 * @param root 保存する階層のルート
	 * @param name 拡張子を除いた保存用ID
	 * @param displayName GUIの表示名。省略時は保存先の値を引き継ぎ、空文字列なら解除する
	 * @return 保存に成功した場合true
	 */
	bool SavePrefab(GameObject* root, const std::string& name,
		const std::optional<std::string>& displayName = std::nullopt);

	/**
	 * @brief 有効な名前のプレハブファイルが保存先に存在するか調べる
	 * @param name 拡張子を除いたプレハブ名
	 * @return 通常ファイルとして存在すればtrue
	 */
	bool PrefabFileExists(const std::string& name);

	/**
	 * @brief ルートからPrefabInstanceだけを外し、GameObjectを残す
	 * @param root 紐付けを解除するルート
	 */
	void UnlinkFromPrefab(GameObject* root);

	/**
	 * @brief プレハブファイルを削除し、現在のシーンにある同名インスタンスの紐付けを外す
	 * @param name 拡張子を除いたプレハブ名
	 * @return Edit中にファイル削除と紐付け解除ができた場合true
	 */
	bool DeletePrefab(const std::string& name);

	/**
	 * @brief Json/Prefabsからプレハブを読み、現在のシーンへ生成する
	 * @param name 拡張子を除いたプレハブ名
	 * @return 生成したルート。読込や生成に失敗した場合nullptr
	 */
	GameObject* InstantiatePrefab(const std::string& name);

	/**
	 * @brief 保存済みプレハブの拡張子を除いた名前を取得する
	 * @return 名前を昇順に並べた一覧
	 */
	std::vector<std::string> GetPrefabNames();

	/**
	 * @brief 一覧の再読込時に各ファイルの表示名を読み取る
	 * @return 保存用ID順の一覧。表示名が未設定の項目も含む
	 */
	std::vector<PrefabListEntry> GetPrefabEntries();
}
