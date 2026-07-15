#pragma once
#include "vector"
#include "WindowManager.h"
class Game
{
private:
	 std::vector<WindowManager*> windowManagers;
public:
	Game(std::vector<WindowManager*> windowManagers);
	~Game();
	void Update();
	void Draw();
};

