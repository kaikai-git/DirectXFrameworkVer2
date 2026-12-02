#include "GameObject.h"
#include "Component.h"
#include "ComponentFactory.h"
#include "DebugDraw.h"
#include "IShadowCaster.h"
#include "Renderer.h"
#include "SceneManager.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include "Physics/RandomUtility.h"
#include "Transform.h"
#include "UI/RectTransform.h"

/**
 * @brief mComponentsを走査している間だけ、Componentの追加・削除を保留させる
 *
 * 走査中のvectorへ要素を入れたり消したりするとイテレータが無効になり、落ちるか気付かないままメモリを壊す。
 * 入れ子の走査（Update中に同じGameObjectを描画するなど）でも、一番外側の走査が終わった時点で一度だけ反映する。
 */
class GameObject::ComponentIterationScope
{
public:
	explicit ComponentIterationScope(GameObject& owner) : mOwner(owner)
	{
		++mOwner.mComponentIterationDepth;
	}
	~ComponentIterationScope()
	{
		--mOwner.mComponentIterationDepth;
		if (mOwner.mComponentIterationDepth == 0)
		{
			mOwner.FlushPendingComponentChanges();
		}
	}
	ComponentIterationScope(const ComponentIterationScope&) = delete;
	ComponentIterationScope& operator=(const ComponentIterationScope&) = delete;

private:
	GameObject& mOwner;
};

void GameObject::InsertComponent(std::unique_ptr<Component> component)
{
	// 走査中に一覧へ入れるとイテレータが無効になるため、走査が終わるまで脇に置く。
	if (mComponentIterationDepth > 0)
	{
		mPendingAddedComponents.push_back(std::move(component));
		return;
	}

	Component* componentPtr = component.get();
	const int myOrder = componentPtr->GetUpdateOrder();
	// 同じ更新順のComponentは追加した順に処理されるよう、自分より大きい更新順の手前に入れる。
	auto iter = std::find_if(mComponents.begin(), mComponents.end(),
		[myOrder](const std::unique_ptr<Component>& ownedComponent)
		{
			return myOrder < ownedComponent->GetUpdateOrder();
		});
	mComponents.insert(iter, std::move(component));

	StartAddedComponent(componentPtr);
}

void GameObject::FlushPendingComponentChanges()
{
	// 反映中に開始処理や解放処理が追加・削除を求めても同じ一覧を書き換えないよう、先に取り出してから処理する。
	std::vector<Component*> removedComponents = std::move(mPendingRemovedComponents);
	mPendingRemovedComponents.clear();
	for (Component* removed : removedComponents)
	{
		std::erase_if(mComponents,
			[removed](const std::unique_ptr<Component>& ownedComponent)
			{
				return ownedComponent.get() == removed;
			});
	}

	std::vector<std::unique_ptr<Component>> addedComponents = std::move(mPendingAddedComponents);
	mPendingAddedComponents.clear();
	for (std::unique_ptr<Component>& added : addedComponents)
	{
		// 走査は終わっているので、ここでは保留されずに一覧へ入り、開始処理まで行われる。
		InsertComponent(std::move(added));
	}
}

void GameObject::StartAddedComponent(Component* component)
{
	// PauseもRuntimeセッションなので、追加したComponentはResumeを待たずに初期化する。
	if (mIsRuntimeStarted && SceneManager::GetInstance().IsRuntimeSession())
	{
		component->StartRuntime();   // 他コンポーネントとの連携
	}
	else if (mIsEditorStarted && SceneManager::GetInstance().IsEditMode())
	{
		component->StartEditor();
	}
}

void GameObject::AddToCurrentScene(std::unique_ptr<GameObject> gameObject)
{
	//シーンの待機リストに追加
	SceneManager::GetInstance().GetCurrentScene()->Instantiate(std::move(gameObject));
}

GameObject* GameObject::Instantiate(std::string gameObjName, GameObjectSpace space)
{
	auto gameObj = std::make_unique<GameObject>(space);
	GameObject* ptr = gameObj.get();
	if (gameObjName != "")ptr->mGameObjName = gameObjName;  //空文字なら名前を指定しない(obj名defaultにする)
	AddToCurrentScene(std::move(gameObj));

	return  ptr;
}


std::string GameObject::GenerateUUID()
{
	std::ostringstream ss;
	//乱数を4つ生成し、16進数で - 区切りに連結した文字列を返す
	ss << std::hex << RandomUtility::UInt32() << "-" << RandomUtility::UInt32() << "-"
		<< RandomUtility::UInt32() << "-" << RandomUtility::UInt32();
	return ss.str();
}


/**
 * @brief 空間区分に応じてTransformかRectTransformを1つだけ生成する
 * @param space オブジェクトの空間区分
 */
GameObject::GameObject(GameObjectSpace space) : mSpace(space)
{
	mUUID = GenerateUUID();

	//座標系を最初に作成
	if (mSpace == GameObjectSpace::UI)
	{
		mLayer = Layer::UI;
		AddComponent<RectTransform>();
	}
	else
	{
		AddComponent<Transform>();
	}
}


bool GameObject::RemoveComponent(Component* component)
{
	if (!component)
	{
		return false;
	}

	//空間を表すコンポーネントはGameObjectに必要なため削除させない
	if (dynamic_cast<Transform*>(component) || dynamic_cast<RectTransform*>(component))
	{
		return false;
	}

	const auto isTarget = [component](const std::unique_ptr<Component>& ownedComponent)
		{
			return ownedComponent.get() == component;
		};

	// まだ一覧へ入っていない保留中のComponentは、どの走査からも参照されていないのですぐに解放してよい。
	auto pendingIter = std::find_if(mPendingAddedComponents.begin(), mPendingAddedComponents.end(), isTarget);
	if (pendingIter != mPendingAddedComponents.end())
	{
		mPendingAddedComponents.erase(pendingIter);
		return true;
	}

	auto iter = std::find_if(mComponents.begin(), mComponents.end(), isTarget);
	if (iter == mComponents.end())
	{
		return false;
	}

	// 走査中に消すとイテレータが無効になり、実行中のComponentが自分を消した場合はthisも解放されてしまう。
	// 走査が終わるまで解放を遅らせ、それまでの間は残りの更新・描画から外すため無効にしておく。
	if (mComponentIterationDepth > 0)
	{
		if (std::find(mPendingRemovedComponents.begin(), mPendingRemovedComponents.end(), component) == mPendingRemovedComponents.end())
		{
			mPendingRemovedComponents.push_back(component);
		}
		component->SetEnabled(false);
		return true;
	}

	mComponents.erase(iter);
	return true;
}



/**
 * @brief 自身とUIまたはWorldの祖先がすべて有効かを判定する
 * @return 描画・更新できる状態ならtrue
 */
bool GameObject::IsActive() const
{
	if (!mSelfActive)
	{
		return false;

	}

	//親オブジェクトが非アクティブなら自分も非アクティブ
	if (Transform* t = GetTransform())
	{
		if (Transform* parentTransform = t->GetParent())  // 親のTransformを取得
		{
			return parentTransform->GetOwner()->IsActive();
		}
	}
	if (RectTransform* rect = GetRectTransform())
	{
		if (RectTransform* parentRect = rect->GetParent())
		{
			return parentRect->GetOwner()->IsActive();
		}
	}
		

	return true;
}


/**
 * @brief Play用の開始処理を既存Componentへ一度ずつ実行する
 * 開始中に追加されたComponentはAddComponentが起動するため、走査対象を先に固定する。
 */
void GameObject::StartRuntime()
{
	if (mIsRuntimeStarted)
	{
		return;
	}
	if (!IsActive())
	{
		// 非表示の間はComponentを開始しないが、親子関係だけは先に復元する。
		// 復元しないと、表示した最初のフレームを親の外で描画したり、親の破棄で子が取り残されたりする。
		ResolveSavedParent();
		return;
	}

	mIsRuntimeStarted = true;

	// コンポーネントのStartRuntime内でComponentが追加されても走査中のvectorを無効化しないよう、対象を先に固定する。
	for (Component* comp : SnapshotComponents())
	{
		comp->StartRuntime();
	}
}

std::vector<Component*> GameObject::SnapshotComponents() const
{
	std::vector<Component*> components;
	components.reserve(mComponents.size());
	for (const auto& comp : mComponents)
	{
		components.push_back(comp.get());
	}
	return components;
}

/**
 * @brief Edit用の開始処理をGameObjectごとに一度だけ実行する
 * 開始処理中のComponent追加はAddComponentが起動するため、既存の対象だけを先に固定する。
 */
void GameObject::StartEditor()
{
	if (!IsActive())
	{
		// 非表示の子が親の外に置かれたままだと、Hierarchy・プレハブ保存・インスタンス更新の
		// 親子走査から抜け落ち、親を作り直したときに存在しない親を指す孤立オブジェクトになる。
		ResolveSavedParent();
		return;
	}

	if (mIsEditorStarted) return;
	mIsEditorStarted = true;

	// StartEditor内でComponentが追加されてもvectorの走査を壊さず、追加分はAddComponentで起動する。
	for (Component* comp : SnapshotComponents())
	{
		comp->StartEditor();
	}
}

/**
 * @brief 非表示のためStartを保留しているオブジェクトや、開始前のオブジェクトの親子関係だけを保存済みUUIDから復元する
 */
void GameObject::ResolveSavedParent()
{
	// 非表示の間や開始前はSceneから毎フレーム呼ばれるため、親が未解決のときだけUUID検索を行う。
	if (Transform* t = GetTransform())
	{
		if (!t->GetParent())
		{
			t->ResolveParent();
		}
	}
	if (RectTransform* rect = GetRectTransform())
	{
		if (!rect->GetParent())
		{
			rect->ResolveParent();
		}
	}
}

void GameObject::SetTimeScale(float timeScale)
{
	mTimeScale = std::clamp(timeScale, 0.0f, MaxTimeScale);
}

/**
 * @brief 有効なComponentのゲーム処理を、時間倍率を掛けた経過時間で進める
 * @param deltaTime シミュレーションの経過時間
 */
void GameObject::UpdateRuntime(float deltaTime)
{
	if (!IsActive())return;

	// 倍率を掛けた経過時間を一度に渡すと、1回の移動量が大きくなって壁をすり抜けたり、
	// 到着判定の距離を飛び越えて目的地を通り過ぎたりする。
	// 1回あたりの経過時間が元の1フレーム分を超えない回数に分割し、通常速度と同じ刻み幅で更新を繰り返す。
	// 倍率0でも1回は更新し、経過時間0のまま知覚やデバッグ設定の反映だけは続けさせる。
	const int stepCount = (std::max)(1, static_cast<int>(std::ceil(mTimeScale)));
	const float stepDeltaTime = deltaTime * mTimeScale / static_cast<float>(stepCount);

	// 更新中に追加・削除されたComponentは、全ステップの更新を終えてから反映する。
	const ComponentIterationScope iterationScope(*this);
	for (int step = 0; step < stepCount; ++step)
	{
		for (auto& comp : mComponents)
		{
			if (comp->IsEnabled())
			{
				// 視線判定のRayなどUpdate中に登録されるデバッグ図形も、
				// 登録したComponentのカテゴリでビューごとに表示を切り替えられるようにする。
				DebugDraw::ScopedCategory debugCategory(comp->GetDebugDrawCategory());
				comp->UpdateRuntime(stepDeltaTime);
			}
		}
	}
}

/**
 * @brief 開始済みのComponentで編集用の表示と操作を更新する
 * @param deltaTime 前フレームからの経過時間
 */
void GameObject::UpdateEditor(float deltaTime)
{
	if (!IsActive())
	{
		return;
	}

	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (comp->IsEnabled())
		{
			// UpdateRuntimeと同様に、編集中に登録されるデバッグ図形もComponentのカテゴリで扱う。
			DebugDraw::ScopedCategory debugCategory(comp->GetDebugDrawCategory());
			comp->UpdateEditor(deltaTime);
		}
	}
}

void GameObject::Draw(Renderer* renderer)
{
	if (!IsActive())return;
	// 描画中のウィンドウのカメラが頭の中にある場合など、視界を塞ぐ本人の階層はこのウィンドウでだけ描かない。
	if (renderer && renderer->GetViewFilter().IsHidden(this)) return;
	DrawComponents(renderer);
}


void GameObject::DrawComponents(Renderer* renderer)
{
	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (comp->IsEnabled())
		{
			comp->Draw(renderer);
		}
	}
}

void GameObject::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!IsActive())
	{
		return;
	}

	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (!comp->IsEnabled())
		{
			continue;
		}

		// 基底ComponentへShadow関数を追加せず、明示的に対応した描画Componentだけを参加させる。
		if (auto* shadowCaster = dynamic_cast<IShadowCaster*>(comp.get()))
		{
			shadowCaster->DrawShadow(shadowRenderer);
		}
	}
}

void GameObject::DrawUIComponents(Renderer* renderer)
{
	if (!IsActive())return;

	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (comp->IsEnabled())
		{
			comp->DrawUI(renderer);
		}
	}
}

void GameObject::DrawWorldUIComponents(Renderer* renderer)
{
	if (!IsActive())return;

	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (comp->IsEnabled())
		{
			comp->DrawWorldUI(renderer);
		}
	}
}

void GameObject::DrawTransparentComponents(Renderer* renderer)
{
	if (!IsActive()) return;
	// 手に持った炎なども不透明物体と同じく視界を塞ぐため、Drawと同じ条件で外す。
	if (renderer && renderer->GetViewFilter().IsHidden(this)) return;
	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (comp->IsEnabled()) comp->DrawTransparent(renderer);
	}
}

/**
 * @brief 描画中のビューで表示するカテゴリのComponentだけデバッグ描画する
 * @param renderer デバッグ描画に使うRenderer
 */
void GameObject::DrawDebugComponents(Renderer* renderer)
{
	if (!IsActive())return;

	const ComponentIterationScope iterationScope(*this);
	for (auto& comp : mComponents)
	{
		if (!comp->IsEnabled())
		{
			continue;
		}

		const DebugDrawCategory category = comp->GetDebugDrawCategory();
		// NavMeshのようにDebugDrawを経由せずGPUへ直接描画するComponentは描画時に絞り込めないため、
		// 描画中のビューで非表示のカテゴリは呼び出し自体を行わない。
		if (!DebugDrawSettings::IsCategoryVisible(category))
		{
			continue;
		}

		DebugDraw::ScopedCategory debugCategory(category);
		comp->DrawDebug(renderer);
	}
}

/**
 * @brief 自身と子孫を破棄予定にし、Sceneの一括解放に備える
 */
void GameObject::Destroy()
{
	if (mIsDead)
	{
		return;
	}

	// 子の破棄で親のchildren一覧が変わるため、先にGameObjectの一覧をコピーする。
	const std::vector<GameObject*> children = GetChildren();
	for (GameObject* child : children)
	{
		if (child)
		{
			child->Destroy();	//再帰的に子孫も破棄予定にする
		}
	}

	// 子を先に外しておくと、自身の親を外すときに子孫の付け替えが発生しない。
	mIsDead = true;
	if (Transform* t = GetTransform())
	{
		t->SetParent(nullptr, false);
	}
	if (RectTransform* rect = GetRectTransform())
	{
		// 解放後の子をHierarchyが参照しないよう、破棄予定にした時点で親の一覧から外す。
		rect->SetParent(nullptr, false);
	}
}

/**
 * @brief 空間に対応するTransformから直接の子を取得する
 * @return 直接の子GameObjectの一覧
 */
std::vector<GameObject*> GameObject::GetChildren() const  // 値返しに統一
{
	std::vector<GameObject*> result;
	if (Transform* t = GetTransform())
	{
		for (Transform* child : t->GetChildren())
		{
			result.push_back(child->GetOwner());
		}
	}
	if (RectTransform* rect = GetRectTransform())
	{
		for (RectTransform* child : rect->GetChildren())
		{
			result.push_back(child->GetOwner());
		}
	}
		
	return result;
}

/**
 * @brief 空間に対応するTransformから親を取得する
 * @return 親GameObject。ルートならnullptr
 */
GameObject* GameObject::GetParent() const  
{
	if (Transform* t = GetTransform())
	{
		if (Transform* parent = t->GetParent())
		{
			return parent->GetOwner();
		}
	}
	if (RectTransform* rect = GetRectTransform())
	{
		if (RectTransform* parent = rect->GetParent())
		{
			return parent->GetOwner();
		}
	}

	return nullptr;
}

bool GameObject::IsSelfOrDescendantOf(const GameObject* ancestor) const
{
	if (!ancestor)
	{
		return false;
	}
	for (const GameObject* current = this; current; current = current->GetParent())
	{
		if (current == ancestor)
		{
			return true;
		}
	}
	return false;
}

void GameObject::DebugGameObject()
{
	//IsActiveフラグ
	std::string checkboxLabel = "IsActive";

	//タグプルダウン

	// 横幅を指定
	float totalWidth = ImGui::GetContentRegionAvail().x;
	//タグとレイヤーの横幅
	float itemWidth = (totalWidth - ImGui::GetStyle().ItemSpacing.x) * 0.3f;

	ImGui::SetNextItemWidth(itemWidth);

	if (ImGui::BeginCombo("Tag", EnumUtility::GetName(mTag)))
	{
		for (Tag nowSelectedTag : EnumUtility::GetValues<Tag>())
		{
			//現在のタグのみを強調表示用のフラグ
			bool isSelected = (mTag == nowSelectedTag);

			if (ImGui::Selectable(EnumUtility::GetName(nowSelectedTag), isSelected))
			{
				// ユーザーが選んだものをlayerに代入
				mTag = nowSelectedTag;
			}

			// 選択中の項目にフォーカスを当てる
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}

		}
		ImGui::EndCombo();
	}

	//タグとレイヤーは横一列
	ImGui::SameLine();

	// 横幅を指定
	ImGui::SetNextItemWidth(itemWidth);	
	//レイヤープルダウン
	if (ImGui::BeginCombo("Layer", EnumUtility::GetName(mLayer)))
	{
		for (Layer nowSelectedLayer : EnumUtility::GetValues<Layer>())
		{
			//現在のレイヤーのみを強調表示用のフラグ
			bool isSelected = (mLayer == nowSelectedLayer);

			if (ImGui::Selectable(EnumUtility::GetName(nowSelectedLayer), isSelected))
			{
				// ユーザーが選んだものをlayerに代入
				SetLayer(nowSelectedLayer);
			}

			// 選択中の項目にフォーカスを当てる
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}

		}
		ImGui::EndCombo();
	}

	
	//アクティブ状態管理
	bool value = IsActive();
	if (ImGui::Checkbox(checkboxLabel.c_str(), &value))
	{
		SetActive(value);
	}

	//ゲームオブジェクト破棄
	if (ImGui::Button("Delete GameObject"))
	{
		this->Destroy();
	}

}

void GameObject::SetLayer(Layer layer)
{

	mLayer = layer;

	//レイヤー更新依頼
	SceneManager::GetInstance().GetCurrentScene()->RequestSeparateLayer();

}

/**
 * @brief 派生Componentの保存実装によらず、復元に必要な型名と有効状態を保存する
 * @return オブジェクト情報と各Component固有の設定を含むJSON
 */
nlohmann::json GameObject::SaveGameObject()
{
	nlohmann::json objJson;

	//基本情報の保存
	objJson["Name"] = mGameObjName;
	objJson["Active"] = mSelfActive;
	objJson["Layer"] = static_cast<int>(mLayer); // enumはintで保存
	objJson["Tag"]	 = static_cast<int>(mTag);
	objJson["Uuid"] = static_cast<std::string>(mUUID);
	objJson["Space"] = static_cast<int>(mSpace);

	//コンポーネントの保存
	for (const auto& comp : mComponents) 
	{
		// 戻り値を受け取ってから push_back する
		nlohmann::json compJson = comp->SaveComponent();
		// 固有データを保存しないComponentにも、復元に必要な共通情報を付与する。
		compJson["Type"] = comp->GetTypeName();
		compJson["Enable"] = comp->IsEnabled();
		objJson["Components"].push_back(compJson);
	}

	return objJson;
}

/**
 * @brief GUIと共通のFactoryからComponentを復元し、固有設定と有効状態を読み込む
 * @param inJson 従来形式の型名とComponent設定を含む保存データ
 */
void GameObject::LoadGameObject(const nlohmann::json& inJson)
{
	//右の方はデフォルト値
	mGameObjName = inJson.value("Name", "DefaultName");
	mSelfActive = inJson.value("Active", true);
	mLayer = static_cast<Layer>(inJson.value("Layer", 0));
	mTag = static_cast<Tag>(inJson.value("Tag", 0));
	mUUID = inJson.value("Uuid", mUUID); // 保存されたUUIDを復元

	// コンポーネントのロード　Component情報があるかチェック
	if (inJson.contains("Components") && inJson["Components"].is_array())
	{
		//コンポーネントの数だけ取り出してロード
		for (const auto& compJson : inJson["Components"])
		{
			if (compJson.is_null()) continue; 

			//Typeでコンポーネントの種類を判別して、適切なクラスのLoadComponentを呼び出す
			std::string type = compJson.value("Type", "");

			Component* newComp = ComponentFactory::CreateComponent(type, this);
			if (newComp)
			{
				newComp->LoadComponent(compJson);
				// 旧JSONにEnableがない場合は、生成時の既定値をそのまま使用する。
				newComp->SetEnabled(compJson.value("Enable", newComp->IsEnabled()));
			}
		}
	}

}
