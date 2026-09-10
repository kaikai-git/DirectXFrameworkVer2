#pragma once
#include <vector>
#include <SimpleMath.h>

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
};

class DebugDraw
{

private:

	// 線のデバッグ描画
	static void DrawLine(Renderer* renderer);
	
	static void DrawCone(Renderer* renderer);


	static std::vector<DebugLine> mDebugLines;     // 線の描画リスト
	static std::vector<DebugLine> mTimedDebugLines; // 指定時間表示する線の描画リスト
	static std::vector<DebugCone> mDebugCones; // このフレームに描画するコーン

public:
	static void DrawDebugPrimitive(Renderer* renderer);
	static void Update(float deltaTime);
	static void Clear();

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

