#pragma once
#include <map>
#include <string>
#include <nlohmann/json.hpp>

/** @brief UIへ対象と原因を渡せるPrefab操作結果 */
struct PrefabResult
{
	bool success = true;
	std::string errorType;
	std::string prefabPath;
	std::string objectId;
	std::string componentId;
	std::string propertyKey;
	std::string message;
	explicit operator bool() const { return success; }
	/** @brief 対象情報を失わず失敗結果を構築する @param type エラー種類 @param path Assetのパス @param text 原因 @return 失敗結果 */
	static PrefabResult Failure(std::string type, std::string path, std::string text)
	{
		PrefabResult result;
		result.success = false;
		result.errorType = std::move(type);
		result.prefabPath = std::move(path);
		result.message = std::move(text);
		return result;
	}
};

/** @brief 実体がないMissing状態でもScene保存情報を維持する正本 */
struct PrefabInstanceRecord
{
	std::string prefabPath;
	std::string instanceId;
	std::string rootObjectId;
	std::map<std::string, std::string> objectUuidMap;
	nlohmann::json rootPlacement = nlohmann::json::object();
	nlohmann::json overrides = nlohmann::json::array();
	nlohmann::json invalidOverrides = nlohmann::json::array();
	std::string structureSignature;
	std::string nonReloadableDataSignature;
	std::string status = "Ready";
	bool runtimeCreated = false;
	/** @brief 接続情報を完全に保存する @return Recordの保存データ */
	nlohmann::json Serialize() const;
	/** @brief Scene保存値からRecordを復元する @param data Recordデータ @return 復元したRecord */
	static PrefabInstanceRecord Deserialize(const nlohmann::json& data);
};

/** @brief フレーム末尾に確定する編集操作の種類 */
enum class PrefabOperation { Create, Instantiate, Apply, Revert, Reload, Unpack, DestroyInstance, DeleteAsset, DeleteInvalidOverride };
