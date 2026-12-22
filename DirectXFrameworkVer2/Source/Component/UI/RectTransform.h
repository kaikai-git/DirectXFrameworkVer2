#pragma once

#include "Component.h"
#include <SimpleMath.h>
#include <algorithm>
#include <string>
#include <vector>

/** @brief UIの描画と入力判定で共有する画面上の矩形と、レイアウト単位からピクセルへの倍率を保持する */
struct UIRect
{
	float left = 0.0f;	// 左端のX座標
	float top = 0.0f;	//上端のY座標
	float width = 0.0f;	// 横幅
	float height = 0.0f;// 高さ
	float scale = 1.0f;

	//マウスの検知判定用
	bool Contains(float x, float y) const
	{
		return x >= left && x <= left + width && y >= top && y <= top + height;
	}
};

class RectTransform : public Component
{
	DECLARE_COMPONENT(RectTransform)

private:
	DirectX::SimpleMath::Vector2 mAnchoredPosition =
		DirectX::SimpleMath::Vector2::Zero;
	DirectX::SimpleMath::Vector2 mSize =
		DirectX::SimpleMath::Vector2(100.0f, 100.0f);
	DirectX::SimpleMath::Vector2 mPivot =
		DirectX::SimpleMath::Vector2(0.5f, 0.5f);
	// AnchoredPositionの原点を親の矩形（親が無ければ画面）のどこに置くかの割合。(0,0)が左上、(1,1)が右下。
	// 画面の角に置くUIは、ウィンドウの大きさが変わっても角からの距離を保てるよう、その角をアンカーにする。
	// 既定の(0.5,0.5)は親の中心で、アンカーを追加する前の配置と同じ結果になる。
	DirectX::SimpleMath::Vector2 mAnchor =
		DirectX::SimpleMath::Vector2(0.5f, 0.5f);
	// trueならSizeを使わず、親の矩形（親が無ければ画面）と同じ大きさにする。
	// UIのまとめ役に使い、子のアンカーが画面の角を指せるようにする。
	bool mStretchToParent = false;
	bool mFitRootToScreen = false;
	std::string mParentUUID;
	RectTransform* mParent = nullptr;
	std::vector<RectTransform*> mChildren;

public:
	RectTransform(GameObject* owner, int updateOrder = 1);
	// シーン全体の解放順は不定なので、破棄時には親子の参照先へ触れない。
	~RectTransform() override = default;
	void StartEditor() override;
	void StartRuntime() override;

	/**
	 * @brief 親を変更し、必要なら画面上の位置を維持する
	 * @param parent 新しい親。nullptrなら親を解除する
	 * @param keepScreenPosition trueなら画面上の位置を維持する
	 */
	void SetParent(RectTransform* parent, bool keepScreenPosition = true);
	RectTransform* GetParent() const { return mParent; }
	const std::vector<RectTransform*>& GetChildren() const { return mChildren; }
	/**
	 * @brief 指定した親の子孫に自身が含まれるかを調べる
	 * @param ancestor 調べる祖先候補
	 * @return 同一または子孫ならtrue
	 */
	bool IsDescendantOf(const RectTransform* ancestor) const;
	/** @brief 保存したUUIDから、配置済みのUI親を復元する */
	void ResolveParent();
	const DirectX::SimpleMath::Vector2& GetAnchoredPosition() const
	{
		return mAnchoredPosition;
	}
	void SetAnchoredPosition(const DirectX::SimpleMath::Vector2& position)
	{
		mAnchoredPosition = position;
	}

	const DirectX::SimpleMath::Vector2& GetSize() const
	{
		return mSize;
	}
	void SetSize(const DirectX::SimpleMath::Vector2& size)
	{
		mSize.x = (std::max)(size.x, 0.0f);
		mSize.y = (std::max)(size.y, 0.0f);
	}

	const DirectX::SimpleMath::Vector2& GetPivot() const
	{
		return mPivot;
	}
	void SetPivot(const DirectX::SimpleMath::Vector2& pivot)
	{
		mPivot.x = std::clamp(pivot.x, 0.0f, 1.0f);
		mPivot.y = std::clamp(pivot.y, 0.0f, 1.0f);
	}

	const DirectX::SimpleMath::Vector2& GetAnchor() const
	{
		return mAnchor;
	}
	void SetAnchor(const DirectX::SimpleMath::Vector2& anchor)
	{
		mAnchor.x = std::clamp(anchor.x, 0.0f, 1.0f);
		mAnchor.y = std::clamp(anchor.y, 0.0f, 1.0f);
	}

	bool IsStretchToParent() const { return mStretchToParent; }
	void SetStretchToParent(bool isStretched) { mStretchToParent = isStretched; }

	UIRect ResolveRect(float screenWidth, float screenHeight) const;
};
