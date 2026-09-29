#pragma once
#include "PrefabTypes.h"

/** @brief Sceneを操作せずPrefabファイルの形式とAtomic入出力を担当する */
class PrefabSerializer
{
public:
	/** @brief AssetのID・Hierarchy・基本形式を実体生成前に確認する @param asset 検証データ @param path 表示用パス @return 検証結果 */
	static PrefabResult Validate(const nlohmann::json& asset, const std::string& path);
	/** @brief JSONを読み込み形式エラーを対象情報とともに返す @param path Assetパス @param asset 読込先 @return 読込結果 */
	static PrefabResult Load(const std::string& path, nlohmann::json& asset);
	/** @brief 一時ファイル検証後に置換し保存失敗で元Assetを壊さない @param path 保存先 @param asset 完全データ @return 保存結果 */
	static PrefabResult SaveAtomic(const std::string& path, const nlohmann::json& asset);
};
