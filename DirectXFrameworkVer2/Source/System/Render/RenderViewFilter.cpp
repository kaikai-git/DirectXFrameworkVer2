#include "RenderViewFilter.h"
#include "GameObject.h"

const GameObject* RenderViewFilter::sHiddenRoot = nullptr;

void RenderViewFilter::BeginView(const GameObject* hiddenRoot)
{
	sHiddenRoot = hiddenRoot;
}

void RenderViewFilter::EndView()
{
	sHiddenRoot = nullptr;
}

bool RenderViewFilter::IsHidden(const GameObject* object)
{
	// 隠す対象が無いウィンドウでは、全オブジェクトについて親をたどる処理を省く。
	if (!sHiddenRoot)
	{
		return false;
	}

	// フードなど子オブジェクトに分かれた部位も視界を塞ぐため、親をたどって隠す階層に属するかを調べる。
	for (const GameObject* current = object; current; current = current->GetParent())
	{
		if (current == sHiddenRoot)
		{
			return true;
		}
	}
	return false;
}
