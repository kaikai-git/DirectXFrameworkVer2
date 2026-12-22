#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <memory>
#include "Material.h"

#include "Texture.h"
#include "IShadowCaster.h"
#include "Physics/Physics.h"

using namespace DirectX::SimpleMath;


class StaticMesh;
class Transform;
/** @brief 静的メッシュの描画と影の生成を行い、画面上の選択に使うレイ判定を提供する */
class MeshRenderer : public Component, public IShadowCaster
{
	DECLARE_COMPONENT(MeshRenderer)


private:
   //描画の貯めの情報（メッシュに関わる情報）
   IndexBuffer             mIndexBuffer;     //インデックスバッファ
   VertexBuffer<Vertex3D> mVertexBuffer;
   VertexBuffer<Vertex3D> mOutlineVertexBuffer; // 輪郭用の平滑化法線。通常描画とは分離する。
   int                     mIndexNum = 0;    //インデックス数

   //描画の貯めの情報（見た目に関わる部分）
   std::vector<std::unique_ptr<Material>>mMaterials;
   std::vector<Subset>mSubsets;
   Shader mShader;
   Shader mUnlitShader; // 手に持ったアイテム用。使うRendererは限られるため、SetUnlitで必要になったときだけ作る
   std::vector<std::shared_ptr<Texture::TextureType>>mTextures;  //テクスチャ


   std::string mCurrentModelKey;
   std::string mCurrentTexKey;
   bool mDrawMesh = true;
   bool mIsIncludedInNavMeshBake = true;
   // 既存のシーンでも影を使えるよう既定は有効にし、不要なObjectだけ個別に除外する。
   bool mCastShadow = true;
   // 手に持っている間だけItemComponentが切り替える、実行中だけの状態。
   // シーンに保存すると拾う前から周囲の暗さを無視して見えてしまうため、Propertyには登録しない。
   bool mIsUnlit = false;
   bool mOutlineEnabled = false;
   float mOutlineWidth = 0.03f; // モデルのローカル座標単位
   Color mOutlineColor = Color(1.0f, 0.8f, 0.0f, 1.0f);
   std::shared_ptr<StaticMesh>mStaticMesh;

protected:
	/**
	 * @brief 通常描画のシェーダーを設定し、派生Rendererによる画面専用表現の差し替えを可能にする
	 *
	 * Unlitが指定されている間は、ライトと影を計算しないシェーダーを設定する。
	 * @return 描画を続行できる場合true
	 */
	virtual bool BindDrawShader();

public:
    /**
     * @brief 描画設定を登録し、モデルを指定した場合だけ描画に必要なリソースを準備する
     * @param owner 所有するGameObject
     * @param updateOrder 更新順序
     * @param modelFile 初期モデルのアセットキー。空なら未選択
     * @param texDirectory 保存用のテクスチャキー
     */
    MeshRenderer(GameObject* owner, int updateOrder = 0, std::string modelFile = {}, std::string texDirectory = {});
    ~MeshRenderer();
    void Draw(Renderer* renderer)override;
	/**
	 * @brief Shadow Passへ静的メッシュの深度を描画する
	 * @param shadowRenderer Shadow PassとShadow用ConstantBufferを管理するRenderer
	 */
	void DrawShadow(ShadowRenderer& shadowRenderer) override;
    /**
     * @brief 描画する静的メッシュを変更する
     * @param modelKey モデルのアセットキー。空ならモデルの選択を解除する
     * @param texKey 保存用のテクスチャキー
     */
    void SetModel(std::string modelKey, std::string texKey);
    void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
    std::shared_ptr<StaticMesh> GetStaticMesh() { return mStaticMesh; }
    /**
     * @brief このRendererが描画している面のうち、レイが最初に当たる面までの距離を求める
     * @param ray 判定するワールド空間のレイ
     * @param outDistance レイの始点から最初に当たった面までの距離
     * @return 描画している面に当たった場合はtrue。メッシュを描画しない設定ならfalse
     */
    bool RaycastMesh(const Physics::Ray& ray, float& outDistance) const;
    bool IsIncludedInNavMeshBake() const { return mIsIncludedInNavMeshBake; }
    void SetIncludedInNavMeshBake(bool isIncluded) { mIsIncludedInNavMeshBake = isIncluded; }
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    void DebugComponent()override;
    void SetUnlit(bool unlit);
    bool IsUnlit() const { return mIsUnlit; }
    void SetOutlineEnabled(bool enabled) { mOutlineEnabled = enabled; }
    bool IsOutlineEnabled() const { return mOutlineEnabled; }
    void SetOutlineWidth(float width);
    float GetOutlineWidth() const { return mOutlineWidth; }
    void SetOutlineColor(const Color& color) { mOutlineColor = color; }
    const Color& GetOutlineColor() const { return mOutlineColor; }
};

