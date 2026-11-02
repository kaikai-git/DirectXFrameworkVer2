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
	 std::vector<WindowManager*> mWindowManagers;
	 std::chrono::steady_clock::time_point mPreviousFrameTime = std::chrono::steady_clock::now();
	InputSystem mInputSystem;
	RenderPipeline mRenderPipeline;
	 WindowType mActiveWindowType = WindowType::Game;
	 WindowManager* mActiveInputWindow = nullptr;
public:
	Game(std::vector<WindowManager*> windowManagers);
	~Game();
	void Update();
	void Draw();
	void EndFrame();
};

