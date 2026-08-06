#include "DebugDraw.h"
#include "LineRenderer.h"

void DebugDraw::DrawLine()
{

	for (auto& line : mDebugLines)
	{
		LineRenderer::DrawLine(line.start, line.end, line.color);
	}
	mDebugLines.clear();
}

void DebugDraw::DrawDebug()
{
	DrawLine();
}

void DebugDraw::AddLine(DebugLine newLine)
{
	mDebugLines.emplace_back(newLine);
}
