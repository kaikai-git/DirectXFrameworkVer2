#pragma once

struct UIScreenConstantBuffer
{
	float screenWidth = 0.0f;
	float screenHeight = 0.0f;
	float padding[2]{};
};

static_assert(sizeof(UIScreenConstantBuffer) == 16);
