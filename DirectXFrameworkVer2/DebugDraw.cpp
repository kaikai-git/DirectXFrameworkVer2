#include "DebugDraw.h"
#include "LineRenderer.h"
#include <algorithm>
#include <cmath>

std::vector<DebugLine> DebugDraw::mDebugLines;
std::vector<DebugLine> DebugDraw::mTimedDebugLines;

void DebugDraw::DrawLine(Renderer* renderer)
{

	for (auto& line : mDebugLines)
	{
		LineRenderer::DrawLine(renderer, line.start, line.end, line.color);
	}

	for (auto& line : mTimedDebugLines)
	{
		LineRenderer::DrawLine(renderer, line.start, line.end, line.color);
	}
}

void DebugDraw::DrawDebug(Renderer* renderer)
{
	DrawLine(renderer);
}

void DebugDraw::Update(float deltaTime)
{
	for (DebugLine& line : mTimedDebugLines)
	{
		line.remainingTime -= deltaTime;
	}

	mTimedDebugLines.erase(
		std::remove_if(
			mTimedDebugLines.begin(),
			mTimedDebugLines.end(),
			[](const DebugLine& line)
			{
				return line.remainingTime <= 0.0f;
			}),
		mTimedDebugLines.end());
}

void DebugDraw::AddLine(DebugLine newLine, float duration)
{
	if (duration > 0.0f)
	{
		newLine.remainingTime = duration;
		mTimedDebugLines.emplace_back(newLine);
		return;
	}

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

void DebugDraw::AddSphere(
	const DirectX::SimpleMath::Vector3& center,
	float radius,
	const DirectX::SimpleMath::Vector3& color,
	int segmentCount)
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

		const float cos0 = std::cos(angle0);
		const float sin0 = std::sin(angle0);
		const float cos1 = std::cos(angle1);
		const float sin1 = std::sin(angle1);

		//XZ平面
		AddLine({
			center + DirectX::SimpleMath::Vector3(cos0 * radius, 0.0f, sin0 * radius),
			center + DirectX::SimpleMath::Vector3(cos1 * radius, 0.0f, sin1 * radius),
			color });

		//XY平面
		AddLine({
			center + DirectX::SimpleMath::Vector3(cos0 * radius, sin0 * radius, 0.0f),
			center + DirectX::SimpleMath::Vector3(cos1 * radius, sin1 * radius, 0.0f),
			color });

		//YZ平面
		AddLine({
			center + DirectX::SimpleMath::Vector3(0.0f, cos0 * radius, sin0 * radius),
			center + DirectX::SimpleMath::Vector3(0.0f, cos1 * radius, sin1 * radius),
			color });
	}
}

void DebugDraw::Clear()
{
	mDebugLines.clear();
}
