#include "SoundLabelUtility.h"
#include "Physics/RandomUtility.h"
#include <cstddef>
#include <utility>

namespace SoundLabelUtility
{
	SELabel ChooseSoundLabel(const std::vector<SELabel>& candidates, std::optional<SELabel> lastLabel)
	{
		// 同じ素材が続くと機械的に聞こえるため、候補が2つ以上あるときは直前に鳴らした音を除いてから選ぶ。
		std::vector<SELabel> choices;
		for (const SELabel label : candidates)
		{
			if (candidates.size() == 1 || label != lastLabel)
			{
				choices.push_back(label);
			}
		}
		// 候補がすべて直前と同じ音だった場合は、除くと選べなくなるため元の候補から選ぶ。
		if (choices.empty())
		{
			choices = candidates;
		}

		return choices[RandomUtility::Index(choices.size())];
	}

	void LoadSoundLabels(const nlohmann::json& componentJson, const std::string& key, std::vector<SELabel>& sounds)
	{
		// キーが無い、または配列でないシーンでは、呼び出し側が入れておいた既定の候補をそのまま使う。
		const auto found = componentJson.find(key);
		if (found == componentJson.end() || !found->is_array())
		{
			return;
		}

		std::vector<SELabel> loadedSounds;
		for (const nlohmann::json& nameJson : *found)
		{
			if (!nameJson.is_string())
			{
				continue;
			}
			// SEが削除・改名されて見つからない名前は鳴らせないため、候補に入れない。
			const std::optional<SELabel> soundLabel = FindSELabel(nameJson.get<std::string>());
			if (soundLabel)
			{
				loadedSounds.push_back(*soundLabel);
			}
		}
		sounds = std::move(loadedSounds);
	}

	void SaveSoundLabels(nlohmann::json& componentJson, const std::string& key, const std::vector<SELabel>& sounds)
	{
		// 番号ではなく名前で保存し、SELabelの並びが変わっても保存済みのシーンで別の音が鳴らないようにする。
		nlohmann::json names = nlohmann::json::array();
		for (const SELabel soundLabel : sounds)
		{
			names.push_back(EnumUtility::GetName(soundLabel));
		}
		componentJson[key] = std::move(names);
	}
}
