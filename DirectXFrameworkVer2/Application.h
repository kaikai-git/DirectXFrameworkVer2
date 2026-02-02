#pragma once
#include "WindowManager.h"



class Application
{

private:
	WindowManager windowManager;
	WindowManager windowManager2;

public:
	Application();
	~Application();
	bool InitApp();
	void Run();
	void MainLoop();
	void UninitApp();
};

