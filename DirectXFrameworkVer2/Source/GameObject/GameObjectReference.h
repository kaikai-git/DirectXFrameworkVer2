#pragma once
#include "GameObject.h"
#include <functional>
/**
 * @brief ゲームオブジェクトのUUIDから対象のゲームオブジェクトを取得
 */
class GameObjectReference
{
private:
	std::string mUUID = "";

public:
	void Set(GameObject* gameObject);

	GameObject* Get() const;
	const std::string& GetUUID() const { return mUUID; }
	void SetUUID(const std::string& uuid);
	void Clear();

	/**
	 * @brief シーン内のGameObjectを選択する汎用GUIを表示
	 * @param label GUIに表示する項目名
	 * @param filter 候補に出すGameObjectを絞り込む条件。trueを返したものだけを一覧へ出す。空の場合は全てのGameObjectを出す
	 * @return 参照先が変更された場合true
	 */
	bool DebugGUI(const char* label, const std::function<bool(const GameObject*)>& filter = {});
};

