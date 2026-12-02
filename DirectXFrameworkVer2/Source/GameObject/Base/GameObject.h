#pragma once
#include <vector>
#include <string>
#include <memory>
#include <type_traits>
#include "Component.h"
#include "GameObjectSpace.h"
#include "Layer.h"
#include "Tag.h"
#include <nlohmann/json.hpp>

// RendererはポインタとしてしかAPIに出てこないため前方宣言にとどめ、SceneManagerを使う処理は.cppへ分けている。
// GameObjectを読むだけのファイルが、描画やシーン管理の変更で再コンパイルされないようにするため。
class Renderer;
class Transform;
class RectTransform;
class ShadowRenderer;

class GameObject
{
private:
    std::string mUUID;   //一意なID
    bool mIsRuntimeStarted = false; //StartRuntimeが実施されたか
    bool mIsEditorStarted = false; //Edit用のStartEditorが実施されたか
    bool mIsDead = false;    //削除フラグ
	GameObjectSpace mSpace = GameObjectSpace::World; //デフォルトはワールド空間オブジェクト
	Transform* mTransform = nullptr; //所有権はcomponentsが持つ
	RectTransform* mRectTransform = nullptr; //所有権はcomponentsが持つ
	float mTimeScale = 1.0f; //Play中にComponentへ渡す経過時間の倍率。デバッグ用の一時的な値なのでシーンには保存しない

	// 更新順に並べた所有Component。走査中に直接追加・削除されるとイテレータが無効になるため、
	// 変更はAddComponent・RemoveComponentだけに限り、外部には読み取り専用の参照だけを渡す。
	std::vector<std::unique_ptr<Component>> mComponents;
	int mComponentIterationDepth = 0;	//mComponentsを走査中の入れ子の深さ。0より大きい間は追加・削除を保留する
	std::vector<std::unique_ptr<Component>> mPendingAddedComponents;	//走査中に追加され、走査後にmComponentsへ入れるComponent
	std::vector<Component*> mPendingRemovedComponents;	//走査中に削除を求められ、走査後に解放するComponent

	class ComponentIterationScope;

	/**
	 * @brief Componentを所有一覧へ入れる。走査中なら走査が終わるまで保留する
	 * @param component 追加するComponent
	 */
	void InsertComponent(std::unique_ptr<Component> component);

	/**
	 * @brief 走査中に保留した削除と追加を、走査が終わった時点でまとめて反映する
	 *
	 * 削除を先に行い、追加したComponentは更新順の位置へ入れてから開始処理を呼ぶ。
	 */
	void FlushPendingComponentChanges();

	/**
	 * @brief 追加したComponentへ、このGameObjectが開始済みのモードに合った開始処理を呼ぶ
	 *
	 * SceneManagerの状態を読むため、テンプレートのAddComponentからヘッダーへSceneManagerを持ち込まないよう.cppへ分けている。
	 * @param component 追加したばかりのComponent
	 */
	void StartAddedComponent(Component* component);

	/**
	 * @brief 生成したGameObjectを現在のシーンの待機リストへ渡す
	 * @param gameObject シーンへ所有権を移すGameObject
	 */
	static void AddToCurrentScene(std::unique_ptr<GameObject> gameObject);

protected:
    Layer mLayer = Layer::GameObject;
    Tag mTag = Tag::Default;

    bool mSelfActive = true;
    std::string mGameObjName = "DefaultName";
public:
	// 倍率が大きいほど1フレームの分割更新の回数が増えるため、処理が際限なく重くならないよう上限を設ける。
	static constexpr float MaxTimeScale = 10.0f;

    explicit GameObject(GameObjectSpace space = GameObjectSpace::World);
	/**
	 * @brief 新しいGameObjectに割り当てる一意のUUIDを生成する
	 * @return 生成したUUID
	 */
	static std::string GenerateUUID();

    GameObjectSpace GetSpace() const
    {
        return mSpace;
    }   

    Transform* GetTransform() const { return mTransform; }
    bool IsRuntimeStarted() const { return mIsRuntimeStarted; }

    /**
     * @brief Play中にこのGameObjectのComponentへ渡す経過時間の倍率を設定する
     *
     * 敵の動きを早送り・スローで観察するなど、特定のオブジェクトだけ時間の進みを変えるために使う。
     * Edit・Pause中の更新には影響しない。シーンには保存しない。
     * @param timeScale 経過時間の倍率。0で停止し、0～MaxTimeScaleの範囲に収める
     */
    void SetTimeScale(float timeScale);
    float GetTimeScale() const { return mTimeScale; }
    /**
     * @brief Componentの開始処理を待たずに、保存済みUUIDから親子関係だけを復元する
     *
     * 非表示で開始を保留している間と、シーンが全オブジェクトを開始する前の一括復元に使う。
     * 親がすでに設定済みなら何もしない。
     */
    void ResolveSavedParent();
    RectTransform* GetRectTransform() const { return mRectTransform; }
    
    const std::string& GetUUID() const { return mUUID; }

    /**
     * @brief 所有しているComponentを更新順で返す
     *
     * 走査中に保留している追加分は、走査が終わるまで含まれない。
     * @return 所有Componentの読み取り専用の一覧
     */
    const std::vector<std::unique_ptr<Component>>& GetComponents() const { return mComponents; }

    /**
     * @brief 開始処理中のComponent追加で走査中のvectorを無効化しないよう、現在の一覧を固定する
     * @return この時点で所持しているComponentの一覧
     */
    std::vector<Component*> SnapshotComponents() const;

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

         // 走査中は保留されるため、返したComponentはGetComponentで見つからないことがある。
         // 開始処理も、保留した場合は走査が終わって一覧へ入れるときに呼ばれる。
         InsertComponent(std::move(comp));

         return compPtr;
     }


     bool RemoveComponent(Component* component);

    template<typename T> T* GetComponent()const
    {
        static_assert(std::is_base_of<Component, T>::value, "T must be a Component");

        for (const auto& comp : mComponents)
        {
            if (T* t = dynamic_cast<T*>(comp.get()))
            {
                return t;
            }
        }
        return nullptr;
    }

    /**
     * @brief 直下の子が持つコンポーネントを探す
     *
     * プレイヤーの子にあるカメラのように、親から決まった役割の子を引くために使う。孫以下はたどらない。
     * @return 子の並び順で最初に見つかったコンポーネント。どの子も持っていない場合はnullptr
     */
    template<typename T> T* GetComponentInChildren() const
    {
        for (GameObject* child : GetChildren())
        {
            if (!child)
            {
                continue;
            }
            if (T* component = child->GetComponent<T>())
            {
                return component;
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
        AddToCurrentScene(std::move(gameObj));

        return  ptr;
    }


    //ゲームオブジェクト生成 GUI用
    static GameObject* Instantiate(std::string gameObjName, GameObjectSpace space = GameObjectSpace::World);

    bool IsActive()const;
    void SetActive(bool isActive) { mSelfActive = isActive; }
    const std::string& GetName()const { return mGameObjName; }


    /** @brief Play用の開始処理をGameObjectごとに一度だけ実行する */
    void StartRuntime();
	/** @brief Edit用の開始処理をGameObjectごとに一度だけ実行する */
	void StartEditor();

    /**
     * @brief Play中に有効なComponentのゲーム処理を、時間倍率を掛けた経過時間で進める
     *
     * 倍率が1を超える場合は、1回の経過時間が元の1フレーム分を超えないよう分割して複数回更新する。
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
    /**
     * @brief 有効なComponentのワールド空間UIを描画する
     * @param renderer 描画中ウィンドウのRenderer
     */
    void DrawWorldUIComponents(Renderer* renderer);
    /**
     * @brief 親を含めて有効なオブジェクトの、有効なComponentだけを半透明描画する
     * @param renderer 描画中ウィンドウのRenderer
     */
    void DrawTransparentComponents(Renderer* renderer);
    void DrawDebugComponents(Renderer* renderer);

    void Destroy();
    bool IsDestroyed()const { return mIsDead; }
    bool IsStarted()const { return mIsRuntimeStarted; }

    std::vector<GameObject*> GetChildren() const;

    //ImGUIデバッグ用
    void DebugGameObject();
    //レイヤー
    Layer GetLayer()const { return mLayer; }
    void SetLayer(Layer layer);

    //タグ
    Tag GetTag()const { return mTag; }

    //セーブとロード
    nlohmann::json SaveGameObject();
    void LoadGameObject(const nlohmann::json& inJson);

    //親子関連
    GameObject* GetParent() const;

    /**
     * @brief このGameObjectが指定したGameObject自身か、その子孫かを調べる
     *
     * 体の部位や当たり判定は子のGameObjectに分けて置かれることがあるため、
     * 当たった相手が対象の一部かどうかを親をたどって判定するときに使う。
     * @param ancestor 祖先として比べるGameObject。nullptrなら常にfalse
     * @return 自身がancestorか、ancestorの子孫ならtrue
     */
    bool IsSelfOrDescendantOf(const GameObject* ancestor) const;
};

