#pragma once

#include "SoundTypes.h"
#include <nlohmann/json.hpp>
#include <random>
#include <string>
#include <vector>

/**
 * @brief 複数のSEを候補として持ち、その中から鳴らす処理で共通して使う関数群
 *
 * 足音のように同じ種類の音を何種類か用意し、鳴らすたびに選び分けるコンポーネントから使う。
 */
namespace SoundLabelUtility
{
	/**
	 * @brief 候補の中から、直前と違う音をランダムに選ぶ
	 * @param candidates 鳴らせる音。空であってはならない
	 * @param lastLabel 直前に鳴らした音
	 * @param random 選択に使う乱数。呼び出し側が持ち、鳴らすたびに同じものを渡す
	 * @return 選んだ音
	 */
	SELabel ChooseSoundLabel(const std::vector<SELabel>& candidates, SELabel lastLabel, std::mt19937& random);

	/**
	 * @brief コンポーネントのJSONから音の候補の一覧を読み込む
	 *
	 * SEの名前の配列を読み、存在しない名前は鳴らせないので除く。
	 * キーが無い、または配列でない場合はsoundsを変更せず、呼び出し側が入れておいた既定の候補を残す。
	 * @param componentJson コンポーネントのJSON
	 * @param key 候補を保存したキー
	 * @param sounds 読み込んだ候補の格納先
	 */
	void LoadSoundLabels(const nlohmann::json& componentJson, const std::string& key, std::vector<SELabel>& sounds);

	/**
	 * @brief 音の候補の一覧を、SEの名前の配列としてコンポーネントのJSONへ書き込む
	 * @param componentJson コンポーネントのJSON
	 * @param key 候補を保存するキー
	 * @param sounds 保存する候補
	 */
	void SaveSoundLabels(nlohmann::json& componentJson, const std::string& key, const std::vector<SELabel>& sounds);
}
