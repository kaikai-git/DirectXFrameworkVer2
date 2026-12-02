#pragma once

#include <vector>

class Scene;
class GameObject;
class WindowManager;
class Renderer;
struct LightConstantBuffer;
struct ShadowFrameData;
enum class DebugView;

/**
 * @brief 一フレームの描画Passとウィンドウ別描画の実行順を管理する
 *
 * GPUリソースは所有せず、各描画先やPipeline Stateの設定はRendererへ委譲する。
 */
class RenderPipeline
{
public:
	/**
	 * @brief 共通のLightとShadowを準備し、登録された各ウィンドウへ描画する
	 * @param scene 描画対象のシーン。nullptrでも各ウィンドウのPresentは行う
	 * @param windows 描画対象となるウィンドウ一覧
	 */
	void Render(Scene* scene, const std::vector<WindowManager*>& windows);

private:
	/**
	 * @brief フレーム共有のShadowMapを一度だけ生成する
	 * @param scene 描画対象のシーン
	 * @param shadowLight LightManagerが選択した影用ライト情報
	 */
	void ExecuteShadowPass(Scene* scene, const ShadowFrameData& shadowLight);

	/**
	 * @brief 一つのWindowに対して全描画Passを決められた順序で実行する
	 * @param scene 描画対象のシーン
	 * @param window 描画先WindowとCameraの組
	 * @param lightBuffer フレーム内で共有するLight情報
	 * @param gameRenderer ImGuiからGameViewのポストプロセスを編集するRenderer
	 * @param drawDebugger このWindowへImGuiを描画する場合true
	 * @return 垂直同期で画面の切り替えを待った時間（ミリ秒）
	 */
	float ExecuteWindowPipeline(
		Scene* scene,
		WindowManager* window,
		const LightConstantBuffer& lightBuffer,
		Renderer* gameRenderer,
		bool drawDebugger);

	/**
	 * @brief Scene描画先とCamera・Lightを設定し、ワールドを描画する
	 * @param scene 描画対象のシーン
	 * @param window CameraとWindow情報
	 * @param renderer Scene Pass状態を設定するRenderer
	 * @param lightBuffer フレーム内で共有するLight情報
	 * @param gameRenderer ImGuiからGameViewのポストプロセスを編集するRenderer
	 * @param drawDebugger ImGuiフレームを開始するWindowの場合true
	 */
	void ExecuteScenePass(
		Scene* scene,
		WindowManager* window,
		Renderer& renderer,
		const LightConstantBuffer& lightBuffer,
		Renderer* gameRenderer,
		bool drawDebugger);

	/**
	 * @brief デバッグ設定で選ばれた敵の視線を、SceneViewのカメラへ表示専用の視点として設定する
	 * @param scene 視点にする敵を探すシーン
	 * @param window 描画中のウィンドウ
	 * @return 視点にした敵。上書きしなかった場合はnullptr
	 */
	const GameObject* ApplyEnemyViewOverride(Scene* scene, WindowManager* window);

	/**
	 * @brief Sceneの描画結果をPostProcess経由でバックバッファへ出力する
	 * @param renderer PostProcessを実行するRenderer
	 * @param applyEffects GameViewの場合true。falseでもSceneテクスチャの転送は行う
	 */
	void ExecutePostProcessPass(Renderer& renderer, bool applyEffects);

	/**
	 * @brief ポストプロセス後の画面へ、アイテムのマーカーなどワールド空間のUIを重ねる
	 * @param scene 描画対象のシーン
	 * @param renderer World UI Passの状態を設定するRenderer
	 */
	void ExecuteWorldUIPass(Scene* scene, Renderer& renderer);

	/**
	 * @brief ビューの表示設定に従い、Sceneと一時的なデバッグ図形を画面上へ重ねる
	 * @param scene Sceneに属するデバッグ表示
	 * @param renderer Overlay描画状態を設定するRenderer
	 * @param view 表示設定の判定に使う描画先のビュー
	 */
	void ExecuteDrawDebugPass(Scene* scene, Renderer& renderer, DebugView view);

	/**
	 * @brief UIを描画し、対象ウィンドウではImGuiも描画する
	 * @param scene 描画対象のシーン
	 * @param renderer UI描画状態を設定するRenderer
	 * @param drawDebugger ImGuiを描画するWindowの場合true
	 */
	void ExecuteUIPass(Scene* scene, Renderer& renderer, bool drawDebugger);

};
