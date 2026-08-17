#pragma once
#include "vector"
#include "WindowManager.h"
#include "InputSystem.h"

/**
 * @brief 開発用ゲームループ
 */
class Editor
{
private:
	std::vector<WindowManager*> windowManagers;
	std::chrono::steady_clock::time_point previousFrameTime = std::chrono::steady_clock::now();
	InputSystem inputSystem;
public:
	Editor(std::vector<WindowManager*> windowManagers);
	~Editor();
	void Update();
	void Draw();
	void EndFrame();
};

