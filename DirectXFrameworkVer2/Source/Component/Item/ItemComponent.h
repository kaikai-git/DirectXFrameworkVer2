#pragma once

#include "Component.h"
#include "Interact/IInteracted.h"
#include "ItemTypes.h"
#include <SimpleMath.h>
#include <string>

class Transform;

/**
 * @brief 取得・所持・使用・投擲に共通するアイテムの基底コンポーネント
 *
 * アイテム自身に固有処理を持たせる場合はUseをオーバーライドする。
 * 扉など使用される側に処理を持たせる場合はIItemUseTargetを実装する。
 */
class ItemComponent : public Component, public IInteracted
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

	DirectX::SimpleMath::Vector3 mHeldPosition = { 0.60f, -0.45f, 2.0f };  //手に持ったときのカメラ基準位置
	DirectX::SimpleMath::Vector3 mHeldRotation = DirectX::SimpleMath::Vector3::Zero; //手に持ったときのローカル回転
	DirectX::SimpleMath::Vector3 mHeldScale = { 0.25f, 0.25f, 0.25f };    //手に持ったときのローカル拡大率
	DirectX::SimpleMath::Vector3 mWorldScale = DirectX::SimpleMath::Vector3::One; //ワールドへ戻すときの拡大率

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
	ItemComponent(GameObject* owner, const int& updateOrder = 20);

	void StartRuntime() override;
	//従来のIInteracted呼び出しとの互換用
	void OnInteracted() override;
	//調べたプレイヤーのインベントリへ自身を追加する
	void OnInteracted(GameObject* interactor) override;
	//選択中の対象にアイテムを使用する。派生クラスで固有処理を実装できる
	virtual ItemUseResult Use(const ItemUseContext& context);

	//インベントリ内での選択状態と手持ち表示を反映する
	void SetInventoryState(bool isSelected, Transform* holdAnchor);

	const std::string& GetItemId() const { return mItemId; }
	const std::string& GetDisplayName() const { return mDisplayName; }
	const std::string& GetDescription() const { return mDescription; }
	ItemType GetItemType() const { return mItemType; }
	bool IsInInventory() const { return mIsInInventory; }
	bool IsHeld() const { return mIsHeld; }

};
