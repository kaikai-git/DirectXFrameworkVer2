#pragma once

#include "Prefab/PrefabUtility.h"
#include <cstddef>
#include <string>
#include <vector>

class GameObject;

/**
 * @brief プレファブ一覧とインスペクターのGUIをまとめて表示する
 */
class PrefabEditorPanel
{
public:
	/**
	 * @brief 一覧から保存用IDに対応するプレファブを配置・削除する
	 * @param selectedObject 配置成功時に生成したルートを選択する
	 */
	void DrawPrefabList(GameObject*& selectedObject);

	/**
	 * @brief 選択オブジェクトの所属先と、プレファブの保存・更新操作を表示する
	 * @param selectedObject 選択変更や更新成功時に対象を更新する
	 */
	void DrawInspector(GameObject*& selectedObject);

private:
	/** @brief ファイルの追加・変更を一覧と編集中の表示名に反映する */
	void RefreshPrefabEntries();

	/**
	 * @brief 一覧とインスペクターで同じ保存用IDから表示名を引けるようにする
	 * @param id 拡張子を除いた保存用ID
	 * @return 対応する項目。ファイルが一覧になければnullptr
	 */
	const PrefabUtility::PrefabListEntry* FindEntry(const std::string& id) const;

	/** @brief 表示名を編集中でなければ、入力した保存用IDの既存名を補う */
	void FillDraftDisplayName();

	/**
	 * @brief 指定した保存先へ書き込み、成功後に一覧と入力欄を更新する
	 * @param selectedObject 保存するオブジェクト
	 * @param target 保存先のIDと表示名
	 */
	void SaveSelectedPrefab(GameObject* selectedObject, const PrefabUtility::PrefabListEntry& target);

	enum class Action { Overwrite, Revert, UpdateAll };
	std::vector<PrefabUtility::PrefabListEntry> mPrefabEntries;
	bool mHasLoadedEntries = false;
	std::string mPrefabSelectionUUID;
	std::string mPrefabMessage;
	PrefabUtility::PrefabListEntry mDraft;
	bool mDisplayNameEdited = false;
	PrefabUtility::PrefabListEntry mDeleteTarget;
	size_t mDeleteInstanceCount = 0;
	PrefabUtility::PrefabListEntry mConfirmTarget;
	Action mAction = Action::Overwrite;
};
