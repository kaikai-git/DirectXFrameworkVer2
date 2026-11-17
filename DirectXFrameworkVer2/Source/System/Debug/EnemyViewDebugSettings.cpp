#include "EnemyViewDebugSettings.h"

std::string EnemyViewDebugSettings::sTargetUUID;

bool EnemyViewDebugSettings::IsEnabled()
{
	return !sTargetUUID.empty();
}

bool EnemyViewDebugSettings::IsTarget(const std::string& uuid)
{
	return IsEnabled() && sTargetUUID == uuid;
}

const std::string& EnemyViewDebugSettings::GetTargetUUID()
{
	return sTargetUUID;
}

void EnemyViewDebugSettings::SetTarget(const std::string& uuid)
{
	sTargetUUID = uuid;
}

void EnemyViewDebugSettings::Clear()
{
	sTargetUUID.clear();
}
