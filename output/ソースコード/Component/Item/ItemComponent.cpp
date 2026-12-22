#include "ItemComponent.h"

#include "IItemUseTarget.h"
#include "BoxCollider.h"
#include "Component/Player/PlayerInventory.h"
#include "Collider.h"
#include "GameObject.h"
#include "MeshRenderer.h"
#include "Physics/MathUtility.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <iostream>
#include <limits>

ItemComponent::ItemComponent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterStringProperty("ItemId", "アイテムID", mItemId);
	RegisterStringProperty("DisplayName", "表示名", mDisplayName);
	RegisterStringProperty("Description", "説明", mDescription);
	RegisterEnumProperty(
		"ItemType",
		"アイテムの種類",
		mItemType);
	RegisterBoolProperty("ConsumeOnSuccessfulUse", "使用成功時に消費", mConsumeOnSuccessfulUse);
	RegisterGameObjectProperty("GripPointUUID", "グリップポイント", mGripPoint);
	RegisterFloatProperty("GripCurl", "握りの強さ", mGripCurl, 0.01f, 0.0f, 1.0f);
	RegisterVector3Property("HeldPosition", "手持ち時の位置", mHeldPosition);
	RegisterVector3Property("HeldRotation", "手持ち時の回転", mHeldRotation, 1.0f);
	// 設置時の大きさで持てるよう、ライターやバールが使うスケールも JSON から読み込める範囲にする。
	RegisterVector3Property("HeldScale", "手持ち時のサイズ", mHeldScale, 0.01f, 0.01f, (std::numeric_limits<float>::max)());
	RegisterVector3Property("WorldScale", "設置時のサイズ", mWorldScale);

	// アイテムの大きさや置き方に合わせて、プレハブごとにマーカーの見た目を調整できるようにする。
	RegisterBoolProperty("ShowMarker", "マーカー表示", mShowMarker);
	RegisterFloatProperty("MarkerSize", "マーカーサイズ", mMarkerSize, 0.05f, 0.1f, 20.0f);
	RegisterVector3Property("MarkerOffset", "マーカーのオフセット", mMarkerOffset, 0.05f);

	// 所持状態はインベントリ操作から決まるため、確認専用としシーンには保存しない。
	constexpr PropertyFlags RuntimeFlags = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	RegisterBoolProperty("IsInInventory", "所持中フラグ", mIsInInventory, RuntimeFlags);
	RegisterBoolProperty("IsHeld", "手持ち中フラグ", mIsHeld, RuntimeFlags);
}

void ItemComponent::StartRuntime()
{
	if (!mTransform)
	{
		return;
	}

	//アイテムをGUIから追加した場合も、取得用レイの対象レイヤーへ自動的に登録する
	if (mOwner->GetLayer() != Layer::Interactable)
	{
		mOwner->SetLayer(Layer::Interactable);
	}

	//投擲などでワールドへ戻すときに元の大きさを使えるよう、配置時の拡大率を記録する
	if (!mIsInInventory)
	{
		mWorldScale = mTransform->GetLocalScale();
	}
}

/**
 * @details
 * - `mGripPoint`の参照先を取得し、未設定・破棄予定・アイテム直下の子でない場合はfalseを返して終了する
 * - 参照先のローカル回転とローカル位置から、アイテムのローカル空間での行列を組み立てる
 */
bool ItemComponent::TryGetGripToItemMatrix(DirectX::SimpleMath::Matrix& gripToItem) const
{
	const GameObject* grip = mGripPoint.Get();
	if (!grip || grip->IsDestroyed())
	{
		return false;
	}

	// ローカル位置とローカル回転は親を基準にした値なので、親がこのアイテムのときだけアイテムのローカル空間の値として使える。
	// 孫以下を参照すると間の親の変換が抜け、別のアイテムの子を参照すると無関係な位置になるため、どちらも取得失敗として扱う。
	const Transform* gripTransform = grip->GetTransform();
	if (!mTransform || !gripTransform || gripTransform->GetParent() != mTransform)
	{
		return false;
	}

	// アイテムのスケール（mHeldScaleなど）は呼び出し側が手に配置するときに適用するため、ローカル位置はスケール適用前の値のまま使う。
	// Grip はグリップポイントの位置と向きを示す目印なので、Grip 自身のスケールは行列に含めず、回転と平行移動だけを使う。
	// SimpleMathは行ベクトルの右掛けなので、回転してから平行移動する順に掛ける。
	using DirectX::SimpleMath::Matrix;
	gripToItem = Matrix::CreateFromQuaternion(gripTransform->GetLocalRotation())
		* Matrix::CreateTranslation(gripTransform->GetLocalPosition());
	return true;
}

/**
 * @details
 * - Inspector に保存した角度をラジアンへ変換し、Transform と同じ軸順でクォータニオンを作る。
 */
DirectX::SimpleMath::Quaternion ItemComponent::GetHeldEffectorRotation() const
{
	return MathUtility::CreateRotationFromDegrees(mHeldRotation);
}

DirectX::SimpleMath::Vector3 ItemComponent::GetMarkerPosition() const
{
	DirectX::SimpleMath::Vector3 center;
	DirectX::SimpleMath::Vector3 top;
	GetMarkerAnchor(center, top);
	// アイテムが回転していてもマーカーは常に真上へ出るよう、オフセットはワールド空間で加える。
	return top + mMarkerOffset;
}

DirectX::SimpleMath::Vector3 ItemComponent::GetShapeCenter() const
{
	// 底面にある基点へレイを向けると、置かれた棚の面をかすめて遮蔽と誤判定しやすいため、形状の中心を使う。
	DirectX::SimpleMath::Vector3 center;
	DirectX::SimpleMath::Vector3 top;
	GetMarkerAnchor(center, top);
	return center;
}

void ItemComponent::GetMarkerAnchor(DirectX::SimpleMath::Vector3& outCenter, DirectX::SimpleMath::Vector3& outTop) const
{
	const DirectX::SimpleMath::Vector3 pivot = mTransform ? mTransform->GetWorldPosition() : DirectX::SimpleMath::Vector3::Zero;
	outCenter = pivot;
	outTop = pivot;

	// アイテムのモデルは基点が底面にあり、高さも数倍違うため、基点からの固定オフセットでは
	// 背の高いアイテムでマーカーが埋もれる。取得判定に使うBoxColliderの形状から位置を決める。
	const BoxCollider* box = mOwner ? mOwner->GetComponent<BoxCollider>() : nullptr;
	if (!box)
	{
		return;
	}

	box->GetWorldCenterAndTop(outCenter, outTop);
}

void ItemComponent::OnInteracted()
{
	//引数なしの調査でも名前変更の影響を受けないよう、Tagで使用者を特定する。
	GameObject* player = nullptr;
	if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
	{
		player = scene->FindGameObjectWithTag(Tag::Player);
	}
	if (!player)
	{
		std::cerr << "ItemComponent: Player with Tag::PLAYER was not found." << std::endl;
	}
	OnInteracted(player);
}

void ItemComponent::OnInteracted(GameObject* interactor)
{
	//取得済みのアイテムを二重に登録しない。投擲中など派生アイテムが取得を禁止している間も、
	//プロンプトやマーカーの表示と食い違わないよう取得させない
	if (!IsPickupAvailable() || !interactor)
	{
		return;
	}

	PlayerInventory* inventory = interactor->GetComponent<PlayerInventory>();
	if (!inventory)
	{
		std::cerr << "Item pickup failed: PlayerInventory was not found." << std::endl;
		return;
	}

	//空きスロットの探索や所持上限の判定はインベントリ側へ任せる
	if (!inventory->TryAddItem(this))
	{
		std::cerr << "Item pickup failed: the item could not be added to the inventory." << std::endl;
	}
}

ItemUseResult ItemComponent::Use(const ItemUseContext& context)
{
	//対象を必要とする鍵や工具は、何も調べていない状態では使用できない
	if (!context.target)
	{
		return ItemUseResult::Failed;
	}

	for (const auto& component : context.target->mComponents)
	{
		//使用される側のコンポーネントが、渡されたアイテムを受け付ける
		IItemUseTarget* target = dynamic_cast<IItemUseTarget*>(component.get());
		if (!target)
		{
			continue;
		}

		ItemUseResult result = target->OnItemUsed(*this, context);

		//対象への使用成功後に消費する設定なら、インベントリへ消費を通知する
		if (result == ItemUseResult::Succeeded && mConsumeOnSuccessfulUse)
		{
			return ItemUseResult::Consumed;
		}
		if (result != ItemUseResult::Failed)
		{
			return result;
		}
	}

	return ItemUseResult::Failed;
}

void ItemComponent::SetInventoryState(bool isSelected, Transform* holdAnchor)
{
	if (!mOwner)
	{
		return;
	}

	mIsInInventory = true;
	mIsHeld = isSelected && holdAnchor;

	//所持中のアイテムがレイ判定や移動判定を妨げないようにする
	SetColliderEnabled(false);

	if (mTransform)
	{
		if (holdAnchor)
		{
			//カメラの子にすることで、プレイヤーの視点移動へ追従させる
			mTransform->SetParent(holdAnchor, false);
		}

		if (mIsHeld)
		{
			mTransform->SetLocalPosition(mHeldPosition);
			mTransform->SetLocalRotation(mHeldRotation);
			mTransform->SetLocalScale(mHeldScale);
		}
	}

	ApplyHeldLighting();

	//選択中のアイテムだけを有効にして、画面右下へ3Dモデルとして表示する
	mOwner->SetActive(mIsHeld);
}

void ItemComponent::ReleaseToWorld(const DirectX::SimpleMath::Vector3& worldPosition)
{
	if (!mOwner)
	{
		return;
	}

	if (mTransform)
	{
		//カメラとの親子関係を解除して、指定されたワールド座標へ置き直す
		mTransform->SetParent(nullptr, true);
		mTransform->SetWorldPosition(worldPosition);
		mTransform->SetLocalScale(mWorldScale);
	}

	mIsInInventory = false;
	mIsHeld = false;
	ApplyHeldLighting();

	//再び調べて拾えるワールドアイテムの状態へ戻す
	SetColliderEnabled(true);
	mOwner->SetActive(true);
}

void ItemComponent::ApplyHeldLighting()
{
	// 手元のアイテムは暗い部屋でも形を見分けられるようUnlitにする。
	// ワールドに置いてある間や投げている途中は、暗がりで光って見えないよう通常のライティングに戻す。
	if (auto* meshRenderer = mOwner->GetComponent<MeshRenderer>())
	{
		meshRenderer->SetUnlit(mIsHeld);
	}
}

void ItemComponent::SetColliderEnabled(bool enabled)
{
	if (!mOwner)
	{
		return;
	}

	for (const auto& component : mOwner->mComponents)
	{
		if (Collider* collider = dynamic_cast<Collider*>(component.get()))
		{
			collider->SetEnabled(enabled);
		}
	}
}

/**
 * @details
 * - Grip の行列を取得し、原点から Grip までの距離へ手持ち倍率を反映する。
 * - Grip の逆変換を手先の目標へ掛け、手持ちの配置と使用前の予測に共通の持ち物の行列を返す。
 */
DirectX::SimpleMath::Matrix ItemComponent::GetHeldItemToAnchorMatrix(const DirectX::SimpleMath::Vector3& position,
	const DirectX::SimpleMath::Quaternion& rotation) const
{
	using namespace DirectX::SimpleMath;
	Matrix gripToItem = Matrix::Identity;
	TryGetGripToItemMatrix(gripToItem);
	// 原点から Grip までの距離は、手持ちの拡大率に応じて変わる。
	const Vector3 heldScale = mTransform ? mTransform->GetLocalScale() : mHeldScale;
	gripToItem.Translation(gripToItem.Translation() * heldScale);
	return gripToItem.Invert() * Matrix::CreateFromQuaternion(rotation) * Matrix::CreateTranslation(position);
}
