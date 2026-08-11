#include "SoundDataBase.h"
#include <imgui.h>
#include "Asset/AssetRegistry.h"


SoundDataBase::SoundDataBase()
{
    mDefinitions[ static_cast<size_t>(SE_LABEL::Squat)] =
        {
            "SE_Squat",
            1.0f,  // baseVolume
            false, // loop
            true,  // isInteractSound
            8.0f,  // maxDistance
            SoundEventType::PlayerAction
        };

        mDefinitions[static_cast<size_t>(SE_LABEL::WALK)] =
        {
            "SE_Walk",
            1.0f,
            false,
            true,
            20.0f,
            SoundEventType::FOOT_STEP
        };
}


/**
 * @brief SEの種類から音の詳細データを返す
 *
 * @param label
 * @return 
 */
const SoundDefinition& SoundDataBase::GetDefinition(SE_LABEL label) const
{
	const size_t index = static_cast<size_t>(label);

	if (index >= mDefinitions.size())
	{
		//エラー時はダミーデータを返す
		static const SoundDefinition invalid{};
		return invalid;
	}

	return mDefinitions[index];
}


void SoundDataBase::DebugWindow()
{
    if (!ImGui::Begin("Sound Database"))
    {
        ImGui::End();
        return;
    }

    for (size_t index = 0;index < mDefinitions.size(); ++index)
    {
        ImGui::PushID(static_cast<int>(index));

        const SE_LABEL label = static_cast<SE_LABEL>(index);

        if (ImGui::CollapsingHeader(GetLabelName(label)))
        {
            DrawDefinitionGUI(label, mDefinitions[index]);
        }

        ImGui::PopID();
    }

    if (ImGui::Button("Save Sound Database"))
    {
        Save();
    }

    ImGui::SameLine();

    if (ImGui::Button("Reload Sound Database"))
    {
        Load();
    }

    ImGui::End();
}



/**
 * @brief GUIには全項目で共通する設定(音声アセット,基準音量
,ループ,ゲーム内に影響するかを常に表示
isInteractSoundが有効な場合だけ、ゲーム用設定を表示
 * @param label
 * @param definition
 */
void SoundDataBase::DrawDefinitionGUI(SE_LABEL label,SoundDefinition& definition)
{
    const char* preview = definition.assetKey.empty() ? "<Select Sound>" : definition.assetKey.c_str();

    //音データを選択
    if (ImGui::BeginCombo("Sound Asset",preview))
    {
        for (const auto& [assetKey, path] :AssetRegistry::GetInstance().GetSoundMap())
        {
            const bool selected = definition.assetKey == assetKey;

            if (ImGui::Selectable(assetKey.c_str(),selected))
            {
                definition.assetKey = assetKey;
            }

            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    ImGui::SliderFloat("Base Volume",&definition.baseVolume,0.0f,1.0f);

    ImGui::Checkbox("Loop",&definition.loop);

    ImGui::Checkbox("Interact Sound",&definition.affectsGameplay);

    if (definition.affectsGameplay)
    {
        ImGui::Indent();

        ImGui::DragFloat(
            "Max Distance",
            &definition.maxDistance,
            0.1f,
            0.0f,
            1000.0f);


        ImGui::Unindent();
    }
}
