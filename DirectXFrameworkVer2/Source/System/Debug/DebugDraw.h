#pragma once
#include <cstddef>
#include <vector>
#include <SimpleMath.h>
#include "DebugDrawSettings.h"

class Renderer;

/**
 * @brief  デバッグ描画を行うクラス
 */

 /**
	* @brief レイの描画設定
	*/
struct DebugLine
{
	DirectX::SimpleMath::Vector3 start;
	DirectX::SimpleMath::Vector3 end;
	DirectX::SimpleMath::Vector3 color;
	float remainingTime = 0.0f;
	// 登録時点ではどのビューへ描画されるか決まらないため、描画時の表示判定に使うカテゴリを保持する。
	// AddLineが登録中のカテゴリで上書きする。
	DebugDrawCategory category = DebugDrawCategory::Other;
};

struct DebugCone
{
	DirectX::SimpleMath::Vector3 origin;
	DirectX::SimpleMath::Vector3 forward;
	float length = 1.0f;
	float angleDegrees = 45.0f;
	DirectX::SimpleMath::Vector3 color{ 1.0f, 1.0f, 0.0f };
	float alpha = 0.2f;
	int segmentCount = 32;
	DebugDrawCategory category = DebugDrawCategory::Other;	//描画時の表示判定に使うカテゴリ
};

class DebugDraw
{

private:

	// 線のデバッグ描画
	static void DrawLine(Renderer* renderer);
	
	struct DebugPrism
	{
		std::vector<DirectX::SimpleMath::Vector2> footprint;
		float minY = 0.0f;
		float maxY = 0.0f;
		DirectX::SimpleMath::Color color;
		DebugDrawCategory category = DebugDrawCategory::Other;
		// 通常の角柱はワールド座標のまま、箱はローカル座標から各頂点を変換する。
		DirectX::SimpleMath::Matrix world = DirectX::SimpleMath::Matrix::Identity;
	};

	static void DrawVolumes(Renderer* renderer);
	static void DrawPrisms(Renderer* renderer);

	static std::vector<DebugLine> sDebugLines;     // 線の描画リスト
	static std::vector<DebugLine> sTimedDebugLines; // 指定時間表示する線の描画リスト
	static std::vector<DebugCone> sDebugCones; // このフレームに描画するコーン
	static std::vector<DebugPrism> sDebugPrisms;

	static DebugDrawCategory sCurrentCategory;	// Add系関数で登録する図形に付与するカテゴリ
	static std::size_t sViewPassLineCount;		// ビューのPass開始時点で登録済みだった線の数
	static std::size_t sViewPassTimedLineCount;	// ビューのPass開始時点で登録済みだった寿命付きの線の数
	static std::size_t sViewPassConeCount;		// ビューのPass開始時点で登録済みだったコーンの数
	static std::size_t sViewPassPrismCount;

public:
	/**
	 * @brief スコープ内で登録した図形へ指定カテゴリを付与し、抜けるときに元のカテゴリへ戻す
	 */
	class ScopedCategory
	{
	private:
		DebugDrawCategory mPreviousCategory;

	public:
		/**
		 * @brief 登録カテゴリを切り替える
		 * @param category スコープ内で登録する図形のカテゴリ
		 */
		explicit ScopedCategory(DebugDrawCategory category);
		~ScopedCategory();
		ScopedCategory(const ScopedCategory&) = delete;
		ScopedCategory& operator=(const ScopedCategory&) = delete;
	};

	/**
	 * @brief 描画中のビューで表示するカテゴリの図形だけを描画する
	 * @param renderer 描画先のRenderer
	 */
	static void DrawDebugPrimitive(Renderer* renderer);
	static void Update(float deltaTime);
	static void Clear();

	/**
	 * @brief ビューごとのDebug Passの開始時点で、フレーム共有の図形数を記録する
	 */
	static void BeginViewPass();

	/**
	 * @brief ビューのDebug Pass中に登録された図形を破棄し、フレーム共有の図形だけを残す
	 */
	static void EndViewPass();

	static void AddLine(DebugLine newLine, float duration = 0.0f);
	static void AddCone(
		const DirectX::SimpleMath::Vector3& origin,
		const DirectX::SimpleMath::Vector3& forward,
		float length,
		float angleDegrees,
		const DirectX::SimpleMath::Vector3& color,
		float alpha = 0.2f,
		int segmentCount = 32);

	/**
	 * @brief 水平な凸輪郭を指定の高さまで伸ばした角柱を、透過色で塗りつぶす
	 * @param footprint ワールドXZ平面で反時計回りに並べた凸輪郭
	 * @param minY 底面のワールド高さ
	 * @param maxY 上面のワールド高さ
	 * @param color 塗りつぶしの色と不透明度
	 */
	static void AddFilledPrism(
		const std::vector<DirectX::SimpleMath::Vector2>& footprint,
		float minY,
		float maxY,
		const DirectX::SimpleMath::Color& color);

	/**
	 * @brief ローカル原点を中心に、回転と拡大率を反映した半透明の箱を登録する
	 * @param size 箱のローカル寸法
	 * @param worldMatrix 箱のワールド行列
	 * @param color 面の色と不透明度
	 */
	static void AddFilledBox(
		const DirectX::SimpleMath::Vector3& size,
		const DirectX::SimpleMath::Matrix& worldMatrix,
		const DirectX::SimpleMath::Color& color);

	/**
	 * @brief XZ平面上に円を描画する線を登録する
	 * @param center 円の中心
	 * @param radius 円の半径
	 * @param color 線の色
	 * @param segmentCount 円を構成する線分数
	 * @param heightOffset Z-fightingを避けるための高さ補正
	 */
	static void AddCircle(
		const DirectX::SimpleMath::Vector3& center,
		float radius,
		const DirectX::SimpleMath::Vector3& color,
		int segmentCount = 32,
		float heightOffset = 0.05f);

	/**
	 * @brief 0以上の整数を、7セグメント表示の要領で線を組み合わせて描く
	 *
	 * ワールド空間へ文字を描く仕組みが無いため、巡回地点の番号のような数字だけの目印をこれで描く。
	 * rightとupにカメラの右方向・上方向を渡すと、どの角度から見ても数字がカメラの方を向いて読める。
	 * @param number 描く数
	 * @param bottomCenter 数字全体の下端中央のワールド座標
	 * @param right 数字の横方向の単位ベクトル
	 * @param up 数字の縦方向の単位ベクトル
	 * @param color 線の色
	 * @param digitHeight 数字1つの高さ
	 * @param digitWidth 数字1つの幅
	 * @param digitSpacing 数字と数字の間隔
	 */
	static void AddNumber(
		std::size_t number,
		const DirectX::SimpleMath::Vector3& bottomCenter,
		const DirectX::SimpleMath::Vector3& right,
		const DirectX::SimpleMath::Vector3& up,
		const DirectX::SimpleMath::Vector3& color,
		float digitHeight = 3.0f,
		float digitWidth = 1.5f,
		float digitSpacing = 0.6f);

	/**
	 * @brief 3つの大円を使ってワイヤーフレーム球を描画する線を登録する
	 * @param center 球の中心
	 * @param radius 球の半径
	 * @param color 線の色
	 * @param segmentCount 1つの円を構成する線分数
	 */
	static void AddSphere(
		const DirectX::SimpleMath::Vector3& center,
		float radius,
		const DirectX::SimpleMath::Vector3& color,
		int segmentCount = 32);

	/**
	 * @brief 軸方向に沿ったワイヤーフレームのカプセルを登録する
	 * @param bottom カプセルの円柱部分の中心線の下端
	 * @param top カプセルの円柱部分の中心線の上端
	 * @param radius カプセルの半径
	 * @param color 線の色
	 * @param segmentCount 円周を構成する分割数
	 */
	static void AddCapsule(
		const DirectX::SimpleMath::Vector3& bottom,
		const DirectX::SimpleMath::Vector3& top,
		float radius,
		const DirectX::SimpleMath::Vector3& color,
		int segmentCount = 16);

	/**
	 * @brief ワールド行列を反映したワイヤーフレームのBoxを登録する
	 * @param center Boxのローカル中心
	 * @param size Boxのローカルサイズ
	 * @param worldMatrix Boxへ適用するワールド行列
	 * @param color 線の色
	 * @param duration 表示時間。0以下の場合は現在のフレームだけ表示する
	 */
	static void AddBox(
		const DirectX::SimpleMath::Vector3& center,
		const DirectX::SimpleMath::Vector3& size,
		const DirectX::SimpleMath::Matrix& worldMatrix,
		const DirectX::SimpleMath::Vector3& color,
		float duration = 0.0f);

	/**
	 * @brief 軸に平行なワイヤーフレームのBoxを登録する
	 */
	static void AddBox(
		const DirectX::SimpleMath::Vector3& center,
		const DirectX::SimpleMath::Vector3& size,
		const DirectX::SimpleMath::Vector3& color,
		float duration = 0.0f);
};

