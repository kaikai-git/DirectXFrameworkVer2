#include "ItemPickupMarker.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerDetector.h"
#include "GameObject.h"
#include "ResourseManager.h"
#include "SceneManager.h"
#include "SpriteQuadRenderer.h"

ItemPickupMarker::ItemPickupMarker(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("ShowDistance", "Show Distance", mShowDistance, 0.1f, 0.1f, 100.0f);
	RegisterStringProperty("IconKey", "Icon", mIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			AssetSelectorGUI::Draw("Icon", mIconKey, AssetRegistry::GetInstance().GetSpriteMap());
		});
}

void ItemPickupMarker::StartRuntime()
{
	mVisibleMarkers.clear();

	mDetector = mOwner ? mOwner->GetComponent<PlayerDetector>() : nullptr;

}

void ItemPickupMarker::UpdateRuntime(float deltaTime)
{
	(void)deltaTime;
	mVisibleMarkers.clear();

	// 取得キーが効かない状態でマーカーだけ出ると、操作できないのに拾えるように見えるため表示しない。
	if (!mDetector || !mDetector->IsInteractionAvailable())
	{
		return;
	}

	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene)
	{
		return;
	}

	for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
	{
		// 照準レイはInteractableレイヤーだけを調べるため、それ以外のアイテムはそもそも取得できない。
		// 所持中で非表示になったアイテムも、ここで除外される。
		if (!object || !object->GetActive() || object->GetLayer() != Layer::Interactable)
		{
			continue;
		}

		ItemComponent* item = object->GetComponent<ItemComponent>();
		// 取得処理はItemComponentのEnableを条件にしないため、取得プロンプトと同じく無効でも対象にする。
		if (!item || !item->IsMarkerEnabled() || !item->IsPickupAvailable())
		{
			continue;
		}

		// 距離と遮蔽の判定はプレイヤーの視点に依存するため、カメラの扱いを含めてPlayerDetectorへ任せる。
		if (!mDetector->IsTargetInView(object, item->GetShapeCenter(), mShowDistance))
		{
			continue;
		}

		mVisibleMarkers.push_back({ item->GetMarkerPosition(), item->GetMarkerSize() });
	}
}

void ItemPickupMarker::DrawWorldUI(Renderer* renderer)
{
	if (!renderer || mVisibleMarkers.empty())
	{
		return;
	}

	LoadIconTexture();
	if (!mIconTexture)
	{
		return;
	}

	for (const Marker& marker : mVisibleMarkers)
	{
		SpriteQuadRenderer::DrawBillboard(renderer, *mIconTexture, marker.position, marker.size);
	}
}

void ItemPickupMarker::LoadIconTexture()
{
	// Inspectorで画像を変えた場合にも追従しつつ、毎フレームのパス検索を避ける。
	if (mLoadedIconKey == mIconKey)
	{
		return;
	}

	mLoadedIconKey = mIconKey;
	mIconTexture.reset();
	// LoadTextureは読み込みに失敗するとassertで停止するため、登録されていないキーでは呼ばない。
	const std::string path = AssetRegistry::GetInstance().GetSpritePath(mIconKey);
	if (!path.empty())
	{
		mIconTexture = ResourseManager::LoadTexture(path);
	}
}
