#include "AnimationEvent.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>

AnimationEventTable::AnimationEventTable(std::string filePath)
	: mFilePath(std::move(filePath))
{
}

std::string AnimationEventTable::MakeFilePath(const std::string& clipPath)
{
	if (clipPath.empty())
	{
		return {};
	}
	return std::filesystem::path(clipPath).replace_extension(".events.json").generic_string();
}

/**
 * @brief 保存先のJSONからイベントを読み込み、現在の一覧を置き換える
 * @return 読み込めた場合はtrue。ファイルが無い場合や壊れている場合は一覧を空にしてfalse
 *
 * イベントを1つも置いていないクリップにはファイルが無いのが普通なので、その場合はエラーを出さない。
 */
bool AnimationEventTable::Load()
{
	mEvents.clear();
	mIsDirty = false;
	if (mFilePath.empty() || !std::filesystem::exists(mFilePath))
	{
		return false;
	}

	try
	{
		std::ifstream file(mFilePath);
		nlohmann::json root;
		file >> root;
		if (!root.contains("Events") || !root["Events"].is_array())
		{
			std::cerr << "Animation event file has no Events array: " << mFilePath << std::endl;
			return false;
		}

		for (const nlohmann::json& eventJson : root["Events"])
		{
			AnimationEvent animationEvent;
			animationEvent.time = eventJson.value("Time", animationEvent.time);
			animationEvent.name = eventJson.value("Name", animationEvent.name);
			animationEvent.stringParameter = eventJson.value("StringParameter", animationEvent.stringParameter);
			animationEvent.floatParameter = eventJson.value("FloatParameter", animationEvent.floatParameter);
			animationEvent.intParameter = eventJson.value("IntParameter", animationEvent.intParameter);
			animationEvent.alwaysFire = eventJson.value("AlwaysFire", animationEvent.alwaysFire);
			mEvents.push_back(std::move(animationEvent));
		}
	}
	catch (const std::exception& exception)
	{
		// 途中まで読んだイベントだけで動くと、一部の音だけ鳴らないなど原因の分かりにくい状態になるため、すべて捨てる。
		std::cerr << "Failed to load animation events: " << mFilePath << " (" << exception.what() << ")" << std::endl;
		mEvents.clear();
		return false;
	}
	return true;
}

bool AnimationEventTable::Save()
{
	if (mFilePath.empty())
	{
		return false;
	}

	// 時刻順に書き出し、ファイルの差分を見たときにイベントの前後関係が分かるようにする。
	// 編集中の選択位置がずれないよう、メモリ上の並びは変えない。
	std::vector<const AnimationEvent*> sortedEvents;
	sortedEvents.reserve(mEvents.size());
	for (const AnimationEvent& animationEvent : mEvents)
	{
		sortedEvents.push_back(&animationEvent);
	}
	std::stable_sort(sortedEvents.begin(), sortedEvents.end(),
		[](const AnimationEvent* left, const AnimationEvent* right) { return left->time < right->time; });

	// 通常のjsonはキーを辞書順に並べ替えるため、時刻と名前が先頭に来るよう追加順を保つordered_jsonで書く。
	nlohmann::ordered_json eventsJson = nlohmann::ordered_json::array();
	for (const AnimationEvent* animationEvent : sortedEvents)
	{
		// 時刻はfloatのまま倍精度へ広げて書く。短く丸めると読み戻したfloatが元とずれ、
		// フレームの区切りちょうどに置いたイベントが1フレーム早く鳴ることがある。
		eventsJson.push_back({
			{ "Time", static_cast<double>(animationEvent->time) },
			{ "Name", animationEvent->name },
			{ "StringParameter", animationEvent->stringParameter },
			{ "FloatParameter", static_cast<double>(animationEvent->floatParameter) },
			{ "IntParameter", animationEvent->intParameter },
			{ "AlwaysFire", animationEvent->alwaysFire },
		});
	}
	nlohmann::ordered_json root;
	root["Events"] = std::move(eventsJson);

	std::ofstream file(mFilePath);
	if (!file)
	{
		std::cerr << "Failed to save animation events: " << mFilePath << std::endl;
		return false;
	}
	file << root.dump(4);
	mIsDirty = false;
	return true;
}
