#pragma once
#include "WindowManager.h"



class Application
{

private:
	WindowManager mWindowManager;
	WindowManager mWindowManager2;
	WindowManager mWindowManager3;

	std::vector<WindowManager*>mWindowManagers;
public:
	Application();
	~Application();
	bool InitApp();
	void Run();
	void MainLoop();
	void UninitApp();
};

