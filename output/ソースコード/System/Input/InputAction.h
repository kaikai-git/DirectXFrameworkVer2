#pragma once
#include "InputSystem.h"
#include "Mapping.h"
#include <optional>
#include <variant>

class InputAction
{
private:
	struct Binding
	{
		ActionMap actionMap;
		ActionType actionType;
		BindingType bindingType;
		BindingValue bindingValue;
		DeviceType deviceType;
	};
	static InputSystem* sInputSystem;
	static std::unordered_map<Action, std::vector<Binding>> sBindings;
	static ActionMap sCurrentActionMap;
	inline static std::optional<ActionMap> sPendingActionMap;
	static bool sIsEnabled;

	/**
	 * @brief 入力が有効なときだけ、アクションに登録されたバインド一覧を取得する
	 * @param action 調べるアクション
	 * @return バインド一覧。入力が無効、または未登録の場合はnullptr
	 */
	static const std::vector<Binding>* FindEnabledBindings(Action action);

	/**
	 * @brief バインドが現在のアクションマップと操作中のデバイスで使える場合に、そのデバイスを返す
	 * @param binding 判定するバインド
	 * @param actionType 呼び出し側が読み取りたい入力の種類
	 * @return 入力を読み取るデバイス。使えない場合はnullptr
	 */
	static IInputDevice* ResolveBindingDevice(const Binding& binding, ActionType actionType);

	/**
	 * @brief 有効なボタンバインドのいずれかが条件を満たすか調べる
	 * @param action 調べるアクション
	 * @param isButtonActive デバイスとキーを受け取り、ボタンの状態を返す関数
	 * @return 条件を満たすボタンが1つでもあればtrue
	 */
	template <typename ButtonQuery>
	static bool IsAnyButtonActive(Action action, ButtonQuery isButtonActive);

public:
	/**
	 * @brief アクションの入力判定に必要なデバイスとボタンの割り当てを初期化する
	 * @param system アクションが使う入力デバイスを管理するInputSystem
	 */
	static void Init(InputSystem* system);

	static void Bind(Action action, const Binding& binding);

	static bool Pressed(Action action);
	static bool Triggered(Action action);
	static bool Released(Action action);

	static float GetAxis(Action action);
	static DirectX::XMFLOAT2 GetVector2(Action action);

	static void ChangeActionMap(ActionMap actionMap);
	/**
	 * @brief 現在のフレームの入力処理が終わるまで、入力先の切り替えを予約する
	 * @param actionMap フレーム末尾に適用する操作マップ
	 */
	static void RequestActionMapChange(ActionMap actionMap)
	{
		sPendingActionMap = actionMap;
	}

	/** @brief このフレームの入力処理と描画が終わった後で、次の入力先を確定する */
	static void ApplyPendingActionMap()
	{
		if (!sPendingActionMap) return;

		const ActionMap actionMap = *sPendingActionMap;
		sPendingActionMap.reset();
		ChangeActionMap(actionMap);
	}
	static ActionMap GetCurrentActionMap() { return sCurrentActionMap; }
	static void SetEnabled(bool enabled) { sIsEnabled = enabled; }
	static bool IsEnabled() { return sIsEnabled; }


};

