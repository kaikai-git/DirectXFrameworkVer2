#include "TestScene.h"
#include "TestObject.h"
#include "Camera.h"
#include "Camera2.h"
#include "TestObject2.h"
#include "Navigation/NavigationSystem.h"
#include <iostream>

TestScene::TestScene()
{
	sceneJsonPath = "Json/TestScene.json";


}

TestScene::~TestScene()
{
	NavigationSystem::GetInstance().Reset();
}

void TestScene::Init(std::vector<WindowManager*>& windows)
{
	Scene::Init(windows);

	const std::string navigationSourcePath = "assets/Model/Stage/nav_test.obj";
	NavigationSystem& navigationSystem = NavigationSystem::GetInstance();
	if (!navigationSystem.BuildFromObj(navigationSourcePath))
	{
		std::cerr << "[Navigation] " << navigationSystem.GetLastError() << std::endl;
		return;
	}

	std::cout
		<< "[Navigation] Source: " << navigationSourcePath << '\n'
		<< "[Navigation] Vertices: " << navigationSystem.GetSourceVertexCount() << '\n'
		<< "[Navigation] Triangles: " << navigationSystem.GetSourceTriangleCount() << '\n'
		<< "[Navigation] Polygons: " << navigationSystem.GetPolygonCount()
		<< std::endl;
}

