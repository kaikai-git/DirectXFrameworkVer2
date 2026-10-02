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

#include <Windows.h>
#include <chrono>

/**
 * @brief 共通のLightとShadowを準備し、登録された各ウィンドウへ描画する
 * @param scene 描画対象のシーン。nullptrでも各ウィンドウのPresentは行う
 * @param windows 描画対象となるウィンドウ一覧
 */
void RenderPipeline::Render(Scene* scene, const std::vector<WindowManager*>& windows)
{
	const auto drawStartTime = std::chrono::steady_clock::now();

	// 各Windowが同じLight情報とShadowMapを使うよう、共通データはフレームにつき一度構築する。
	ShadowLightConstants shadowLight{};
	const LightConstantBuffer lightBuffer = LightManager::GetInstance().BuildLightBuffer(&shadowLight);
	ExecuteShadowPass(scene, shadowLight);

	WindowManager* debugWindow = FindDebugWindow(windows);
	for (WindowManager* window : windows)
	{
		if (!window)
		{
			continue;
		}

		ExecuteWindowPipeline(scene, window, lightBuffer, window == debugWindow);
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
	bool drawDebugger)
{
	Renderer& renderer = window->GetRenderer();
	ExecuteScenePass(scene, window, renderer, lightBuffer, drawDebugger);
	ExecutePostProcessPass(renderer);
	ExecuteDrawDebugPass(scene, renderer);
	ExecuteUIPass(scene, renderer, drawDebugger);
	renderer.DrawEnd();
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
	if (window->GetTargetCamera())
	{
		window->GetTargetCamera()->SetCamera(&renderer);
	}

	// Scene Passの共有Light Bufferを、このWindowのRendererへ設定する。
	renderer.SetLightData(lightBuffer);

	if (drawDebugger)
	{
		Debugger::GetInstance().SetActiveWindow(window->GetWindowHandle());
		Debugger::GetInstance().BeginFrame(&renderer);
	}

	if (scene)
	{
		scene->DrawWorld(&renderer);
	}
}

/** @brief Sceneの描画結果をPostProcess経由でバックバッファへ出力する */
void RenderPipeline::ExecutePostProcessPass(Renderer& renderer)
{
	renderer.ApplyPostProcess();
}

/**
 * @brief 一括表示が有効な場合だけSceneと一時的なデバッグ図形を重ねる
 * @param scene 描画対象のシーン
 * @param renderer 描画先のRenderer
 */
void RenderPipeline::ExecuteDrawDebugPass(Scene* scene, Renderer& renderer)
{
	// 個別の描画設定を保持するため、描画入口だけを一括で止める。
	if (!DebugDrawSettings::IsEnabled())
	{
		return;
	}

	renderer.BeginDrawDebugPass();
	if (scene)
	{
		scene->DrawDebug(&renderer);
	}
	DebugDraw::DrawDebugPrimitive(&renderer);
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

/** @brief ImGuiを表示するウィンドウをフォーカス等から選択する */
WindowManager* RenderPipeline::FindDebugWindow(
	const std::vector<WindowManager*>& windows) const
{
	const HWND foregroundWindow = ::GetForegroundWindow();
	for (WindowManager* window : windows)
	{
		if (window && window->GetWindowHandle() == foregroundWindow)
		{
			return window;
		}
	}

	// 分離したImGuiウィンドウがフォーカス中なら、直前の描画先を維持する。
	const HWND previousDebugWindowHandle = Debugger::GetInstance().GetActiveWindow();
	for (WindowManager* window : windows)
	{
		if (window && window->GetWindowHandle() == previousDebugWindowHandle)
		{
			return window;
		}
	}

	for (WindowManager* window : windows)
	{
		if (window)
		{
			return window;
		}
	}
	return nullptr;
}
