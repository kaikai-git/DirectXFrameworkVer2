#pragma once

enum class GameObjectSpace
{
	World,
	UI,
	Max
};

inline const char* GameObjectSpaceToString(GameObjectSpace space)
{
	switch (space)
	{
	case GameObjectSpace::World:
		return "World";
	case GameObjectSpace::UI:
		return "UI";
	default:
		return "Unknown";
	}
}
