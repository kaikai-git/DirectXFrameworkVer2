#include "ParticleEffectEditor.h"
#include "ParticleEffectLibrary.h"
#include <imgui.h>

bool ParticleEffectEditor::Draw(const char* label, std::string& effectName)
{
	bool isNameChanged = false;
	ImGui::PushID(label);

	ParticleEffectLibrary& library = ParticleEffectLibrary::GetInstance();
	if (ImGui::BeginCombo(label, effectName.c_str()))
	{
		// フォルダの一覧は開いている間だけ読み、Inspectorを表示しているだけで毎フレームファイルを走査しないようにする。
		for (const std::string& name : library.GetEffectNames())
		{
			const bool isSelected = name == effectName;
			if (ImGui::Selectable(name.c_str(), isSelected))
			{
				isNameChanged = !isSelected;
				effectName = name;
			}
		}
		ImGui::EndCombo();
	}

	const std::shared_ptr<ParticleEffect> effect = library.Get(effectName);
	if (!effect)
	{
		ImGui::TextDisabled("Invalid effect name. Use letters, digits, '_' or '-'.");
		ImGui::PopID();
		return isNameChanged;
	}

	if (ImGui::TreeNodeEx("Effect Settings", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::TextDisabled("Shared by every user of '%s'.", effectName.c_str());
		effect->DrawInspector();

		ImGui::Separator();
		if (ImGui::Button("Save"))
		{
			mStatus = library.Save(effectName) ? "Saved." : "Save failed.";
		}
		ImGui::SameLine();
		if (ImGui::Button("Reload"))
		{
			mStatus = library.Reload(effectName) ? "Reloaded." : "No saved file to reload.";
		}

		ImGui::InputText("New Name", mNewName, sizeof(mNewName));
		ImGui::SameLine();
		if (ImGui::Button("Save As"))
		{
			const std::string newName = mNewName;
			if (library.SaveAs(effectName, newName))
			{
				// 別名で保存した後は新しい設定を編集できるよう、この利用者の参照先も切り替える。
				effectName = newName;
				isNameChanged = true;
				mNewName[0] = '\0';
				mStatus = "Saved as a new effect.";
			}
			else
			{
				mStatus = "Save As failed. Use letters, digits, '_' or '-'.";
			}
		}
		if (!mStatus.empty())
		{
			ImGui::TextDisabled("%s", mStatus.c_str());
		}
		ImGui::TreePop();
	}

	ImGui::PopID();
	return isNameChanged;
}
