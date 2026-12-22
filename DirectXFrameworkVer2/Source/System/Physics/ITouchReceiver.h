#pragma once
#include <SimpleMath.h>
#include "GameObject.h"
#include "Component.h"

/**
 * @brief 物が体に当たった瞬間に、当てた側が知っている事実
 *
 * 当たり判定は動く側が自分の移動をSweepして行うため、当てられた側は接触があったことも、どこに当たったかも分からない。
 * そのため当てた側が接触を知らせる。どちらを向くかなどの解釈は、自分の位置を知っている受け取った側が行う。
 */
struct TouchEvent
{
	DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;	//接触した瞬間の、当たった物のワールド座標
	// 投げられた物のように飛んできて当たった場合の、接触した瞬間の速度。
	// 体を押し当てる接触では、進む向きが相手のいる方向と一致しない（体に沿って横へ滑っている場合など）ためゼロにする。
	// ゼロの場合、受け取った側はpositionから相手のいる方向を求める。
	DirectX::SimpleMath::Vector3 velocity = DirectX::SimpleMath::Vector3::Zero;
	// 体を押し当てる接触で、当てた側が進もうとしていた水平の速さ。
	// 向きは滑りで当てにならないためvelocityには入れず、押す勢いの大きさだけを伝える。
	// ゼロの場合は勢いが分からないものとして、受け取った側が既定の強さで扱う。
	float pushSpeed = 0.0f;
	GameObject* source = nullptr;												//当たった物
};

//投げられた物などが体に当たったことを知りたいComponentに付けるインターフェース
class ITouchReceiver
{
public:
	virtual void OnTouched(const TouchEvent& touchEvent) = 0;
	virtual ~ITouchReceiver() = default;

	/**
	 * @brief 当たったGameObject、またはその親が持つ接触の受け取り手へ、接触を知らせる
	 *
	 * 受け取り手を探す処理なので、呼ぶ時点ではまだ受け取り手のインスタンスが分からない。そのためstaticにしている。
	 * Colliderは体の部位として子のGameObjectに置かれることがあるため、当たったGameObjectから親へたどり、
	 * 最初に見つかった受け取り手へ知らせる。壁や床のように受け取り手が居ない相手では何も起こらない。
	 * @param hitObject 衝突判定で当たったGameObject
	 * @param touchEvent 当てた側が知っている接触の情報
	 * @return 受け取り手が見つかり、接触を知らせた場合はtrue
	 */
	static bool Send(const GameObject* hitObject, const TouchEvent& touchEvent)
	{
		for (const GameObject* object = hitObject; object; object = object->GetParent())
		{
			for (const std::unique_ptr<Component>& component : object->mComponents)
			{
				if (ITouchReceiver* receiver = dynamic_cast<ITouchReceiver*>(component.get()))
				{
					receiver->OnTouched(touchEvent);
					return true;
				}
			}
		}
		return false;
	}
};
