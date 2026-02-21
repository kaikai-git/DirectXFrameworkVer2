#include "Transform.h"


Transform::Transform(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "Transform";
}


void Transform::Update(float deltaTime)
{

	//ローカル行列を作成
	Matrix localScaleMatrix = Matrix::CreateScale(scale);
	Matrix localRotationMatrix = Matrix::CreateFromQuaternion(rotation);
	Matrix localPositionMatrix = Matrix::CreateTranslation(position);

	worldMatrix = localScaleMatrix * localRotationMatrix * localPositionMatrix;
}

void Transform::SetLocalPosition(Vector3 pos)
{
	SetLocalPosition(pos.x, pos.y, pos.z);
}

void Transform::SetLocalPosition(float x, float y, float z)
{
	position.x = x;
	position.y = y;
	position.z = z;

}

void Transform::SetWorldPosition()
{

}


void Transform::DebugComponent()
{
	//Transformコンポ―ネント
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	ImGui::PushID((void*)this);
	if (ImGui::TreeNode(GetComponentName().c_str()))
	{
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
		ImGui::TreePop();	//Treenodeを閉じる
	}
	ImGui::PopID();
}