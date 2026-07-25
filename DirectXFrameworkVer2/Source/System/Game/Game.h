#pragma once
#include "vector"
#include "WindowManager.h"
class Game
{
private:
	 std::vector<WindowManager*> windowManagers;
	 std::chrono::steady_clock::time_point previousFrameTime = std::chrono::steady_clock::now();

public:
	Game(std::vector<WindowManager*> windowManagers);
	~Game();
	void Update();
	void Draw();
};

