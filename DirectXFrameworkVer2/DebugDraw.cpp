#include "DebugDraw.h"
#include "LineRenderer.h"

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

void DebugDraw::Clear()
{
	mDebugLines.clear();
}
