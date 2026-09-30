#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <vector>

class GameObject;

namespace PrefabUtility
{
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
	 * @return 生成したルート。不正なJSONならnullptr
	 */
	GameObject* InstantiateWithUuidMap(const nlohmann::json& prefabJson, const std::unordered_map<std::string, std::string>& localToScene);

	/**
	 * @brief ルート以下を保存形式へ変換し、階層外への参照を除く
	 * @param root 保存する階層のルート
	 * @return ルートを先頭にしたプレハブJSON。rootが無ければ空のJSON
	 */
	nlohmann::json BuildPrefabJson(GameObject* root);

	/**
	 * @brief 各LocalIdへ新しいUUIDを割り当ててプレハブを生成する
	 * @param prefabJson プレハブJSON
	 * @return 生成したルート。不正なJSONならnullptr
	 */
	GameObject* InstantiatePrefabJson(const nlohmann::json& prefabJson);

	/**
	 * @brief プレハブJSONをJson/Prefabsへ保存する
	 * @param root 保存する階層のルート
	 * @param name 拡張子を除いた保存名
	 * @return 保存に成功した場合true
	 */
	bool SavePrefab(GameObject* root, const std::string& name);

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
}
