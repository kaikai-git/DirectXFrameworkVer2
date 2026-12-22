#include "LoadingTipPicker.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <utility>

void LoadingTipPicker::SetTips(std::vector<std::string> tips, std::uint32_t seed)
{
	mTips = std::move(tips);
	mRandom.seed(seed);
	std::shuffle(mTips.begin(), mTips.end(), mRandom);
	mNextIndex = 0;
}

const std::string& LoadingTipPicker::Next()
{
	static const std::string EmptyTip;
	if (mTips.empty())
	{
		return EmptyTip;
	}

	if (mNextIndex >= mTips.size())
	{
		// 巡回の境目で同じものが続かないよう、直前に表示したものが先頭に来たら末尾と入れ替える。
		const std::string lastTip = mTips.back();
		std::shuffle(mTips.begin(), mTips.end(), mRandom);
		if (mTips.size() > 1 && mTips.front() == lastTip)
		{
			std::swap(mTips.front(), mTips.back());
		}
		mNextIndex = 0;
	}
	return mTips[mNextIndex++];
}

std::vector<std::string> LoadingTipPicker::LoadFromFile(const std::string& filePath)
{
	std::vector<std::string> tips;
	std::ifstream file(filePath);
	if (!file)
	{
		std::cerr << "Loading tips not found: " << filePath << std::endl;
		return tips;
	}

	try
	{
		nlohmann::json tipsJson;
		file >> tipsJson;
		const auto tipsIt = tipsJson.find("Tips");
		if (tipsIt == tipsJson.end() || !tipsIt->is_array())
		{
			return tips;
		}
		for (const nlohmann::json& tip : *tipsIt)
		{
			if (tip.is_string() && !tip.get_ref<const std::string&>().empty())
			{
				tips.push_back(tip.get<std::string>());
			}
		}
	}
	catch (const nlohmann::json::exception& error)
	{
		std::cerr << "Loading tips parse error: " << filePath << " " << error.what() << std::endl;
	}
	return tips;
}
