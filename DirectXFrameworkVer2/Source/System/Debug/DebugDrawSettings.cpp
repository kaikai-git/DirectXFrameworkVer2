#include "DebugDrawSettings.h"

bool DebugDrawSettings::sEnabled = true;
std::array<DebugDrawSettings::ViewSettings, DebugDrawSettings::ViewCount> DebugDrawSettings::sViewSettings =
	DebugDrawSettings::CreateDefaultViewSettings();
DebugView DebugDrawSettings::sCurrentView = DebugView::Scene;
bool DebugDrawSettings::sHasCurrentView = false;

std::array<DebugDrawSettings::ViewSettings, DebugDrawSettings::ViewCount> DebugDrawSettings::CreateDefaultViewSettings()
{
	std::array<ViewSettings, ViewCount> settings{};
	for (ViewSettings& viewSettings : settings)
	{
		viewSettings.enabled = true;
		viewSettings.categoryEnabled.fill(true);
	}

	// Releaseビルドでビューを隠す処理はここでは行わない。
	// IsEnabledがIsAvailableを見て、GameViewだけでなくSceneViewを含むすべての描画を止めるため。
	return settings;
}

bool DebugDrawSettings::IsEnabled()
{
	// Releaseビルドでは、全体スイッチの値にかかわらず常に描画しない。
	// 描画の入口（RenderPipeline）や、ヒートマップの転送など表示中だけ行う処理がこの判定を使うため、ここで止めればまとめて止まる。
	return IsAvailable && sEnabled;
}

void DebugDrawSettings::SetEnabled(bool enabled)
{
	sEnabled = enabled;
}

void DebugDrawSettings::Toggle()
{
	sEnabled = !sEnabled;
}

bool DebugDrawSettings::IsViewEnabled(DebugView view)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	if (viewIndex >= ViewCount)
	{
		return false;
	}

	return sViewSettings[viewIndex].enabled;
}

void DebugDrawSettings::SetViewEnabled(DebugView view, bool enabled)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	if (viewIndex >= ViewCount)
	{
		return;
	}

	sViewSettings[viewIndex].enabled = enabled;
}

bool DebugDrawSettings::IsCategoryEnabled(DebugView view, DebugDrawCategory category)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	const std::size_t categoryIndex = static_cast<std::size_t>(category);
	if (viewIndex >= ViewCount || categoryIndex >= CategoryCount)
	{
		return false;
	}

	return sViewSettings[viewIndex].categoryEnabled[categoryIndex];
}

void DebugDrawSettings::SetCategoryEnabled(DebugView view, DebugDrawCategory category, bool enabled)
{
	const std::size_t viewIndex = static_cast<std::size_t>(view);
	const std::size_t categoryIndex = static_cast<std::size_t>(category);
	if (viewIndex >= ViewCount || categoryIndex >= CategoryCount)
	{
		return;
	}

	sViewSettings[viewIndex].categoryEnabled[categoryIndex] = enabled;
}

void DebugDrawSettings::BeginView(DebugView view)
{
	sCurrentView = view;
	sHasCurrentView = true;
}

void DebugDrawSettings::EndView()
{
	sHasCurrentView = false;
}

bool DebugDrawSettings::IsCategoryVisible(DebugDrawCategory category)
{
	// 全体スイッチの値を直接見ず、Releaseビルドで常にfalseになるIsEnabledを通して判定する。
	if (!IsEnabled())
	{
		return false;
	}

	// ビューの描画外ではどのビュー設定を使うか決まらないため、全体スイッチだけで判定する。
	if (!sHasCurrentView)
	{
		return true;
	}

	return IsViewEnabled(sCurrentView) && IsCategoryEnabled(sCurrentView, category);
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
