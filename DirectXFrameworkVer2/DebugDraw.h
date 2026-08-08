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
};

class DebugDraw
{

private:

	// 線のデバッグ描画
	static void DrawLine(Renderer* renderer);


	static std::vector<DebugLine> mDebugLines;     // 線の描画リスト

public:
	static void DrawDebug(Renderer* renderer);
	static void Clear();

	static void AddLine(DebugLine newLine);
};

