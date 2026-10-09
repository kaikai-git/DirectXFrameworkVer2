#pragma once
#include "vector"
#include "WindowManager.h"
#include "InputSystem.h"
#include "System/Render/RenderPipeline.h"
/**
 * @brief 本番用ゲームループ
 */
class Game
{
private:
	 std::vector<WindowManager*> windowManagers;
	 std::chrono::steady_clock::time_point previousFrameTime = std::chrono::steady_clock::now();
	InputSystem inputSystem;
	RenderPipeline mRenderPipeline;
	 WindowType activeWindowType = WindowType::Game;
	 WindowManager* activeInputWindow = nullptr;
public:
	Game(std::vector<WindowManager*> windowManagers);
	~Game();
	void Update();
	void Draw();
	void EndFrame();
};

