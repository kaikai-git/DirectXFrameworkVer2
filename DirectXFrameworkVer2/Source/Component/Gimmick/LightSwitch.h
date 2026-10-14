#pragma once

#include "Component.h"
#include "Interact/IInteracted.h"
#include "GameObject/GameObjectReference.h"
#include <SimpleMath.h>

/**
 * @brief 調べる操作で、自分を含むLightCircuitの点灯状態を切り替える壁スイッチ
 *
 * どのライトを操作するかはスイッチではなくLightCircuitが持つ。
 * プレハブのインスタンス更新ではインスタンスごとの設定が失われるため、
 * プレハブにはボタンの見た目の設定だけを持たせ、紐付けはプレハブ外の回路に置く。
 */
class LightSwitch : public Component, public IInteracted
{
	DECLARE_COMPONENT(LightSwitch)

public:
	/**
	 * @brief ボタンの参照とオン・オフの傾きを保存可能なPropertyとして登録する
	 * @param owner スイッチ本体
	 * @param updateOrder 更新順序
	 */
	LightSwitch(GameObject* owner, const int& updateOrder = 100);

	/** @brief スイッチ音を鳴らし、自分を含むすべての回路の点灯状態を反転する */
	void OnInteracted() override;

	/**
	 * @brief 回路の点灯状態に合わせてボタンを傾け、オン・オフを見た目で示す
	 * @param isOn 点灯している場合true
	 */
	void SetButtonOn(bool isOn);

private:
	GameObjectReference mButtonObject;	//傾けるボタンのオブジェクト。プレハブ内の子を参照する
	// ロッカー型のボタンを上下に倒した姿勢。モデルの向きに合わせてInspectorで調整する
	DirectX::SimpleMath::Vector3 mButtonOnRotation = { -10.0f, 0.0f, 0.0f };	//点灯時のボタンのローカル回転（度）
	DirectX::SimpleMath::Vector3 mButtonOffRotation = { 10.0f, 0.0f, 0.0f };	//消灯時のボタンのローカル回転（度）
};
