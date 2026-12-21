#include "ItemPickupPrompt.h"
#include "Physics/MathUtility.h"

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

ItemPickupPrompt::ItemPickupPrompt(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("DetectorObject", "検出オブジェクト", mDetectorObject);
	RegisterGameObjectProperty("KeyIconObject", "キーアイコンオブジェクト", mKeyIconObject);
	RegisterGameObjectProperty("NameTextObject", "名前テキストオブジェクト", mNameTextObject);
	RegisterGameObjectProperty("BackgroundObject", "背景オブジェクト", mBackgroundObject);
	RegisterGameObjectProperty("MarkerObject", "マーカーオブジェクト", mMarkerObject);
	RegisterStringProperty("KeyboardIconKey", "キーボードアイコン", mKeyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "ゲームパッドアイコン", mGamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const std::map<std::string, std::string>& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("キーボードアイコン", mKeyboardIconKey, images);
			AssetSelectorGUI::Draw("ゲームパッドアイコン", mGamepadIconKey, images);
		});
}

void ItemPickupPrompt::StartRuntime()
{
	ResolveReferences();
	mKeyIconApplier.Reset();
	mHasAnchor = false;
	mShowName = false;
	SetVisible(false);
}

void ItemPickupPrompt::UpdateRuntime()
{
	ResolveReferences();
	const IInteractionMarker* target = FindFocusedTarget();
	mHasAnchor = target != nullptr;
	if (!target)
	{
		SetVisible(false);
		return;
	}

	// 白い丸のマーカーと同じ位置を指すことで、近づいて調べられる状態になった時に丸からプロンプトへ切り替わって見えるようにする。
	mAnchorWorldPosition = target->GetMarkerPosition();
	const std::string name = target->GetPromptName();
	mShowName = !name.empty();
	if (mNameText && mShowName)
	{
		mNameText->SetText(name);
	}
	mKeyIconApplier.Apply(mKeyIcon, mKeyboardIconKey, mGamepadIconKey);
	SetVisible(true);
}

void ItemPickupPrompt::DrawUI(Renderer* renderer)
{
	// Edit中は配置確認用の表示を見せるため、位置も表示状態も変えない。
	// プロンプトを出す対象が無い場合は、UpdateRuntimeで非表示にしてある。
	if (!renderer || !mHasAnchor || !SceneManager::GetInstance().IsRuntimeSession())
	{
		return;
	}

	RectTransform* rectTransform = mOwner->GetRectTransform();
	if (!rectTransform)
	{
		return;
	}

	const float width = static_cast<float>(renderer->GetWidth());
	const float height = static_cast<float>(renderer->GetHeight());
	// AnchoredPositionは親の矩形の中でアンカーが指す点からの相対位置なので、その点を基準にする。
	// 親が無いルートは画面全体が親の矩形になる。既定のアンカーでは親の中心が基準になる。
	UIRect parentRect{ 0.0f, 0.0f, width, height };
	if (const RectTransform* parent = rectTransform->GetParent())
	{
		parentRect = parent->ResolveRect(width, height);
	}
	const DirectX::SimpleMath::Vector2& anchor = rectTransform->GetAnchor();
	const DirectX::SimpleMath::Vector2 anchorPoint(
		parentRect.left + parentRect.width * anchor.x, parentRect.top + parentRect.height * anchor.y);

	// PlayとPauseでは映すカメラが入れ替わり、ウィンドウの大きさも変わるため、描画のたびにそのとき映しているカメラで位置を求め直す。
	// UIパスでもRendererにはScene Passで設定したカメラの行列が残っているので、それをそのまま使う。
	DirectX::SimpleMath::Vector2 anchoredPosition;
	const bool isInFront = TryProjectToAnchoredPosition(mAnchorWorldPosition, renderer->GetViewMatrix(),
		renderer->GetProjectionMatrix(), width, height, anchorPoint, anchoredPosition);

	// シーンカメラからは対象が背後にあることもあるため、その間はUI要素を隠す。
	// 表示状態は描画の直前に毎回決め直すので、映すカメラが戻れば再び表示される。
	SetVisible(isInFront);
	if (isInFront)
	{
		// 投影結果は画面上のピクセルなので、親の描画倍率を除いてレイアウト単位に戻す。
		rectTransform->SetAnchoredPosition(anchoredPosition / parentRect.scale);
	}
}

bool ItemPickupPrompt::TryProjectToAnchoredPosition(
	const DirectX::SimpleMath::Vector3& worldPosition,
	const DirectX::SimpleMath::Matrix& view,
	const DirectX::SimpleMath::Matrix& projection,
	float screenWidth,
	float screenHeight,
	const DirectX::SimpleMath::Vector2& anchorPoint,
	DirectX::SimpleMath::Vector2& outPosition)
{
	// SimpleMathは行ベクトルで計算するため、ワールド座標にビュー行列、プロジェクション行列の順で掛けてクリップ座標にする。
	const DirectX::SimpleMath::Vector4 clip = DirectX::SimpleMath::Vector4::Transform(
		DirectX::SimpleMath::Vector4(worldPosition.x, worldPosition.y, worldPosition.z, 1.0f), view * projection);

	// 透視投影のwはカメラ前方への距離に相当する。0以下（カメラの真横や背後）では透視除算で符号が反転し、
	// 画面上の誤った位置へ出てしまうため、変換できないものとして扱う。0に極めて近い場合も除算が発散するため除外する。
	if (clip.w <= MathUtility::ZeroEpsilon)
	{
		return false;
	}

	// 正規化デバイス座標は中央が原点で右・上が正の-1～1。UIは左上原点で下向きが正のピクセル座標のため、
	// Yの向きを反転してから画面サイズへ広げる。
	const float ndcX = clip.x / clip.w;
	const float ndcY = clip.y / clip.w;
	const float screenX = (ndcX + 1.0f) * 0.5f * screenWidth;
	const float screenY = (1.0f - ndcY) * 0.5f * screenHeight;
	outPosition = { screenX - anchorPoint.x, screenY - anchorPoint.y };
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
	// 表示先が差し替わった場合は、DeviceKeyIconが同じ画像キーでも新しいUI要素へ設定し直す。
	mKeyIcon = keyObject ? keyObject->GetComponent<Image>() : nullptr;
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
	// プロンプトを出せる条件は対象ごとに違うため、対象側の判定に任せる。
	// アイテムのOnInteractedはEnableを条件にしないため、無効なItemComponentも除外されない。
	return target && target->IsInteractionPromptAvailable() ? target : nullptr;
}

void ItemPickupPrompt::SetVisible(bool visible)
{
	if (mKeyIcon)
	{
		mKeyIcon->SetEnabled(visible);
	}
	// 名前の無い対象では、空のバナーが出ないよう名前とバナーをまとめて隠す。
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
