#include "ItemPickupMarker.h"
#include "System/GameLoop/GameTime.h"
#include "Physics/MathUtility.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Interact/IInteractionMarker.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SpriteQuadRenderer.h"
#include "Transform.h"
#include <cmath>

ItemPickupMarker::ItemPickupMarker(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("ShowDistance", "表示距離", mShowDistance, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("ShowAngle", "表示角度", mShowAngle, 0.5f, 0.0f, 180.0f);
	RegisterStringProperty("IconKey", "アイコン", mIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			AssetSelectorGUI::Draw("アイコン", mIconKey, AssetRegistry::GetInstance().GetSpriteMap());
		});
}

void ItemPickupMarker::StartRuntime()
{
	mVisibleMarkers.clear();

	mDetector = mOwner ? mOwner->GetComponent<PlayerDetector>() : nullptr;

}

void ItemPickupMarker::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	(void)deltaTime;
	mVisibleMarkers.clear();

	// 取得キーが効かない状態でマーカーだけ出ると、操作できないのに拾えるように見えるため表示しない。
	if (!mDetector || !mDetector->IsInteractionAvailable())
	{
		return;
	}

	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	Transform* viewTransform = mDetector->GetViewTransform();
	if (!scene || !viewTransform)
	{
		return;
	}

	// 取得プロンプトへ引き継ぐ対象は、調べる操作で実際に拾われる対象と同じものにする。
	// 照準の補正や射程・遮蔽の条件もPlayerDetectorと共通になり、プロンプトが出ているのに拾えない状態を防ぐ。
	const GameObject* pickupTarget = mDetector->FindInteractableObject();

	const DirectX::SimpleMath::Vector3 viewPosition = viewTransform->GetWorldPosition();
	const DirectX::SimpleMath::Vector3 viewForward = viewTransform->GetForward();
	// 角度そのものではなく、正面と対象方向の単位ベクトルのDot積（=角度のcos）で比べ、アイテムごとのacosを省く。
	// cosは角度が大きいほど小さくなるため、Dot積がこの値以上なら表示角度の内側にある。
	const float minFacingDot = std::cos(DirectX::XMConvertToRadians(mShowAngle));

	for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
	{
		// 照準レイはInteractableレイヤーだけを調べるため、それ以外の対象はそもそも調べられない。
		// 所持中で非表示になったアイテムも、ここで除外される。
		if (!object || !object->IsActive() || object->GetLayer() != Layer::Interactable)
		{
			continue;
		}

		// アイテムやスイッチなど、白い円を出す対象だけを扱う。プロンプトを出してよいかの条件は対象の種類ごとに違うため、
		// 対象側の判定に任せる（アイテムは取得処理がEnableを見ないため、無効なItemComponentでも対象になる）。
		const IInteractionMarker* target = PlayerDetector::FindInteractionMarker(object);
		if (!target || !target->IsMarkerEnabled() || !target->IsInteractionPromptAvailable())
		{
			continue;
		}

		// 今すぐ調べられる対象は、表示距離や角度の外でも取得プロンプトへ引き継ぐ対象として記録する。
		// 調べられる範囲がマーカーの表示距離より広い場合でも、調べられるのに何も出ない状態にしない。
		if (object == pickupTarget)
		{
			mVisibleMarkers.push_back({ target->GetMarkerPosition(), target->GetMarkerSize(), true });
			continue;
		}

		// プレイヤーが対象の方を向いている時だけ表示し、背後や視界の端の物にまでマーカーが出て画面が騒がしくならないようにする。
		// Raycastを伴う遮蔽判定より軽いため、先に角度で候補を絞る。
		const DirectX::SimpleMath::Vector3 shapeCenter = target->GetShapeCenter();
		DirectX::SimpleMath::Vector3 toTarget = shapeCenter - viewPosition;
		// カメラと対象がほぼ重なっている場合は向きを決められないため、角度の判定を省いて正面にあるものとして扱う。
		if (toTarget.LengthSquared() > MathUtility::ZeroEpsilon)
		{
			// Dot積を角度のcosとして扱うため、対象への向きを単位ベクトルにそろえる。
			toTarget.Normalize();
			if (viewForward.Dot(toTarget) < minFacingDot)
			{
				continue;
			}
		}

		// 距離と遮蔽の判定はプレイヤーの視点に依存するため、カメラの扱いを含めてPlayerDetectorへ任せる。
		if (!mDetector->IsTargetInView(object, shapeCenter, mShowDistance))
		{
			continue;
		}

		mVisibleMarkers.push_back({ target->GetMarkerPosition(), target->GetMarkerSize(), false });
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
		// 拾える対象には同じ位置へItemPickupPromptが取得キーと名前を出すため、白い円を重ねて描かない。
		if (marker.isPickupTarget)
		{
			continue;
		}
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
		mIconTexture = ResourceManager::LoadTexture(path);
	}
}
