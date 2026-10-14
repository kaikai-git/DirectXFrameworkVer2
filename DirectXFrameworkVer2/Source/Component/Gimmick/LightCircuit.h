#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <vector>

/**
 * @brief 複数の壁スイッチと複数のライトを1つの回路として紐付け、点灯状態をまとめて管理する
 *
 * CollectChildrenが有効な場合は、子孫にあるスイッチとライトを自動で回路に含める。
 * ランプとスイッチを子に持つプレハブのルートに置けば、UUIDで参照しなくても紐付けがプレハブ内で完結する。
 * 子孫以外のスイッチやライトは、SwitchesとLightsに追加して紐付ける。
 * 1つのライトを複数の回路に入れた場合は、最後に反映した回路の状態になる。
 */
class LightCircuit : public Component
{
	DECLARE_COMPONENT(LightCircuit)

public:
	/**
	 * @brief スイッチ・ライトの参照リストと初期状態を保存可能なPropertyとして登録する
	 * @param owner 回路を表すGameObject
	 * @param updateOrder 更新順序
	 */
	LightCircuit(GameObject* owner, const int& updateOrder = 100);

	/** @brief Edit中もライトとスイッチの見た目を保存済みの状態にそろえる */
	void StartEditor() override;
	/** @brief Play開始時に保存済みの状態をライトとスイッチへ反映する */
	void StartRuntime() override;
	/**
	 * @brief Play開始時に反映しきれなかった初期状態を、最初の更新で反映し直す
	 * @param deltaTime シミュレーションの経過時間
	 */
	void UpdateRuntime(float deltaTime) override;
	/** @brief Edit・Pause中のInspector変更を、ライトとスイッチへすぐ反映する */
	void UpdateEditor(float deltaTime) override;

	/** @brief 点灯状態を反転する */
	void Toggle() { SetOn(!mIsOn); }

	/**
	 * @brief 点灯状態を変更し、回路内のライトとスイッチへ反映する
	 * @param isOn 点灯する場合true
	 */
	void SetOn(bool isOn);
	bool IsOn() const { return mIsOn; }

	/**
	 * @brief 指定したスイッチがこの回路に含まれるかを返す
	 * @param switchObject 調べるスイッチのGameObject
	 * @return スイッチ一覧に含まれるか、CollectChildrenが有効で回路の子孫にある場合true
	 */
	bool ContainsSwitch(const GameObject* switchObject) const;

private:
	std::vector<GameObjectReference> mSwitches;	//この回路を切り替える壁スイッチ
	std::vector<GameObjectReference> mLights;	//切り替えるライト。指定したオブジェクトとその子のLightComponentが対象
	bool mIsOn = false;							//点灯状態。保存値はシーン開始時の初期状態になる
	bool mCollectChildren = true;				//子孫にあるスイッチとライトを自動で回路に含めるか
	bool mNeedsRuntimeApply = false;			//Play開始後の最初の更新で、点灯状態を反映し直すか

	/**
	 * @brief 現在の点灯状態を、回路内のライトの有効状態とスイッチのボタンへ反映する
	 */
	void Apply();
};
