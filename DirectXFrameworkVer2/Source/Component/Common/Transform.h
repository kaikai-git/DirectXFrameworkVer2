#pragma once
#include "Component.h"
#include "GameObject.h"
#include <SimpleMath.h>
using namespace DirectX::SimpleMath;

/// <summary>
/// 座標を扱うクラス
/// </summary>
class Transform :public Component
{
	DECLARE_COMPONENT(Transform)

    Vector3 localPosition = Vector3(0.0f,0.0f,0.0f);     //ローカル座標
    //Vector3 worldPosition = Vector3(0.0f, 0.0f, 0.0f);   //ワールド座標

    Quaternion localRotation = Quaternion::Identity;        //ローカル回転
    Quaternion worldRotation = Quaternion::Identity;        //ワールド回転
    Vector3 localEulerAngles = Vector3(0.0f, 0.0f, 0.0f);   //オイラー角度度数法
    Vector3 localScale = Vector3(1.0f, 1.0f, 1.0f);         //ローカルスケール
    Vector3 worldScale = Vector3(1.0f, 1.0f, 1.0f);         //ワールドスケール

    Matrix worldMatrix;                                  //ワールドでの行列
    Matrix localMatrix;                                  //ローカルでの行列

    const std::string NONE_PARENT_ID = "";
    std::string parentUUID = NONE_PARENT_ID;                         //親オブジェクトのID
    Transform* parent = nullptr;                                    //親のTransformコンポ―ネント
    std::vector<Transform*>children;                     //子供のTrasformコンポ―ネント
public:
    void StartRuntime()override;
    void UpdateRuntime(float deltaTime)override;
	void StartEditor() override;
	void UpdateEditor(float deltaTime) override;

    //ローカル座標
    Vector3 GetLocalPosition()const { return localPosition; }
    void SetLocalPosition(const Vector3& pos);
    void SetLocalPosition(float x,float y,float z);

    //ローカル回転
    Quaternion GetLocalRotation()const { return localRotation; }
    void SetLocalRotation(const Vector3& scale);
    void SetLocalRotation(float x, float y, float z);
    /**
     * @brief Quaternionを正規化して保存し、Inspector用Euler角と同期する
     * @param rotation 設定するQuaternion
     */
    void SetLocalRotation(const Quaternion& rotation);

    //ローカルスケーリング
    Vector3 GetLocalScale()const { return localScale; }
    void SetLocalScale(const Vector3& scale);
    void SetLocalScale(float x, float y, float z);


    //ワールド座標
    Vector3 GetWorldPosition();
    void SetWorldPosition(const Vector3& position);

    //ワールド回転
    Quaternion GetWorldRotation();
    void SetWorldRotation(const Vector3& rotation);
    void SetWorldRotation(float x, float y, float z);

    //ワールドスケーリング

    //親子セット
    void SetParent(Transform* parent);
    void SetParent(Transform* parent, bool worldPositionStays);
	Transform* GetParent()const { return parent; }
    bool SearchParent(Transform* _parent);

    /**
     * @brief 自身の子オブジェクトから指定のコンポーネントが着いたオブジェクトを探索
     *
     * @return 
     */
    template<typename T> std::vector<T*> GetComponentsInChildren()const
    {
        static_assert(std::is_base_of<Component, T>::value, "T must be a Component");

        std::vector<T*> result;
        for (Transform* child : children)
        {
            if (!child)
            {
                continue;
            }

            GameObject* childOwner = child->GetOwner();
            if (!childOwner)
            {
                continue;
            }

            // 直接の子を調べる
            if (T* component = childOwner->GetComponent<T>())
            {
                result.push_back(component);
            }

            // 孫以下にある同じ型のコンポーネントも追加する
       /*     std::vector<T*> descendants = child->GetComponentsInChildren<T>();
            result.insert(
                result.end(),
                descendants.begin(),
                descendants.end());*/
        }

        return result;
    }

    void LookAt(const DirectX::SimpleMath::Vector3& target);    

    const std::vector<Transform*>& GetChildren() const { return children; }

    /**
     * @brief 行列を分解し、スケール・回転・位置を出力する
     * @param mat 分解する行列
     * @param outScale 分解したスケール
     * @param outRot 分解した回転
     * @param outPos 分解した位置
     */
    void DecomposeMatrix(const Matrix& mat, Vector3& outScale, Quaternion& outRot, Vector3& outPos) const;
    Vector3 QuaternionToEuler(const Quaternion& q);
    void ResolveParent();       //IDから親子関係をセット

    

    /**
     * @brief Inspectorとシーン保存対象のTransform Propertyを登録する
     * @param owner このTransformを所有するGameObject
     * @param updateOrder コンポーネントの更新順序
     */
    Transform(GameObject* owner, const int& updateOrder = 1);

    void SetLocalPosition();
    const Matrix& GetWorldMatrix();
    Matrix& GetWolrdMatrix()
    {
        GetWorldMatrix();
        return worldMatrix;
    }

    //前方ベクトルの取得
    Vector3 GetForward()
    {
        DirectX::SimpleMath::Vector3 forward = DirectX::SimpleMath::Vector3::TransformNormal(
            DirectX::SimpleMath::Vector3::UnitZ,
            GetWorldMatrix());
        forward.Normalize();
        return forward;
    }



};

