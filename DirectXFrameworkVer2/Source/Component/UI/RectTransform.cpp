#include "RectTransform.h"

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
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterVector2Property("AnchoredPosition", "Anchored Position", mAnchoredPosition, 0.5f);
	RegisterVector2Property("Size", "Size", mSize, 0.5f, 0.0f, 10000.0f);
	RegisterVector2Property("Pivot", "Pivot", mPivot, 0.01f, 0.0f, 1.0f);

}


//RectTransformが持っている設定値から、UIを実際に画面のどこへ表示するかを計算する
UIRect RectTransform::ResolveRect(float screenWidth, float screenHeight) const
{
	//画面中央をUIの基準位置にする(1280×720なら、基準位置はanchorX = 640 anchorY = 360
	const float anchorX = screenWidth * 0.5f;
	const float anchorY = screenHeight * 0.5f;

	UIRect rect{};
	rect.width = mSize.x;
	rect.height = mSize.y;

	//描画時に必要なのは左上なので、サイズの半分を引く
	rect.left = anchorX + mAnchoredPosition.x - rect.width * mPivot.x;
	rect.top = anchorY + mAnchoredPosition.y - rect.height * mPivot.y;
	return rect;
}
