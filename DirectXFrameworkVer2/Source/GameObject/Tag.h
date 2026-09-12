#pragma once
#include <string>
enum class Tag 
{
   DEFAULT = 0,
   PLAYER = 1,
   CAMERA = 2,
   PLAYER_MARKER = 3,
   TEST = 4,
   MAX
};

inline std::string TagToString(Tag tag)
{
    switch (tag)
    {
        case Tag::DEFAULT:     return "Default";
        case Tag::PLAYER:      return "Player";
        case Tag::CAMERA:        return "Camera";
        case Tag::PLAYER_MARKER: return "Player Marker";
        case Tag::TEST: return "Test";

        default:               return "Unknown";
    }
}
