#pragma once

#include "Component.h"
#include <string>
#include <unordered_map>

/**
 * @brief プレハブの各LocalIdとシーン内UUIDの対応をルートに記録する
 *
 * Componentとして保存することで、シーン保存とPlay終了時の復元にも対応する。
 */
class PrefabInstance : public Component
{
	DECLARE_COMPONENT(PrefabInstance)

private:
	std::string mPrefabName;
	std::unordered_map<std::string, std::string> mObjectMap;

public:
	/**
	 * @brief プレハブとの対応情報を持つコンポーネントを作る
	 * @param owner 所有するGameObject
	 * @param updateOrder 更新順序
	 */
	PrefabInstance(GameObject* owner, const int& updateOrder = 100);

	const std::string& GetPrefabName() const { return mPrefabName; }
	const std::unordered_map<std::string, std::string>& GetObjectMap() const { return mObjectMap; }

	/**
	 * @brief 保存元とLocalIdからシーンUUIDへの対応をまとめて更新する
	 * @param name 保存元プレハブの名前
	 * @param map プレハブ内LocalIdからシーン内UUIDへの対応
	 */
	void SetPrefabData(const std::string& name, const std::unordered_map<std::string, std::string>& map);

	/**
	 * @brief 更新時にUUIDを再利用できるよう、LocalIdとの対応を配列として保存する
	 * @return プレハブ名と対応表を含むComponent設定
	 */
	nlohmann::json SaveComponent() override;

	/**
	 * @brief シーン読込時にプレハブ名とLocalIdの対応表を復元する
	 * @param compJson 保存されたComponent設定
	 */
	void LoadComponent(const nlohmann::json& compJson) override;

	void DebugComponent() override;
};
