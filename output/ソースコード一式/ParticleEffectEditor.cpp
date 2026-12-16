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
		ImGui::TextDisabled("エフェクト名が不正です。半角英数字・_・- のみ使えます。");
		ImGui::PopID();
		return isNameChanged;
	}

	if (ImGui::TreeNodeEx("エフェクト設定", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::TextDisabled("'%s' を使うすべてのエミッターで共有されます。", effectName.c_str());
		effect->DrawInspector();

		ImGui::Separator();
		if (ImGui::Button("保存"))
		{
			mStatus = library.Save(effectName) ? "保存しました。" : "保存に失敗しました。";
		}
		ImGui::SameLine();
		if (ImGui::Button("再読み込み"))
		{
			mStatus = library.Reload(effectName) ? "再読み込みしました。" : "再読み込みする保存ファイルがありません。";
		}

		ImGui::InputText("新しい名前", mNewName, sizeof(mNewName));
		ImGui::SameLine();
		if (ImGui::Button("名前を付けて保存"))
		{
			const std::string newName = mNewName;
			if (library.SaveAs(effectName, newName))
			{
				// 別名で保存した後は新しい設定を編集できるよう、このエディターが編集する設定の参照先も切り替える。
				effectName = newName;
				isNameChanged = true;
				mNewName[0] = '\0';
				mStatus = "新しいエフェクトとして保存しました。";
			}
			else
			{
				mStatus = "名前を付けて保存に失敗しました。半角英数字・_・- のみ使えます。";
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
