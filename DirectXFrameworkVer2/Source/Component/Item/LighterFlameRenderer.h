#pragma once
#include "Component.h"
#include "Shader.h"
#include <memory>
#include <wrl/client.h>

class LighterItem;
class Texture;

/** @brief 芯を固定した炎を半透明パスへ描き、点火と揺れを子ライトと同期する */
class LighterFlameRenderer : public Component
{
	DECLARE_COMPONENT(LighterFlameRenderer)
public:
	struct FrameSample
	{
		int frameA = 0;
		int frameB = 0;
		float blend = 0.0f;
		DirectX::SimpleMath::Vector2 uvA, uvB, uvScale;
	};
	/** @brief 炎の調整項目と確認専用値を登録する @param owner 所有者 @param updateOrder 更新順序 */
	LighterFlameRenderer(GameObject* owner, const int& updateOrder = 100);
	/** @brief シーンごとのライト強度を基準値として記録し、点火演出を初期化する */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void UpdateEditor(float deltaTime) override;
	void DrawTransparent(Renderer* renderer) override;
	/** @brief 点火・有効状態をまとめて判定する @return 描画対象ならtrue */
	bool ShouldDraw() const;
	/** @brief 配置確認では完成形、Playでは現在の点火伸長率を返す @return 消火中は0、それ以外は0から1 */
	float GetIgnitionProgress() const;
	/** @brief 停止時の先頭コマ、または個体の位相を加味した再生コマを返す @return コマ番号と補間用UV */
	FrameSample GetFrameSample() const;
	float GetAnimationTime() const { return mAnimationTime; }
	float GetPhase() const { return mPhase; }
	float GetBaseLightIntensity() const { return mBaseLightIntensity; }

	/**
	 * @brief シートの最後から先頭へも補間できるコマとUVをGPUに依存せず求める
	 * @param time 経過秒 @param fps 毎秒コマ数 @param columns 列数 @param rows 行数 @param count 使用コマ数
	 * @return 隣接するコマ番号、混合率、各コマ左上UVと一コマ分のUV幅
	 */
	static FrameSample CalculateFrames(float time, float fps, int columns, int rows, int count);
	/**
	 * @brief 根元を固定したまま、真上方向を視線の垂直面へ投影して炎の板を作る
	 * @param anchor 芯のワールド位置 @param size 親スケール反映済みの幅と高さ
	 * @param cameraWorld 描画するカメラのビュー逆行列 @param baseAnchorV 画像内の根元V
	 * @param minRatio 見下ろしによる高さ縮小の下限 @return 正規直交する向きと縮小・根元補正を含む行列
	 */
	static DirectX::SimpleMath::Matrix CalculateWorld(const DirectX::SimpleMath::Vector3& anchor,
		const DirectX::SimpleMath::Vector2& size, const DirectX::SimpleMath::Matrix& cameraWorld,
		float baseAnchorV, float minRatio);
	/** @brief 点火直後は速く伸び、終端で滑らかに止まる進行率を返す @param lit 点火状態 @param elapsed 点火後の秒数 @param duration 点火にかかる秒数 @return 0から1の進行率 */
	static float CalculateIgnition(bool lit, float elapsed, float duration);
	/** @brief 複数周期の正弦波を重ね、明るさと高さに共用する揺れを返す @param time 経過秒 @param phase 個体別の位相 @return -1から1の揺れ */
	static float CalculateFlicker(float time, float phase);
	/** @brief 同じ個体は常に同じ揺れとなる位相をUUIDから作る @param uuid 個体の識別子 @return ラジアン単位の位相 */
	static float CalculatePhase(const std::string& uuid);

private:
	/** @brief 毎回親から検索し、編集で親や子が変わっても古い参照を保持しない @return 親のライター。無ければnullptr */
	LighterItem* FindLighter() const;
	/** @brief 選択画像と個体別の定数・シェーダーを必要時だけ作る @return 描画資源がそろっていればtrue */
	bool EnsureResources();
	std::string mSpriteKey = "T_LighterFlame_Sheet_001";
	std::string mLoadedSpriteKey;
	int mColumns = 4, mRows = 4, mFrameCount = 16;
	float mFramesPerSecond = 18.0f;
	float mBrightness = 1.0f;
	DirectX::SimpleMath::Vector3 mTint = DirectX::SimpleMath::Vector3::One;
	float mBaseAnchorV = 0.9f, mMinViewHeightRatio = 0.35f;
	float mIgnitionDuration = 0.12f, mFlickerAmount = 0.12f, mLightFlickerAmount = 0.15f;
	float mAnimationTime = 0.0f, mFlickerTime = 0.0f, mIgnitionTime = 0.0f, mPhase = 0.0f;
	float mBaseLightIntensity = 0.0f;
	float mDebugIgnition = 0.0f;
	int mDebugFrame = 0;
	bool mWasLit = false, mPreview = true, mHasBaseLight = false, mTriedShader = false;
	Shader mShader;
	std::shared_ptr<Texture> mTexture;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mFlameBuffer;
};
