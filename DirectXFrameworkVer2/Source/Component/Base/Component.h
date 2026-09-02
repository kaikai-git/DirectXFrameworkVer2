#pragma once
#include <string>
#include "Renderer.h"
#include <imgui.h>
#include <nlohmann/json.hpp>

class GameObject;
//コンポーネントの基底抽象クラス
class Component
{
private:

protected:
	GameObject* mOwner;
	int mUpdateOrder;// 更新順序小さいほど先に処理
	bool isEnabled = true;
	std::string componentName = "DefaultName";


public:
	Component(GameObject* owner, const int& updateOrder = 100);//（ コンポーネントの所有者、更新順序）

	GameObject* GetOwner()const { return mOwner; }

	bool GetEnable()const { return isEnabled; }
	void SetEnable(bool _isEnabled) { isEnabled = _isEnabled; }
	std::string GetComponentName()const { return componentName; }
	void SetComponentName(std::string _componentName) { componentName = _componentName; }

	virtual ~Component();
	virtual void Awake();
	virtual void Start();
	virtual void Update(float deltaTime);
	virtual void Draw(Renderer* renderer);
	virtual void DrawUI(Renderer* renderer) {}
	virtual void DrawDebug(Renderer* renderer);
	virtual void DebugComponent();

	virtual nlohmann::json SaveComponent();	//コンポーネントの情報を保存 継承先でオーバーライドして保存内容を追加する
	virtual void LoadComponent(const nlohmann::json& compJson);

	int GetUpdateOrder() const { return mUpdateOrder; }

};
