#pragma once

#include <string>

class GameObject;

/**
 * @brief 長押しで進めるギミックが、残量のプロンプトUIへ表示内容を伝えるインターフェース
 *
 * プロンプトUIを特定のギミックへ依存させず、ドア以外の長押しギミックでも同じUIを使えるようにする。
 */
class IHoldProgressTarget
{
public:
	virtual ~IHoldProgressTarget() = default;

	/**
	 * @brief 指定の相手が今このギミックを長押しで進められるかを返す
	 * @param interactor 調べているGameObject
	 * @return 進められる場合はtrue。falseの間はプロンプトを表示しない
	 */
	virtual bool CanHoldProgress(const GameObject* interactor) const = 0;

	/**
	 * @brief 残量を返す
	 * @return 調べ始める前は1、完了すると0
	 */
	virtual float GetRemainingRatio() const = 0;

	/**
	 * @brief プロンプトに表示する対象名を返す
	 * @return UTF-8の対象名
	 */
	virtual const std::string& GetHoldPromptName() const = 0;
};
