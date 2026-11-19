#pragma once
#include <array>
#include <cstddef>

/**
 * @brief ビューごとに表示を切り替える単位となるデバッグ描画の分類
 */
enum class DebugDrawCategory
{
	Collider,	//コライダー形状
	NavMesh,	//NavMesh形状とAgentの経路線
	Sound,		//音の波紋
	Light,		//ライトの影響範囲と照度判定のRay
	AI,			//敵の視界と視線判定のRay
	Other,		//上記に分類されないRayや移動デバッグ
	Count
};

/**
 * @brief デバッグ表示の設定を個別に保持する描画先
 */
enum class DebugView
{
	Scene,
	Game,
	Count
};

/**
 * @brief 個別の描画設定を変えずにデバッグ図形全体の表示を切り替える
 *
 * 全体スイッチに加え、Scene/Gameのビューごとに表示有無とカテゴリ別の表示有無を保持する。
 * 描画中のビューはRenderPipelineがBeginView/EndViewで設定する。
 * ReleaseビルドではIsAvailableがfalseになり、どの設定でもデバッグ図形を描画しない。
 */
class DebugDrawSettings
{
public:
	// このビルドにデバッグ描画を含めるか。
	// ReleaseビルドにはImGuiが無く表示を切り替える手段が無いうえ、プレイヤーに見せるものでもないため含めない。
	// 実行時の設定ではなくconstexprにしておき、Releaseでは図形の登録やデバッグ用GPUリソースの作成を、
	// 判定ごとコンパイル時に取り除けるようにする。
#ifdef _DEBUG
	static constexpr bool IsAvailable = true;
#else
	static constexpr bool IsAvailable = false;
#endif

private:
	static constexpr std::size_t CategoryCount = static_cast<std::size_t>(DebugDrawCategory::Count);
	static constexpr std::size_t ViewCount = static_cast<std::size_t>(DebugView::Count);

	struct ViewSettings
	{
		bool enabled = true;								//このビューへデバッグ図形を描画するか
		std::array<bool, CategoryCount> categoryEnabled{};	//カテゴリごとに描画するか
	};

	static bool sEnabled;
	static std::array<ViewSettings, ViewCount> sViewSettings;
	static DebugView sCurrentView;		//描画中のビュー
	static bool sHasCurrentView;		//BeginViewからEndViewまでの間か

	/**
	 * @brief ビューごとの初期設定を作る
	 * @return すべてのビューとカテゴリを表示する設定
	 */
	static std::array<ViewSettings, ViewCount> CreateDefaultViewSettings();

public:
	/**
	 * @brief 現在の一括表示設定を返す
	 * @return デバッグ図形を表示する場合はtrue
	 */
	static bool IsEnabled();

	/**
	 * @brief 個別設定を保持したまま一括表示設定を変更する
	 * @param enabled デバッグ図形を表示する場合はtrue
	 */
	static void SetEnabled(bool enabled);

	/**
	 * @brief 現在の一括表示設定を反転する
	 */
	static void Toggle();

	/**
	 * @brief 指定ビューのデバッグ表示設定を返す
	 * @param view 対象のビュー
	 * @return そのビューへデバッグ図形を描画する場合はtrue
	 */
	static bool IsViewEnabled(DebugView view);

	/**
	 * @brief カテゴリ別の設定を保持したまま、指定ビューのデバッグ表示を切り替える
	 * @param view 対象のビュー
	 * @param enabled そのビューへデバッグ図形を描画する場合はtrue
	 */
	static void SetViewEnabled(DebugView view, bool enabled);

	/**
	 * @brief 指定ビューでのカテゴリ別の表示設定を返す
	 * @param view 対象のビュー
	 * @param category 対象のカテゴリ
	 * @return そのビューでカテゴリを描画する設定の場合はtrue
	 */
	static bool IsCategoryEnabled(DebugView view, DebugDrawCategory category);

	/**
	 * @brief 指定ビューでのカテゴリ別の表示を切り替える
	 * @param view 対象のビュー
	 * @param category 対象のカテゴリ
	 * @param enabled そのビューでカテゴリを描画する場合はtrue
	 */
	static void SetCategoryEnabled(DebugView view, DebugDrawCategory category, bool enabled);

	/**
	 * @brief 以降の表示判定に使うビューを設定する
	 * @param view これからデバッグ描画を行うビュー
	 */
	static void BeginView(DebugView view);

	/**
	 * @brief ビューの描画が終わったことを通知し、ビュー別の判定を解除する
	 */
	static void EndView();

	/**
	 * @brief 全体スイッチと描画中ビューの設定から、カテゴリを描画するかを判定する
	 * @param category 判定するカテゴリ
	 * @return 描画する場合はtrue。ビュー外では全体スイッチだけで判定する
	 */
	static bool IsCategoryVisible(DebugDrawCategory category);

	/**
	 * @brief UI表示用のカテゴリ名を返す
	 * @param category 対象のカテゴリ
	 * @return カテゴリ名。範囲外の場合は"Unknown"
	 */
	static const char* GetCategoryName(DebugDrawCategory category);

	/**
	 * @brief UI表示用のビュー名を返す
	 * @param view 対象のビュー
	 * @return ビュー名。範囲外の場合は"Unknown"
	 */
	static const char* GetViewName(DebugView view);
};
