#include "Component.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "TestSupport.h"
#include <algorithm>
#include <exception>
#include <iostream>

namespace
{
	/** @brief 開始・更新・解放の回数を数え、反映のタイミングを確かめるためのComponent */
	class CountingComponent : public Component
	{
		DECLARE_COMPONENT(CountingComponent)
	public:
		CountingComponent(GameObject* owner, int updateOrder = 100, bool* destroyedFlag = nullptr)
			: Component(owner, updateOrder), mDestroyedFlag(destroyedFlag)
		{
		}
		~CountingComponent() override
		{
			if (mDestroyedFlag)
			{
				*mDestroyedFlag = true;
			}
		}
		void StartEditor() override { ++startCount; }
		void UpdateEditor(float deltaTime) override { ++updateCount; }
		void UpdateRuntime(float deltaTime) override { ++updateCount; }

		int startCount = 0;
		int updateCount = 0;

	private:
		bool* mDestroyedFlag = nullptr;
	};

	/** @brief 更新中に、同じGameObjectへComponentの追加・削除を一度だけ求めるComponent */
	class MutatingComponent : public Component
	{
		DECLARE_COMPONENT(MutatingComponent)
	public:
		enum class Action
		{
			AddAndRemoveOther,	// 新しいComponentを足し、別のComponentを消す
			RemoveSelf,			// 実行中の自分自身を消す
			AddThenRemoveAdded,	// 足したばかりのComponentを同じ更新中に消す
		};

		MutatingComponent(GameObject* owner, Action action, Component* victim = nullptr, bool* addedDestroyedFlag = nullptr)
			: Component(owner, 50), mAction(action), mVictim(victim), mAddedDestroyedFlag(addedDestroyedFlag)
		{
		}
		void UpdateEditor(float deltaTime) override { Mutate(); }
		void UpdateRuntime(float deltaTime) override { Mutate(); }

		CountingComponent* added = nullptr;
		int mutateCount = 0;

	private:
		/**
		 * @brief 最初の1回だけ所有者のComponent一覧を変更する
		 *
		 * 自分を消した後もメンバへ書き込み、解放済みの領域を触っていないことを確かめる。
		 */
		void Mutate()
		{
			if (mutateCount++ > 0)
			{
				return;
			}
			switch (mAction)
			{
			case Action::AddAndRemoveOther:
				added = mOwner->AddComponent<CountingComponent>(10);
				Require(mOwner->RemoveComponent(mVictim), "Removing another component during iteration must be accepted");
				break;
			case Action::RemoveSelf:
				Require(mOwner->RemoveComponent(this), "Removing itself during iteration must be accepted");
				break;
			case Action::AddThenRemoveAdded:
				added = mOwner->AddComponent<CountingComponent>(100, mAddedDestroyedFlag);
				Require(mOwner->RemoveComponent(added), "Removing a pending component must be accepted");
				added = nullptr;
				break;
			}
			// 自分を消した場合でも、走査が終わるまで解放されないのでここで触ってよい。
			mVictim = nullptr;
		}

		Action mAction;
		Component* mVictim = nullptr;
		bool* mAddedDestroyedFlag = nullptr;
	};

	/**
	 * @brief 指定したComponentが一覧に入っているかを調べる
	 * @param object 調べるGameObject
	 * @param component 探すComponent
	 * @return 一覧に入っていればtrue
	 */
	bool Contains(const GameObject& object, const Component* component)
	{
		const auto& components = object.GetComponents();
		return std::any_of(components.begin(), components.end(),
			[component](const std::unique_ptr<Component>& owned) { return owned.get() == component; });
	}

	/** @brief 更新中に足したComponentは走査後に更新順の位置へ入って開始し、消したComponentは走査後に解放される */
	void TestAddAndRemoveDuringUpdate()
	{
		GameObject object;
		bool victimDestroyed = false;
		auto* victim = object.AddComponent<CountingComponent>(200, &victimDestroyed);
		auto* mutating = object.AddComponent<MutatingComponent>(MutatingComponent::Action::AddAndRemoveOther, victim);
		object.StartEditor();

		object.UpdateEditor(0.016f);
		CountingComponent* added = mutating->added;
		Require(added != nullptr, "AddComponent during iteration must still return the new component");
		Require(Contains(object, added), "The added component must be in the list after the iteration");
		Require(added->startCount == 1, "The added component must start once when it joins the list");
		Require(added->updateCount == 0, "The added component must not update in the frame it was added");
		Require(victimDestroyed && !Contains(object, victim), "The removed component must be released after the iteration");

		// 更新順10は、更新順50のMutatingComponentより前に並ぶ。
		const auto& components = object.GetComponents();
		const auto addedPos = std::find_if(components.begin(), components.end(), [added](const auto& c) { return c.get() == added; });
		const auto mutatingPos = std::find_if(components.begin(), components.end(), [mutating](const auto& c) { return c.get() == mutating; });
		Require(addedPos < mutatingPos, "The added component must be placed by its update order");

		object.UpdateEditor(0.016f);
		Require(added->updateCount == 1, "The added component must update from the next frame");
	}

	/** @brief 実行中のComponentが自分を消しても、その呼び出しが終わるまで解放されない */
	void TestRemoveSelfDuringUpdate()
	{
		GameObject object;
		auto* mutating = object.AddComponent<MutatingComponent>(MutatingComponent::Action::RemoveSelf);
		auto* after = object.AddComponent<CountingComponent>(100);
		object.StartRuntime();

		object.UpdateRuntime(0.016f);
		Require(!Contains(object, mutating), "A component that removed itself must be gone after the iteration");
		Require(after->updateCount == 1, "Components after the removed one must still update in the same frame");
	}

	/** @brief 同じ走査の中で足して消したComponentは、一覧へ入らずにすぐ解放される */
	void TestAddThenRemoveDuringUpdate()
	{
		GameObject object;
		bool addedDestroyed = false;
		object.AddComponent<MutatingComponent>(MutatingComponent::Action::AddThenRemoveAdded, nullptr, &addedDestroyed);
		object.StartEditor();
		const size_t countBefore = object.GetComponents().size();

		object.UpdateEditor(0.016f);
		Require(addedDestroyed, "A component added and removed in one iteration must be released");
		Require(object.GetComponents().size() == countBefore, "A component added and removed in one iteration must not join the list");
	}

	/** @brief 走査していないときの追加・削除は、これまで通りすぐに反映される */
	void TestImmediateOutsideIteration()
	{
		GameObject object;
		object.StartEditor();
		bool destroyed = false;
		auto* component = object.AddComponent<CountingComponent>(100, &destroyed);
		Require(Contains(object, component) && component->startCount == 1, "Adding outside iteration must insert and start immediately");
		Require(object.GetComponent<CountingComponent>() == component, "GetComponent must find a component added outside iteration");
		Require(object.RemoveComponent(component) && destroyed, "Removing outside iteration must release immediately");
	}
}

int main()
{
	try
	{
		// 開始処理の分岐がEditモードを前提にしているため、テスト開始時の状態を確かめておく。
		Require(SceneManager::GetInstance().IsEditMode(), "Tests expect the editor to start in Edit mode");
		TestAddAndRemoveDuringUpdate();
		TestRemoveSelfDuringUpdate();
		TestAddThenRemoveDuringUpdate();
		TestImmediateOutsideIteration();
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		return 1;
	}
	std::cout << "ComponentIterationTests PASS" << std::endl;
	return 0;
}
