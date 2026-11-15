#pragma once
#include <vector>

class GameObject;

/**
 * @brief 1つのウィンドウの描画から、指定したGameObjectの階層を外す
 *
 * カメラを誰かの頭の中に置いて映すとき、本人のメッシュが視界を塞がないようにするためのもの。
 * GameObjectを非アクティブにすると更新や他のウィンドウ・影の描画まで止まってしまうため、
 * ウィンドウごとのRendererに持たせ、そのウィンドウの描画の入口でだけ判定する。
 * 何を隠すかは呼び出し側が決め、描画側は「隠す対象か」だけを問い合わせる。
 */
class RenderViewFilter
{
private:
	std::vector<const GameObject*> mHiddenRoots;	//このウィンドウで描かない階層の根

public:
	/**
	 * @brief 指定した階層を、このウィンドウの描画から外す
	 * @param root 描画から外す階層の根。nullptrや登録済みのものは無視する
	 */
	void Hide(const GameObject* root);

	/**
	 * @brief 登録した階層を全て解除する
	 *
	 * 隠す対象は描画のたびに決め直すため、前回の対象が残らないよう毎回の描画の前に呼ぶ。
	 * 破棄されたGameObjectを指したまま判定することも、これで防ぐ。
	 */
	void Clear() { mHiddenRoots.clear(); }

	/**
	 * @brief 指定したGameObjectを、このウィンドウで描かないかを返す
	 * @param object 判定するGameObject
	 * @return 登録した階層の根そのものか、その子孫である場合はtrue
	 */
	bool IsHidden(const GameObject* object) const;
};
