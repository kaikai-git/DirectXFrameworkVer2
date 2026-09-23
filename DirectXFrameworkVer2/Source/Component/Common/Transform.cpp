
#include "Transform.h"
#include "SceneManager.h"
#include "GameObject.h"
#include <cmath>
#include <algorithm>

Transform::Transform(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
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

	resultRotation.Normalize();

	localRotation = resultRotation;
	localEulerAngles = QuaternionToEuler(localRotation);
}

/// <summary>
/// 親を設定する
/// </summary>
/// <param name="_parent"></param>
void Transform::SetParent(Transform* _parent)
{
	SetParent(_parent,true);
}

/// <summary>
/// 親を設定する
/// </summary>
/// <param name="_parent">親オブジェクトのTransformコンポ―ネント</param>
/// <param name="worldPositionStays">ワールド座標を保持するか、falseならワールド情報を破棄</param>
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

		//todo親を解除した時オイラー角度が変わっていない。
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
	SetLocalRotation(QuaternionToEuler(resultRotation));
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

	//クォータニオンをGUI用にオイラーに変換
	localEulerAngles = QuaternionToEuler(outRot);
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

/// <summary>
/// コンポーネントのロード
/// </summary>
/// <param name="compJson">コンポーネントの情報</param>
void Transform::LoadComponent(const nlohmann::json& compJson)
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

	//親オブジェクトのIDをロード
	if (compJson.contains("ParentUUID"))
	{
		
		//if (pendingParentUUID.empty()) return;
		parentUUID = compJson["ParentUUID"];
	}
}

/// <summary>
/// 座標の保存
/// </summary>
nlohmann::json Transform::SaveComponent()
{
	nlohmann::json compJson;

	// Position (Vector3)
	compJson["Position"] = { {"x", localPosition.x}, {"y", localPosition.y}, {"z", localPosition.z} };

	// Rotation (Quaternion)
	compJson["Rotation"] = { {"x", localRotation.x}, {"y", localRotation.y}, {"z", localRotation.z}, {"w", localRotation.w} };

	// Scale (Vector3)
	compJson["Scale"] = { {"x", localScale.x}, {"y", localScale.y}, {"z", localScale.z} };

	//親のUUIDを保存
	compJson["ParentUUID"] = parent ? parent->mOwner->GetUUID() : NONE_PARENT_ID;

	return compJson;
}


void Transform::DebugComponent()
{
	//Transformコンポ―ネント
	// 親選択
	{
		std::string currentParentName = parent ? parent->mOwner->GetName() : "None";
		if (ImGui::BeginCombo("Parent", currentParentName.c_str()))
		{
			//親がいれば、その親を選択状態にする
			if (ImGui::Selectable("None", parent == nullptr))
			{
				SetParent(nullptr, true);	//Noneを選択した時親を外す
			}

			auto objects = SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects();

			for (auto* obj : objects)
			{
				if (obj == mOwner) continue;	//自分のオブジェクトは除外

				Transform* t = obj->GetComponent<Transform>();
				if (!t) continue;

				// 自分の子孫なら除外（循環参照防止）
				if (SearchParent(t))continue;

				bool isSelected = (parent == t);
				if (ImGui::Selectable(obj->GetName().c_str(), isSelected))	//親オブジェクトはハイライト表示
				{
					SetParent(t, true);
				}
				if (isSelected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		ImGui::Separator();
	}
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
		float rot[3] = { localEulerAngles.x, localEulerAngles.y, localEulerAngles.z };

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


	}
}
