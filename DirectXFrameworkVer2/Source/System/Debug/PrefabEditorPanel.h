#pragma once

#include <cstddef>
#include <string>
#include <vector>

class GameObject;

/**
 * @brief プレハブ一覧とインスペクタのGUIをまとめて表示する
 */
class PrefabEditorPanel
{
public:
	/**
	 * @brief 一覧の読込・生成・削除を表示する
	 * @param selectedObject 現在選択中のオブジェクト。生成成功時は生成したルートに更新する
	 */
	void DrawPrefabList(GameObject*& selectedObject);

	/**
	 * @brief 選択中オブジェクトのプレハブ保存・更新操作を表示する
	 * @param selectedObject 現在選択中のオブジェクト。選択変更や更新成功時は対象を更新する
	 */
	void DrawInspector(GameObject*& selectedObject);

private:
	/**
	 * @brief 保存失敗の理由を表示し、成功時だけプレハブ一覧を更新する
	 * @param selectedObject 保存対象のオブジェクト
	 */
	void SaveSelectedPrefab(GameObject* selectedObject);

	std::vector<std::string> mPrefabNames;
	bool mHasLoadedPrefabNames = false;
	std::string mPrefabSelectionUUID;
	std::string mPrefabMessage;
	std::string mPrefabInspectorPrefabName;
	bool mPrefabInspectorPrefabFileExists = false;
	std::string mPrefabDeleteName;
	size_t mPrefabDeleteInstanceCount = 0;
	char mPrefabNameBuffer[256]{};
	int mPrefabAction = 0;
};
