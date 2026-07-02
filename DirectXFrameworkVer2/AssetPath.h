#pragma once
#include <string>
#include <map>


inline std::map<std::string, std::string>modelMap
{
	{ "Cylinder", "assets/Model/cylinder/cylinder.obj"} ,
	{ "Balloon", "assets/Model/Balloon/Balloon.obj" },
	{ "Default", "assets/Model/Default/Default.obj" },
	{ "Shagekijyou", "assets/Model/Shagekijyou/Shagekijyou.obj" }
};

inline std::map<std::string, std::string>modelTexMap
{
	{ "Cylinder", "assets/Model/cylinder" },
	{ "Balloon", "assets/Model/Balloon" },
	{ "Default", "assets/Model/Default" },
	{ "Shagekijyou", "assets/Model/Shagekijyou" }
};

inline std::map<std::string, std::string>spriteMap
{
	{ "Default", "assets/Image/default.png"},
	{ "Error", "assets/Image/error.png"},

	{ "Boy", "assets/Image/man.png"},
	{ "Girl", "assets/Image/woman.png" }

};

//class AssetPath
//{
//public:
//
//}