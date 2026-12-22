#pragma once
#include "ParticleEffect.h"
#include "VertexTypes.h"
#include <SimpleMath.h>
#include <cfloat>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Renderer;
class Texture;

/**
 * @brief 1種類のパーティクル設定に従ってパーティクルをCPUで動かし、1回の描画でまとめて描く
 *
 * 一度に存在するパーティクルは多くても数百個なので、ComputeShaderは使わずCPUで更新する。
 * パーティクルごとに描画命令を出すと数百回の描画になるため、板ポリゴンの頂点を毎フレームCPUで作り、
 * 投擲の予測線と同じく1つの動的頂点バッファへまとめて1回で描く。
 * いつ・どこから出すかは持たず、Emitを呼ぶ側（ParticleEmitterや用途ごとのComponent）が決める。
 * 設定はParticleEffectLibraryと共有しているため、Inspectorでの編集は生きているパーティクルの見た目にもその場で反映される。
 */
class ParticleSystem
{
public:
	/** @brief 床が無いことを表す床の高さ。どのパーティクルもこれより下へは落ちないため跳ね返らない */
	static constexpr float NoFloor = -FLT_MAX;

	/** @brief 1パーティクルの状態 */
	struct Particle
	{
		DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;	//現在のワールド座標
		DirectX::SimpleMath::Vector3 velocity = DirectX::SimpleMath::Vector3::Zero;	//現在の速度（ワールド単位/秒）
		float age = 0.0f;			//発生してからの秒数
		float lifetime = 0.0f;		//消えるまでの秒数
		float size = 0.0f;			//発生時の板ポリゴンの幅。寿命に応じた倍率は描画時に掛ける
		float rotation = 0.0f;		//Billboardの板ポリゴンの回転角（ラジアン）
		float angularSpeed = 0.0f;	//Billboardの板ポリゴンの回転速度（ラジアン/秒）
		float floorHeight = NoFloor;	//跳ね返る床の高さ。毎フレーム床を探さずに済むよう、発生時の床の高さを持ち続ける
		int variant = 0;			//画像をタイルに分けた設定で、このパーティクルが使うタイルの番号（左上から右へ数える）
	};

	/**
	 * @brief 同時に存在できるパーティクルの数を決めて、更新中に配列を確保し直さないよう領域を確保する
	 * @param capacity 同時に存在できるパーティクルの数
	 */
	explicit ParticleSystem(std::size_t capacity = 256);

	/**
	 * @brief 使う設定を変える。生きているパーティクルは消さず、以降の動きと見た目に新しい設定を使う
	 * @param effect 設定。nullptrの間はパーティクルを出さず、更新・描画もしない
	 */
	void SetEffect(std::shared_ptr<const ParticleEffect> effect) { mEffect = std::move(effect); }
	const std::shared_ptr<const ParticleEffect>& GetEffect() const { return mEffect; }

	/**
	 * @brief 同時に存在できるパーティクルの数を変える
	 *
	 * 減らした場合は、上限を超えた分を古い順ではなく配列の末尾から捨てる。見た目は数フレームで入れ替わるため区別できない。
	 * @param capacity 同時に存在できるパーティクルの数
	 */
	void SetCapacity(std::size_t capacity);
	std::size_t GetCapacity() const { return mCapacity; }

	/**
	 * @brief 設定の範囲から乱数で選んだ向き・速さ・寿命・大きさで1パーティクル発生させる
	 * @param position 発生位置（ワールド座標）
	 * @param direction 飛ばす向きの軸。設定のSpreadAngleの円錐内でばらつかせる。長さは問わず、0なら真上とする
	 * @param floorHeight 跳ね返る床の高さ。床が無い場合はNoFloor
	 * @param baseVelocity 飛ばす向きの速さに加える速度。動いている発生元の速度を引き継がせる場合に使う
	 * @return 発生させた場合はtrue。設定が無い・上限に達している場合はfalse
	 */
	bool Emit(
		const DirectX::SimpleMath::Vector3& position,
		const DirectX::SimpleMath::Vector3& direction,
		float floorHeight = NoFloor,
		const DirectX::SimpleMath::Vector3& baseVelocity = DirectX::SimpleMath::Vector3::Zero);

	/**
	 * @brief 状態をすべて指定して1パーティクル発生させる
	 *
	 * 上限に達している場合は発生させない。古いパーティクルを消して入れ替えると、尾を引いている途中の線が突然消えて目立つため。
	 * @param particle 発生させるパーティクル。ageは通常0を指定する
	 * @return 発生させた場合はtrue
	 */
	bool EmitParticle(const Particle& particle);

	/**
	 * @brief 全てのパーティクルを経過時間だけ動かし、寿命を過ぎたものを消す
	 * @param deltaTime 前フレームからの経過時間
	 */
	void Update(float deltaTime);

	/** @brief 全てのパーティクルを消す */
	void Clear() { mParticles.clear(); }

	const std::vector<Particle>& GetParticles() const { return mParticles; }

	/**
	 * @brief 全てのパーティクルを描画する
	 *
	 * 半透明パスから呼ぶこと。変更した合成方法は描画後に元へ戻す。
	 * AlphaBlendの設定では、このシステムのパーティクルどうしだけを奥から順に並べ替えて描く。
	 * @param renderer 描画中ウィンドウのRenderer。保持しているビュー行列から板ポリゴンの向きを決める
	 */
	void Draw(Renderer* renderer);

	/**
	 * @brief 1パーティクルを、カメラの方を向いた板ポリゴンの三角形2枚として頂点列へ追加する
	 *
	 * 頂点色は「色 × 明るさ × 不透明度」を掛けた乗算済みの色にする。
	 * alphaには、AlphaBlendでは背景を隠す割合を入れ、Additiveでは0を入れる。
	 * どちらも乗算済みアルファの合成（ONE / INV_SRC_ALPHA）で描け、alphaが0なら背景を残したまま色を足す加算になる。
	 * @param particle 描くパーティクル
	 * @param effect 見た目の設定
	 * @param cameraPosition カメラのワールド座標
	 * @param cameraRight カメラの右方向
	 * @param cameraUp カメラの上方向
	 * @param outVertices 頂点の追加先。Billboardは中心を(0.5, 0.5)とするUV、Streakは幅方向をX・先端0から尾1をYとするUV。
	 *                    画像をタイルに分けた設定では、そのUVをパーティクルのvariantのタイルの範囲へ縮めて移す
	 */
	static void AppendParticleVertices(
		const Particle& particle,
		const ParticleEffect& effect,
		const DirectX::SimpleMath::Vector3& cameraPosition,
		const DirectX::SimpleMath::Vector3& cameraRight,
		const DirectX::SimpleMath::Vector3& cameraUp,
		std::vector<Vertex2D>& outVertices);

	/**
	 * @brief 軸を中心とする円錐の中から、立体角で一様になるよう向きを選ぶ
	 * @param axis 円錐の軸の単位ベクトル
	 * @param spreadAngle 円錐の半角（ラジアン）
	 * @param randomHeight 0～1の乱数。軸からの傾きを決める
	 * @param randomAngle 0～1の乱数。軸まわりの向きを決める
	 * @return 単位ベクトル
	 */
	static DirectX::SimpleMath::Vector3 CalculateConeDirection(
		const DirectX::SimpleMath::Vector3& axis,
		float spreadAngle,
		float randomHeight,
		float randomAngle);

private:
	/**
	 * @brief 設定のテクスチャ名が変わっていれば読み込み直す
	 * @param textureKey AssetRegistryのスプライト名
	 * @return 読み込めたテクスチャ。空の名前・読み込みに失敗した場合はnullptr
	 */
	Texture* EnsureTexture(const std::string& textureKey);

	std::shared_ptr<const ParticleEffect> mEffect;
	std::vector<Particle> mParticles;	//生きているパーティクル。消すときは末尾と入れ替えて詰め、確保し直さない
	std::size_t mCapacity = 0;
	std::vector<Vertex2D> mVertices;	//描画用の頂点。毎フレームの確保を避けるため保持する
	std::vector<std::size_t> mDrawOrder;	//AlphaBlendで奥から描くためのパーティクルの添字。毎フレームの確保を避けるため保持する
	std::shared_ptr<Texture> mTexture;
	std::string mLoadedTextureKey;	//mTextureの読み込み元のスプライト名。設定の変更を検出して読み込み直すために使う
};
