#pragma once
#include <SimpleMath.h>
#include <nlohmann/json.hpp>
#include <string>

/** @brief パーティクルの板ポリゴンをどの向きに張るか */
enum class ParticleRenderMode
{
	Billboard,	//常にカメラの方を向く板ポリゴン。煙・光のにじみ・破片などに使う
	Streak,		//速度の向きへ伸びる板ポリゴン。火花のように速く飛ぶパーティクルの軌跡に使う
};

/** @brief パーティクルの色を画面へどう重ねるか */
enum class ParticleBlendMode
{
	Additive,	//背景へ足し込む。光るパーティクルに使い、前後の並べ替えが要らない
	AlphaBlend,	//不透明度で背景と混ぜる。煙や破片に使い、奥から順に描く
};

/**
 * @brief 1パーティクルのパーティクルの発生時の値の範囲・動き方・見た目をまとめた設定
 *
 * どこから・いつ出すかは持たず、出た後の1パーティクルがどう振る舞いどう見えるかだけを表す。
 * 出すタイミングは ParticleEmitter や鉈の火花のような用途ごとのComponentが決めるため、
 * 同じ設定を複数の場所から使い回せる。ParticleEffectLibrary が assets/Data/Particle のJSONと対応付けて共有する。
 */
struct ParticleEffect
{
	// 発生時の値。パーティクルごとに範囲内から乱数で選ぶ
	float minLifetime = 0.5f;		//消えるまでの秒数の下限
	float maxLifetime = 1.0f;		//消えるまでの秒数の上限
	float minSpeed = 2.0f;			//初速の下限（ワールド単位/秒）
	float maxSpeed = 5.0f;			//初速の上限（ワールド単位/秒）
	float spreadAngle = 30.0f;		//発生方向を軸として向きをばらつかせる円錐の半角（度）。180で全方向
	float minSize = 0.3f;			//板ポリゴンの幅の下限（ワールド単位）。Billboardでは直径、Streakでは線の太さ
	float maxSize = 0.5f;			//板ポリゴンの幅の上限（ワールド単位）
	float endSizeScale = 1.0f;		//寿命の終わりの大きさの倍率。発生時の大きさから寿命に比例して近づける
	bool randomRotation = true;		//Billboardの発生時の向きを乱数で決めるか。丸い光では見た目が変わらない
	float minAngularSpeed = 0.0f;	//Billboardの回転速度の下限（度/秒）。向きはパーティクルごとに乱数で決める
	float maxAngularSpeed = 0.0f;	//Billboardの回転速度の上限（度/秒）

	// 動き
	float gravity = 0.0f;			//下向きの加速度（ワールド単位/秒^2）。1単位がおよそ7cmなので、現実の重力に近いのは150前後
	float airDrag = 0.0f;			//速度の減衰率（1/秒）
	bool collideWithFloor = false;	//発生時に渡された床の高さで跳ね返すか
	float bounceRestitution = 0.35f;	//床へ向かう速さのうち、跳ね返りで残す割合
	float bounceFriction = 0.6f;	//床に沿った速さのうち、跳ね返りで残す割合

	// 見た目
	ParticleRenderMode renderMode = ParticleRenderMode::Billboard;
	ParticleBlendMode blendMode = ParticleBlendMode::Additive;
	std::string textureKey;			//AssetRegistryのスプライト名。空なら中心ほど明るい柔らかい形を計算で描く
	int textureColumns = 1;			//画像を横に何列のタイルへ分けるか。パーティクルごとにランダムなタイルを使い、破片の形などをばらつかせる
	int textureRows = 1;			//画像を縦に何行のタイルへ分けるか
	float streakSeconds = 0.04f;	//Streakで速度に掛けて尾の長さにする秒数。速いパーティクルほど長い線になる
	DirectX::SimpleMath::Color startColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);	//発生直後の色と不透明度
	DirectX::SimpleMath::Color endColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);	//消える直前の色と不透明度
	float brightness = 1.0f;		//色に掛ける倍率。描画先はUNORMで1に丸められるため、1を超えると芯が白く飛ぶ
	float fadeInRatio = 0.0f;		//寿命のうち、不透明度を0から上げていく割合。大きなパーティクルが突然現れて見えないようにする
	float fadeOutExponent = 1.0f;	//終盤の消え方。不透明度へ「1 - 寿命比^この値」を掛け、大きいほど最後まで明るさを保つ

	/**
	 * @brief JSONから設定を読み込む
	 *
	 * 含まれないキーは現在の値のまま残し、古いファイルへ後から項目を足しても読めるようにする。
	 * @param json 設定を含むJSONオブジェクト
	 */
	void Load(const nlohmann::json& json);

	/** @return 全ての設定を含むJSONオブジェクト */
	nlohmann::json Save() const;

	/**
	 * @brief 設定をImGuiで編集する
	 * @return 値を変更した場合はtrue
	 */
	bool DrawInspector();

	/** @brief 下限と上限の逆転や負の値などを、計算が破綻しない範囲へ直す */
	void Sanitize();

	/**
	 * @brief 寿命の経過に応じて不透明度に掛ける倍率を求める
	 * @param lifeRatio 発生時を0、寿命の終わりを1とする経過の割合
	 * @return 0～1の倍率。寿命の終わりでは0になる
	 */
	float CalculateFade(float lifeRatio) const;

	/**
	 * @brief パーティクルごとに選べる画像のタイルの数を返す
	 * @return 画像を使う場合は列数×行数。画像を使わない場合は、計算で描く形がUV全体を前提にしているため1
	 */
	int GetTextureTileCount() const;
};
