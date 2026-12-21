#include "AssetSelectorGUI.h"

#include <imgui.h>

bool AssetSelectorGUI::Draw(
	const char* label,
	std::string& selectedKey,
	const std::map<std::string, std::string>& assets,
	const char* emptyPreview)
{
	if (!label)
	{
		return false;
	}

	bool changed = false;
	const char* preview = selectedKey.empty() ? emptyPreview : selectedKey.c_str();

	if (ImGui::BeginCombo(label, preview))
	{
		for (const std::pair<const std::string, std::string>& asset : assets)
		{
			const std::string& assetKey = asset.first;
			const bool selected = selectedKey == assetKey;

			if (ImGui::Selectable(assetKey.c_str(), selected))
			{
				selectedKey = assetKey;
				changed = true;
			}

			if (selected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}

		ImGui::EndCombo();
	}

	return changed;
}
