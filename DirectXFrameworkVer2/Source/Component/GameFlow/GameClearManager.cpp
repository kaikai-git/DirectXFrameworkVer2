#include "GameClearManager.h"

#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Component/Common/Collider/MeshCollider.h"
#include "Physics/CollisionMath.h"
#include "Component/UI/FadeBehaviour.h"
#include "GameOverManager.h"
#include "InputAction.h"
#include "Player/PlayerCapture.h"
#include "Player/PlayerMover.h"
#include "FirstPersonCamera.h"
#include "Camera/CameraAnimation.h"
#include "SceneManager.h"
#include "Transform.h"
#include "Component/UI/UIText.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>

/**
 * @brief クリア条件と表示先をInspectorで指定し、既存のScene保存形式で保持する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
GameClearManager::GameClearManager(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("PlayerObject", "プレイヤーオブジェクト", mPlayerObject);
	RegisterGameObjectProperty("ClearColliderObject", "クリア判定オブジェクト", mClearColliderObject);
	RegisterGameObjectProperty("FadeObject", "フェードオブジェクト", mFadeObject);
	RegisterGameObjectProperty("GameClearTitleObject", "クリア表示オブジェクト", mGameClearTitleObject);
	// タイトルへ戻る操作はUIの決定なので、キーボードはEnter、ゲームパッドはAの画像を既定にする。
	// 操作ガイドのバナーはデバイスが変わっても同じ枠に画像を出すため、横長のEnterに合わせて、Aも同じ縦横比の画像を使う。
	mReturnHint.label = "タイトルに戻る";
	mReturnHint.keyboardIconKey = "prompt_key_enter";
	mReturnHint.gamepadIconKey = "prompt_pad_a_wide";
	RegisterGameObjectProperty("ReturnHintBannerObject", "戻る操作ガイドバナーオブジェクト", mReturnHint.bannerObject);
	RegisterStringProperty("ReturnHintLabel", "戻る操作ガイドのテキスト", mReturnHint.label);
	RegisterStringProperty("ReturnKeyboardIconKey", "戻る操作のキーボードアイコン", mReturnHint.keyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("ReturnGamepadIconKey", "戻る操作のゲームパッドアイコン", mReturnHint.gamepadIconKey, PropertyFlags::Serialize);
	RegisterFloatProperty("FadeOutDuration", "フェードアウト時間 (秒)", mFadeOutDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("ContactMargin", "接触判定の余裕", mContactMargin, 0.01f, 0.0f, 1.0f);
	// 手動クリアはデバッグ操作だけに留め、SceneやSnapshotへ要求を保存しない。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			ImGui::BeginDisabled(!CanRequestClear());
			if (ImGui::Button("今すぐクリア")) RequestGameClear();
			ImGui::EndDisabled();
		});
}

bool GameClearManager::CanRequestClear() const
{
	return SceneManager::GetInstance().IsSimulationRunning() && IsEnabled() && mOwner->IsActive()
		&& mPhase == Phase::WaitingForContact && !mClearRequested;
}

/** @brief GUIから直接演出を進めず、Play中のRuntime更新へ一度だけ手動クリアを予約する */
void GameClearManager::RequestGameClear()
{
	if (CanRequestClear()) mClearRequested = true;
}

/** @brief Runtime用状態を初期化し、Editで配置を確認できるクリア文字を暗転完了まで非表示にする */
void GameClearManager::StartRuntime()
{
	mPhase = Phase::WaitingForContact;
	mClearRequested = false;
	mWaitingForDecisionRelease = true;
	// 操作ガイドのバナーは自身のStartRuntimeで非表示から始まるため、ここでは表示先を取得するだけでよい。
	mReturnHint.ResolveBanner();

	UIText* title = GetClearTitle();
	if (!title) return;
	title->SetText(ClearTitleText);
	SetClearTitleVisible(false);
}

/**
 * @brief 到達を検知して暗転を開始し、文字表示後の新しい決定入力だけでタイトルへ戻る
 */
void GameClearManager::UpdateRuntime()
{
	// 演出の経過時間と完了判定はFadeBehaviourが管理し、このComponentは状態遷移だけを扱う。
	switch (mPhase)
	{
	case Phase::WaitingForContact:
		UpdateWaitingForContact();
		break;
	case Phase::ClearVisible:
		UpdateClearVisible();
		break;
	case Phase::FadingOut:
	case Phase::TransitionRequested:
		// 暗転は完了通知を待ち、Scene変更の予約後は追加の決定を受け付けない。
		break;
	}
}

void GameClearManager::UpdateWaitingForContact()
{
	if (!mClearRequested && !IsTouchingClearCollider()) return;

	// GUI要求も通常の接触と同じ演出へ合流させ、描画中にゲーム状態を変更しない。
	mClearRequested = false;
	BeginClear();
}

void GameClearManager::UpdateClearVisible()
{
	// 暗転中に押された決定を持ち越さず、文字を見てから改めて押した入力で遷移する。
	if (mWaitingForDecisionRelease)
	{
		if (!InputAction::Pressed(Action::Decide) && !InputAction::Triggered(Action::Decide))
		{
			mWaitingForDecisionRelease = false;
		}
		return;
	}
	if (!InputAction::Triggered(Action::Decide)) return;

	mPhase = Phase::TransitionRequested;
	SceneManager::GetInstance().RequestChangeScene(SceneName::Title);
}

UIText* GameClearManager::GetClearTitle() const
{
	GameObject* titleObject = mGameClearTitleObject.Get();
	if (!titleObject) return nullptr;
	return titleObject->GetComponent<UIText>();
}

void GameClearManager::SetClearTitleVisible(bool visible)
{
	UIText* title = GetClearTitle();
	if (!title) return;
	title->SetEnabled(visible);
}

FadeBehaviour* GameClearManager::GetAvailableFade() const
{
	GameObject* fadeObject = mFadeObject.Get();
	if (!fadeObject) return nullptr;
	FadeBehaviour* fade = fadeObject->GetComponent<FadeBehaviour>();
	if (!fade || !fadeObject->IsActive() || !fade->IsEnabled()) return nullptr;
	return fade;
}

/**
 * @details
 * - プレイヤーとゴールが有効か確認し、掴まれている場合はクリア判定を行わない
 * - 両方のColliderが有効ならプレイヤーのカプセルとゴールの接触を調べる
 */
bool GameClearManager::IsTouchingClearCollider() const
{
	GameObject* player = mPlayerObject.Get();
	GameObject* goal = mClearColliderObject.Get();
	if (!player || !goal || player == goal) return false;
	if (!player->IsActive() || !goal->IsActive()) return false;

	const PlayerCapture* capture = player->GetComponent<PlayerCapture>();
	if (capture && capture->IsCaptured()) return false;

	const CapsuleCollider* playerCollider = player->GetComponent<CapsuleCollider>();
	const Collider* goalCollider = goal->GetComponent<Collider>();
	if (!playerCollider || !goalCollider) return false;
	if (!playerCollider->IsEnabled() || !goalCollider->IsEnabled()) return false;
	if (!goal->GetTransform()) return false;

	return IsCapsuleTouchingCollider(*playerCollider, *goalCollider);
}

bool GameClearManager::IsCapsuleTouchingCollider(const CapsuleCollider& playerCollider, const Collider& goalCollider) const
{
	Physics::Capsule capsule = playerCollider.GetWorldCapsule();
	// PlayerMoverはskinWidth分だけ壁の手前で止まるため、判定用の半径だけを広げて接触を拾う。
	// ワールド空間で補正することで、スケールやしゃがみ姿勢が変わっても隙間の単位を維持する。
	capsule.radius += std::isfinite(mContactMargin) ? (std::max)(mContactMargin, 0.0f) : DefaultContactMargin;
	// シーン全体の最初の接触を使うと床などに隠されるため、指定されたColliderだけを照合する。
	if (const BoxCollider* box = dynamic_cast<const BoxCollider*>(&goalCollider))
	{
		DirectX::SimpleMath::Vector3 normal, position;
		return CollisionMath::CapsuleOverlapsBox(capsule, box->GetWorldBox(), normal, position);
	}
	if (const CapsuleCollider* targetCapsule = dynamic_cast<const CapsuleCollider*>(&goalCollider))
	{
		return CollisionMath::CapsuleOverlapsCapsule(capsule, targetCapsule->GetWorldCapsule());
	}
	if (const MeshCollider* mesh = dynamic_cast<const MeshCollider*>(&goalCollider))
	{
		return mesh->IntersectsCapsule(capsule.bottom, capsule.top, capsule.radius);
	}
	return false;
}

/** @brief 暗転要求が成立してからクリア状態へ移り、ゲームオーバー演出との競合を防ぐ */
void GameClearManager::BeginClear()
{
	if (!TryStartClearFade()) return;

	// フェードを受理した後にだけ操作を止め、表示先の不備でゲーム操作を失わないようにする。
	mPhase = Phase::FadingOut;
	InputAction::ChangeActionMap(ActionMap::UI);
	StopPlayerMovement();
	StopFirstPersonCameras();
	DisableGameOverManagers();
}

bool GameClearManager::TryStartClearFade()
{
	FadeBehaviour* fade = GetAvailableFade();
	if (!fade) return false;
	UIText* title = GetClearTitle();
	if (!title || !title->GetOwner()->IsActive()) return false;

	GameObjectReference managerObject;
	managerObject.Set(mOwner);
	// 完了までに管理Componentが削除されても解放済みのthisを使わないよう、UUIDで再取得する。
	return fade->RequestFade([managerObject]
		{
			GameObject* owner = managerObject.Get();
			if (!owner) return;
			GameClearManager* manager = owner->GetComponent<GameClearManager>();
			if (!manager) return;
			manager->ShowClearTitle();
		}, FadeType::FadeOut, mFadeOutDuration);
}

void GameClearManager::StopPlayerMovement()
{
	GameObject* player = mPlayerObject.Get();
	if (!player) return;
	PlayerMover* mover = player->GetComponent<PlayerMover>();
	if (!mover) return;
	mover->SetEnabled(false);
}

/**
 * @details
 * - クリア後に敵が接近しても視点が切り替わらないよう、子カメラの視点操作とジャンプスケアを停止する
 */
void GameClearManager::StopFirstPersonCameras()
{
	GameObject* player = mPlayerObject.Get();
	if (!player) return;
	for (GameObject* child : player->GetChildren())
	{
		FirstPersonCamera* camera = child->GetComponent<FirstPersonCamera>();
		if (camera) camera->SetEnabled(false);
		CameraAnimation* animation = child->GetComponent<CameraAnimation>();
		if (animation) animation->SetEnabled(false);
	}
}

void GameClearManager::DisableGameOverManagers()
{
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene) return;
	// クリア成立後に敵に掴まれても、GameOverの文字やボタンを重ねて表示しない。
	for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
	{
		GameOverManager* gameOver = object->GetComponent<GameOverManager>();
		if (!gameOver) continue;
		gameOver->SetEnabled(false);
	}
}

/** @brief 黒画面への到達後に文字を表示し、決定入力を一度解放してから受け付ける */
void GameClearManager::ShowClearTitle()
{
	if (mPhase != Phase::FadingOut) return;
	SetClearTitleVisible(true);
	// 黒い画面で何を押せば進めるか分からないまま止まらないよう、クリアの文字と同時に戻る操作のキーを表示する。
	mReturnHint.Show();
	mWaitingForDecisionRelease = true;
	mPhase = Phase::ClearVisible;
}
