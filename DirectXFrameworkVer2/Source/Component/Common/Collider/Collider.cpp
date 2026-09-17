#include "Collider.h"

#include "MeshRenderer.h"
#include "StaticMesh.h"

Collider::Collider(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{

}


/**
 * @brief 現在のメッシュの保存済みBoundsを参照し、頂点の再走査を避ける
 * @return MeshRendererが保持する有効なBounds。メッシュがない場合や空の場合はnullptr
 */
const MeshBounds* Collider::GetMeshBoundsForFit() const
{
	MeshRenderer* meshRenderer = mOwner ? mOwner->GetComponent<MeshRenderer>() : nullptr;
	const std::shared_ptr<StaticMesh> staticMesh = meshRenderer ? meshRenderer->GetStaticMesh() : nullptr;
	if (!staticMesh || !staticMesh->GetBounds().IsValid())
	{
		return nullptr;
	}

	// MeshRendererがStaticMeshを所有している間だけ利用する参照とし、Collider側へキャッシュしない。
	return &staticMesh->GetBounds();
}

/**
 * @brief 起動時のフィットにもInspectorと同じBounds取得経路を使用する
 */
void Collider::Start()
{
	if (const MeshBounds* bounds = GetMeshBoundsForFit())
	{
		FitToMeshBounds(*bounds);
	}
}

void Collider::FitToMeshBounds(const MeshBounds& bounds)
{
	(void)bounds;
}



void Collider::Update(float deltaTime)
{

}

void Collider::Draw(Renderer* renderer)
{
}

void Collider::LoadComponent(const nlohmann::json& compJson)
{
	// Collider全体で共通する有効状態とデバッグ表示設定をここで読み込む。
	SetEnable(compJson.value("Enable", GetEnable()));
	SetDrawCollider(compJson.value("DrawCollider", GetDrawCollider()));
}



nlohmann::json Collider::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため
	compJson["Enable"] = GetEnable();
	compJson["DrawCollider"] = GetDrawCollider();


	return compJson;
}

/**
 * @brief Inspectorから現在のメッシュへ明示的に再フィットするボタンを表示する
 */
void Collider::DebugComponent()
{
	const MeshBounds* bounds = GetMeshBoundsForFit();
	ImGui::PushID(this);
	ImGui::BeginDisabled(bounds == nullptr);
	if (ImGui::Button("Fit") && bounds)
	{
		// 描画のたびに形状を書き換えず、ボタンを押した時だけ既存のローカル寸法計算を適用する。
		FitToMeshBounds(*bounds);
	}
	ImGui::EndDisabled();
	if (!bounds)
	{
		ImGui::TextDisabled("Fit requires a mesh with valid bounds.");
	}
	ImGui::PopID();
}
