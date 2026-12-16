#include "RenderViewFilter.h"
#include "GameObject.h"
#include <algorithm>

void RenderViewFilter::Hide(const GameObject* root)
{
	if (!root || std::find(mHiddenRoots.begin(), mHiddenRoots.end(), root) != mHiddenRoots.end())
	{
		return;
	}
	mHiddenRoots.push_back(root);
}

bool RenderViewFilter::IsHidden(const GameObject* object) const
{
	// 隠す対象が無いウィンドウでは、全オブジェクトについて親をたどる処理を省く。
	if (mHiddenRoots.empty())
	{
		return false;
	}

	// フードなど子オブジェクトに分かれた部位も視界を塞ぐため、親をたどって隠す階層に属するかを調べる。
	for (const GameObject* current = object; current; current = current->GetParent())
	{
		if (std::find(mHiddenRoots.begin(), mHiddenRoots.end(), current) != mHiddenRoots.end())
		{
			return true;
		}
	}
	return false;
}
