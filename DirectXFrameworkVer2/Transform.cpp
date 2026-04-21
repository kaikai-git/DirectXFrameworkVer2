#include "Transform.h"


Transform::Transform(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "Transform";
}


void Transform::Update(float deltaTime)
{

	//ローカル行列を作成
	Matrix localScaleMatrix = Matrix::CreateScale(localScale);
	Matrix localRotationMatrix = Matrix::CreateFromQuaternion(localRotation);
	Matrix localPositionMatrix = Matrix::CreateTranslation(localPosition);

	worldMatrix = localScaleMatrix * localRotationMatrix * localPositionMatrix;
}

void Transform::SetLocalPosition(Vector3 pos)
{
	SetLocalPosition(pos.x, pos.y, pos.z);
}

void Transform::SetLocalPosition(float x, float y, float z)
{
	localPosition.x = x;
	localPosition.y = y;
	localPosition.z = z;

}

void Transform::SetWorldPosition()
{

}

/// <summary>
/// コンポーネントのロード
/// </summary>
/// <param name="compJson">コンポーネントの情報</param>
void Transform::LoadComponent(nlohmann::json compJson)
{
	// Position のロード
	if (compJson.contains("Position"))
	{
		auto& posJson = compJson["Position"];
		localPosition.x = posJson.value("x", 0.0f);
		localPosition.y = posJson.value("y", 0.0f);
		localPosition.z = posJson.value("z", 0.0f);
	}

	// Rotation のロード
	if (compJson.contains("Rotation"))
	{
		auto& rotJson = compJson["Rotation"];
		localRotation.x = rotJson.value("x", 0.0f);
		localRotation.y = rotJson.value("y", 0.0f);
		localRotation.z = rotJson.value("z", 0.0f);
		localRotation.w = rotJson.value("w", 1.0f); // クォータニオンのwはデフォルト1.0
	}

	// Scale のロード
	if (compJson.contains("Scale"))
	{
		auto& scaJson = compJson["Scale"];
		localScale.x = scaJson.value("x", 1.0f);
		localScale.y = scaJson.value("y", 1.0f);
		localScale.z = scaJson.value("z", 1.0f);
	}


}

/// <summary>
/// 座標の保存
/// </summary>
nlohmann::json Transform::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため

	// Position (Vector3)
	compJson["Position"] = { {"x", localPosition.x}, {"y", localPosition.y}, {"z", localPosition.z} };

	// Rotation (Quaternion)
	compJson["Rotation"] = { {"x", localRotation.x}, {"y", localRotation.y}, {"z", localRotation.z}, {"w", localRotation.w} };

	// Scale (Vector3)
	compJson["Scale"] = { {"x", localScale.x}, {"y", localScale.y}, {"z", localScale.z} };

	return compJson;
}


void Transform::DebugComponent()
{
	//Transformコンポ―ネント
	//ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	//ImGui::PushID((void*)this);
	
		/*{
			std::string label = "Parent##";
			if (parent)
			{
				ImGui::Text("Parent : %s", parent->mOwner->GetName().c_str());

			}
			else
			{
				ImGui::Text("Parent : None");

			}
		}*/

		//インスペクターはローカル空間//
		{
			float pos[3] = { this->GetLocalPosition().x, this->GetLocalPosition().y, this->GetLocalPosition().z };

			std::string dragLabel = "Position##";
			if (ImGui::DragFloat3(dragLabel.c_str(), pos, 0.1f))
			{
				this->SetLocalPosition(pos[0], pos[1], pos[2]);
			}

			ImGui::Separator();	//要素を区切る
		}

		/*{
			float rot[3] = { this->GetLocalRotation().x, this->GetLocalRotation().y, this->GetLocalRotation().z };

			std::string dragLabel = "Rotation##";
			if (ImGui::DragFloat3(dragLabel.c_str(), rot, 0.1f))
			{
				this->SetLocalRotation(rot[0], rot[1], rot[2]);
			}

			ImGui::Separator();
		}

		{
			float scale[3] = { this->GetLocalScale().x, this->GetLocalScale().y, this->GetLocalScale().z };

			std::string dragLabel = "Scale##";
			if (ImGui::DragFloat3(dragLabel.c_str(), scale, 0.1f))
			{
				this->SetLocalScale(scale[0], scale[1], scale[2]);
			}

			ImGui::Separator();

		}*/
}