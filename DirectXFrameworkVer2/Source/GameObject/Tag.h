#pragma once
#include <string>
enum class Tag 
{
   Default = 0,
   Player = 1,
   Camera = 2,
   PlayerMarker = 3,
   Test = 4,
   Max
};

inline std::string TagToString(Tag tag)
{
    switch (tag)
    {
        case Tag::Default:     return "Default";
        case Tag::Player:      return "Player";
        case Tag::Camera:        return "Camera";
        case Tag::PlayerMarker: return "Player Marker";
        case Tag::Test: return "Test";

        default:               return "Unknown";
    }
}
