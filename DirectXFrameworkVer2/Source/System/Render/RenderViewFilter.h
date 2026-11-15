#pragma once

class GameObject;

/**
 * @brief 描画中のウィンドウでだけ、指定したGameObjectの階層を描画から外す
 *
 * カメラを誰かの頭の中に置いて映すとき、本人のメッシュが視界を塞がないようにするためのもの。
 * GameObjectを非アクティブにすると更新や他のウィンドウ・影の描画まで止まってしまうため、
 * RenderPipelineが1ウィンドウの描画の間だけ対象を設定し、描画の入口で判定する。
 * 何を隠すかは呼び出し側が決め、描画側は「隠す対象か」だけを問い合わせる。
 */
class RenderViewFilter
{
private:
	static const GameObject* sHiddenRoot;	//描画中のウィンドウで描かない階層の根。隠す対象が無い間はnullptr

public:
	/**
	 * @brief 1ウィンドウの描画の開始を通知し、指定した階層を以降の描画から外す
	 * @param hiddenRoot 描画から外す階層の根。隠す対象が無いウィンドウではnullptr
	 */
	static void BeginView(const GameObject* hiddenRoot);

	/** @brief 1ウィンドウの描画の終了を通知し、次のウィンドウでは全て描かれるよう戻す */
	static void EndView();

	/**
	 * @brief 描画中のウィンドウで、指定したGameObjectを描かないかを返す
	 * @param object 判定するGameObject
	 * @return 隠す階層の根そのものか、その子孫である場合はtrue
	 */
	static bool IsHidden(const GameObject* object);
};
