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
	mHitboxRanges.clear();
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
				const auto& rows = root.at("TimeCurve").at("Keys").get_ref<const nlohmann::json::array_t&>();
				for (const auto& row : rows)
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
	RebuildHitboxRanges();
	return true;
}

/** @brief 編集直後の再生にも読み込み時と同じ検証結果を使う */
void AnimationEventTable::MarkDirty()
{
	RebuildHitboxRanges();
	mIsDirty = true;
}

/**
 * @details
 * - 時刻と長さが有限でクリップ内に収まる行だけを残す
 * - 点イベントの並びを保ち、Hitboxの開始・終了時刻を別に記録する
 * - 攻撃区間を開始時刻順に並べ、長さがない区間や重なりがあれば武器判定を無効にする
 */
void AnimationEventTable::RebuildHitboxRanges()
{
	mPointEventIndices.clear();
	mHitboxRanges.clear();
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

	bool hasEmptyHitbox = false;
	for (size_t index = 0; index < mEvents.size(); ++index)
	{
		const auto& event = mEvents[index];
		if (event.name == HitboxEventName)
		{
			if (event.IsRange())
			{
				mHitboxRanges.push_back({event.time, event.time + event.duration});
			}
			else
			{
				hasEmptyHitbox = true;
				std::cerr << "Hitbox requires a positive Duration: " << mFilePath << '\n';
			}
		}
		else if (!event.IsRange())
		{
			mPointEventIndices.push_back(index);
		}
	}
	std::sort(mHitboxRanges.begin(), mHitboxRanges.end(),
		[](const auto& first, const auto& second) { return first.start < second.start; });
	// 同じポーズが二振りに属すると命中回数が曖昧になる。終了端は含まないため、隣り合う区間は別の振りとして扱える。
	const auto overlap = std::adjacent_find(mHitboxRanges.begin(), mHitboxRanges.end(),
		[](const auto& first, const auto& second) { return second.start < first.end; });
	if (overlap != mHitboxRanges.end())
	{
		std::cerr << "Overlapping Hitbox intervals: " << mFilePath << '\n';
	}
	if (hasEmptyHitbox || overlap != mHitboxRanges.end()) mHitboxRanges.clear();
}

/**
 * @details
 * - 攻撃区間がなければnullptrを返す
 * - 終了時刻がポーズより後にある最初の区間を探す。振り終わったポーズにも最後の区間の終了時刻を残す
 */
const AnimationTimeRange* AnimationEventTable::GetHitboxRange(float clipTime) const
{
	if (mHitboxRanges.empty()) return nullptr;
	const auto next = std::upper_bound(mHitboxRanges.begin(), mHitboxRanges.end(), clipTime,
		[](float time, const AnimationTimeRange& range) { return time < range.end; });
	if (next == mHitboxRanges.end()) return &mHitboxRanges.back();
	return &*next;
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
		auto& keys = root["TimeCurve"]["Keys"] = nlohmann::ordered_json::array();
		for (const auto& key : mTimeCurve->GetKeys())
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
