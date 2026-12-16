#include "SoundLabelGUI.h"
#include "imgui.h"
#include <cstddef>

namespace SoundLabelGUI
{
	std::optional<SELabel> DrawCombo(const char* comboLabel, const char* preview, std::optional<SELabel> selected)
	{
		std::optional<SELabel> picked;
		if (ImGui::BeginCombo(comboLabel, preview))
		{
			for (const SELabel label : EnumUtility::GetValues<SELabel>())
			{
				if (ImGui::Selectable(EnumUtility::GetName(label), label == selected))
				{
					picked = label;
				}
			}
			ImGui::EndCombo();
		}
		return picked;
	}

	bool DrawList(const char* label, std::vector<SELabel>& sounds)
	{
		if (!ImGui::TreeNode(label))
		{
			return false;
		}

		bool hasChanged = false;
		size_t removeIndex = sounds.size();
		for (size_t index = 0; index < sounds.size(); ++index)
		{
			// 同じ名前のコンボとボタンが行ごとに並ぶため、添字をIDに加えて行を区別する。
			ImGui::PushID(static_cast<int>(index));
			const std::optional<SELabel> picked = DrawCombo("##Sound", EnumUtility::GetName(sounds[index]), sounds[index]);
			if (picked)
			{
				sounds[index] = *picked;
				hasChanged = true;
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Remove"))
			{
				removeIndex = index;
			}
			ImGui::PopID();
		}
		// 表示の途中で要素を消すと残りの行の添字がずれるため、すべての行を表示し終えてから消す。
		if (removeIndex < sounds.size())
		{
			sounds.erase(sounds.begin() + static_cast<std::ptrdiff_t>(removeIndex));
			hasChanged = true;
		}

		// 追加用のコンボでは、まだ何も選んでいないため選択中のSEを示さない。
		const std::optional<SELabel> added = DrawCombo("##Add", "Add...", std::nullopt);
		if (added)
		{
			sounds.push_back(*added);
			hasChanged = true;
		}
		ImGui::TreePop();
		return hasChanged;
	}
}
