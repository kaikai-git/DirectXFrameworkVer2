#pragma once
#include "GameObject.h"
/**
 * @brief ゲームオブジェクトのUUIDから対象のゲームオブジェクトを取得
 */
class GameObjectReference
{
private:
	std::string mUUID = "";
	GameObject* mObject = nullptr;

public:
	void Set(GameObject* gameObject);

	bool Resolve();
	GameObject* Get() const { return mObject; }
	const std::string& GetUUID() const { return mUUID; }
	void SetUUID(const std::string& uuid);
	void Clear();

	/**
	 * @brief シーン内のGameObjectを選択する汎用GUIを表示
	 * @param label GUIに表示する項目名
	 * @return 参照先が変更された場合true
	 */
	bool DebugGUI(const char* label);
};

