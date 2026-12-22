#include "LighterItem.h"

#include "GameObject.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "SoundManager.h"
#include "Transform.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"

LighterItem::LighterItem(GameObject* owner, int updateOrder)
	: ItemComponent(owner, updateOrder)
{
	SetItemType(ItemType::Tool);
	// モデル名をコードに埋め込まず、モデルを差し替えてもプレハブの設定変更だけで済むようにする。
	RegisterStringProperty("ClosedModelKey", "閉じた状態のモデル", mClosedModelKey, PropertyFlags::Serialize);
	RegisterStringProperty("OpenModelKey", "開いた状態のモデル", mOpenModelKey, PropertyFlags::Serialize);
	// 手入力による打ち間違いを防ぐため、Inspectorでは登録済みモデルの一覧から選ばせる。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const std::map<std::string, std::string>& models = AssetRegistry::GetInstance().GetModelMap();
			AssetSelectorGUI::Draw("閉じた状態のモデル", mClosedModelKey, models);
			AssetSelectorGUI::Draw("開いた状態のモデル", mOpenModelKey, models);
		});
}

LightComponent* LighterItem::FindFlameLight() const
{
    return mOwner->GetComponentInChildren<LightComponent>();
}

bool LighterItem::IsLit() const
{
    const LightComponent* light = FindFlameLight();
    return light && light->IsEnabled();
}

ItemUseResult LighterItem::Use(const ItemUseContext&)
{
    LightComponent* flameLight = FindFlameLight();
    if (!flameLight) return ItemUseResult::Failed;
    // 親の表示状態とは独立させ、所持スロットを切り替えても点火状態が残るようにする。
    const bool isOpen = flameLight->IsEnabled();
    // 閉じた蓋の中から炎が出ないよう、点火・消火と同時に蓋の見た目も切り替える。
    if (MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>())
    {
        const std::string& modelKey = isOpen ? mClosedModelKey : mOpenModelKey;
        // モデルを設定していないプレハブでも、見た目を変えずに点火・消火だけは行えるようにする。
        if (!modelKey.empty()) meshRenderer->SetModel(modelKey, modelKey);
    }
    SoundManager::GetInstance().PlaySE(isOpen ? SELabel::LighterClose : SELabel::LighterOpen);
    flameLight->SetEnabled(!isOpen);
    return ItemUseResult::Succeeded;
}

/**
 * @details
 * - 手に持っていたワールド位置で所持状態を解除し、ライターの親とアイテムの当たり判定をワールド用に戻す。
 * - ライターを非アクティブにし、再び有効になるまで表示や取得の対象から外す。
 */
void LighterItem::DeactivateFromInventory()
{
	// 再び有効にしたときに取得できるよう、所持中のフラグとカメラとの親子関係を解除する。
	DirectX::SimpleMath::Vector3 worldPosition = DirectX::SimpleMath::Vector3::Zero;
	if (mTransform) worldPosition = mTransform->GetWorldPosition();
	ReleaseToWorld(worldPosition);
	mOwner->SetActive(false);
}
