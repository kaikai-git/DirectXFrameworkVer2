#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "Interact/IInteracted.h"
#include "Interact/IInteractionMarker.h"
#include "ItemTypes.h"
#include <SimpleMath.h>
#include <string>

class Transform;
struct HandMotionDefinition;

/**
 * @brief 取得・所持・使用・投擲に共通するアイテムの基底コンポーネント
 *
 * アイテム自身に固有処理を持たせる場合はUseをオーバーライドする。
 * 扉など使用される側に処理を持たせる場合はIItemUseTargetを実装する。
 */
class ItemComponent : public Component, public IInteracted, public IInteractionMarker
{
	DECLARE_COMPONENT(ItemComponent)

private:
	std::string mItemId = "Item";                //アイテムを識別するためのID
	std::string mDisplayName = "Item";           //画面やインスペクターに表示する名前
	std::string mDescription;                    //アイテムの説明文
	ItemType mItemType = ItemType::Other;        //アイテムの用途を表す分類
	bool mConsumeOnSuccessfulUse = false;        //対象への使用成功時に消費するか
	bool mIsInInventory = false;                 //現在インベントリに格納されているか
	bool mIsHeld = false;                        //現在選択され、手元に表示されているか

	float mGripCurl = 0.0f;	///< 手に持ったときの指の握りの強さ（0〜1）

	GameObjectReference mGripPoint;             //グリップポイントを示す、アイテム直下の子オブジェクト（Grip）への参照

	DirectX::SimpleMath::Vector3 mHeldPosition = { 0.60f, -0.45f, 2.0f };  //手に持つ基準から見た位置。Grip の参照を設定した持ち物では手先の目標位置
	DirectX::SimpleMath::Vector3 mHeldRotation = DirectX::SimpleMath::Vector3::Zero; //手に持つ基準から見た回転（度）。Grip の参照を設定した持ち物では手先の目標回転
	DirectX::SimpleMath::Vector3 mHeldScale = { 0.25f, 0.25f, 0.25f };    //手に持ったときのローカル拡大率
	DirectX::SimpleMath::Vector3 mWorldScale = DirectX::SimpleMath::Vector3::One; //ワールドへ戻すときの拡大率

	// 取得できることを示すマーカーの見た目の設定。表示の判定と描画はプレイヤー側のItemPickupMarkerが行う
	bool mShowMarker = true;                     //取得できる間、白い円のマーカーを表示するか
	float mMarkerSize = 1.5f;                    //マーカーの直径（ワールド単位）
	DirectX::SimpleMath::Vector3 mMarkerOffset = { 0.0f, 1.2f, 0.0f }; //形状の上端からマーカーの中心までのワールド空間でのずれ

	/**
	 * @brief 視線判定とマーカー配置に使う、アイテムの形状の中心と上端を求める
	 * @param outCenter 形状の中心のワールド座標
	 * @param outTop 形状の中心の真上にある、形状の上端のワールド座標
	 */
	void GetMarkerAnchor(DirectX::SimpleMath::Vector3& outCenter, DirectX::SimpleMath::Vector3& outTop) const;

	/**
	 * @brief 手に持っている間だけ、モデルをライトと影の影響を受けない表示にする
	 *
	 * mIsHeldを更新した後に呼ぶ。
	 */
	void ApplyHeldLighting();

protected:
	//派生アイテムが自身の分類を固定するために使用する
	void SetItemType(ItemType itemType) { mItemType = itemType; }
	//取得中は当たり判定を無効にし、ワールドへ戻すときは再び有効にする
	void SetColliderEnabled(bool enabled);
	/** @brief 所持解除後に使用するアイテムのスケールを取得する */
	DirectX::SimpleMath::Vector3 GetWorldItemScale() const { return mWorldScale; }
	/**
	 * @brief 投擲などで派生アイテムを所持状態からワールドへ戻す
	 * @param worldPosition ワールドへ戻す位置
	 */
	void ReleaseToWorld(const DirectX::SimpleMath::Vector3& worldPosition);
public:
	/**
	 * @brief アイテム共通の編集・保存対象をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject
	 * @param updateOrder 更新順序
	 */
	ItemComponent(GameObject* owner, int updateOrder = 20);

	void StartRuntime() override;
	/**
	 * @brief プレイヤーが今このアイテムを取得できるかを返す
	 *
	 * 取得処理・取得プロンプト・マーカー表示はすべてこの判定に従う。
	 * @return 取得できる場合はtrue
	 */
	virtual bool IsPickupAvailable() const { return !mIsInInventory; }
	/**
	 * @brief 取得できる間だけ、白い円とキー・名前のプロンプトを出す
	 *
	 * 取得処理はItemComponentのEnableを条件にしないため、プロンプトもEnableを見ずに取得の可否だけで決める。
	 * @return 取得できる場合はtrue
	 */
	bool IsInteractionPromptAvailable() const override { return IsPickupAvailable(); }
	bool IsMarkerEnabled() const override { return mShowMarker; }
	float GetMarkerSize() const override { return mMarkerSize; }
	/**
	 * @brief マーカーを描画するワールド座標を返す
	 * @return 形状の上端にMarkerOffsetを加えた位置
	 */
	DirectX::SimpleMath::Vector3 GetMarkerPosition() const override;
	/**
	 * @brief 視線判定でレイを向ける、アイテムの形状の中心を返す
	 * @return BoxColliderの中心のワールド座標。BoxColliderが無い場合はTransformの位置
	 */
	DirectX::SimpleMath::Vector3 GetShapeCenter() const override;
	/** @brief プロンプトにはアイテムの表示名を添える */
	std::string GetPromptName() const override { return mDisplayName; }
	//従来のIInteracted呼び出しとの互換用
	void OnInteracted() override;
	//調べたプレイヤーのインベントリへ自身を追加する
	void OnInteracted(GameObject* interactor) override;
	//選択中の対象にアイテムを使用する。派生クラスで固有処理を実装できる
	virtual ItemUseResult Use(const ItemUseContext& context);

	//インベントリ内での選択状態と手持ち表示を反映する
	void SetInventoryState(bool isSelected, Transform* holdAnchor);

	/**
	 * @brief アイテムのローカル空間での、グリップポイントの位置と向きを行列で取得する
	 * @param gripToItem アイテムと Grip のスケールを含まない行列の書き込み先。取得失敗時は呼び出し前の値が残る
	 * @return グリップポイントにアイテム直下の有効な子オブジェクトが設定されていて、行列を取得できた場合はtrue
	 */
	bool TryGetGripToItemMatrix(DirectX::SimpleMath::Matrix& gripToItem) const;

	/** @return 使用前に再生する手のモーション定義。即時に使うアイテムでは nullptr */
	virtual const HandMotionDefinition* GetUseMotion() const { return nullptr; }
	/**
	 * @brief 手先の目標に Grip を重ねる、カメラ基準の持ち物の行列を求める
	 * @param position カメラから見た手先の位置
	 * @param rotation カメラから見た手先の向き
	 * @return 手持ち倍率を反映した Grip の逆変換と手先の目標を合成した行列。拡大率は含まない
	 */
	DirectX::SimpleMath::Matrix GetHeldItemToAnchorMatrix(const DirectX::SimpleMath::Vector3& position,
		const DirectX::SimpleMath::Quaternion& rotation) const;

	/** @return Grip の参照が設定されている場合はtrue */
	bool HasGripPoint() const { return !mGripPoint.GetUUID().empty(); }
	/** @return アイテムを手に持ったときの指の握りの強さ（0〜1） */
	float GetGripCurl() const { return mGripCurl; }
	/** @return 手に持つ基準から見た手先の目標位置 */
	DirectX::SimpleMath::Vector3 GetHeldEffectorPosition() const { return mHeldPosition; }
	/** @return 手に持つ基準から見た手先の目標回転 */
	DirectX::SimpleMath::Quaternion GetHeldEffectorRotation() const;

	const std::string& GetItemID() const { return mItemId; }
	const std::string& GetDisplayName() const { return mDisplayName; }
	const std::string& GetDescription() const { return mDescription; }
	ItemType GetItemType() const { return mItemType; }
	bool IsInInventory() const { return mIsInInventory; }
	bool IsHeld() const { return mIsHeld; }

};
