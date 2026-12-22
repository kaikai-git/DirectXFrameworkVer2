#include "RenderPipeline.h"

#include "CameraComponent.h"
#include "DebugDraw.h"
#include "DebugDrawSettings.h"
#include "Debugger.h"
#include "Enemy/EnemyVision.h"
#include "GameObject.h"
#include "System/Debug/EnemyViewDebugSettings.h"
#include "Environment/WindowGlassRenderer.h"
#include "Render/Light/LightManager.h"
#include "Renderer.h"
#include "Scene.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "WindowManager.h"

#include <chrono>
#include <initializer_list>

/**
 * @details
 * - 全ウィンドウで共有するライトの情報を作り、影をフレームにつき一度だけ描く
 * - SceneViewを表示しているかを調べ、敵視点で描いてよいウィンドウを決める
 * - 隠しているSceneViewを除くウィンドウごとに全描画Passを実行し、ImGuiを重ねるウィンドウではImGuiも描く
 * - 全ウィンドウを描き終えてから、一時的なデバッグ図形を消す
 * - 画面の切り替えを待った時間と、それを除いた描画の時間を負荷表示へ送る
 */
void RenderPipeline::Render(Scene* scene, const std::vector<WindowManager*>& windows)
{
	const std::chrono::steady_clock::time_point drawStartTime = std::chrono::steady_clock::now();

	// 各Windowが同じLight情報とShadowMapを使うよう、共通データはフレームにつき一度構築する。
	ShadowFrameData shadowLight{};
	ShadowRenderer* shadows = Renderer::GetShadowRenderer();
	const LightConstantBuffer lightBuffer = LightManager::GetInstance().BuildLightBuffer(&shadowLight,
		shadows ? shadows->GetSpotLimit() : 0, shadows ? shadows->GetPointLimit() : 0);
	ExecuteShadowPass(scene, shadowLight);

	// SceneViewを出している間は、GameViewをプレイヤーの視点のまま残し、敵視点はSceneViewだけに映す。
	// 2枚あるのにGameViewまで敵視点にすると、プレイヤーの視点と敵の視点を見比べられなくなるため。
	// SceneViewを隠している間はGameViewしか無いので、今までどおりGameViewが映しているカメラを敵視点にする。
	bool isSceneViewVisible = false;
	for (const WindowManager* window : windows)
	{
		if (window && window->IsSceneView() && window->IsVisible())
		{
			isSceneViewVisible = true;
			break;
		}
	}

	// Windowごとに画面の切り替えで待つため、全Windowの待ち時間を合計する。
	float presentWaitTimeMs = 0.0f;
	for (WindowManager* window : windows)
	{
		if (!window)
		{
			continue;
		}

		// F4で隠しているSceneViewは誰にも見えないため、描画もPresentもせず負荷をかけない。
		// GameViewは隠していても描く。描画の中でアニメーションのポーズなどを確定させており、
		// ウィンドウを隠して本番のゲームループを回すテストもその結果を確かめているため。
		if (window->IsSceneView() && !window->IsVisible())
		{
			continue;
		}

		const bool drawDebugger = Debugger::GetInstance().IsHostWindow(window->GetWindowHandle());
		const bool canUseEnemyView = !isSceneViewVisible || window->IsSceneView();
		presentWaitTimeMs += ExecuteWindowPipeline(scene, window, lightBuffer, drawDebugger, canUseEnemyView);
	}

	// 全Windowへの描画後に消去しないと、後続Windowでデバッグ図形が欠落する。
	DebugDraw::Clear();

	// 垂直同期の待ちは処理をしていない時間なので、描画の時間から除いて別に記録する。
	// 含めたままだと、処理が軽くても余った時間が描画の時間に足され、負荷を読み取れなくなる。
	const float totalDrawTimeMs = std::chrono::duration<float, std::milli>(
		std::chrono::steady_clock::now() - drawStartTime).count();
	Debugger::GetInstance().RecordDrawTime(totalDrawTimeMs - presentWaitTimeMs, presentWaitTimeMs);
}

/**
 * @brief 全ウィンドウで共有する影をスポット一面・ポイント六面ずつ生成する
 * @param scene 描画対象。存在しない場合は前フレームの影を無効化する
 * @param shadowLight 今フレームの影Pass情報
 */
void RenderPipeline::ExecuteShadowPass(
	Scene* scene,
	const ShadowFrameData& shadowLight)
{
	ShadowRenderer* shadowRenderer = Renderer::GetShadowRenderer();
	if (!shadowRenderer)
	{
		return;
	}
	// Sceneが無い場合も定数を更新し、以前の影が次のSceneに残らないようにする。
	shadowRenderer->BeginFrame(scene ? shadowLight : ShadowFrameData{});
	if (!scene) return;
	for (int i = 0; i < shadowLight.spotCount; ++i)
	{
		if (shadowRenderer->BeginSpotPass(i, shadowLight.spots[i]))
		{
			scene->DrawShadow(*shadowRenderer);
			shadowRenderer->EndPass();
		}
	}
	// ポイントは全方向の遮蔽物が必要なので、各ライトの六面をそれぞれの視錐台で描画する。
	for (int i = 0; i < shadowLight.pointCount; ++i)
	{
		for (int face = 0; face < PointShadowFaces; ++face)
		{
			if (shadowRenderer->BeginPointFacePass(i, face, shadowLight.points[i].faces[face]))
			{
				scene->DrawShadow(*shadowRenderer);
				shadowRenderer->EndPass();
			}
		}
	}
}

/**
 * @details
 * - 前回の描画で隠した対象を空にし、敵視点が有効なら視点にした敵を隠す
 * - ワールド・ポストプロセス・ワールド空間のUIを描く
 * - 映しているカメラに合ったビューの設定でデバッグ図形を描き、UIとImGuiを重ねる
 * - Presentで画面を切り替え、その待ち時間を返す
 */
float RenderPipeline::ExecuteWindowPipeline(
	Scene* scene,
	WindowManager* window,
	const LightConstantBuffer& lightBuffer,
	bool drawDebugger,
	bool canUseEnemyView)
{
	Renderer& renderer = window->GetRenderer();

	// 隠す対象は描画のたびに決め直すため、前回の対象を残さないよう先に空にする。
	RenderViewFilter& viewFilter = renderer.GetViewFilter();
	viewFilter.Clear();

	// Update後の頭の姿勢で映せるよう、カメラ行列を作るScene Passの直前に敵視点を反映する。
	// 視点は頭の中にあるため、このウィンドウでは本人のメッシュや視界コーンを描かず視界を確保する。
	// フィルターは描画のたびに作り直すので、敵視点を解除すれば次のフレームから本人も描かれる。
	if (const GameObject* viewingEnemy = ApplyEnemyViewOverride(scene, window, canUseEnemyView))
	{
		viewFilter.Hide(viewingEnemy);
	}

	ExecuteScenePass(scene, window, renderer, lightBuffer, drawDebugger);
	ExecutePostProcessPass(renderer);
	// ColorGradingなどで色が変わらないようポストプロセスの後に描き、
	// デバッグ図形はその上に重ねて確認できるようDebug Passより前に描く。
	ExecuteWorldUIPass(scene, renderer);
	// Edit中・Pause中の確認用とPlay中の画面とで、デバッグ図形の表示設定を分けられるよう、映しているカメラでビューを決める。
	const DebugView debugView = window->IsShowingSceneCamera() ? DebugView::Scene : DebugView::Game;
	ExecuteDrawDebugPass(scene, renderer, debugView);
	ExecuteUIPass(scene, renderer, drawDebugger);

	// DrawEndのPresentは、垂直同期が有効なら次の画面更新まで、無効でもGPUの描画が追いつくまで待つことがあるため、
	// この区間だけを待ち時間として計る。
	const std::chrono::steady_clock::time_point presentStartTime = std::chrono::steady_clock::now();
	// 垂直同期で待つのはGameViewだけにする。SceneViewでも待つと1フレームで2回画面の更新を待つことになり、
	// SceneViewを出しただけでGameViewのフレームレートが半分に落ちる。確認用のSceneViewは、ティアリングが出ても支障が無い。
	renderer.DrawEnd(!window->IsSceneView());
	return std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - presentStartTime).count();
}

/**
 * @details
 * - ウィンドウのゲームカメラとシーンカメラの両方から、前フレームの敵視点を解除する
 * - このウィンドウを敵視点で描かないとき、敵視点が無効なとき、視点にする敵や視線が得られないときは、通常のカメラのまま終了する
 * - 今映しているカメラへ、敵の目の位置・視線・水平視野角を表示専用の視点として設定する
 */
const GameObject* RenderPipeline::ApplyEnemyViewOverride(Scene* scene, WindowManager* window, bool canUseEnemyView)
{
	// 壁際でも手前の壁がニアクリップで切れて向こう側が透けないよう、通常のカメラより大幅に近づける。
	constexpr float EnemyViewNearPlane = 0.1f;

	// Play・Pauseを切り替えると映すカメラが入れ替わるため、映していない方にも前フレームの敵視点が残らないよう両方を解除する。
	// 残ったままだと、SceneCameraControllerが敵視点中と判断して操作を受け付けなくなる。
	for (CameraComponent* ownedCamera : { window->GetGameCamera(), window->GetSceneCamera() })
	{
		if (ownedCamera)
		{
			ownedCamera->ClearViewOverride();
		}
	}

	CameraComponent* camera = window->GetActiveCamera();
	// 敵視点は、このウィンドウが今映しているカメラに適用する。
	// GameViewだけのときは、Play中にプレイヤーを操作しながら、敵からどう見えているかを確かめられる。
	// SceneViewを出している間は、呼び出し側がGameViewを対象から外し、プレイヤーの視点のまま残す。
	if (!canUseEnemyView || !camera || !scene || !EnemyViewDebugSettings::IsEnabled())
	{
		return nullptr;
	}

	GameObject* enemy = scene->FindGameObjectByUUID(EnemyViewDebugSettings::GetTargetUUID());
	EnemyVision* vision = (enemy && enemy->IsActive()) ? enemy->GetComponent<EnemyVision>() : nullptr;
	EnemyVision::EyePose eye;
	if (!vision || !vision->TryGetEyePose(eye, true))
	{
		return nullptr;
	}

	// 視野角の判定は水平面上で行われるため、水平な視線と水平視野角をそのまま渡すと、
	// 画面の左右端が視野角の境界に一致し、映っている範囲がそのまま視野角内になる。
	camera->SetViewOverride(eye.position, eye.forward, vision->GetViewAngle(), EnemyViewNearPlane);
	return enemy;
}

/** @brief Sceneの描画先とCamera・Lightを設定し、ワールドを描画する */
void RenderPipeline::ExecuteScenePass(
	Scene* scene,
	WindowManager* window,
	Renderer& renderer,
	const LightConstantBuffer& lightBuffer,
	bool drawDebugger)
{
	renderer.BeginScenePass();
	// Play中はゲームカメラ、Edit中・Pause中はシーンカメラから描く。
	CameraComponent* camera = window->GetActiveCamera();
	if (camera)
	{
		camera->SetCamera(&renderer);
	}

	// Scene Passの共有Light Bufferを、このWindowのRendererへ設定する。
	renderer.SetLightData(lightBuffer);

	if (drawDebugger)
	{
		// Gizmoを画面に映っている物の位置へ重ねるため、このウィンドウが映しているカメラを渡す。
		Debugger::GetInstance().BeginFrame(&renderer, camera);
	}

	if (scene)
	{
		scene->DrawWorld(&renderer);
		// ガラスは描画済みの不透明物体を奥の景色として読むので、シーンカラーがそろった直後に描く。
		// 炎より先に描くことで、ガラスの手前に持ったライターの炎までガラス越しにぼかさない。
		renderer.BeginGlassPass();
		WindowGlassRenderer::DrawAll(&renderer);
		renderer.EndGlassPass();

		// 不透明物体の深度がそろった後で炎を加算し、VHSや視界ぼかしにはシーンと一緒に渡す。
		renderer.BeginTransparentPass();
		scene->DrawTransparent(&renderer);
		renderer.EndTransparentPass();
	}
}

/** @brief Sceneの描画結果をPostProcess経由でバックバッファへ出力する */
void RenderPipeline::ExecutePostProcessPass(Renderer& renderer)
{
	// Pause中もポーズした瞬間の見た目のまま確認できるよう、シーンカメラを映している間も画像効果をかける。
	renderer.ApplyPostProcess(true);
}

/** @brief ポストプロセス後の画面へ、ワールド空間のUIを重ねる */
void RenderPipeline::ExecuteWorldUIPass(Scene* scene, Renderer& renderer)
{
	if (!scene)
	{
		return;
	}

	renderer.BeginWorldUIPass();
	scene->DrawWorldUI(&renderer);
	renderer.EndWorldUIPass();
}

/**
 * @brief 一括表示とビューの表示が有効な場合だけ、Sceneと一時的なデバッグ図形を重ねる
 * @param scene 描画対象のシーン
 * @param renderer 描画先のRenderer
 * @param view 表示設定の判定に使う描画先のビュー
 */
void RenderPipeline::ExecuteDrawDebugPass(Scene* scene, Renderer& renderer, DebugView view)
{
	// 個別の描画設定を保持するため、描画入口だけを一括で止める。
	// ビュー単位の非表示も同様に入口で止め、カテゴリ別の設定は保持したままにする。
	if (!DebugDrawSettings::IsEnabled() || !DebugDrawSettings::IsViewEnabled(view))
	{
		return;
	}

	// Component側とDebugDraw側のカテゴリ判定が、このウィンドウのビュー設定を参照するようにする。
	DebugDrawSettings::BeginView(view);
	DebugDraw::BeginViewPass();

	renderer.BeginDrawDebugPass();
	if (scene)
	{
		scene->DrawDebug(&renderer);
	}
	DebugDraw::DrawDebugPrimitive(&renderer);

	DebugDraw::EndViewPass();
	DebugDrawSettings::EndView();
}

/** @brief UIを描画し、対象ウィンドウではImGuiも描画する */
void RenderPipeline::ExecuteUIPass(Scene* scene, Renderer& renderer, bool drawDebugger)
{
	renderer.BeginUIPass();
	if (scene)
	{
		scene->DrawUI(&renderer);
	}

	if (drawDebugger)
	{
		Debugger::GetInstance().EndFrame();
	}
}
