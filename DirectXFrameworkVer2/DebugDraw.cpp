#include "DebugDraw.h"
#include "LineRenderer.h"
#include <cmath>

std::vector<DebugLine> DebugDraw::mDebugLines;

void DebugDraw::DrawLine(Renderer* renderer)
{

	for (auto& line : mDebugLines)
	{
		LineRenderer::DrawLine(renderer, line.start, line.end, line.color);
	}
}

void DebugDraw::DrawDebug(Renderer* renderer)
{
	DrawLine(renderer);
}

void DebugDraw::AddLine(DebugLine newLine)
{
	mDebugLines.emplace_back(newLine);
}

void DebugDraw::AddCircle(
	const DirectX::SimpleMath::Vector3& center,
	float radius,
	const DirectX::SimpleMath::Vector3& color,
	int segmentCount,
	float heightOffset)
{
	if (radius <= 0.0f || segmentCount < 3)
	{
		return;
	}

	constexpr float twoPi = DirectX::XM_2PI;

	for (int segmentIndex = 0; segmentIndex < segmentCount; ++segmentIndex)
	{
		const float angle0 = twoPi * segmentIndex / segmentCount;
		const float angle1 = twoPi * (segmentIndex + 1) / segmentCount;

		const DirectX::SimpleMath::Vector3 point0(
			center.x + std::cos(angle0) * radius,
			center.y + heightOffset,
			center.z + std::sin(angle0) * radius);

		const DirectX::SimpleMath::Vector3 point1(
			center.x + std::cos(angle1) * radius,
			center.y + heightOffset,
			center.z + std::sin(angle1) * radius);

		AddLine({ point0, point1, color });
	}
}

void DebugDraw::Clear()
{
	mDebugLines.clear();
}
