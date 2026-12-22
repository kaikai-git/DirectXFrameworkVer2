#include "PrefabEditorPanel.h"

#include "GameObject.h"
#include "Prefab/PrefabInstance.h"
#include "SceneManager.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>

void PrefabEditorPanel::RefreshPrefabEntries()
{
	mPrefabEntries = PrefabUtility::GetPrefabEntries();
	mHasLoadedEntries = true;
	FillDraftDisplayName();
}

const PrefabUtility::PrefabListEntry* PrefabEditorPanel::FindEntry(const std::string& id) const
{
	const auto entry = std::find_if(mPrefabEntries.begin(), mPrefabEntries.end(),
		[&id](const PrefabUtility::PrefabListEntry& item) { return item.id == id; });
	return entry == mPrefabEntries.end() ? nullptr : &*entry;
}

void PrefabEditorPanel::FillDraftDisplayName()
{
	if (!mDisplayNameEdited)
	{
		const PrefabUtility::PrefabListEntry* entry = FindEntry(mDraft.id);
		mDraft.displayName = entry ? entry->displayName : "";
	}
}

void PrefabEditorPanel::DrawPrefabList(GameObject*& selectedObject)
{
	const bool isEdit = SceneManager::GetInstance().IsEditMode();
	ImGui::BeginDisabled(!isEdit);
	if (ImGui::CollapsingHeader("プレファブ一覧###Prefabs"))
	{
		// 一覧の走査は初回・手動更新・保存や削除の成功時に限定する。
		if (ImGui::Button("一覧を更新") || !mHasLoadedEntries)
		{
			RefreshPrefabEntries();
		}
		for (const PrefabUtility::PrefabListEntry& entry : mPrefabEntries)
		{
			ImGui::PushID(entry.id.c_str());
			ImGui::TextUnformatted(entry.GetLabel().c_str());
			ImGui::SetItemTooltip("保存用ID: %s", entry.id.c_str());
			ImGui::SameLine();
			if (ImGui::Button("配置"))
			{
				GameObject* root = PrefabUtility::InstantiatePrefab(entry.id);
				if (root)
				{
					selectedObject = root;
				}
				mPrefabMessage = root ? entry.GetLabel() + "を配置しました" : "配置に失敗しました（ファイル・コンソールを確認）";
			}
			ImGui::SameLine();
			const bool deleteRequested = ImGui::Button("削除");
			ImGui::PopID();
			if (deleteRequested)
			{
				mDeleteTarget = entry;
				mDeleteInstanceCount = PrefabUtility::FindInstances(entry.id).size();
				// 確認画面と同じIDスコープで開き、同じ表示名の別項目とも区別する。
				ImGui::OpenPopup("プレファブの削除");
			}
		}
		ImGui::TextWrapped("%s", mPrefabMessage.c_str());
	}
	ImGui::EndDisabled();

	if (ImGui::BeginPopupModal("プレファブの削除", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::Text("「%s」を削除します。", mDeleteTarget.GetLabel().c_str());
		ImGui::Text("保存用ID: %s", mDeleteTarget.id.c_str());
		ImGui::Text("シーン内の配置 %zu 件は、オブジェクトを残して紐付けを解除します。", mDeleteInstanceCount);
		ImGui::BeginDisabled(!isEdit);
		if (ImGui::Button("削除する") && isEdit)
		{
			if (PrefabUtility::DeletePrefab(mDeleteTarget.id))
			{
				RefreshPrefabEntries();
				mPrefabMessage = mDeleteTarget.GetLabel() + "を削除しました";
			}
			else
			{
				mPrefabMessage = mDeleteTarget.GetLabel() + "の削除に失敗しました";
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("キャンセル"))
		{
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void PrefabEditorPanel::SaveSelectedPrefab(GameObject* selectedObject, const PrefabUtility::PrefabListEntry& target)
{
	// 未編集の表示名は、上書き先のファイルに保存されている最新の値を引き継ぐ。
	std::optional<std::string> displayName;
	if (mDisplayNameEdited)
	{
		displayName = target.displayName;
	}
	if (!PrefabUtility::IsValidPrefabName(target.id))
	{
		mPrefabMessage = "保存用IDには半角英数字・_・- が使えます";
	}
	else if (!PrefabUtility::CanSaveAsPrefab(selectedObject))
	{
		mPrefabMessage = "入れ子のプレファブは保存できません";
	}
	else if (!PrefabUtility::SavePrefab(selectedObject, target.id, displayName))
	{
		mPrefabMessage = "書き込みに失敗しました";
	}
	else
	{
		mDisplayNameEdited = false;
		RefreshPrefabEntries();
		mPrefabMessage = mDraft.GetLabel() + "を保存しました";
	}
}

void PrefabEditorPanel::DrawInspector(GameObject*& selectedObject)
{
	if (!selectedObject)
	{
		mPrefabSelectionUUID.clear();
		return;
	}

	if (!mHasLoadedEntries)
	{
		// 一覧を開く前にシーン内の配置を選択した場合にも表示名を解決する。
		RefreshPrefabEntries();
	}
	const std::string uuid = selectedObject->GetUUID();
	PrefabInstance* instance = selectedObject->GetComponent<PrefabInstance>();
	if (mPrefabSelectionUUID != uuid)
	{
		mPrefabSelectionUUID = uuid;
		mDraft.id = instance ? instance->GetPrefabName() : selectedObject->GetName();
		mDisplayNameEdited = false;
		FillDraftDisplayName();
	}
	ImGui::Separator();
	ImGui::PushID(uuid.c_str());
	const bool isEdit = SceneManager::GetInstance().IsEditMode();
	ImGui::BeginDisabled(!isEdit);
	GameObject* root = PrefabUtility::FindInstanceRoot(selectedObject);
	if (root && root != selectedObject)
	{
		const std::string& id = root->GetComponent<PrefabInstance>()->GetPrefabName();
		const PrefabUtility::PrefabListEntry* entry = FindEntry(id);
		ImGui::Text("所属プレファブ: %s", entry ? entry->GetLabel().c_str() : id.c_str());
		if (ImGui::Button("プレファブのルートを選択"))
		{
			selectedObject = root;
		}
	}
	else
	{
		if (ImGui::InputText("保存用ID", &mDraft.id))
		{
			FillDraftDisplayName();
		}
		ImGui::TextDisabled("保存用IDは半角英数字・_・- のみ");
		if (ImGui::InputText("表示名", &mDraft.displayName))
		{
			mDisplayNameEdited = true;
		}
		if (ImGui::Button("プレファブとして保存"))
		{
			// 外部で追加された保存先も、書き込む前に上書き確認する。
			if (PrefabUtility::PrefabFileExists(mDraft.id))
			{
				RefreshPrefabEntries();
				mConfirmTarget = mDraft;
				mAction = Action::Overwrite;
				ImGui::OpenPopup("プレファブ操作の確認");
			}
			else
			{
				SaveSelectedPrefab(selectedObject, mDraft);
			}
		}
		if (instance)
		{
			const std::string& id = instance->GetPrefabName();
			if (const PrefabUtility::PrefabListEntry* entry = FindEntry(id))
			{
				ImGui::Text("配置元: %s", entry->GetLabel().c_str());
				ImGui::SetItemTooltip("保存用ID: %s", id.c_str());
				if (ImGui::Button("この配置をプレファブの値に戻す"))
				{
					mConfirmTarget = *entry;
					mAction = Action::Revert;
					ImGui::OpenPopup("プレファブ操作の確認");
				}
				const size_t count = PrefabUtility::FindInstances(id).size();
				const std::string label = "シーン内の全配置に反映（" + std::to_string(count) + "件）";
				if (ImGui::Button(label.c_str()))
				{
					mConfirmTarget = *entry;
					mAction = Action::UpdateAll;
					ImGui::OpenPopup("プレファブ操作の確認");
				}
			}
			else
			{
				ImGui::Text("配置元: %s（ファイルがありません）", id.c_str());
				if (ImGui::Button("紐付けを解除"))
				{
					PrefabUtility::UnlinkFromPrefab(selectedObject);
					mPrefabMessage = "プレファブとの紐付けを解除しました";
				}
			}
		}
	}
	ImGui::EndDisabled();

	if (ImGui::BeginPopupModal("プレファブ操作の確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::Text("対象: %s", mConfirmTarget.GetLabel().c_str());
		ImGui::Text("保存用ID: %s", mConfirmTarget.id.c_str());
		switch (mAction)
		{
		case Action::Overwrite:
			ImGui::TextUnformatted("このオブジェクトの内容でプレファブを上書きします。");
			break;
		case Action::Revert:
			ImGui::TextUnformatted("この配置で変更した値をプレファブの値に戻します。");
			break;
		case Action::UpdateAll:
			ImGui::Text("シーン内の全配置 %zu 件をプレファブの値に戻します。",
				PrefabUtility::FindInstances(mConfirmTarget.id).size());
			break;
		}
		ImGui::BeginDisabled(!isEdit);
		if (ImGui::Button("実行") && isEdit)
		{
			if (mAction == Action::Overwrite)
			{
				SaveSelectedPrefab(selectedObject, mConfirmTarget);
			}
			else if (mAction == Action::Revert)
			{
				GameObject* replacement = PrefabUtility::UpdateInstance(selectedObject);
				if (replacement)
				{
					// 更新で旧オブジェクトは破棄されるため、新しく生成されたルートを選び直す。
					selectedObject = replacement;
				}
				mPrefabMessage = replacement ? "プレファブの値に戻しました" : "更新に失敗しました（詳細はコンソール）";
			}
			else
			{
				const size_t count = PrefabUtility::FindInstances(mConfirmTarget.id).size();
				const std::vector<GameObject*> updated = PrefabUtility::UpdateAllInstances(mConfirmTarget.id);
				// 一括更新でも以前のポインターは使えないため、維持されるUUIDで選択対象を復元する。
				for (GameObject* replacement : updated)
				{
					if (replacement->GetUUID() == uuid)
					{
						selectedObject = replacement;
					}
				}
				mPrefabMessage = std::to_string(count) + " 件中 " + std::to_string(updated.size()) + " 件を更新しました";
				if (updated.size() != count)
				{
					mPrefabMessage += "（詳細はコンソール）";
				}
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("キャンセル"))
		{
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	ImGui::TextWrapped("%s", mPrefabMessage.c_str());
	ImGui::PopID();
}
