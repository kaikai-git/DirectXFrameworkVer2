#include "DebugDrawSettings.h"

bool DebugDrawSettings::mEnabled = true;

bool DebugDrawSettings::IsEnabled()
{
	return mEnabled;
}

void DebugDrawSettings::SetEnabled(bool enabled)
{
	mEnabled = enabled;
}

void DebugDrawSettings::Toggle()
{
	mEnabled = !mEnabled;
}
