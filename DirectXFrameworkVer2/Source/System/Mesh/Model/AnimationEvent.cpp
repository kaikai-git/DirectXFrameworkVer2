#include "AnimationEvent.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>

AnimationEventTable::AnimationEventTable(std::string filePath, float clipDurationSeconds)
	: mClipDurationSeconds(clipDurationSeconds), mFilePath(std::move(filePath))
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
 * @details
 * - ファイルの配列を開き、数値の型や引数が壊れた行だけを除く
 * - クリップの長さに照らして各時刻を検証し、点と当たり判定の区間を分類する
 * @return 読み込めた場合はtrue。ファイルが無い場合や壊れている場合は一覧を空にしてfalse
 *
 * イベントを1つも置いていないクリップにはファイルが無いのが普通なので、その場合はエラーを出さない。
 */
bool AnimationEventTable::Load()
{
	mTimeCurve.reset();
	mEvents.clear();
	mPointEventIndices.clear();
	mHitboxRange.reset();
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
		if (!root.is_object() || (root.contains("Events") && !root.at("Events").is_array()))
		{
			std::cerr << "Animation event file has no Events array: " << mFilePath << std::endl;
			return false;
		}

		if (root.contains("TimeCurve"))
		{
			std::string error;
			std::vector<TimeCurveKey> keys;
			try
			{
				const std::vector<nlohmann::json>& rows = root.at("TimeCurve").at("Keys").get_ref<const nlohmann::json::array_t&>();
				for (const nlohmann::json& row : rows)
				{
					const float playbackProgress = row.at("Input").get<float>();
					const float clipProgress = row.at("Output").get<float>();
					keys.push_back({playbackProgress, clipProgress});
				}
				mTimeCurve = TimeCurve::Create(std::move(keys), error);
			}
			catch (const nlohmann::json::exception& exception)
			{
				error = "TimeCurve.Keys に Input と Output の数値を持つ点を配列で指定してください。詳細 ";
				error += exception.what();
			}
			if (!error.empty()) std::cerr << "TimeCurve の設定を読み込めませんでした。ファイル「" << mFilePath << "」 " << error << '\n';
		}

		if (!root.contains("Events")) return true;
		for (const nlohmann::json& eventJson : root.at("Events"))
		{
			if (!eventJson.contains("Time") || !eventJson["Time"].is_number() ||
				(eventJson.contains("Duration") && !eventJson["Duration"].is_number()))
			{
				std::cerr << "Invalid animation event Time or Duration: " << mFilePath << " " << eventJson << '\n';
				continue;
			}
			try
			{
				AnimationEvent event;
				event.time = eventJson.at("Time").get<float>();
				event.duration = eventJson.value("Duration", 0.0f);
				event.name = eventJson.value("Name", event.name);
				event.stringParameter = eventJson.value("StringParameter", event.stringParameter);
				event.floatParameter = eventJson.value("FloatParameter", event.floatParameter);
				event.intParameter = eventJson.value("IntParameter", event.intParameter);
				event.alwaysFire = eventJson.value("AlwaysFire", event.alwaysFire);
				mEvents.push_back(std::move(event));
			}
			catch (const nlohmann::json::exception& error)
			{
				// 1件の引数の型が違っていても、同じクリップの正常な足音や効果音は残す。
				std::cerr << "Invalid animation event: " << mFilePath << " (" << error.what() << ")\n";
			}
		}
	}
	catch (const std::exception& exception)
	{
		// ファイル全体を解析できないときは、前の読み込みの結果を使わない。
		std::cerr << "Failed to load animation events: " << mFilePath << " (" << exception.what() << ")" << std::endl;
		mEvents.clear();
		return false;
	}
	RebuildHitboxRange();
	return true;
}

/** @brief 編集直後の再生にも読み込み時と同じ検証結果を使う */
void AnimationEventTable::MarkDirty()
{
	RebuildHitboxRange();
	mIsDirty = true;
}

/**
 * @brief クリップからはみ出す行を除き、点の通知先と有効なHitbox区間を更新する
 * @details
 * - 時刻と長さが有限でクリップ内に収まる行だけを残す
 * - 点は元の並びで覚え、Hitboxは正の長さを持つ1件だけを判定に使う
 */
void AnimationEventTable::RebuildHitboxRange()
{
	mPointEventIndices.clear();
	mHitboxRange.reset();
	std::erase_if(mEvents, [this](const AnimationEvent& event)
	{
		const float end = event.time + event.duration;
		// 区間は終了端を含まない。丸めで開始と終了が一致するほど短い区間も使えない。
		bool fitsClip = end <= mClipDurationSeconds;
		if (mClipDurationSeconds == 0.0f)
		{
			// クリップを持たない従来の単独テーブルは点だけを扱える。
			fitsClip = !event.IsRange();
		}
		const bool valid = std::isfinite(end) && event.time >= 0.0f && event.duration >= 0.0f &&
			(!event.IsRange() || end > event.time) && fitsClip;
		if (!valid)
		{
			std::cerr << "Invalid animation event time range: " << mFilePath << " " << event.name << '\n';
		}
		return !valid;
	});

	size_t hitboxCount = 0;
	for (size_t index = 0; index < mEvents.size(); ++index)
	{
		const AnimationEvent& event = mEvents[index];
		if (event.name == HitboxEventName)
		{
			++hitboxCount;
			if (event.IsRange())
			{
				mHitboxRange = AnimationTimeRange{event.time, event.time + event.duration};
			}
			else
			{
				std::cerr << "Hitbox requires a positive Duration: " << mFilePath << '\n';
			}
		}
		else if (!event.IsRange())
		{
			mPointEventIndices.push_back(index);
		}
	}
	// 同じ名前の区間から任意の1件を選ぶと編集順で当たり方が変わるため、重複時は全体を無効にする。
	if (hitboxCount > 1)
	{
		mHitboxRange.reset();
		std::cerr << "Duplicate Hitbox intervals: " << mFilePath << '\n';
	}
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
		if (animationEvent->IsRange())
		{
			eventsJson.back()["Duration"] = static_cast<double>(animationEvent->duration);
		}
	}
	nlohmann::ordered_json root;
	root["Events"] = std::move(eventsJson);
	if (mTimeCurve)
	{
		nlohmann::ordered_json& keys = root["TimeCurve"]["Keys"] = nlohmann::ordered_json::array();
		for (const TimeCurveKey& key : mTimeCurve->GetKeys())
			keys.push_back({{"Input", key.playbackProgress}, {"Output", key.clipProgress}});
	}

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
