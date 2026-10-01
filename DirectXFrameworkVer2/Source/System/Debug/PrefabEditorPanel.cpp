#include "PrefabEditorPanel.h"

#include "GameObject.h"
#include "Prefab/PrefabInstance.h"
#include "Prefab/PrefabUtility.h"
#include "SceneManager.h"
#include <imgui.h>
#include <algorithm>
#include <cstring>

#pragma execution_character_set("utf-8")

void PrefabEditorPanel::DrawPrefabList(GameObject*& selectedObject)
{
	ImGui::BeginDisabled(!SceneManager::GetInstance().IsEditMode());
	if (ImGui::CollapsingHeader("Prefabs"))
	{
		if (!m_hasLoadedPrefabNames)
		{
			// 起動直後でも一覧が空にならないよう、初めて開いた時だけ既存ファイルを走査する。
			m_prefabNames = PrefabUtility::GetPrefabNames();
			m_hasLoadedPrefabNames = true;
		}
		// ファイル走査によるフレーム負荷を避け、明示的な更新と保存成功時だけ一覧を取り直す。
		if (ImGui::Button("Refresh"))
		{
			m_prefabNames = PrefabUtility::GetPrefabNames();
			m_hasLoadedPrefabNames = true;
		}
		for (const std::string& name : m_prefabNames)
		{
			bool openDeletePopup = false;
			ImGui::PushID(name.c_str());
			ImGui::Text("%s", name.c_str());
			ImGui::SameLine();
			if (ImGui::Button("Instantiate"))
			{
				GameObject* root = PrefabUtility::InstantiatePrefab(name);
				if (root)
				{
					selectedObject = root;
				}
				m_prefabMessage = root ? "生成しました" : "生成に失敗しました（ファイル・コンソールを確認）";
			}
			ImGui::SameLine();
			if (ImGui::Button("Delete"))
			{
				m_prefabDeleteName = name;
				m_prefabDeleteInstanceCount = PrefabUtility::FindInstances(name).size();
				openDeletePopup = true;
			}
			ImGui::PopID();
			if (openDeletePopup)
			{
				// 確認画面は一覧項目のIDスコープ外にあるため、項目IDを外してから開く。
				ImGui::OpenPopup("Confirm Delete Prefab");
			}
		}
		ImGui::Text("%s", m_prefabMessage.c_str());
	}
	ImGui::EndDisabled();

	if (ImGui::BeginPopupModal("Confirm Delete Prefab", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		const std::string message = "プレハブ " + m_prefabDeleteName + " を削除します。シーン内の " +
			std::to_string(m_prefabDeleteInstanceCount) + " 個のインスタンスは紐付けが外れます（オブジェクト自体は残ります）。";
		ImGui::TextWrapped("%s", message.c_str());
		ImGui::BeginDisabled(!SceneManager::GetInstance().IsEditMode());
		if (ImGui::Button("Confirm") && SceneManager::GetInstance().IsEditMode())
		{
			const std::string deletingName = m_prefabDeleteName;
			if (PrefabUtility::DeletePrefab(deletingName))
			{
				m_prefabNames = PrefabUtility::GetPrefabNames();
				m_hasLoadedPrefabNames = true;
				if (m_prefabInspectorPrefabName == deletingName)
				{
					m_prefabInspectorPrefabFileExists = false;
				}
				m_prefabMessage = "削除しました: " + deletingName;
			}
			else
			{
				m_prefabMessage = "削除に失敗しました: " + deletingName;
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void PrefabEditorPanel::SaveSelectedPrefab(GameObject* selectedObject)
{
	const std::string name = m_prefabNameBuffer;
	if (!PrefabUtility::IsValidPrefabName(name))
	{
		m_prefabMessage = "名前が不正です（半角英数字・_・- のみ）";
	}
	else if (!PrefabUtility::CanSaveAsPrefab(selectedObject))
	{
		m_prefabMessage = "入れ子プレハブは保存できません";
	}
	else if (!PrefabUtility::SavePrefab(selectedObject, name))
	{
		m_prefabMessage = "書き込みに失敗しました";
	}
	else
	{
		m_prefabMessage = "保存しました: " + name;
		m_prefabNames = PrefabUtility::GetPrefabNames();
		m_hasLoadedPrefabNames = true;
		m_prefabInspectorPrefabName = name;
		m_prefabInspectorPrefabFileExists = true;
	}
}

void PrefabEditorPanel::DrawInspector(GameObject*& selectedObject)
{
	if (!selectedObject)
	{
		m_prefabSelectionUuid.clear();
		return;
	}

	const std::string uuid = selectedObject->GetUUID();
	PrefabInstance* instance = selectedObject->GetComponent<PrefabInstance>();
	const std::string name = instance ? instance->GetPrefabName() : selectedObject->GetName();
	if (m_prefabSelectionUuid != uuid)
	{
		m_prefabSelectionUuid = uuid;
		strncpy_s(m_prefabNameBuffer, name.c_str(), _TRUNCATE);
		m_prefabInspectorPrefabName = instance ? name : "";
		// ファイル走査を毎フレーム繰り返さないよう、選択が変わった時だけ存在状態を更新する。
		m_prefabInspectorPrefabFileExists = instance && PrefabUtility::PrefabFileExists(name);
	}
	ImGui::Separator();
	ImGui::PushID(uuid.c_str());
	const bool isEdit = SceneManager::GetInstance().IsEditMode();
	ImGui::BeginDisabled(!isEdit);
	GameObject* root = PrefabUtility::FindInstanceRoot(selectedObject);
	if (root && root != selectedObject)
	{
		ImGui::Text("プレハブ %s のインスタンスの一部です",
			root->GetComponent<PrefabInstance>()->GetPrefabName().c_str());
		if (ImGui::Button("Select Prefab Root"))
		{
			selectedObject = root;
		}
	}
	else
	{
		ImGui::InputText("Prefab Name", m_prefabNameBuffer, sizeof(m_prefabNameBuffer));
		ImGui::Text("半角英数字・_・- のみ");
		if (ImGui::Button("Save as Prefab"))
		{
			// 外部で追加されたファイルも上書き確認できるよう、保存操作時だけ存在を再確認する。
			const auto currentNames = PrefabUtility::GetPrefabNames();
			if (std::find(currentNames.begin(), currentNames.end(), m_prefabNameBuffer) != currentNames.end())
			{
				m_prefabAction = 1;
				ImGui::OpenPopup("Confirm Prefab");
			}
			else
			{
				SaveSelectedPrefab(selectedObject);
			}
		}
		if (instance)
		{
			if (m_prefabInspectorPrefabName == name && m_prefabInspectorPrefabFileExists)
			{
				ImGui::Text("Prefab: %s", name.c_str());
				if (ImGui::Button("Revert This Instance"))
				{
					m_prefabAction = 2;
					ImGui::OpenPopup("Confirm Prefab");
				}
				const size_t count = PrefabUtility::FindInstances(name).size();
				const std::string label = "Update All Instances In Scene (" + std::to_string(count) + ")";
				if (ImGui::Button(label.c_str()))
				{
					m_prefabAction = 3;
					ImGui::OpenPopup("Confirm Prefab");
				}
			}
			else
			{
				ImGui::Text("Prefab: %s（ファイルがありません）", name.c_str());
				if (ImGui::Button("Unlink"))
				{
					PrefabUtility::UnlinkFromPrefab(selectedObject);
					m_prefabInspectorPrefabName.clear();
					m_prefabInspectorPrefabFileExists = false;
					m_prefabMessage = "プレハブとの紐付けを解除しました";
				}
			}
		}
	}
	ImGui::EndDisabled();
	if (ImGui::BeginPopupModal("Confirm Prefab", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		const char* messages[] = { "",
			"上書きすると、このオブジェクトの内容がプレハブ全体に反映されます。",
			"このインスタンスで変えた値はプレハブの値に戻ります。",
			"各インスタンスで個別に変えた値はプレハブの値に戻ります。" };
		ImGui::Text("%s", messages[m_prefabAction]);
		ImGui::BeginDisabled(!isEdit);
		if (ImGui::Button("Confirm") && isEdit)
		{
			if (m_prefabAction == 1)
			{
				SaveSelectedPrefab(selectedObject);
			}
			else if (m_prefabAction == 2)
			{
				GameObject* replacement = PrefabUtility::UpdateInstance(selectedObject);
				if (replacement)
				{
					// 更新で旧オブジェクトは破棄されるため、新しく生成されたルートを選び直す。
					selectedObject = replacement;
				}
				m_prefabMessage = replacement ? "プレハブの値に戻しました" : "更新に失敗しました（詳細はコンソール）";
			}
			else if (m_prefabAction == 3)
			{
				const size_t count = PrefabUtility::FindInstances(name).size();
				const auto updated = PrefabUtility::UpdateAllInstances(name);
				// 一括更新でも以前のポインターは使えないため、維持されるUUIDで選択対象を復元する。
				for (GameObject* replacement : updated)
				{
					if (replacement->GetUUID() == uuid)
					{
						selectedObject = replacement;
					}
				}
				m_prefabMessage = std::to_string(count) + " 個中 " + std::to_string(updated.size()) + " 個を更新しました";
				if (updated.size() != count)
				{
					m_prefabMessage += "（詳細はコンソール）";
				}
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	ImGui::Text("%s", m_prefabMessage.c_str());
	ImGui::PopID();
}
