#pragma once
#include <vector>
#include <string>
#include <memory>
#include <type_traits>
#include "Renderer.h"
#include "Component.h"
#include "SceneManager.h"
#include "GameObjectSpace.h"
#include "Layer.h"
#include "Tag.h"
#include <iostream>
#include <nlohmann/json.hpp>


class Transform;
class RectTransform;
class ShadowRenderer;
class Scene;

class GameObject
{
private:
    friend class Scene;
    Scene* mScene = nullptr;
    std::string mPrefabInstanceId;
    std::string mPrefabObjectId;
    bool mDeferredLifecycle = false;
    std::vector<Component*> mLoadTargets;
    std::string uuid;   //一意なID
    bool isRuntimeStarted = false; //StartRuntimeが実施されたか
    bool isEditorStarted = false; //Edit用のStartEditorが実施されたか
    bool isDead = false;    //削除フラグ
	GameObjectSpace mSpace = GameObjectSpace::World; //デフォルトはワールド空間オブジェクト
	Transform* mTransform = nullptr; //所有権はcomponentsが持つ
	RectTransform* mRectTransform = nullptr; //所有権はcomponentsが持つ
protected:
    Layer layer = Layer::GAME_OBJECT;
    Tag tag = Tag::DEFAULT;

    bool mSelfActive = true;
    std::string gameObjName = "DefaultName";
public:
    explicit GameObject(GameObjectSpace space = GameObjectSpace::World);

    GameObjectSpace GetSpace() const
    {
        return mSpace;
    }   

    Transform* GetTransform() const { return mTransform; }
    bool IsRuntimeStarted() const { return isRuntimeStarted; }
    RectTransform* GetRectTransform() const { return mRectTransform; }
    
    std::string GetUUID() const { return uuid; }

    std::vector<std::unique_ptr<Component>> components;

     /**
      * @brief Componentを更新順に追加し、開始済みのモードでは対応する開始処理を呼ぶ
      * @tparam T 追加するComponentの型
      * @tparam Args コンストラクタ引数の型
      * @param args Componentへ渡すコンストラクタ引数
      * @return 追加または既存のComponent。空間区分に合わない場合はnullptr
      */
     template<typename T,typename...Args>
     T* AddComponent(Args&&...args)
     {
         //TがComponentを継承しているか検証
         static_assert(std::is_base_of<Component, T>::value, "T must be a Component");

         //TransformはWorldオブジェクトに1つだけ持たせる
         if constexpr (std::is_same_v<T, Transform>)
         {
             // UIへ追加すると空間用Componentが二重になるため拒否する。
             if (mSpace != GameObjectSpace::World)
             {
                 return nullptr;
             }

             //FactoryやJSONから再追加されても、所有するTransformは1つに保つ。
             if (mTransform)
             {
                 return mTransform;
             }
         }

         //RectTransformはUIオブジェクトに必ず1つだけ持たせる
         if constexpr (std::is_same_v<T, RectTransform>)
         {
             if (mSpace != GameObjectSpace::UI)
             {
                 return nullptr;
             }

             if (mRectTransform)
             {
                 return mRectTransform;
             }
         }

        //                                     forwardによって右辺値と左辺値を区別してコンストラクタに渡せる（右辺値の場合コピーが発生しない）  args...は可変長引数の束を展開したもの
         std::unique_ptr<T>comp(new T(this, std::forward <Args>(args)...));   //make_uniqueしたいが外部関数のためComponentをmake_uniqueできないのでnewで生成

         T* compPtr = comp.get();

         std::cout << "追加先オブジェクト" << gameObjName << std::endl;

         int myOrder = compPtr->GetUpdateOrder();
         auto iter = components.begin();
         for (; iter != components.end(); ++iter)
         {
             //自分より大きい更新順があれば処理抜ける
             if (myOrder < (*iter)->GetUpdateOrder())
             {
                 break;
             }
         }

         components.insert(iter, std::move(comp));
         if constexpr (std::is_same_v<T, Transform>)
         {
             //構築が完了したTransformだけを、後続Componentが参照できるよう所有者へ公開する。
             mTransform = compPtr;
         }
         if constexpr (std::is_same_v<T, RectTransform>)
         {
             //構築が完了したRectTransformだけを、後続のUI Componentへ公開する。
             mRectTransform = compPtr;
         }
         
         // PauseもRuntimeセッションなので、追加したComponentはResumeを待たずに初期化する。
         if (!mDeferredLifecycle && isRuntimeStarted && SceneManager::GetInstance().IsRuntimeSession())
         {
             compPtr->InvokeAwake();   // 自己初期化
             compPtr->StartRuntime();   // 他コンポーネントとの連携
         }
         else if (!mDeferredLifecycle && isEditorStarted && SceneManager::GetInstance().IsEditMode())
         {
             compPtr->InvokeAwake();
             compPtr->StartEditor();
         }

         return compPtr;
     }


     bool RemoveComponent(Component* component);

    template<typename T> T* GetComponent()const
    {
        static_assert(std::is_base_of<Component, T>::value, "T must be a Component");

        for (const auto& comp : components)
        {
            if (T* t = dynamic_cast<T*>(comp.get()))
            {
                return t;
            }
        }
        return nullptr;
    }

    //ゲームオブジェクト生成
    template<typename T>static T* Instantiate()
    {
        static_assert(std::is_base_of<GameObject, T>::value, "T must be a GameObject");

        auto gameObj = std::unique_ptr<T>(new T());
        T* ptr = gameObj.get();
        //シーンの待機リストに追加
        SceneManager::GetInstance().GetCurrentScene()->Instantiate(std::move(gameObj));

        return  ptr;
    }


    //ゲームオブジェクト生成 GUI用
    static GameObject* Instantiate(std::string _gameObjName, GameObjectSpace space = GameObjectSpace::World)
    {
        auto gameObj = std::make_unique<GameObject>(space);
        GameObject* ptr = gameObj.get();
        if(_gameObjName != "")ptr->gameObjName = _gameObjName;  //空文字なら名前を指定しない(obj名defaultにする)
        //シーンの待機リストに追加
        SceneManager::GetInstance().GetCurrentScene()->Instantiate(std::move(gameObj));

        return  ptr;
    }

    Scene* GetScene() const { return mScene; }
    const std::string& GetPrefabInstanceId() const { return mPrefabInstanceId; }
    const std::string& GetPrefabObjectId() const { return mPrefabObjectId; }
    bool IsPrefabInstance() const { return !mPrefabInstanceId.empty(); }
    void SetPrefabMembership(std::string instanceId, std::string objectId) { mPrefabInstanceId = std::move(instanceId); mPrefabObjectId = std::move(objectId); }
    void SetDeferredLifecycle(bool deferred) { mDeferredLifecycle = deferred; }
    bool IsDeferredLifecycle() const { return mDeferredLifecycle; }
    void SetUUID(std::string value) { uuid = std::move(value); }
    bool GetSelfActive() const { return mSelfActive; }
    /** @brief Prefab判定へ再入せず単体を破棄予定にする */
    void MarkDestroyed();
    /** @brief 全ComponentをPropertyロードより先に生成する @param data 完全Objectデータ */
    void PrepareDeserialize(const nlohmann::json& data);
    /** @brief 生成済みComponentへ完全データを適用する @param data 完全Objectデータ */
    void FinishDeserialize(const nlohmann::json& data);

    bool GetActive()const;
    void SetActive(bool _isActive) { mSelfActive = _isActive; }
    std::string GetName()const { return gameObjName; }


    void Awake();               //自分自身の準備
    void AwakeComponents();

    /** @brief Play用の開始処理をGameObjectごとに一度だけ実行する */
    void StartRuntime();
	/** @brief Edit用の開始処理をGameObjectごとに一度だけ実行する */
	void StartEditor();

    /**
     * @brief Play中に有効なComponentのゲーム処理を進める
     * @param deltaTime シミュレーションの経過時間
     */
    void UpdateRuntime(float deltaTime);
    /**
     * @brief Edit用の開始処理を終えたComponentを更新する
     * @param deltaTime 前フレームからの経過時間
     */
    void UpdateEditor(float deltaTime);

    void Draw(Renderer* renderer);
    void DrawComponents(Renderer* renderer);
    /**
     * @brief Shadow描画に対応したComponentだけをShadow Passへ参加させる
     * @param shadowRenderer Shadow Passの状態を管理するRenderer
     */
    void DrawShadow(ShadowRenderer& shadowRenderer);
    void DrawUIComponents(Renderer* renderer);
    void DrawDebugComponents(Renderer* renderer);

    void Destroy();
    bool GetIsDestroy()const { return isDead; }
    bool GetIsStarted()const { return isRuntimeStarted; }

    std::vector<GameObject*> GetChildren() const;

    //ImGUIデバッグ用
    void DebugGameObject();
    //レイヤー
    Layer GetLayer()const { return layer; }
    void SetLayer(Layer layer);

    //タグ
    Tag GetTag()const { return tag; }

    //セーブとロード
    nlohmann::json SaveGameObject();
    void LoadGameObject(const nlohmann::json& inJson);

    //親子関連
    GameObject* GetParent() const;
};

