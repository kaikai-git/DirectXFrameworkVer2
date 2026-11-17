#pragma once
#include <map>
#include <string>
#include <functional>
#include <vector>
#include <type_traits>
#include "GameObject.h"

// 登録はRegisterComponentsから明示的に呼び、静的変数の初期化順に依存させない。
#define REGISTER_COMPONENT(TYPE) ComponentFactory::Register<TYPE>();

class ComponentFactory
{
private:
	static std::map<std::string, std::function<Component*(GameObject*)>> sComponentFactories;
public:
	/**
	 * @brief 型自身の名前で生成処理を登録し、GUIとJSON復元で共有する
	 * @tparam T 引数に所有者を指定して生成できるComponent型
	 */
	template<class T>
	static void Register()
	{
		static_assert(std::is_base_of_v<Component, T>);
		static_assert(!std::is_abstract_v<T>);
		sComponentFactories.insert_or_assign(T::TypeName, [](GameObject* gameObject) -> Component*
		{
			return gameObject->AddComponent<T>();
		});
	}

	/** @brief シーンのロードやGUI操作が始まる前に、使用するComponentを一括登録する */
	static void RegisterComponents();

	/**
	 * @brief GUIからの追加とロード時JSON復元に共通の生成経路を提供する
	 * @param typeName 登録済みのComponent型名
	 * @param gameObject 追加先のゲームオブジェクト
	 * @return 生成または再利用されたComponent。未登録や追加不可の場合はnullptr
	 */
	static Component* CreateComponent(const std::string& typeName, GameObject* gameObject);

	/**
	 * @brief GUI用の型名一覧を登録情報から取得する
	 * @return 型名順に並べた登録済みComponentの名前
	 */
	static std::vector<std::string> GetRegisteredTypeNames();
};

