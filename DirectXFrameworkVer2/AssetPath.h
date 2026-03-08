#pragma once
#include <string>
#include <map>


inline std::map<std::string, std::string>modelMap
{
	{ "CylinderModel", "assets/Model/cylinder/cylinder.obj"} ,
	{ "Balloon", "assets/Model/Balloon/Balloon.obj" },
	{ "Default", "assets/Model/Default/Default.obj" }

};

inline std::map<std::string, std::string>modelTexMap
{
	{ "CylinderTex", "assets/Model/cylinder" },
	{ "Balloon", "assets/Model/Balloon" },
	{ "Default", "assets/Model/Default" }

};

inline std::map<std::string, std::string>spriteMap
{
	{ "Default", "assets/Image/default.png"},

	{ "Boy", "assets/Image/man.png"},
	{ "Girl", "assets/Image/woman.png" }

};

//class AssetPath
//{
//public:
//
//}