#include "RenderPipeline.h"

#include "CameraComponent.h"
#include "DebugDraw.h"
#include "DebugDrawSettings.h"
#include "Debugger.h"
#include "Render/Light/LightManager.h"
#include "Renderer.h"
#include "Scene.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "WindowManager.h"

#include <chrono>

/**
 * @brief GameViewのRendererを決め、共有LightとShadowを各ウィンドウへ描画する
 * @param scene 描画対象のシーン。nullptrでも各ウィンドウのPresentは行う
 * @param windows 描画対象となるウィンドウ一覧
 */
void RenderPipeline::Render(Scene* scene, const std::vector<WindowManager*>& windows)
{
	const auto drawStartTime = std::chrono::steady_clock::now();
	Renderer* gameRenderer = nullptr;
	for (WindowManager* window : windows)
	{
		if (window && window->GetWindowType() == WindowType::Game)
		{
			gameRenderer = &window->GetRenderer();
			break;
		}
	}

	// 各Windowが同じLight情報とShadowMapを使うよう、共通データはフレームにつき一度構築する。
	ShadowLightConstants shadowLight{};
	const LightConstantBuffer lightBuffer = LightManager::GetInstance().BuildLightBuffer(&shadowLight);
	ExecuteShadowPass(scene, shadowLight);

	for (WindowManager* window : windows)
	{
		if (!window)
		{
			continue;
		}

		const bool drawDebugger = Debugger::GetInstance().IsHostWindow(window->GetWindowHandle());
		ExecuteWindowPipeline(scene, window, lightBuffer, gameRenderer, drawDebugger);
	}

	// 全Windowへの描画後に消去しないと、後続Windowでデバッグ図形が欠落する。
	DebugDraw::Clear();

	const float drawTimeMs = std::chrono::duration<float, std::milli>(
		std::chrono::steady_clock::now() - drawStartTime).count();
	Debugger::GetInstance().RecordDrawTime(drawTimeMs);
}

/** @brief フレーム共有のShadowMapを一度だけ生成する */
void RenderPipeline::ExecuteShadowPass(
	Scene* scene,
	const ShadowLightConstants& shadowLight)
{
	if (!scene)
	{
		return;
	}

	ShadowRenderer* shadowRenderer = Renderer::GetShadowRenderer();
	if (!shadowRenderer || !shadowRenderer->Begin(shadowLight))
	{
		return;
	}

	scene->DrawShadow(*shadowRenderer);
	shadowRenderer->End();
}

/** @brief 一つのWindowに対して全描画Passを決められた順序で実行する */
void RenderPipeline::ExecuteWindowPipeline(
	Scene* scene,
	WindowManager* window,
	const LightConstantBuffer& lightBuffer,
	Renderer* gameRenderer,
	bool drawDebugger)
{
	Renderer& renderer = window->GetRenderer();
	const bool isGameWindow = window->GetWindowType() == WindowType::Game;
	ExecuteScenePass(scene, window, renderer, lightBuffer, gameRenderer, drawDebugger);
	ExecutePostProcessPass(renderer, isGameWindow);
	// ColorGradingなどで色が変わらないようポストプロセスの後に描き、
	// デバッグ図形はその上に重ねて確認できるようDebug Passより前に描く。
	ExecuteWorldUIPass(scene, renderer);
	// SceneViewが複数ある場合も同じ設定で表示されるよう、ウィンドウ種別単位でビューを決める。
	ExecuteDrawDebugPass(scene, renderer, isGameWindow ? DebugView::Game : DebugView::Scene);
	ExecuteUIPass(scene, renderer, drawDebugger);
	renderer.DrawEnd();
}

/** @brief Sceneの描画先とCamera・Lightを設定し、ワールドを描画する */
void RenderPipeline::ExecuteScenePass(
	Scene* scene,
	WindowManager* window,
	Renderer& renderer,
	const LightConstantBuffer& lightBuffer,
	Renderer* gameRenderer,
	bool drawDebugger)
{
	renderer.BeginScenePass();
	if (window->GetTargetCamera())
	{
		window->GetTargetCamera()->SetCamera(&renderer);
	}

	// Scene Passの共有Light Bufferを、このWindowのRendererへ設定する。
	renderer.SetLightData(lightBuffer);

	if (drawDebugger)
	{
		Debugger::GetInstance().BeginFrame(gameRenderer, window->GetTargetCamera());
	}

	if (scene)
	{
		scene->DrawWorld(&renderer);
	}
}

/** @brief Sceneの描画結果をPostProcess経由でバックバッファへ出力する */
void RenderPipeline::ExecutePostProcessPass(Renderer& renderer, bool applyEffects)
{
	renderer.ApplyPostProcess(applyEffects);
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
