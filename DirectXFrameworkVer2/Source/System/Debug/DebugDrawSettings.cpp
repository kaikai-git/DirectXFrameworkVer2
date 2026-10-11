#include "DebugDrawSettings.h"

bool DebugDrawSettings::mEnabled = true;
std::array<DebugDrawSettings::ViewSettings, DebugDrawSettings::ViewCount> DebugDrawSettings::mViewSettings =
	DebugDrawSettings::CreateDefaultViewSettings();
DebugView DebugDrawSettings::mCurrentView = DebugView::Scene;
bool DebugDrawSettings::mHasCurrentView = false;

std::array<DebugDrawSettings::ViewSettings, DebugDrawSettings::ViewCount> DebugDrawSettings::CreateDefaultViewSettings()
{
	std::array<ViewSettings, ViewCount> settings{};
	for (ViewSettings& viewSettings : settings)
	{
		viewSettings.enabled = true;
		viewSettings.categoryEnabled.fill(true);
	}

#ifndef _DEBUG
	// ReleaseビルドにはImGuiが無く表示を切り替える手段が無いため、
	// プレイヤーが見るGameViewには最初からデバッグ図形を出さない。
	settings[static_cast<std::size_t>(DebugView::Game)].enabled = false;
#endif

	return settings;
}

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

bool DebugDrawSettings::IsViewEnabled(DebugView view)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	if (viewIndex >= ViewCount)
	{
		return false;
	}

	return mViewSettings[viewIndex].enabled;
}

void DebugDrawSettings::SetViewEnabled(DebugView view, bool enabled)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	if (viewIndex >= ViewCount)
	{
		return;
	}

	mViewSettings[viewIndex].enabled = enabled;
}

bool DebugDrawSettings::IsCategoryEnabled(DebugView view, DebugDrawCategory category)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	const std::size_t categoryIndex = static_cast<std::size_t>(category);
	if (viewIndex >= ViewCount || categoryIndex >= CategoryCount)
	{
		return false;
	}

	return mViewSettings[viewIndex].categoryEnabled[categoryIndex];
}

void DebugDrawSettings::SetCategoryEnabled(DebugView view, DebugDrawCategory category, bool enabled)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	const std::size_t categoryIndex = static_cast<std::size_t>(category);
	if (viewIndex >= ViewCount || categoryIndex >= CategoryCount)
	{
		return;
	}

	mViewSettings[viewIndex].categoryEnabled[categoryIndex] = enabled;
}

void DebugDrawSettings::BeginView(DebugView view)
{
	mCurrentView = view;
	mHasCurrentView = true;
}

void DebugDrawSettings::EndView()
{
	mHasCurrentView = false;
}

bool DebugDrawSettings::IsCategoryVisible(DebugDrawCategory category)
{
	if (!mEnabled)
	{
		return false;
	}

	// ビューの描画外ではどのビュー設定を使うか決まらないため、全体スイッチだけで判定する。
	if (!mHasCurrentView)
	{
		return true;
	}

	return IsViewEnabled(mCurrentView) && IsCategoryEnabled(mCurrentView, category);
}

const char* DebugDrawSettings::GetCategoryName(DebugDrawCategory category)
{
	switch (category)
	{
	case DebugDrawCategory::Collider:	return "Collider";
	case DebugDrawCategory::NavMesh:	return "NavMesh";
	case DebugDrawCategory::Sound:		return "Sound";
	case DebugDrawCategory::Light:		return "Light";
	case DebugDrawCategory::AI:			return "AI";
	case DebugDrawCategory::Other:		return "Other";
	default:							return "Unknown";
	}
}

const char* DebugDrawSettings::GetViewName(DebugView view)
{
	switch (view)
	{
	case DebugView::Scene:	return "Scene";
	case DebugView::Game:	return "Game";
	default:				return "Unknown";
	}
}
