#include "SoundLabelGUI.h"
#include "imgui.h"
#include <cstddef>

namespace SoundLabelGUI
{
	SELabel DrawCombo(const char* comboLabel, const char* preview, SELabel selected)
	{
		SELabel picked = SELabel::Max;
		if (ImGui::BeginCombo(comboLabel, preview))
		{
			for (int labelIndex = 0; labelIndex < static_cast<int>(SELabel::Max); ++labelIndex)
			{
				const SELabel label = static_cast<SELabel>(labelIndex);
				if (ImGui::Selectable(GetLabelName(label), label == selected))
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
			const SELabel picked = DrawCombo("##Sound", GetLabelName(sounds[index]), sounds[index]);
			if (picked != SELabel::Max)
			{
				sounds[index] = picked;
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

		const SELabel added = DrawCombo("##Add", "Add...", SELabel::Max);
		if (added != SELabel::Max)
		{
			sounds.push_back(added);
			hasChanged = true;
		}
		ImGui::TreePop();
		return hasChanged;
	}
}
