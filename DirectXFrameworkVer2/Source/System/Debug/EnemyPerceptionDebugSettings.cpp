#include "EnemyPerceptionDebugSettings.h"

bool EnemyPerceptionDebugSettings::sIsPlayerVisionBlocked = false;
bool EnemyPerceptionDebugSettings::sIsHearingMuted = false;
bool EnemyPerceptionDebugSettings::sIsAreaObservationBlocked = false;

bool EnemyPerceptionDebugSettings::IsPlayerVisionBlocked()
{
	return sIsPlayerVisionBlocked;
}

void EnemyPerceptionDebugSettings::SetPlayerVisionBlocked(bool isBlocked)
{
	sIsPlayerVisionBlocked = isBlocked;
}

bool EnemyPerceptionDebugSettings::IsHearingMuted()
{
	return sIsHearingMuted;
}

void EnemyPerceptionDebugSettings::SetHearingMuted(bool isMuted)
{
	sIsHearingMuted = isMuted;
}

bool EnemyPerceptionDebugSettings::IsAreaObservationBlocked()
{
	return sIsAreaObservationBlocked;
}

void EnemyPerceptionDebugSettings::SetAreaObservationBlocked(bool isBlocked)
{
	sIsAreaObservationBlocked = isBlocked;
}
