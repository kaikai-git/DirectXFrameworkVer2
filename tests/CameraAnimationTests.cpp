#include "CameraAnimation.h"
#include "Component/GameFlow/GameOverManager.h"
#include "Component/UI/Image.h"
#include "Component/UI/FadeBehaviour.h"
#include <imgui.h>
#include <imgui_internal.h>
#include "FirstPersonCamera.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyAttack.h"
#include "NavMeshAgent.h"
#include "PlayerCapture.h"
#include "PlayerMover.h"
#include "SoundManager.h"
#include "UI/UIText.h"
#include <chrono>
#include "CameraComponent.h"
#include "Animation/Animator.h"
#include "Game.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "RenderTestSupport.h"
#include "Transform.h"
#include <cmath>
#include <iostream>

using namespace DirectX::SimpleMath;

/** @brief カメラの保存、敵基準の補間、GameViewとSceneViewのプレビューを検証する */
namespace
{
	/**
	 * @brief ジャンプスケアのキーを編集して保存後も同じ視点が得られることを調べる
	 * @param source 配布シーンから読み込んだ設定
	 * @details
	 * - 別のカメラに設定を復元し、キーの追加、移動、重複の拒否と削除を確認する
	 * - 回転と縮尺のある敵を基準に、カメラの位置と向きを検査する
	 */
	void TestKeys(CameraAnimation& source)
	{
		GameObject camera, enemy;
		CameraAnimation* copy = camera.AddComponent<CameraAnimation>();
		const nlohmann::json saved = source.SaveComponent();
		copy->LoadComponent(saved);
		Require(copy->SaveComponent() == saved && saved.contains("JumpscareKeys"), "ジャンプスケアの保存と復元");
		Require(copy->GetDuration() == 0.75f, "ジャンプスケアの尺");
		const std::optional<size_t> inserted = copy->SetKey(copy->Evaluate(0.03f));
		Require(inserted == 1 && !copy->SetKey({ 0.03f }), "重複を拒否");
		Require(!copy->SetKey({ -1.0f }, inserted), "負の時刻を拒否");
		const std::optional<size_t> moved = copy->SetKey({ 4.0f, { 0, 2, 3 }, { 0, 180, 0 } }, inserted);
		Require(moved && *moved == copy->GetKeys().size() - 1, "複数のキーをまたいで移動");
		Transform* root = enemy.GetTransform();
		root->SetWorldPosition({ 10, 0, 10 });
		root->SetLocalRotation(0, 90, 0);
		root->SetLocalScale(0.2f, 0.2f, 0.2f);
		// 敵の正面が+Xなので、足元から前へ3だけ進めたカメラの視線は-Xを向く。
		const Matrix world = copy->GetView(*root, 4).Invert();
		Require(Vector3::Distance(world.Translation(), { 13, 2, 10 }) < 0.001f &&
			Vector3::TransformNormal(Vector3::UnitZ, world).x < -0.999f, "敵の向きに追従し、縮尺は除く");
		copy->RemoveKey(*moved);
		Require(copy->SaveComponent() == saved, "追加したキーの削除で元の設定に戻る");
	}

	/**
	 * @brief 読み込んだクリップの指定ボーンを、敵の縮尺を反映した足元基準の位置に変換する
	 * @param enemy シーンに配置した敵
	 * @param clip サンプリングするクリップ
	 * @param time 再生時刻（秒）
	 * @param name ボーン名
	 * @return 敵の足元からの相対位置（ワールド単位）
	 * @details
	 * - 指定時刻のポーズを組み立て、対象のボーンを探す
	 * - シーンでの配置とモデルの正面補正を反映してから、足元を原点とする空間へ戻す
	 */
	Vector3 SampleBone(GameObject& enemy, const AnimationClip& clip, float time, const char* name)
	{
		const SkeletalMesh* mesh = enemy.GetComponent<SkeletalMeshRenderer>()->GetMesh();
		std::vector<Matrix> nodes;
		mesh->EvaluatePose(&clip, time, nodes);
		const int index = mesh->FindNodeIndex(name);
		Require(index >= 0, "演出に使うボーンがありません");
		const Matrix world = nodes.at(index) * enemy.GetComponent<Animator>()->GetPoseRecord().modelToWorld;
		// カメラのキーと同じ距離で比較するため、ワールド行列から敵の位置と回転だけを除く。
		Transform* root = enemy.GetTransform();
		Matrix basis = Matrix::CreateFromQuaternion(root->GetWorldRotation());
		basis.Translation(root->GetWorldPosition());
		return (world * basis.Invert()).Translation();
	}

	/**
	 * @brief ImGuiのマウス操作を再現し、カメラと敵の再生時刻を照合する
	 * @param animation 配布シーンのゲームカメラ
	 * @param window GameViewとして使う非表示ウィンドウ
	 * @param sceneView 同じ敵をシーンカメラで描画するウィンドウ
	 * @details
	 * - 実際のシーンにある敵とジャンプスケアのクリップを取得する
	 * - Inspectorから開き、シークした時刻のポーズを両ビューが共有し、GameViewだけ視点が変わることを確認する
	 * - マーカーの移動と再生終了時の視点を確認し、敵とゲームカメラの設定が変わっていないか調べる
	 * - ウィンドウを閉じて開き直し、ドッキングしたまま表示できるか調べる
	 */
	void TestPreview(CameraAnimation& animation, WindowManager& window, WindowManager& sceneView)
	{
		Renderer& renderer = window.GetRenderer();
		GameObject* enemy = animation.GetEnemy();
		Require(enemy && enemy->GetComponent<SkeletalMeshRenderer>(), "敵の参照");
		Animator* animator = enemy->GetComponent<Animator>();
		const nlohmann::json saved = animator->SaveComponent();
		Require(animator->GetFinalPose(), "編集前のポーズを取得");
		const std::vector<Matrix> originalPose = *animator->GetFinalPose();
		const Matrix cameraWorld = animation.GetOwner()->GetTransform()->GetWorldMatrix();
		ImGuiContext* context = ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.DisplaySize = { 900, 700 };
		unsigned char* pixels;
		int width, height;
		io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		// 本体のWin32バックエンドと同じく、メインビューポートにGameViewのハンドルを渡す。
		ImGui::GetMainViewport()->PlatformHandleRaw = window.GetWindowHandle();
		const auto inspector = [&]()
		{
			ImGui::NewFrame();
			ImGui::SetNextWindowPos({ 610, 20 });
			ImGui::SetNextWindowSize({ 285, 400 });
			ImGui::Begin("Inspector");
			animation.DebugComponent();
			const ImVec2 button = ImGui::GetItemRectMin();
			ImGui::End();
			ImGui::Render();
			return button;
		};
		const auto openTimeline = [&]()
		{
			const ImVec2 button = inspector();
			io.AddMousePosEvent(button.x + 6, button.y + 6);
			inspector();
			io.AddMouseButtonEvent(0, true);
			inspector();
			io.AddMouseButtonEvent(0, false);
			inspector();
		};
		openTimeline();

		// Inspectorの選択を外したまま、シーンと同じ順序で更新してから描画する。
		ImGui::NewFrame();
		constexpr const char* TimelineTitle = "ジャンプスケアのカメラアニメーション";
		ImGui::SetWindowPos(TimelineTitle, { 20, 20 });
		const auto draw = [&]()
		{
			ImGui::Render();
			animation.UpdateEditor(0.016f);
			animator->LateUpdateEditor(0.016f);
			const std::uint64_t updatedSerial = animator->GetPoseRecord().serial;
			renderer.BeginScenePass();
			window.GetActiveCamera()->SetCamera(&renderer);
			const Matrix sceneCameraView = renderer.GetViewMatrix();
			ImGui::NewFrame();
			Require(animator->GetPoseRecord().serial == updatedSerial, "GameViewの描画前にポーズを再計算しない");
			return renderer.GetViewMatrix() != sceneCameraView;
		};
		const auto click = [&](float x, float y)
		{
			io.AddMousePosEvent(x, y);
			draw();
			io.AddMouseButtonEvent(0, true);
			draw();
			io.AddMouseButtonEvent(0, false);
			draw();
			// 描画後のタイムライン操作は、次のGameViewの描画に反映される。
			return draw();
		};
		Require(!draw(), "編集開始時はシーンカメラを維持");
		const ImGuiStyle& style = ImGui::GetStyle();
		const float row = ImGui::GetFrameHeightWithSpacing();
		const float first = 20 + ImGui::GetFrameHeight() + style.WindowPadding.y;
		const float controls = first + ImGui::GetTextLineHeightWithSpacing();
		const float left = 20 + style.WindowPadding.x + 12;
		const float span = 580 - 2 * style.WindowPadding.x - 24;
		const float timeline = controls + 2 * row;
		Require(click(left, controls + 8), "プレビュー開始");
		// 初期表示の中央を押すと、ジャンプスケアの半分の時刻に移る。マウスのピクセル単位の丸めだけを許容する。
		click(left + span * 0.5f, timeline + 8);
		const std::shared_ptr<const AnimationClip> clip = Animator::LoadAnimationClip(animation.GetClipKey());
		Require(clip && clip->key == "Warden_Jumpscare" && std::abs(clip->GetDurationSeconds() - 0.75) < 0.01,
			"ジャンプスケアのクリップ");
		const SkeletalMesh* mesh = enemy->GetComponent<SkeletalMeshRenderer>()->GetMesh();
		std::vector<Matrix> expectedPose;
		mesh->EvaluatePose(clip.get(), 0.375f, expectedPose);
		Require(animator->GetFinalPose() && *animator->GetFinalPose() == expectedPose, "シークした時刻のポーズを表示");
		const std::optional<PosedClipTime>& time = animator->GetPoseRecord().currentClipTime;
		Require(time && time->clipKey == clip->key && time->clipTime == 0.375f, "ポーズの記録もシーク時刻に一致");
		Require(renderer.GetViewMatrix() == animation.GetView(*enemy->GetTransform(), 0.375f), "敵とカメラの時刻が一致");
		const std::uint64_t serial = animator->GetPoseRecord().serial;
		enemy->Draw(&renderer);
		ImGui::Render();
		Renderer& sceneRenderer = sceneView.GetRenderer();
		sceneRenderer.BeginScenePass();
		Require(sceneView.GetSceneCamera(), "SceneViewのカメラを取得");
		sceneView.GetSceneCamera()->SetCamera(&sceneRenderer);
		enemy->Draw(&sceneRenderer);
		Require(sceneRenderer.GetViewMatrix() != renderer.GetViewMatrix(), "SceneViewはシーンカメラを維持");
		Require(animator->GetPoseRecord().serial == serial && animator->GetFinalPose() &&
			*animator->GetFinalPose() == expectedPose, "SceneViewもGameViewと同じポーズを使用");
		io.AddMousePosEvent(left + span, timeline + 42);
		draw();
		io.AddMouseButtonEvent(0, true);
		draw();
		io.AddMousePosEvent(left + span * 0.96f, timeline + 42);
		draw();
		io.AddMouseButtonEvent(0, false);
		draw();
		Require(std::abs(animation.GetDuration() - 0.72f) < 0.005f, "最後のキーをドラッグ");
		click(left, timeline + 8);
		const Vector3 lunge = SampleBone(*enemy, *clip, 0.38f, "head");
		const CameraKeyframe close = animation.Evaluate(0.38f);
		// 頭が正面へ出て、カメラは頭の手前で止まることを確かめる。
		Require(lunge.z > 4 && close.position.z > lunge.z + 4 &&
			std::abs(lunge.y - close.position.y) < 2, "顔の接近と目線の高さ");
		const float play = left + ImGui::GetFrameHeight() + style.ItemInnerSpacing.x +
			ImGui::CalcTextSize("プレビュー").x + style.ItemSpacing.x;
		click(play, controls + 8);
		for (int i = 0; i < 50; ++i)
		{
			draw();
			enemy->Draw(&renderer);
		}
		Require(renderer.GetViewMatrix() == animation.GetView(*enemy->GetTransform(), animation.GetDuration()), "編集後の最後のキーで停止");
		Require(!click(left, controls + 8) && animator->GetFinalPose() &&
			*animator->GetFinalPose() == originalPose, "プレビュー解除後に元のポーズへ戻る");
		enemy->Draw(&renderer);
		Require(animator->SaveComponent() == saved &&
			animation.GetOwner()->GetTransform()->GetWorldMatrix() == cameraWorld, "元のアニメーションとカメラを保持");
		// 閉じた後に再び同じ場所を押しても、プレビューが開始しないことを確認する。
		click(20 + 580 - ImGui::GetFrameHeight() * 0.5f, 20 + ImGui::GetFrameHeight() * 0.5f);
		Require(!click(left, controls + 8), "閉じたタイムラインの登録を解除");
		ImGui::Render();
		openTimeline();
		ImGui::NewFrame();
		const ImGuiID dock = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
		ImGui::DockBuilderDockWindow(TimelineTitle, dock);
		ImGui::Render();
		ImGui::NewFrame();
		ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
		ImGui::Render();
		ImGuiWindow* timelineWindow = ImGui::FindWindowByName(TimelineTitle);
		Require(timelineWindow && timelineWindow->Active && timelineWindow->DockId == dock, "タイムラインのドッキングを維持");
		animation.SetEnabled(false);
		ImGui::NewFrame();
		ImGui::Render();
		Require(!timelineWindow->Active, "コンポーネントを無効にするとタイムラインを閉じる");
		animation.SetEnabled(true);
		ImGui::DestroyContext(context);
	}

	/**
	 * @brief シーンに配置した暗幕が描画先の全画面を覆うか調べる
	 * @param panel 画面全体に伸縮する暗幕
	 * @param window 現在のカメラを映すウィンドウ
	 * @param blackout 黒い画像を期待する場合はtrue
	 * @details
	 * - 通常のUIパスで白い背景に暗幕だけを描く
	 * - タイトルとボタンが重なる前の全画素を読み戻し、暗転の有無を確認する
	 */
	void CheckBlackout(GameObject& panel, WindowManager& window, bool blackout)
	{
		Renderer& renderer = window.GetRenderer();
		// ウィンドウごとの解像度に合わせてビューポートを設定してからUIを描く。
		renderer.BeginScenePass();
		renderer.BeginUIPass();
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
		Renderer::GetDeviceContext()->OMGetRenderTargets(1, target.GetAddressOf(), nullptr);
		constexpr float White[] = { 1, 1, 1, 1 };
		Renderer::GetDeviceContext()->ClearRenderTargetView(target.Get(), White);
		panel.DrawUIComponents(&renderer);

		const std::uint8_t expected = blackout ? 0 : 255;
		bool matched = true;
		ForEachReadbackRow(GetBoundTarget().Get(), [&](UINT, const std::uint8_t* row)
		{
			// 画面の色だけを比較し、バックバッファのアルファ値は検査しない。
			for (UINT x = 0; x < renderer.GetWidth(); ++x)
			{
				const std::uint8_t* pixel = row + x * 4;
				if (pixel[0] != expected || pixel[1] != expected || pixel[2] != expected) matched = false;
			}
		});
		Require(matched, blackout ? "フェード完了後は全画面を暗転" : "フェード開始前は背景を維持");
	}

	/**
	 * @brief 実際の接触から掴みとゲームオーバーまでを確認する
	 * @param game 更新と描画に使うゲーム
	 * @param window ゲームカメラとシーンカメラを切り替えるGameView
	 * @param sceneView シーンカメラ専用のウィンドウ
	 * @details
	 * - 敵の正面にプレイヤーを置き、カプセルの接触を確認する
	 * - 視認から掴みに移り、カメラと効果音が敵のクリップに同期するか調べる
	 * - 最終キーの後に暗幕が徐々に不透明になり、両方のビューが暗転してからメニューが現れることを確かめる
	 */
	void TestCapture(Game& game, WindowManager& window, WindowManager& sceneView)
	{
		Renderer& renderer = window.GetRenderer();
		SceneManager& scenes = SceneManager::GetInstance();
		Scene* scene = scenes.GetCurrentScene();
		GameObject* enemy = scene->FindGameObject("Enemy");
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		GameObject* camera = scene->FindGameObject("Camera0");
		CameraAnimation* animation = camera->GetComponent<CameraAnimation>();
		FirstPersonCamera* view = camera->GetComponent<FirstPersonCamera>();
		EnemyAIController* ai = enemy->GetComponent<EnemyAIController>();
		Animator* animator = enemy->GetComponent<Animator>();
		PlayerCapture* capture = player->GetComponent<PlayerCapture>();
		GameOverManager* gameOver = scene->FindGameObject("GameOver")->GetComponent<GameOverManager>();
		GameObject* panel = scene->FindGameObject("GameOverFade");
		Require(panel && panel->GetComponent<FadeBehaviour>() && gameOver->SaveComponent().at("FadeObject") == panel->GetUUID(),
			"ゲームオーバーはシーンに配置した暗幕を参照する");
		Image* image = panel->GetComponent<Image>();
		Require(image && image->GetColor().w == 0.0f, "配置した暗幕は透明な状態で開始");
		UIText* title = scene->FindGameObject("GameOverTitle")->GetComponent<UIText>();
		scene->FindGameObject("WakeUpCutscene")->SetActive(false);
		scenes.RequestEnterPlayMode();
		game.EndFrame();

		// 接触位置が移動処理で補正される前に、発見したフレームの遷移を調べる。
		enemy->GetTransform()->SetWorldPosition({ 71.69f, -9.948158f, 160.98f });
		enemy->GetTransform()->SetLocalRotation(0, 0, 0);
		player->GetTransform()->SetWorldPosition({ 71.69f, 2.05f, 167.98f });
		enemy->GetComponent<NavMeshAgent>()->SetEnabled(false);
		enemy->GetComponent<EnemyMover>()->SetEnabled(false);
		player->GetComponent<PlayerMover>()->SetEnabled(false);
		ai->ForcePatrol();
		Require(!SoundManager::GetInstance().IsSEPlaying(SELabel::Jumpscare, camera), "プレビュー音をPlayに持ち越さない");
		EnemyAttack* attack = enemy->GetComponent<EnemyAttack>();
		Require(attack->CheackCanGrabPlayer(*player), "プレイヤーと敵の接触");
		bool captured = false, scare = false, fading = false;
		float previousAlpha = 0.0f;
		SoundManager& sound = SoundManager::GetInstance();
		const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + std::chrono::seconds(18);
		while (!title->IsEnabled() && std::chrono::steady_clock::now() < deadline)
		{
			game.Update();
			Require(ai->GetCurrentState() != EnemyStateType::Attack, "プレイヤーに武器を振らない");
			if (ai->GetBlackBoard().mCanSeePlayer)
			{
				Require(ai->GetCurrentState() == EnemyStateType::Grab, "近距離で発見したフレームに掴む");
			}
			if (ai->GetCurrentState() == EnemyStateType::Grab)
			{
				const std::optional<PosedClipTime>& pose = animator->GetPoseRecord().currentClipTime;
				Require(capture->IsCaptured() && pose && pose->clipKey == animation->GetClipKey() && !pose->isLooping,
					"掴まれるとジャンプスケアを一度だけ再生");
				Require(!view->IsEnabled(), "掴まれた後は視点操作を停止する");
				if (!captured)
				{
					Require(animation->IsCapturePlaying(), "掴みと同時にジャンプスケアを開始");
					CheckBlackout(*panel, window, false);
					CheckBlackout(*panel, sceneView, false);
				}
				captured = true;
				const Matrix expected = animation->GetView(*enemy->GetTransform(), animator->GetAnimationTime()).Invert();
				const Matrix& actual = camera->GetTransform()->GetWorldMatrix();
				// 親の回転と浮動小数の丸めを含むため、位置と回転の誤差を個別に許容する。
				Require(Vector3::Distance(expected.Translation(), actual.Translation()) < 0.01f &&
					Vector3::Distance(expected.Up(), actual.Up()) < 0.001f &&
					Vector3::Distance(expected.Forward(), actual.Forward()) < 0.001f, "視点と敵の時刻が一致");
				scare |= sound.IsSEPlaying(SELabel::Jumpscare, camera);
				Require(!animation->IsCapturePlaying() || !title->IsEnabled(), "演出中はメニューを隠す");
				Require(animation->HasCaptureFinished() == (animator->GetAnimationTime() >= animation->GetDuration()), "最終キーで演出終了");
			}

			const float alpha = image->GetColor().w;
			Require(alpha >= previousAlpha && alpha <= 1.0f, "暗幕の不透明度が逆戻りしない");
			if (!animation->HasCaptureFinished()) Require(alpha == 0.0f, "演出中は暗幕を透明に保つ");
			if (alpha > 0.0f && alpha < 1.0f) fading = true;
			Require(title->IsEnabled() == (alpha == 1.0f), "暗転完了と同時にメニューを表示");
			previousAlpha = alpha;
			game.Draw();
			if (captured) Require(!renderer.GetViewFilter().IsHidden(player), "掴み中もプレイヤーを描画から除外しない");
			game.EndFrame();
		}
		Require(captured && !animation->IsCapturePlaying() && title->IsEnabled(), "掴みからゲームオーバーへ移行");
		Require(scare, "ジャンプスケア音を再生");
		Require(fading, "演出後の暗幕は半透明の状態を経て黒くなる");
		CheckBlackout(*panel, window, true);
		Require(window.GetSceneCamera(), "シーンカメラを取得");
		CheckBlackout(*panel, sceneView, true);
		window.SetShowingSceneCamera(true);
		CheckBlackout(*panel, window, true);
		window.SetShowingSceneCamera(false);
		CheckBlackout(*panel, window, true);

		// 暗幕だけで全画面が黒くなった状態から、通常のUI描画順でメニューが手前に重なることを確認する。
		scene->DrawUI(&renderer);
		bool menuVisible = false;
		ForEachReadbackRow(GetBoundTarget().Get(), [&](UINT, const std::uint8_t* row)
		{
			for (UINT x = 0; x < renderer.GetWidth(); ++x)
			{
				const std::uint8_t* pixel = row + x * 4;
				if (pixel[0] || pixel[1] || pixel[2]) menuVisible = true;
			}
		});
		Require(menuVisible, "暗幕の手前にゲームオーバーメニューを表示");
		scenes.RequestStopPlayMode();
		game.EndFrame();
	}
}

/**
 * @brief 非表示のGameViewとSceneViewでタイムラインと暗転を確認する
 * @return 成功時は0、検査に失敗した場合は1
 * @details
 * - Debugの初期シーンからカメラを取得する
 * - キーとプレビュー、掴みから暗転までの死亡演出を検査し、ウィンドウを閉じる
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM");
		Require(SUCCEEDED(Renderer::InitDevice()), "Direct3D");
		WindowManager window;
		WindowManager sceneView;
		Require(window.MakeWindow({ 320, 180, "CameraAnimationTests", false, false }), "GameView");
		Require(sceneView.MakeWindow({ 400, 240, "CameraAnimationSceneView", false, false, true }), "SceneView");
		Game game({ &window, &sceneView });
		game.Update();
		game.Draw();
		game.EndFrame();
		CameraAnimation* animation = window.GetGameCamera()->GetOwner()->GetComponent<CameraAnimation>();
		Require(animation, "Camera0のCameraAnimation");
		TestKeys(*animation);
		const nlohmann::json saved = animation->SaveComponent();
		TestPreview(*animation, window, sceneView);
		animation->LoadComponent(saved);
		TestCapture(game, window, sceneView);
		SceneManager::GetInstance().Uninit();
		sceneView.UninitWindow();
		window.UninitWindow();
		std::cout << "CameraAnimationTests PASS" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "CameraAnimationTests FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
