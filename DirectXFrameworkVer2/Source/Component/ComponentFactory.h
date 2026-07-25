#pragma once
#include <map>
#include <string>
#include <functional>
#include <vector>
#include "Component.h"
class GameObject;
//class Component;
class ComponentFactory
{
public:
	static std::map<std::string, std::function<Component*(GameObject*)>>componentFactories;
};

