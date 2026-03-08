#pragma once
#include <string>
enum class Tag 
{
   DEFAULT,
   PLAYER,
   CAMERA,
   MAX
};

inline std::string TagToString(Tag tag)
{
    switch (tag)
    {
        case Tag::DEFAULT:     return "Default";
        case Tag::PLAYER:      return "Player";
        case Tag::CAMERA:      return "Camera";
        default:               return "Unknown";
    }
}