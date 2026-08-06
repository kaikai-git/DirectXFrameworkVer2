#pragma once
#include <vector>
#include <SimpleMath.h>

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
	static void DrawLine();


	static std::vector<DebugLine> mDebugLines;     // 線の描画リスト

public:
	static void DrawDebug();

	static void AddLine(DebugLine newLine);
};

