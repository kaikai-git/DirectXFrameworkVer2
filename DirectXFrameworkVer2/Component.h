#pragma once
#include <string>
#include "Renderer.h"

class GameObject;
//コンポーネントの基底抽象クラス
class Component
{
	friend class GameObject;
private:
	Component(const Component&) = delete;                             //コピーコンストラクタ禁止  GameObject a; GameObject b = a;
	Component& operator=(const Component&) = delete;                  //コピー代入演算子を禁止    GameObject c;  c = a;
	void* operator new(size_t size) { return ::operator new(size); }    //外部からのnewを禁止 継承先でも有効
	void* operator new[](size_t) = delete;                              //配列のnew禁止       継承先でも有効

protected:
	Component(GameObject* owner, const int& updateOrder = 100);//（ コンポーネントの所有者、更新順序）
	GameObject* mOwner;
	int mUpdateOrder;// 更新順序小さいほど先に処理
	bool isEnabled = true;
	std::string componentName = "DefaultName";


public:
	GameObject* GetOwner()const { return mOwner; }

	bool GetEnable()const { return isEnabled; }
	void SetEnable(bool _isEnabled) { isEnabled = _isEnabled; }
	std::string GetComponentName()const { return componentName; }
	void SetComponentName(std::string _componentName) { componentName = _componentName; }

	virtual ~Component();
	virtual void Init();
	virtual void Update(float deltaTime);
	virtual void Draw(Renderer* renderer);
	virtual void DebugComponent();
	int GetUpdateOrder() const { return mUpdateOrder; }

};
