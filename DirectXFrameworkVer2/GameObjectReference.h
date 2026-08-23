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
};

