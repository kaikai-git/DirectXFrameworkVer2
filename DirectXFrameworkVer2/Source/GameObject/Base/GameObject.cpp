#include "GameObject.h"
#include "Component.h"
#include "ComponentFactory.h"
#include "IShadowCaster.h"
#include <random>
#include "Transform.h"
#include "UI/RectTransform.h"
#include "Prefab/PrefabManager.h"


/// <summary>
/// GameObjectに一意のIDを生成する
/// </summary>
/// <returns></returns>
static std::string GenerateUUID()
{
	std::random_device rd;
	std::mt19937 gen(rd());

	std::uniform_int_distribution<uint32_t> dis;
	std::ostringstream ss;
	ss << std::hex << dis(gen) << "-" << dis(gen) << "-" << dis(gen) << "-" << dis(gen);//乱数を4つ生成し、16進数で - 区切りに連結した文字列を返す
	return ss.str();
}


/**
 * @brief 空間区分に応じてTransformかRectTransformを1つだけ生成する
 * @param space オブジェクトの空間区分
 */
GameObject::GameObject(GameObjectSpace space) : mSpace(space)
{
	uuid = GenerateUUID();

	//座標系を最初に作成
	if (mSpace == GameObjectSpace::UI)
	{
		layer = Layer::UI;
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

	auto iter = std::find_if(components.begin(),components.end(),
		[component](const std::unique_ptr<Component>& ownedComponent)
		{
			return ownedComponent.get() == component;
		});


	if (iter != components.end())
	{
		components.erase(iter);
		return true;
	}

	return false;
}



bool GameObject::GetActive() const
{
	if (isDead || !mSelfActive)
	{
		return false;

	}

	//親オブジェクトが非アクティブなら自分も非アクティブ
	if (Transform* t = GetTransform())
	{
		if (Transform* parentTransform = t->GetParent())  // 親のTransformを取得
		{
			return parentTransform->GetOwner()->GetActive();
		}
	}
		

	return true;
}


void GameObject::Awake()
{
	//if (!GetActive())return;
	AwakeComponents();
}


/** @brief 新規Componentも初回だけAwakeを行い、Reloadやモード開始で再実行しない */
void GameObject::AwakeComponents()
{

	for (auto& comp : components)
	{
		comp->InvokeAwake();
	}
}

/**
 * @brief Play用の開始処理を既存Componentへ一度ずつ実行する
 * 開始中に追加されたComponentはAddComponentが起動するため、走査対象を先に固定する。
 */
void GameObject::StartRuntime()
{
	if (mDeferredLifecycle || isDead) return;
	AwakeComponents();
	if (isRuntimeStarted)
	{
		return;
	}
	if (!GetActive())
	{
		return;
	}

	isRuntimeStarted = true;

	// コンポーネントのStartRuntime内でComponentが追加されても走査中のvectorを無効化しないよう、対象を先に固定する。
	std::vector<Component*> startTargets;
	startTargets.reserve(components.size());
	for (auto& comp : components)
	{
		startTargets.push_back(comp.get());
	}
	for (Component* comp : startTargets)
	{
		comp->StartRuntime();
	}
}

/**
 * @brief Edit用の開始処理をGameObjectごとに一度だけ実行する
 * 開始処理中のComponent追加はAddComponentが起動するため、既存の対象だけを先に固定する。
 */
void GameObject::StartEditor()
{
	if (mDeferredLifecycle || isDead) return;
	AwakeComponents();
	if (!GetActive())
	{
		return;
	}

	if (isEditorStarted) return;
	isEditorStarted = true;

	// StartEditor内でComponentが追加されてもvectorの走査を壊さず、追加分はAddComponentで起動する。
	std::vector<Component*> startTargets;
	startTargets.reserve(components.size());
	for (auto& comp : components)
	{
		startTargets.push_back(comp.get());
	}
	for (Component* comp : startTargets)
	{
		comp->StartEditor();
	}
}

void GameObject::UpdateRuntime(float deltaTime)
{
	if (!GetActive())return;

	for (auto& comp : components)
	{
		if (comp->GetEnable())
		{
			comp->UpdateRuntime(deltaTime);
		}
	}
}

/**
 * @brief 開始済みのComponentで編集用の表示と操作を更新する
 * @param deltaTime 前フレームからの経過時間
 */
void GameObject::UpdateEditor(float deltaTime)
{
	if (!GetActive())
	{
		return;
	}

	for (auto& comp : components)
	{
		if (comp->GetEnable())
		{
			comp->UpdateEditor(deltaTime);
		}
	}
}

void GameObject::Draw(Renderer* renderer)
{
	if (!GetActive())return;
	DrawComponents(renderer);
}


void GameObject::DrawComponents(Renderer* renderer)
{

	for (auto& comp : components)
	{
		if (comp->GetEnable())
		{
			comp->Draw(renderer);
		}
	}
}

void GameObject::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!GetActive())
	{
		return;
	}

	for (auto& comp : components)
	{
		if (!comp->GetEnable())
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
	if (!GetActive())return;

	for (auto& comp : components)
	{
		if (comp->GetEnable())
		{
			comp->DrawUI(renderer);
		}
	}
}

void GameObject::DrawDebugComponents(Renderer* renderer)
{
	if (!GetActive())return;

	for (auto& comp : components)
	{
		if (comp->GetEnable())
		{
			comp->DrawDebug(renderer);
		}
	}
}

/**
 * @brief Gameplayの共通入口からPrefab Rootの全体破棄へ接続する
 */
void GameObject::Destroy()
{
    if (isDead) return;
    if (mScene && IsPrefabInstance() && mScene->IsPrefabRoot(*this))
    {
        mScene->DestroyPrefabInstance(mPrefabInstanceId);
        return;
    }
    MarkDestroyed();
}

/**
 * @brief 走査対象を固定して単体の親子関係を解除し、解放をSceneへ委ねる
 */
void GameObject::MarkDestroyed()
{
    if (isDead) return;
    isDead = true;
    if (Transform* t = GetTransform())
    {
        const auto children = t->GetChildren();
        // SetParentは親のvectorを変更するため、先にコピーして取りこぼしと無効な反復子を防ぐ。
        t->SetParent(nullptr, false);
        for (Transform* child : children) child->SetParent(nullptr, false);
    }
}

// GameObject.h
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
		
	return result;
}

/// <summary>
/// Transformコンポーネントから親オブジェクトを取得
/// </summary>
/// <returns></returns>
GameObject* GameObject::GetParent() const  
{
	if (Transform* t = GetTransform())
	{
		if (Transform* parent = t->GetParent())
		{
			return parent->GetOwner();
		}
	}

	return nullptr;
}

/**
 * @brief PrefabのEdit制限を表示しRoot削除をフレーム末尾へ予約する
 */
void GameObject::DebugGameObject()
{
    const bool locked = IsPrefabInstance() && SceneManager::GetInstance().IsEditMode();
    ImGui::BeginDisabled(locked);
	//IsActiveフラグ
	std::string checkboxLabel = "IsActive";

	//タグプルダウン

	// 横幅を指定
	float totalWidth = ImGui::GetContentRegionAvail().x;
	//タグとレイヤーの横幅
	float itemWidth = (totalWidth - ImGui::GetStyle().ItemSpacing.x) * 0.3f;

	ImGui::SetNextItemWidth(itemWidth);

	std::string currentSelectedTag = TagToString(tag);

	if (ImGui::BeginCombo("Tag", currentSelectedTag.c_str()))
	{
		for (int i = 0; i < (int)Tag::MAX; i++)
		{
			Tag nowSelectedTag = static_cast<Tag>(i);
			std::string tagName = TagToString(nowSelectedTag);

			//現在のタグのみを強調表示用のフラグ
			bool isSelected = (tag == nowSelectedTag);

			if (ImGui::Selectable(tagName.c_str(), isSelected))
			{
				// ユーザーが選んだものをlayerに代入
				tag = nowSelectedTag;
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
	std::string currentSelected = LayerToString(layer);

	//レイヤープルダウン
	if (ImGui::BeginCombo("Layer", currentSelected.c_str()))
	{
		for (int i = 0; i < (int)Layer::MAX; i++)
		{
			Layer nowSelectedLayer = static_cast<Layer>(i);
			std::string layerName = LayerToString(nowSelectedLayer);

			//現在のレイヤーのみを強調表示用のフラグ
			bool isSelected = (layer == nowSelectedLayer);

			if (ImGui::Selectable(layerName.c_str(), isSelected))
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
	bool value = GetSelfActive();
	if (ImGui::Checkbox(checkboxLabel.c_str(), &value))
	{
		SetActive(value);
	}

    ImGui::EndDisabled();
    // Edit中は内部の子だけを削除できない。RuntimeのDestroy入口にはこのUI制限を適用しない。
    ImGui::BeginDisabled(locked && (!mScene || !mScene->IsPrefabRoot(*this)));
    if (ImGui::Button("Delete GameObject"))
    {
        if (locked) PrefabManager::GetInstance().Request(*mScene, PrefabOperation::DestroyInstance, mPrefabInstanceId);
        else Destroy();
    }
    ImGui::EndDisabled();

}

void GameObject::SetLayer(Layer _layer)
{

	layer = _layer;

	//レイヤー更新依頼
	SceneManager::GetInstance().GetCurrentScene()->RequestSeparaterLayer();

}

/**
 * @brief 派生Componentの保存実装によらず、復元に必要な型名と有効状態を保存する
 * @return オブジェクト情報と各Component固有の設定を含むJSON
 */
nlohmann::json GameObject::SaveGameObject()
{
	nlohmann::json objJson;

	//基本情報の保存
	objJson["Name"] = gameObjName;
	objJson["Active"] = mSelfActive;
	objJson["Layer"] = static_cast<int>(layer); // enumはintで保存
	objJson["Tag"]	 = static_cast<int>(tag);
	objJson["Uuid"] = static_cast<std::string>(uuid);
	objJson["Space"] = static_cast<int>(mSpace);
    if (IsPrefabInstance())
    {
        objJson["PrefabInstanceId"] = mPrefabInstanceId;
        objJson["PrefabObjectId"] = mPrefabObjectId;
    }

	//コンポーネントの保存
	for (const auto& comp : components) 
	{
		// 戻り値を受け取ってから push_back する
		nlohmann::json compJson = comp->SaveComponent();
		// 固有データを保存しないComponentにも、復元に必要な共通情報を付与する。
		compJson["Type"] = comp->GetTypeName();
		compJson["Enable"] = comp->GetEnable();
        if (!comp->GetPrefabComponentId().empty()) compJson["PrefabComponentId"] = comp->GetPrefabComponentId();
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
    PrepareDeserialize(inJson);
    FinishDeserialize(inJson);
}

/**
 * @brief Scene UUIDと所属を先に確定し、全Componentの生成段階を分離する
 * @param inJson 完全Objectデータ
 */
void GameObject::PrepareDeserialize(const nlohmann::json& inJson)
{
    gameObjName = inJson.value("Name", "DefaultName");
    mSelfActive = inJson.value("Active", true);
    layer = static_cast<Layer>(inJson.value("Layer", 0));
    tag = static_cast<Tag>(inJson.value("Tag", 0));
    uuid = inJson.value("Uuid", uuid);
    mPrefabInstanceId = inJson.value("PrefabInstanceId", "");
    mPrefabObjectId = inJson.value("PrefabObjectId", "");
    mLoadTargets.clear();
    if (!inJson.contains("Components")) return;
    for (const auto& compJson : inJson["Components"])
    {
        if (compJson.is_null()) { mLoadTargets.push_back(nullptr); continue; }
        Component* component = ComponentFactory::CreateComponent(compJson.value("Type", ""), this);
        if (!component) throw std::runtime_error("未登録または空間に適合しないComponent Typeです");
        component->SetPrefabComponentId(compJson.value("PrefabComponentId", ""));
        mLoadTargets.push_back(component);
    }
}

/**
 * @brief Factory生成順の対応を使い、同型Componentを取り違えず完全データをロードする
 * @param inJson 完全Objectデータ
 */
void GameObject::FinishDeserialize(const nlohmann::json& inJson)
{
    if (!inJson.contains("Components")) return;
    for (std::size_t index = 0; index < mLoadTargets.size(); ++index)
    {
        Component* component = mLoadTargets[index];
        if (!component) continue;
        const auto& data = inJson["Components"][index];
        component->LoadComponent(data);
        component->SetEnable(data.value("Enable", component->GetEnable()));
    }
    mLoadTargets.clear();
}
