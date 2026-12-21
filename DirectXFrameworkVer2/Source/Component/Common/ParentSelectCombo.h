#pragma once

#include "GameObject.h"
#include "SceneManager.h"
#include "imgui.h"

#include <string>

/**
 * @brief シーン内のGameObjectから親を選ぶInspector用コンボボックスを描画する
 *
 * TransformとRectTransformは親の型と循環の判定方法だけが異なるため、その差を関数で受け取る。
 *
 * @param currentParent 現在の親。未設定ならnullptr
 * @param resolveCandidate GameObjectから親候補を取得する関数。候補にできない場合はnullptrを返す
 * @param setParent 選択された親を適用する関数。「None」が選ばれた場合はnullptrを渡す
 */
template <typename TransformType, typename ResolveCandidate, typename SetParent>
void DrawParentSelectCombo(
	TransformType* currentParent,
	ResolveCandidate resolveCandidate,
	SetParent setParent)
{
	const std::string currentParentName = currentParent ? currentParent->GetOwner()->GetName() : "None";
	if (ImGui::BeginCombo("Parent", currentParentName.c_str()))
	{
		if (ImGui::Selectable("None", currentParent == nullptr))
		{
			setParent(nullptr);
		}

		std::vector<GameObject*> objects = SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects();
		for (GameObject* object : objects)
		{
			TransformType* candidate = resolveCandidate(object);
			if (!candidate)
			{
				continue;
			}

			const bool isSelected = currentParent == candidate;
			if (ImGui::Selectable(object->GetName().c_str(), isSelected))
			{
				setParent(candidate);
			}
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}
	ImGui::Separator();
}
