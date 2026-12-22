#pragma once

#include <DirectXMath.h>

//マウスなどの画面上の位置を指し示す入力に必要な機能だけを定義したインターフェース
class IPointerInput
{
public:
	virtual ~IPointerInput() = default;

	virtual const DirectX::XMFLOAT2& GetPointerPosition() const = 0;	//ポインター位置の取得
	virtual float GetPointerViewportWidth() const = 0;					//描画領域の横幅
	virtual float GetPointerViewportHeight() const = 0;					//描画領域の高さ
	virtual bool HasPointerFocus() const = 0;							//ポインター入力の対象となるウィンドウが、現在操作可能か
};
