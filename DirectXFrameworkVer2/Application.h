#pragma once
#include "WindowManager.h"



class Application
{

private:
	WindowManager windowManager;

public:
	Application();
	~Application();
	bool InitApp();
	void Run();
	void MainLoop();
	void UninitApp();
};

