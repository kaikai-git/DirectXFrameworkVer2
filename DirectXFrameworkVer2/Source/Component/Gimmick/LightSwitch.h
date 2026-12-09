#pragma once

#include "Component.h"
#include "Interact/IInteracted.h"
#include "Interact/IInteractionMarker.h"
#include "GameObject/GameObjectReference.h"
#include <SimpleMath.h>

/**
 * @brief 調べる操作で、自分を含むLightCircuitの点灯状態を切り替える壁スイッチ
 *
 * どのライトを操作するかはスイッチではなくLightCircuitが持つ。
 * プレハブのインスタンス更新ではインスタンスごとの設定が失われるため、
 * プレハブにはボタンとマーカーの見た目の設定だけを持たせ、紐付けはプレハブ外の回路に置く。
 * アイテムと同じく近くで向いている時は白い円を、照準を合わせた時はキーと矢印のプロンプトを出す（名前は出さない）。
 */
class LightSwitch : public Component, public IInteracted, public IInteractionMarker
{
	DECLARE_COMPONENT(LightSwitch)

public:
	/**
	 * @brief ボタンの参照とオン・オフの傾きを保存可能なPropertyとして登録する
	 * @param owner スイッチ本体
	 * @param updateOrder 更新順序
	 */
	LightSwitch(GameObject* owner, int updateOrder = 100);

	/** @brief スイッチ音を鳴らし、自分を含むすべての回路の点灯状態を反転する */
	void OnInteracted() override;

	/**
	 * @brief 回路の点灯状態に合わせてボタンを傾け、オン・オフを見た目で示す
	 * @param isOn 点灯している場合true
	 */
	void SetButtonOn(bool isOn);

	/**
	 * @brief 押せる間だけ、白い円とキーのプロンプトを出す
	 *
	 * 無効なスイッチはOnInteractedで何もしないため、押せるように見せない。
	 * @return Componentが有効な場合はtrue
	 */
	bool IsInteractionPromptAvailable() const override { return IsEnabled(); }
	bool IsMarkerEnabled() const override { return mShowMarker; }
	float GetMarkerSize() const override { return mMarkerSize; }
	/**
	 * @brief マーカーとプロンプトを出すワールド座標を返す
	 * @return スイッチの形状の上端にMarkerOffsetを加えた位置
	 */
	DirectX::SimpleMath::Vector3 GetMarkerPosition() const override;
	/**
	 * @brief 視線判定でレイを向ける、スイッチの形状の中心を返す
	 * @return BoxColliderの中心のワールド座標。BoxColliderが無い場合はTransformの位置
	 */
	DirectX::SimpleMath::Vector3 GetShapeCenter() const override;

private:
	GameObjectReference mButtonObject;	//傾けるボタンのオブジェクト。プレハブ内の子を参照する
	// ロッカー型のボタンを上下に倒した姿勢。モデルの向きに合わせてInspectorで調整する
	DirectX::SimpleMath::Vector3 mButtonOnRotation = { -10.0f, 0.0f, 0.0f };	//点灯時のボタンのローカル回転（度）
	DirectX::SimpleMath::Vector3 mButtonOffRotation = { 10.0f, 0.0f, 0.0f };	//消灯時のボタンのローカル回転（度）

	// 押せることを示すマーカーの見た目。アイテムと見た目をそろえるため、既定値はItemComponentと同じにする
	bool mShowMarker = true;											//押せる間、白い円のマーカーを表示するか
	float mMarkerSize = 1.5f;											//マーカーの直径（ワールド単位）
	DirectX::SimpleMath::Vector3 mMarkerOffset = { 0.0f, 1.2f, 0.0f };	//形状の上端からマーカーの中心までのワールド空間でのずれ

	/**
	 * @brief 視線判定とマーカー配置に使う、スイッチの形状の中心と上端を求める
	 * @param outCenter 形状の中心のワールド座標
	 * @param outTop 形状の中心の真上にある、形状の上端のワールド座標
	 */
	void GetMarkerAnchor(DirectX::SimpleMath::Vector3& outCenter, DirectX::SimpleMath::Vector3& outTop) const;
};
