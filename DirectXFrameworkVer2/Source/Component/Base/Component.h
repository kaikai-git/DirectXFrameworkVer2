#pragma once
#include <string>
#include "Renderer.h"
#include <imgui.h>
#include <nlohmann/json.hpp>

class GameObject;

// クラス宣言の先頭に置き、保存名とFactoryの登録名を同じ型名から取得する。
#define DECLARE_COMPONENT(TYPE) \
public: \
    static constexpr const char* TypeName = #TYPE; \
    const char* GetTypeName() const override { return TypeName; } \
private:

//コンポーネントの基底抽象クラス
class Component
{
private:

protected:
	GameObject* mOwner;
	int mUpdateOrder;// 更新順序小さいほど先に処理
	bool isEnabled = true;


public:
	Component(GameObject* owner, const int& updateOrder = 100);//（ コンポーネントの所有者、更新順序）

	GameObject* GetOwner()const { return mOwner; }

	bool GetEnable()const { return isEnabled; }
	void SetEnable(bool _isEnabled) { isEnabled = _isEnabled; }
	virtual const char* GetTypeName() const = 0;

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
