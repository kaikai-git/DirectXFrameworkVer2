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

void Transform::SetLocalRotation(Vector3 rotate)
{
	SetLocalRotation(rotate.x, rotate.y, rotate.z);
}

void Transform::SetLocalRotation(float x, float y, float z)
{
	localRotation.x = x;
	localRotation.y = y;
	localRotation.z = z;

}

void Transform::SetLocalScale(Vector3 scale)
{
	SetLocalPosition(scale.x, scale.y, scale.z);

}

void Transform::SetLocalScale(float x, float y, float z)
{
	localScale.x = x;
	localScale.y = y;
	localScale.z = z;
}

void Transform::SetWorldPosition()
{

}

void Transform::SetParent(Transform* _parent)
{

}

/// <summary>
/// 親を設定する
/// </summary>
/// <param name="_parent">親オブジェクトのTransformコンポ―ネント</param>
/// <param name="worldPositionStays">ワールド座標を保持するか、falseならワールド情報を破棄</param>
void Transform::SetParent(Transform* _parent, bool worldPositionStays)
{
	if (parent == _parent)return;

	//親を変える前にワールド行列を保存
	Matrix oldWorldMatrix = GetWolrdMatrix();

	//旧親のchildrenリストから自分を削除
	if (parent)
	{
		std::vector<Transform*> siblings = parent->children;
		siblings.erase(std::remove(siblings.begin(), siblings.end(), this), siblings.end());
	}

	//新しい親をセット
	parent = _parent;
	if (parent)
	{
		parent->children.push_back(this);
	}

	//ワールドを維持する場合、ローカルSRTを再計算
	if (worldPositionStays)
	{
		// 新しい親の空間でのローカルに変換
		Matrix newLocal = oldWorldMatrix * parent->GetWolrdMatrix().Invert();
		DecomposeMatrix(newLocal, localScale, localRotation, localPosition);
	}
}

/// <summary>
/// 行列をSRTに分解
/// </summary>
/// <param name="mat">分解する対象の行列</param>
/// <param name="outScale"></param>
/// <param name="outRot"></param>
/// <param name="outPos"></param>
void Transform::DecomposeMatrix(
	const Matrix& mat,
	Vector3& outScale,
	Quaternion& outRot,
	Vector3& outPos)
{
	DirectX::XMVECTOR s, r, t;

	// DirectXの組み込み関数で行列をSRTに分解
	XMMatrixDecompose(&s, &r, &t, mat);

	// XMVECTOR → 使いやすい型に変換して出力
	XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&outScale), s);
	XMStoreFloat4(reinterpret_cast<DirectX::XMFLOAT4*>(&outRot), r);
	XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&outPos), t);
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

		{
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

		}
}