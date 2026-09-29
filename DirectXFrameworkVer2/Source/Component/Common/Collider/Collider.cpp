#include "Collider.h"

#include "MeshRenderer.h"
#include "StaticMesh.h"

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
Collider::Collider(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("DrawCollider", "Draw Collider", isDrawDebug);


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
void Collider::StartRuntime()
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



void Collider::UpdateRuntime(float deltaTime)
{

}

void Collider::Draw(Renderer* renderer)
{
}

/**
 * @brief Inspectorから現在のメッシュへ明示的に再フィットするボタンを表示する
 */
void Collider::DebugComponent()
{
	Component::DebugComponent();
	const MeshBounds* bounds = GetMeshBoundsForFit();
	ImGui::PushID(this);
	ImGui::BeginDisabled(bounds == nullptr);
	if (ImGui::Button("Fit") && bounds)
	{
		// 描画のたびに形状を書き換えず、ボタンを押した時だけ既存のローカル寸法計算を適用する。
        nlohmann::json before = nlohmann::json::object();
        for (const auto& property : GetProperties().GetProperties())
            if (!property.key.empty()) before[property.key] = GetProperties().ReadValue(property.key);
        FitToMeshBounds(*bounds);
        // Fitボタンという明示的な編集に限り、実際に変更された登録項目を共通通知する。
        for (const auto& property : GetProperties().GetProperties())
            if (!property.key.empty() && before[property.key] != GetProperties().ReadValue(property.key))
                GetProperties().NotifyUserEdited(property.key);
	}
	ImGui::EndDisabled();
	if (!bounds)
	{
		ImGui::TextDisabled("Fit requires a mesh with valid bounds.");
	}
	ImGui::PopID();
}
