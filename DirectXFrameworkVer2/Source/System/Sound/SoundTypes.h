#pragma once

enum class BGM_LABEL
{
	TITLE,
	MAX
};

enum class SE_LABEL
{
	Squat,		//しゃがみ音
	WALK,		//歩き音

	MAX
};


enum class SoundEventType
{
	Footstep,
	Running,
	ObjectImpact,
	Door,
	PlayerAction
};

inline const char* GetLabelName(SE_LABEL label)
{
	switch (label)
	{
	case SE_LABEL::Squat: return "Squat";
	case SE_LABEL::WALK:  return "Walk";
	default:              return "Unknown";
	}
}

inline const char* GetEventTypeName(SoundEventType eventType)
{
	switch (eventType)
	{
	case SoundEventType::Footstep:     return "Footstep";
	case SoundEventType::Running:      return "Running";
	case SoundEventType::ObjectImpact: return "Object Impact";
	case SoundEventType::Door:         return "Door";
	case SoundEventType::PlayerAction: return "Player Action";
	default:                           return "Unknown";
	}
}

//enum class SoundEventType
//{
//    Footstep,
//    Running,
//    ObjectImpact,
//    Door,
//    PlayerAction,
//    Count
//};
//
//inline constexpr const char* SOUND_EVENT_TYPE_NAMES[] =
//{
//    "Footstep",
//    "Running",
//    "Object Impact",
//    "Door",
//    "Player Action"
//};
//
//static_assert( std::size(SOUND_EVENT_TYPE_NAMES) == static_cast<size_t>(SoundEventType::Count));
