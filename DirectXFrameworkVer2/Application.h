#pragma once
#include "WindowManager.h"



class Application
{

private:
	WindowManager windowManager;
	WindowManager windowManager2;
	std::vector<WindowManager*>windowManagers;
public:
	Application();
	~Application();
	bool InitApp();
	void Run();
	void MainLoop();
	void UninitApp();
};

