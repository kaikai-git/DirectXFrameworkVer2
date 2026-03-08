#pragma once
#include <map>
#include <string>
#include <functional>
#include <vector>
class GameObject;
class ComponentFactory
{
public:
	static std::map<std::string, std::function<void(GameObject*)>>componentFactories;
};

