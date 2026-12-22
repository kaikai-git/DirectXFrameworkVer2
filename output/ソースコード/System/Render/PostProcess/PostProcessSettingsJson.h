#pragma once

#include <SimpleMath.h>
#include <nlohmann/json.hpp>

namespace PostProcessSettingsJson
{
	/**
	 * @brief エフェクト固有設定のJSONを取得する
	 * @param root ポストプロセス設定のJSON
	 * @param sectionName エフェクト固有設定のキー
	 * @return 固有設定のJSON。旧形式の場合はルート直下に設定が並ぶためrootを返す
	 */
	inline const nlohmann::json& FindSection(const nlohmann::json& root, const char* sectionName)
	{
		const bool hasSection = root.contains(sectionName) && root[sectionName].is_object();
		return hasSection ? root[sectionName] : root;
	}

	/**
	 * @brief RGB配列の設定を読み込む
	 * @param section 読込元のJSON
	 * @param key 色のキー
	 * @param color 読込先。キーが無い場合や配列でない場合は現在値を保つ
	 */
	inline void ReadColor(const nlohmann::json& section, const char* key, DirectX::SimpleMath::Vector3& color)
	{
		if (section.contains(key) && section[key].is_array() && section[key].size() >= 3)
		{
			const nlohmann::json& values = section[key];
			color = { values[0].get<float>(), values[1].get<float>(), values[2].get<float>() };
		}
	}
}
