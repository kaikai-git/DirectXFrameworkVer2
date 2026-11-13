#include "ItemPickupPrompt.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Player/PlayerDetector.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "Interact/IInteractionMarker.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "UI/RectTransform.h"
#include "UIText.h"

ItemPickupPrompt::ItemPickupPrompt(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("DetectorObject", "Detector Object", mDetectorObject);
	RegisterGameObjectProperty("KeyIconObject", "Key Icon Object", mKeyIconObject);
	RegisterGameObjectProperty("NameTextObject", "Name Text Object", mNameTextObject);
	RegisterGameObjectProperty("BackgroundObject", "Background Object", mBackgroundObject);
	RegisterGameObjectProperty("MarkerObject", "Marker Object", mMarkerObject);
	RegisterStringProperty("KeyboardIconKey", "Keyboard Icon", mKeyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "Gamepad Icon", mGamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const auto& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("Keyboard Icon", mKeyboardIconKey, images);
			AssetSelectorGUI::Draw("Gamepad Icon", mGamepadIconKey, images);
		});
}

void ItemPickupPrompt::StartRuntime()
{
	ResolveReferences();
	mHasAppliedIcon = false;
	mHasAnchor = false;
	mShowName = false;
	SetVisible(false);
}

void ItemPickupPrompt::UpdateRuntime(float)
{
	ResolveReferences();
	const IInteractionMarker* target = FindFocusedTarget();
	mHasAnchor = target != nullptr;
	if (!target)
	{
		SetVisible(false);
		return;
	}

	// 白い丸のマーカーと同じ位置を指すことで、近づいて調べられる状態になった時に丸から案内へ切り替わって見えるようにする。
	mAnchorWorldPosition = target->GetMarkerPosition();
	const std::string name = target->GetPromptName();
	mShowName = !name.empty();
	if (mNameText && mShowName)
	{
		mNameText->SetText(name);
	}
	ApplyKeyIcon();
	SetVisible(true);
}

void ItemPickupPrompt::DrawUI(Renderer* renderer)
{
	// Edit中は配置確認用の表示を見せるため、位置も表示状態も変えない。
	// 案内を出す対象が無い場合は、UpdateRuntimeで非表示にしてある。
	if (!renderer || !mHasAnchor || !SceneManager::GetInstance().IsRuntimeSession())
	{
		return;
	}

	RectTransform* rectTransform = mOwner ? mOwner->GetRectTransform() : nullptr;
	if (!rectTransform)
	{
		return;
	}

	const float width = static_cast<float>(renderer->GetWidth());
	const float height = static_cast<float>(renderer->GetHeight());
	// AnchoredPositionは親の矩形の中心からの相対位置なので、親の中心を基準にする。親が無いルートは画面中心が基準になる。
	DirectX::SimpleMath::Vector2 parentCenter(width * 0.5f, height * 0.5f);
	if (const RectTransform* parent = rectTransform->GetParent())
	{
		const UIRect parentRect = parent->ResolveRect(width, height);
		parentCenter = { parentRect.left + parentRect.width * 0.5f, parentRect.top + parentRect.height * 0.5f };
	}

	// GameViewとSceneViewは別のカメラと解像度で描画されるため、描画のたびにそのウィンドウのカメラで位置を求め直す。
	// UIパスでもRendererにはScene Passで設定したカメラの行列が残っているので、それをそのまま使う。
	DirectX::SimpleMath::Vector2 anchoredPosition;
	const bool isInFront = TryProjectToAnchoredPosition(mAnchorWorldPosition, renderer->GetViewMatrix(),
		renderer->GetProjectionMatrix(), width, height, parentCenter, anchoredPosition);

	// SceneViewのカメラからは対象が背後にあることもあるため、そのウィンドウでは部品を隠す。
	// 表示状態はウィンドウごとの描画の直前に毎回決め直すので、他のウィンドウの表示には影響しない。
	SetVisible(isInFront);
	if (isInFront)
	{
		rectTransform->SetAnchoredPosition(anchoredPosition);
	}
}

bool ItemPickupPrompt::TryProjectToAnchoredPosition(
	const DirectX::SimpleMath::Vector3& worldPosition,
	const DirectX::SimpleMath::Matrix& view,
	const DirectX::SimpleMath::Matrix& projection,
	float screenWidth,
	float screenHeight,
	const DirectX::SimpleMath::Vector2& parentCenter,
	DirectX::SimpleMath::Vector2& outPosition)
{
	// SimpleMathは行ベクトルで計算するため、ワールド座標にビュー行列、プロジェクション行列の順で掛けてクリップ座標にする。
	const DirectX::SimpleMath::Vector4 clip = DirectX::SimpleMath::Vector4::Transform(
		DirectX::SimpleMath::Vector4(worldPosition.x, worldPosition.y, worldPosition.z, 1.0f), view * projection);

	// 透視投影のwはカメラ前方への距離に相当する。0以下（カメラの真横や背後）では透視除算で符号が反転し、
	// 画面上の誤った位置へ出てしまうため、変換できないものとして扱う。0に極めて近い場合も除算が発散するため除外する。
	constexpr float MinClipW = 0.0001f;
	if (clip.w <= MinClipW)
	{
		return false;
	}

	// 正規化デバイス座標は中央が原点で右・上が正の-1～1。UIは左上原点で下向きが正のピクセル座標のため、
	// Yの向きを反転してから画面サイズへ広げる。
	const float ndcX = clip.x / clip.w;
	const float ndcY = clip.y / clip.w;
	const float screenX = (ndcX + 1.0f) * 0.5f * screenWidth;
	const float screenY = (1.0f - ndcY) * 0.5f * screenHeight;
	outPosition = { screenX - parentCenter.x, screenY - parentCenter.y };
	return true;
}

void ItemPickupPrompt::ResolveReferences()
{
	GameObject* detectorObject = mDetectorObject.Get();
	// 指定先が消えた場合は別の検出器へ乗り換えず、未設定の場合だけプレイヤーを補う。
	if (mDetectorObject.GetUUID().empty())
	{
		if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
		{
			detectorObject = scene->FindGameObjectWithTag(Tag::Player);
		}
	}
	mPlayerDetector = detectorObject ? detectorObject->GetComponent<PlayerDetector>() : nullptr;

	GameObject* keyObject = mKeyIconObject.Get();
	Image* keyIcon = keyObject ? keyObject->GetComponent<Image>() : nullptr;
	// 旧ポインタは参照せず、表示先の差し替え時には同じ画像キーでも新しい部品へ適用する。
	if (keyIcon != mKeyIcon)
	{
		mHasAppliedIcon = false;
	}
	mKeyIcon = keyIcon;
	GameObject* nameObject = mNameTextObject.Get();
	mNameText = nameObject ? nameObject->GetComponent<UIText>() : nullptr;
	GameObject* backgroundObject = mBackgroundObject.Get();
	mBackground = backgroundObject ? backgroundObject->GetComponent<Image>() : nullptr;
	GameObject* markerObject = mMarkerObject.Get();
	mMarker = markerObject ? markerObject->GetComponent<Image>() : nullptr;
}

const IInteractionMarker* ItemPickupPrompt::FindFocusedTarget() const
{
	// UI操作中や検出無効時は、実際には使えない取得キーを表示しない。
	// 判定は白い丸のマーカー表示と共通にし、片方だけが表示される状態を防ぐ。
	if (!mPlayerDetector || !mPlayerDetector->IsInteractionAvailable() || !mPlayerDetector->CanInteract())
	{
		return nullptr;
	}

	const IInteractionMarker* target = PlayerDetector::FindInteractionMarker(mPlayerDetector->FindInteractableObject());
	// 案内を出せる条件は対象ごとに違うため、対象側の判定に任せる。
	// アイテムのOnInteractedはEnableを条件にしないため、無効なItemComponentも除外されない。
	return target && target->IsInteractionPromptAvailable() ? target : nullptr;
}

void ItemPickupPrompt::SetVisible(bool visible)
{
	if (mKeyIcon)
	{
		mKeyIcon->SetEnabled(visible);
	}
	// スイッチなど名前の無い対象では、空の帯が出ないよう名前と帯をまとめて隠す。
	const bool nameVisible = visible && mShowName;
	if (mNameText)
	{
		mNameText->SetEnabled(nameVisible);
	}
	if (mBackground)
	{
		mBackground->SetEnabled(nameVisible);
	}
	if (mMarker)
	{
		mMarker->SetEnabled(visible);
	}
}

void ItemPickupPrompt::ApplyKeyIcon()
{
	if (!mKeyIcon)
	{
		return;
	}
	const DeviceType device = InputSystem::GetActiveDevice();
	const std::string& key = device == DeviceType::GamePad ? mGamepadIconKey : mKeyboardIconKey;
	if (mHasAppliedIcon && mAppliedDevice == device && mAppliedIconKey == key)
	{
		return;
	}
	mKeyIcon->SetImage(key);
	mAppliedDevice = device;
	mAppliedIconKey = key;
	mHasAppliedIcon = true;
}
