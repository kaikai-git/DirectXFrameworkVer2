
#include "Transform.h"
#include "SceneManager.h"
#include "GameObject.h"
#include <cmath>
#include <algorithm>

Transform::Transform(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterCustomProperty(
		PropertyFlags::Debug,
		[this]
		{
			const std::string currentParentName = parent ? parent->GetOwner()->GetName() : "None";
			if (ImGui::BeginCombo("Parent", currentParentName.c_str()))
			{
				if (ImGui::Selectable("None", parent == nullptr))
				{
					SetParent(nullptr, true);
				}

				auto objects = SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects();
				for (auto* object : objects)
				{
					if (object == mOwner)
					{
						continue;
					}

					Transform* candidate = object->GetComponent<Transform>();
					// 自分の子孫を親にすると循環するため、候補から除外する。
					if (!candidate || SearchParent(candidate))
					{
						continue;
					}

					const bool isSelected = parent == candidate;
					if (ImGui::Selectable(object->GetName().c_str(), isSelected))
					{
						SetParent(candidate, true);
					}
					if (isSelected)
					{
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			ImGui::Separator();
		});

	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			// PropertyRegistryの編集値を一時保持し、変更時はSetter経由でTransformへ反映する。
			Vector3 editedPosition = localPosition;
			if (ImGui::DragFloat3("Position", &editedPosition.x, 0.1f))
			{
				SetLocalPosition(editedPosition);
			}
			ImGui::Separator();
		},
		[this](const nlohmann::json& compJson)
		{
			if (!compJson.contains("Position") || !compJson["Position"].is_object())
			{
				return;
			}

			const auto& positionJson = compJson["Position"];
			SetLocalPosition(
				positionJson.value("x", 0.0f),
				positionJson.value("y", 0.0f),
				positionJson.value("z", 0.0f));
		},
		[this](nlohmann::json& compJson)
		{
			compJson["Position"] =
			{
				{"x", localPosition.x},
				{"y", localPosition.y},
				{"z", localPosition.z}
			};
		});

	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			// InspectorにはEuler角を見せ、変更時は回転SetterでQuaternionと表示値を同期する。
			Vector3 editedRotation = localEulerAngles;
			if (ImGui::DragFloat3("Rotation", &editedRotation.x, 0.1f))
			{
				SetLocalRotation(editedRotation);
			}
			ImGui::Separator();
		},
		[this](const nlohmann::json& compJson)
		{
			if (!compJson.contains("Rotation") || !compJson["Rotation"].is_object())
			{
				return;
			}

			const auto& rotationJson = compJson["Rotation"];
			const Quaternion rotation(
				rotationJson.value("x", 0.0f),
				rotationJson.value("y", 0.0f),
				rotationJson.value("z", 0.0f),
				rotationJson.value("w", 1.0f));
			// シーンに保存されたQuaternionを正規化し、Inspector用Euler角も復元する。
			SetLocalRotation(rotation);
		},
		[this](nlohmann::json& compJson)
		{
			// Inspector用Euler角へ変換し直さず、既存シーンと同じQuaternion形式を保つ。
			compJson["Rotation"] =
			{
				{"x", localRotation.x},
				{"y", localRotation.y},
				{"z", localRotation.z},
				{"w", localRotation.w}
			};
		});

	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			// Positionと同様、一時値をSetterへ渡してTransformの更新経路をそろえる。
			Vector3 editedScale = localScale;
			if (ImGui::DragFloat3("Scale", &editedScale.x, 0.1f))
			{
				SetLocalScale(editedScale);
			}
		},
		[this](const nlohmann::json& compJson)
		{
			if (!compJson.contains("Scale") || !compJson["Scale"].is_object())
			{
				return;
			}

			const auto& scaleJson = compJson["Scale"];
			SetLocalScale(
				scaleJson.value("x", 1.0f),
				scaleJson.value("y", 1.0f),
				scaleJson.value("z", 1.0f));
		},
		[this](nlohmann::json& compJson)
		{
			compJson["Scale"] =
			{
				{"x", localScale.x},
				{"y", localScale.y},
				{"z", localScale.z}
			};
		});

	RegisterCustomProperty(
		PropertyFlags::Serialize,
		{},
		[this](const nlohmann::json& compJson)
		{
			// ParentUUIDはStart時のResolveParentまで保持し、ロード中に親ポインタは変更しない。
			if (compJson.contains("ParentUUID") && compJson["ParentUUID"].is_string())
			{
				parentUUID = compJson["ParentUUID"].get<std::string>();
			}
		},
		[this](nlohmann::json& compJson)
		{
			// 保存時点の親ポインタを正とし、親がなければ従来どおり空文字を保存する。
			compJson["ParentUUID"] = parent ? parent->GetOwner()->GetUUID() : NONE_PARENT_ID;
		});
}


void Transform::Start()
{
	ResolveParent();
}

void Transform::Update(float deltaTime)
{
	GetWorldMatrix();
}

const Matrix& Transform::GetWorldMatrix()
{
	//ローカル行列を作成
	Matrix localScaleMatrix = Matrix::CreateScale(localScale);
	Matrix localRotationMatrix = Matrix::CreateFromQuaternion(localRotation);
	Matrix localPositionMatrix = Matrix::CreateTranslation(localPosition);

	localMatrix = localScaleMatrix * localRotationMatrix * localPositionMatrix;

	if (parent)
	{
		// 親の最新状態から計算することで、GameObjectの更新順に依存させない
		worldMatrix = localMatrix * parent->GetWorldMatrix();
	}
	else
	{
		worldMatrix = localMatrix;
	}

	return worldMatrix;
}


void Transform::SetLocalPosition(const Vector3& pos)
{
	SetLocalPosition(pos.x, pos.y, pos.z);
}

void Transform::SetLocalPosition(float x, float y, float z)
{
	localPosition.x = x;
	localPosition.y = y;
	localPosition.z = z;

}

void Transform::SetLocalRotation(const Vector3& rotate)
{
	SetLocalRotation(rotate.x, rotate.y, rotate.z);
}

void Transform::SetLocalRotation(float x, float y, float z)
{
	localEulerAngles = Vector3(x, y, z);
	float rx = DirectX::XMConvertToRadians(x);
	float ry = DirectX::XMConvertToRadians(y);
	float rz = DirectX::XMConvertToRadians(z);
	localRotation = Quaternion::CreateFromYawPitchRoll(ry, rx, rz);
}

void Transform::SetLocalRotation(const Quaternion& rotation)
{
	localRotation = rotation;
	localRotation.Normalize();
	localEulerAngles = QuaternionToEuler(localRotation);
}

void Transform::SetLocalScale(const Vector3& scale)
{
	SetLocalScale(scale.x, scale.y, scale.z);

}

void Transform::SetLocalScale(float x, float y, float z)
{
	localScale.x = x;
	localScale.y = y;
	localScale.z = z;
}

Vector3 Transform::GetWorldPosition()
{
	const Matrix& matrix = GetWorldMatrix();

	return Vector3(matrix._41, matrix._42, matrix._43);
}

void Transform::SetWorldPosition(const Vector3& position)
{

	if (!parent)
	{
		SetLocalPosition(position);
		return;
	}

	// ワールド座標を親のローカル空間へ変換する
	const Matrix inverseParentMatrix =parent->GetWorldMatrix().Invert();
	const Vector3 local = Vector3::Transform(position,inverseParentMatrix);
	SetLocalPosition(local);
}

Quaternion Transform::GetWorldRotation()
{
	Vector3 worldScale;
	Quaternion rotation;
	Vector3 worldPosition;

	DecomposeMatrix(
		GetWorldMatrix(),
		worldScale,
		rotation,
		worldPosition);

	return rotation;
}

void Transform::SetWorldRotation(const Vector3& rotation)
{
	SetWorldRotation(rotation.x, rotation.y, rotation.z);
}

void Transform::SetWorldRotation(float x, float y, float z)
{
	// 親がいなければワールド回転とローカル回転は同じ
	if (!parent)
	{
		SetLocalRotation(x, y, z);
		return;
	}

	// 指定されたワールド回転をQuaternionへ変換する
	const float rx = DirectX::XMConvertToRadians(x);
	const float ry = DirectX::XMConvertToRadians(y);
	const float rz = DirectX::XMConvertToRadians(z);

	const Quaternion desiredWorldRotation =
		Quaternion::CreateFromYawPitchRoll(
			ry,
			rx,
			rz);

	// 親のWorldMatrixから回転成分だけを取得する
	Vector3 parentWorldScale;
	Quaternion parentWorldRotation;
	Vector3 parentWorldPosition;

	DecomposeMatrix(
		parent->GetWorldMatrix(),
		parentWorldScale,
		parentWorldRotation,
		parentWorldPosition);

	// 回転だけの行列を作る
	const Matrix desiredWorldRotationMatrix =
		Matrix::CreateFromQuaternion(desiredWorldRotation);

	const Matrix parentWorldRotationMatrix =
		Matrix::CreateFromQuaternion(parentWorldRotation);

	// World = Local * Parent
	// なので
	// Local = World * inverse(Parent)
	const Matrix localRotationMatrix = desiredWorldRotationMatrix * parentWorldRotationMatrix.Invert();

	// 求めたLocal回転をQuaternionへ戻す
	Vector3 resultScale;
	Quaternion resultRotation;
	Vector3 resultPosition;

	DecomposeMatrix(
		localRotationMatrix,
		resultScale,
		resultRotation,
		resultPosition);

	SetLocalRotation(resultRotation);
}

/**
 * @brief 親を設定し、ワールド座標を維持する
 * @param _parent 新しい親。nullptrを指定すると親を解除する
 */
void Transform::SetParent(Transform* _parent)
{
	SetParent(_parent,true);
}

/**
 * @brief 親を設定し、指定に応じてワールド座標維持のためのローカル変換を再計算する
 * @param _parent 新しい親。nullptrを指定すると親を解除する
 * @param worldPositionStays trueならワールド座標を維持し、falseならローカル値を維持する
 */
void Transform::SetParent(Transform* _parent, bool worldPositionStays)
{
	if (parent == _parent)return;

	//親にするオブジェクトがすでに自分の子供か確認（循環になるの阻止）
	if (SearchParent(_parent))return;

	//親を変える前にワールド行列を保存
	Matrix oldWorldMatrix = GetWolrdMatrix();

	//旧親のchildrenリストから自分を削除
	if (parent)
	{
		parent->children.erase(std::remove(parent->children.begin(), parent->children.end(), this),
			parent->children.end()
		);
	}

	//親を解除処理
	if (_parent == nullptr)
	{
		parent = nullptr;
		parentUUID = NONE_PARENT_ID;
		DecomposeMatrix(oldWorldMatrix, localScale, localRotation, localPosition);
		// 分解で得たQuaternionをSetterへ渡し、Inspector表示用Euler角も同時に更新する。
		SetLocalRotation(localRotation);
		return;
	}


	

	//新しい親をセット
	parent = _parent;
	parentUUID = parent->mOwner->GetUUID();

	if (parent)
	{
		parent->children.push_back(this);	//親側にこのオブジェクトを追加
	}

	//ワールドを維持する場合、ローカルSRTを再計算
	if (worldPositionStays)
	{
		// 新しい親の空間でのローカルに変換
		Matrix newLocal = oldWorldMatrix * parent->GetWolrdMatrix().Invert();
		DecomposeMatrix(newLocal, localScale, localRotation, localPosition);
		// 新しい親の空間へ変換した回転をSetterで正規化し、Euler角と同期する。
		SetLocalRotation(localRotation);
	}
}

/// <summary>
/// 
/// </summary>
/// <param name="_parent"></param>
/// <returns>自分の子供ならtrue</returns>
bool Transform::SearchParent(Transform* _parent)
{
	Transform* check = _parent;
	while (check != nullptr)
	{
		if (check == this)
		{
			return true;
		}
		check = check->parent;
	}

	return false;

}

/**
 * @brief ターゲットを注視するように回転を設定
 *
 * @param target 注視する方向
 */
void Transform::LookAt(const Vector3& target)
{
	const Vector3 worldPosition = GetWorldPosition();
	Vector3 forward = target - worldPosition;
	if (forward.LengthSquared() <= 0.000001f)
	{
		return;
	}
	forward.Normalize();

	//ローカル+Zが目標方向を向くようにワールド回転行列を作る
	Vector3 up = Vector3::Up;
	if (std::abs(forward.Dot(up)) > 0.999f)
	{
		up = Vector3::Right;
	}
	Vector3 right = up.Cross(forward);
	right.Normalize();
	up = forward.Cross(right);
	up.Normalize();

	Matrix desiredWorldMatrix(
		right.x, right.y, right.z, 0.0f,
		up.x, up.y, up.z, 0.0f,
		forward.x, forward.y, forward.z, 0.0f,
		worldPosition.x, worldPosition.y, worldPosition.z, 1.0f);
	Matrix desiredLocalMatrix = desiredWorldMatrix;
	if (parent)
	{
		desiredLocalMatrix = desiredWorldMatrix * parent->GetWorldMatrix().Invert();
	}

	Vector3 resultScale;
	Quaternion resultRotation;
	Vector3 resultPosition;
	DecomposeMatrix(desiredLocalMatrix, resultScale, resultRotation, resultPosition);
	SetLocalRotation(resultRotation);
}


void Transform::DecomposeMatrix(
	const Matrix& mat,
	Vector3& outScale,
	Quaternion& outRot,
	Vector3& outPos) const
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
///クォータニオンをオイラーに変換するYXZでDirectXに合わせる
/// </summary>
/// <returns></returns>
Vector3 Transform::QuaternionToEuler(const Quaternion& q)
{
	//計算に使用する行列の部分
	float m00 = 1.0f - 2.0f * (q.y * q.y + q.z * q.z);
	float m02 = 2.0f * (q.x * q.z + q.y * q.w);
	float m10 = 2.0f * (q.x * q.y + q.z * q.w);
	float m11 = 1.0f - 2.0f * (q.x * q.x + q.z * q.z);
	float m12 = 2.0f * (q.y * q.z - q.x * q.w);
	float m20 = 2.0f * (q.x * q.z - q.y * q.w);
	float m22 = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);

	// 正規化済みでも丸め誤差でasinの定義域をわずかに超えるため、直立・倒立付近のNaNを防ぐ。
	float pitch = asinf(std::clamp(-m12, -1.0f, 1.0f));		//x軸の角度
	float yaw;						//y軸の角度
	float roll;						//z軸の角度

	if (fabsf(cosf(pitch)) > 0.0001f)
	{
		yaw = atan2f(m02, m22);
		roll = atan2f(m10, m11);
	}
	//ジンバルロック時
	else
	{
		yaw = atan2f(-m20, m00);
		roll = 0.0f;
	}

	//ラジアン->度数法に戻す
	return Vector3
	(
		DirectX::XMConvertToDegrees(pitch),
		DirectX::XMConvertToDegrees(yaw),
		DirectX::XMConvertToDegrees(roll)
	);
}

/// <summary>
/// 事前にロードしていたIDを元に親子関係をセット
/// </summary>
void Transform::ResolveParent()
{
	if (parentUUID == NONE_PARENT_ID)return;
	GameObject* parentObj = SceneManager::GetInstance().GetCurrentScene()->FindGameObjectByUUID(parentUUID);

	if (!parentObj)return;

	Transform* parentT = parentObj->GetComponent<Transform>();

	// JSONに保存されているPosition/Rotation/Scaleはローカル値なので、
	// ロード時の親子関係復元ではワールド座標維持の再計算を行わない。
	SetParent(parentT, false);
}

