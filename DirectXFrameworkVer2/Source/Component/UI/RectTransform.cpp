#include "RectTransform.h"

#include "GameObject.h"
#include "ParentSelectCombo.h"
#include "SceneManager.h"

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
RectTransform::RectTransform(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	////基底Component構築中は所有者へ未登録のため、RectTransform自身の参照をここで設定する。
	//mRectTransform = this;
	RegisterCustomProperty(
		PropertyFlags::Debug,
		[this]
		{
			DrawParentSelectCombo(
				mParent,
				[this](GameObject* object) -> RectTransform*
				{
					RectTransform* candidate = object->GetRectTransform();
					// 子孫を親候補にすると循環し、矩形計算と階層描画が終わらなくなる。
					return candidate && candidate != this && !candidate->IsDescendantOf(this) ? candidate : nullptr;
				},
				[this](RectTransform* parent) { SetParent(parent, true); });
		});
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterVector2Property("AnchoredPosition", "位置 (アンカー基準)", mAnchoredPosition, 0.5f);
	RegisterVector2Property("Size", "サイズ", mSize, 0.5f, 0.0f, 10000.0f);
	RegisterVector2Property("Pivot", "基準点", mPivot, 0.01f, 0.0f, 1.0f);
	RegisterVector2Property("Anchor", "アンカー (親の中での位置)", mAnchor, 0.01f, 0.0f, 1.0f);
	RegisterBoolProperty("StretchToParent", "親の大きさに合わせる", mStretchToParent);
	RegisterBoolProperty("FitRootToScreen", "ルートのサイズを基準解像度にする", mFitRootToScreen);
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
	// ただし親の大きさに合わせる矩形は0サイズでは大きさが0になり、その中の角を指すアンカーも中央に寄る。
	// そのため、そうした親との間で付け替えると、実際の画面ではアンカーの位置の差だけずれることがある。
	const UIRect oldRect = keepScreenPosition ? ResolveRect(0.0f, 0.0f) : UIRect{};
	if (mParent)
	{
		std::vector<RectTransform*>& siblings = mParent->mChildren;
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
 * @brief 親の矩形（親が無ければ画面）の中でアンカーが指す点を原点にして、画面上の矩形を求める
 * @param screenWidth 画面の幅
 * @param screenHeight 画面の高さ
 * @return 描画やマウス判定に使う矩形
 * @details
 * - 親の描画矩形と倍率を取得し、基準解像度を持つルートでは画面に収まる倍率を求める
 * - アンカーとピボットを基に、レイアウト上の距離とサイズを画面のピクセルに換算する
 */
UIRect RectTransform::ResolveRect(float screenWidth, float screenHeight) const
{
	// 親が無いルートは画面全体を親の矩形とみなす。
	UIRect parentRect{ 0.0f, 0.0f, screenWidth, screenHeight };
	if (mParent)
	{
		parentRect = mParent->ResolveRect(screenWidth, screenHeight);
	}
	else if (mFitRootToScreen && screenWidth > 0.0f && screenHeight > 0.0f && mSize.x > 0.0f && mSize.y > 0.0f)
	{
		// 縦横のうち先に画面端へ達する方に合わせ、子の画像や文字も同じ縦横比で収める。
		parentRect.scale = (std::min)(screenWidth / mSize.x, screenHeight / mSize.y);
	}

	// 親のPivotに左右されず、親の表示矩形そのものを割合で指して原点にする。
	// 角をアンカーにすれば、ウィンドウの大きさが変わっても角からの距離が保たれる。
	const float anchorX = parentRect.left + parentRect.width * mAnchor.x;
	const float anchorY = parentRect.top + parentRect.height * mAnchor.y;

	UIRect rect{};
	rect.scale = parentRect.scale;
	rect.width = mStretchToParent ? parentRect.width : mSize.x * rect.scale;
	rect.height = mStretchToParent ? parentRect.height : mSize.y * rect.scale;

	// Pivotが指す矩形内の位置を原点に合わせるため、サイズに応じた距離を引く。
	rect.left = anchorX + mAnchoredPosition.x * rect.scale - rect.width * mPivot.x;
	rect.top = anchorY + mAnchoredPosition.y * rect.scale - rect.height * mPivot.y;
	return rect;
}
