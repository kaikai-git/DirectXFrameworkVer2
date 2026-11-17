#include "EnemyBehaviorDebugSettings.h"
#include "GameObject.h"
#include <algorithm>

float EnemyBehaviorDebugSettings::sTimeScale = 1.0f;
bool EnemyBehaviorDebugSettings::sIsCookingSkipped = false;

float EnemyBehaviorDebugSettings::GetTimeScale()
{
	return sTimeScale;
}

void EnemyBehaviorDebugSettings::SetTimeScale(float timeScale)
{
	// 適用先のGameObjectでも同じ範囲に収められるが、Inspectorに範囲外の値が表示されたままにならないよう、ここでもそろえる。
	sTimeScale = std::clamp(timeScale, 0.0f, GameObject::MaxTimeScale);
}

bool EnemyBehaviorDebugSettings::IsCookingSkipped()
{
	return sIsCookingSkipped;
}

void EnemyBehaviorDebugSettings::SetCookingSkipped(bool isSkipped)
{
	sIsCookingSkipped = isSkipped;
}
