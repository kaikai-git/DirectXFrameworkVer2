#include "RectTransform.h"

#include "GameObject.h"
#include "SceneManager.h"

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
RectTransform::RectTransform(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	////基底Component構築中は所有者へ未登録のため、RectTransform自身の参照をここで設定する。
	//mRectTransform = this;
	RegisterCustomProperty(
		PropertyFlags::Debug,
		[this]
		{
			const std::string currentParentName = mParent ? mParent->GetOwner()->GetName() : "None";
			if (ImGui::BeginCombo("Parent", currentParentName.c_str()))
			{
				if (ImGui::Selectable("None", mParent == nullptr))
				{
					SetParent(nullptr, true);
				}

				for (GameObject* object : SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects())
				{
					RectTransform* candidate = object->GetRectTransform();
					// 子孫を親候補にすると循環し、矩形計算と階層描画が終わらなくなる。
					if (!candidate || candidate == this || candidate->IsDescendantOf(this))
					{
						continue;
					}

					const bool isSelected = mParent == candidate;
					if (ImGui::Selectable(object->GetName().c_str(), isSelected))
					{
						SetParent(candidate, true);
					}
					if (isSelected)
					{
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			ImGui::Separator();
		});
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterVector2Property("AnchoredPosition", "Anchored Position", mAnchoredPosition, 0.5f);
	RegisterVector2Property("Size", "Size", mSize, 0.5f, 0.0f, 10000.0f);
	RegisterVector2Property("Pivot", "Pivot", mPivot, 0.01f, 0.0f, 1.0f);
	RegisterStringProperty("ParentUUID", "", mParentUUID, PropertyFlags::Serialize);

}


void RectTransform::StartEditor()
{
	ResolveParent();
}

void RectTransform::StartRuntime()
{
	ResolveParent();
}

/**
 * @brief 親の変更前後で画面中心からの矩形位置を比較し、必要な差だけローカル位置を補正する
 * @param parent 新しい親。nullptrなら画面中心を原点に戻す
 * @param keepScreenPosition trueなら画面上の位置を維持する
 */
void RectTransform::SetParent(RectTransform* parent, bool keepScreenPosition)
{
	// 同じ親への付け替えは不要で、自身や子孫を親にすると親をたどる処理が循環する。
	if (mParent == parent || (parent && parent->IsDescendantOf(this)))
	{
		return;
	}

	// どの階層でも画面中央が共通の基準なので、0サイズで計算すれば画面サイズに依存しない差を得られる。
	const UIRect oldRect = keepScreenPosition ? ResolveRect(0.0f, 0.0f) : UIRect{};
	if (mParent)
	{
		auto& siblings = mParent->mChildren;
		siblings.erase(std::remove(siblings.begin(), siblings.end(), this), siblings.end());
	}

	mParent = parent;
	mParentUUID = parent ? parent->GetOwner()->GetUUID() : "";
	if (mParent)
	{
		mParent->mChildren.push_back(this);
	}

	if (keepScreenPosition)
	{
		const UIRect newRect = ResolveRect(0.0f, 0.0f);
		mAnchoredPosition.x += oldRect.left - newRect.left;
		mAnchoredPosition.y += oldRect.top - newRect.top;
	}
}

/**
 * @brief 親鎖をたどり、自身が指定先の子孫かを判定する
 * @param ancestor 祖先候補
 * @return 同一または子孫ならtrue
 */
bool RectTransform::IsDescendantOf(const RectTransform* ancestor) const
{
	for (const RectTransform* current = this; current; current = current->mParent)
	{
		if (current == ancestor)
		{
			return true;
		}
	}
	return false;
}

/** @brief JSONの位置は親基準なので、ローカル値を維持したままUUIDから親を復元する */
void RectTransform::ResolveParent()
{
	if (mParentUUID.empty())
	{
		return;
	}
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	GameObject* parentObject = scene ? scene->FindGameObjectByUUID(mParentUUID) : nullptr;
	if (!parentObject)
	{
		// 後から親が配置される場合に備え、未解決のUUIDは保存値のまま残す。
		return;
	}
	if (RectTransform* parent = parentObject->GetRectTransform())
	{
		SetParent(parent, false);
	}
}

/**
 * @brief 親の矩形中心を原点にして、画面上の矩形を求める
 * @param screenWidth 画面の幅
 * @param screenHeight 画面の高さ
 * @return 描画やマウス判定に使う矩形
 */
UIRect RectTransform::ResolveRect(float screenWidth, float screenHeight) const
{
	float anchorX = screenWidth * 0.5f;
	float anchorY = screenHeight * 0.5f;
	if (mParent)
	{
		// 親のPivotに左右されず、その表示矩形の中心を子の原点にする。
		const UIRect parentRect = mParent->ResolveRect(screenWidth, screenHeight);
		anchorX = parentRect.left + parentRect.width * 0.5f;
		anchorY = parentRect.top + parentRect.height * 0.5f;
	}

	UIRect rect{};
	rect.width = mSize.x;
	rect.height = mSize.y;

	// Pivotが指す矩形内の位置を原点に合わせるため、サイズに応じた距離を引く。
	rect.left = anchorX + mAnchoredPosition.x - rect.width * mPivot.x;
	rect.top = anchorY + mAnchoredPosition.y - rect.height * mPivot.y;
	return rect;
}
