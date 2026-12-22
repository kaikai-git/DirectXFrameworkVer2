#pragma once

#include <SimpleMath.h>
#include <DirectXCollision.h>
#include <algorithm>
#include <array>
#include <cmath>

/**
 * @brief 特定のクラスに属さない、ゲーム全体で共通して使う数学の関数群
 *
 * 向きの判定や値の補間のように、複数のコンポーネントが同じ計算を必要とするものを置く。
 * どれも数行の計算なので、呼び出しごとの関数呼び出しを避けられるようヘッダーにinlineで定義する。
 */
namespace MathUtility
{
	// 絶対値がこれ以下の値はゼロとみなす。ゲーム内で使う0.001以下のしきい値・許容誤差はすべてこの値にまとめている。
	// ・長さや長さの2乗：ほぼ長さが無く、正規化すると誤差が拡大されてNaNや極端な向きになるベクトルを除く
	// ・距離・時間・行列式・係数：ほぼゼロの値で割って結果が発散するのを防ぐ
	// ・速さ・重み・角度の差：動いていない、影響が無い、到着しているとみなす
	constexpr float ZeroEpsilon = 1.0e-6f;

	/**
	 * @brief 方向ベクトルを水平面へ投影し、単位ベクトルにする
	 *
	 * キャラクターの向きや視野のように高さを無視して扱う方向を、後続のDot積・Cross積で
	 * 角度の余弦・正弦としてそのまま使える形にそろえるために使う。
	 * @param direction 投影する方向。長さは問わない
	 * @param horizontal 水平な単位ベクトルの格納先。向きが定まらない場合はゼロベクトルが入る
	 * @return ほぼ真上・真下を向いている、または長さがほぼ無く、水平の向きが定まらない場合はfalse
	 */
	inline bool TryGetHorizontalDirection(
		const DirectX::SimpleMath::Vector3& direction,
		DirectX::SimpleMath::Vector3& horizontal)
	{
		const float lengthSquared = direction.x * direction.x + direction.z * direction.z;
		// ほぼゼロの長さで割ると誤差が大きく拡大されて向きが信用できなくなるため、割らずに失敗として返す。
		if (lengthSquared <= ZeroEpsilon)
		{
			horizontal = DirectX::SimpleMath::Vector3::Zero;
			return false;
		}
		const float inverseLength = 1.0f / std::sqrt(lengthSquared);
		horizontal = DirectX::SimpleMath::Vector3(direction.x * inverseLength, 0.0f, direction.z * inverseLength);
		return true;
	}

	/**
	 * @brief 水平な2方向の間の、上方向まわりの符号付き角度を求める
	 *
	 * Cross積のY成分が回す向きと角度の正弦、Dot積が余弦にあたるため、atan2で-π～πの角度が得られる。
	 * この角度で上方向まわりに回転させると、fromがtoに重なる。
	 * @param from 基準の水平な単位ベクトル
	 * @param to 目標の水平な単位ベクトル
	 * @return 角度（ラジアン）
	 */
	inline float CalculateYawAngle(
		const DirectX::SimpleMath::Vector3& from,
		const DirectX::SimpleMath::Vector3& to)
	{
		return std::atan2(from.Cross(to).y, from.Dot(to));
	}

	/**
	 * @brief 値がNaNや無限大の場合に、代わりの値を返す
	 *
	 * JSONやInspectorから入った不正な値をシェーダーや物理計算へ渡すと、結果全体がNaNになって描画や挙動が壊れるため、
	 * 使う直前にこの関数を通して安全な値へ置き換える。
	 * @param value 確かめる値
	 * @param fallback valueが有限でない場合に返す値
	 * @return valueが有限ならvalue、そうでなければfallback
	 */
	inline float FiniteOr(float value, float fallback)
	{
		if (std::isfinite(value))
		{
			return value;
		}
		return fallback;
	}

	/**
	 * @brief 0～1の進行率を、始まりと終わりで変化が緩やかになる曲線へ直す
	 *
	 * 3t^2-2t^3は両端で傾きが0になるため、一定の速さで補間したときに出る動き出しと止まり際の唐突さが消える。
	 * @param progress 進行率。0～1の外は両端に丸める
	 * @return 緩急を付けた進行率（0.0～1.0）
	 */
	inline float SmoothStep(float progress)
	{
		const float t = std::clamp(progress, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}

	/**
	 * @brief 目標へ滑らかに近づける補間の、このフレームの係数を求める
	 *
	 * 毎フレーム固定の係数で補間すると、フレームレートが高いほど速く目標へ着いてしまう。
	 * 1-exp(-速さ×経過時間)を係数にすると、フレームレートによらず同じ時間で同じだけ目標へ近づく。
	 * @param speed 近づく速さ。大きいほど早く目標へ着く
	 * @param deltaTime 前フレームからの経過時間
	 * @return Lerpへ渡す係数（0.0～1.0）
	 */
	inline float CalculateFollowRate(float speed, float deltaTime)
	{
		return 1.0f - std::exp(-speed * deltaTime);
	}

	/**
	 * @brief 3成分がすべて有限の値か調べる
	 *
	 * NaNや無限大の座標を境界の計算や行列へ渡すと、結果全体が壊れるため、使う前にこの関数で確かめる。
	 * 異常な値が見つかったときの扱い（範囲全体を捨てる、その頂点だけを除くなど）は呼び出し側で決める。
	 * @param value 確かめるベクトル
	 * @return x・y・zがすべて有限の場合はtrue
	 */
	inline bool IsFinite(const DirectX::XMFLOAT3& value)
	{
		return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
	}

	/**
	 * @brief 2次元ベクトルの外積（Z成分）を求める
	 *
	 * 値の符号で、aから見てbが左（正）にあるか右（負）にあるかが分かる。
	 * 反時計回りの多角形では、辺ベクトルと「辺の始点から点へのベクトル」の外積が正なら、点は辺の内側にある。
	 * @param a 基準のベクトル
	 * @param b 向きを調べるベクトル
	 * @return a.x * b.y - a.y * b.x
	 */
	inline float Cross2D(const DirectX::SimpleMath::Vector2& a, const DirectX::SimpleMath::Vector2& b)
	{
		return a.x * b.y - a.y * b.x;
	}

	/**
	 * @brief ローカル空間の箱の8頂点を、行列で変換した座標として求める
	 *
	 * 8頂点を1つずつ変換するため、回転・負のスケールに加え、親の不均一スケールと子の回転が重なって
	 * せん断がかかった箱も正確に表せる。BoundingOrientedBox::Transformは行の長さを拡大率とみなすため、せん断を表せない。
	 * 頂点の順番はDirectX::BoundingBox::GetCornersと同じ。変換結果が有限かどうかは確かめないので、必要なら呼び出し側で調べる。
	 * @param center ローカル空間での箱の中心
	 * @param extents ローカル空間での箱の各軸の半分の大きさ
	 * @param world ローカル空間から変換先の空間への行列
	 * @param outCorners 変換後の8頂点の格納先
	 */
	inline void TransformBoxCorners(
		const DirectX::SimpleMath::Vector3& center,
		const DirectX::SimpleMath::Vector3& extents,
		const DirectX::SimpleMath::Matrix& world,
		std::array<DirectX::SimpleMath::Vector3, DirectX::BoundingBox::CORNER_COUNT>& outCorners)
	{
		const DirectX::BoundingBox localBox(center, extents);
		DirectX::XMFLOAT3 localCorners[DirectX::BoundingBox::CORNER_COUNT];
		localBox.GetCorners(localCorners);
		for (std::size_t i = 0; i < outCorners.size(); ++i)
		{
			outCorners[i] = DirectX::SimpleMath::Vector3::Transform(DirectX::SimpleMath::Vector3(localCorners[i]), world);
		}
	}

	/**
	 * @brief 行列の1～3行目の長さから、X・Y・Z軸それぞれの拡大率を求める
	 *
	 * DirectXの行列では1～3行目がローカルのX・Y・Z軸を変換先の空間で表したベクトルなので、その長さがその軸の拡大率になる。
	 * 回転では長さが変わらないため、親子の回転を含むワールド行列からでも拡大率だけを取り出せる。
	 * 長さなので負のスケールも正の値になり、親の不均一スケールと子の回転が重なったせん断も表せない。
	 * Transformの拡大率の設定値ではなく、親子をたどった実際の大きさが必要なときに使う。
	 * @param matrix 拡大率を取り出す行列
	 * @return X・Y・Z軸の拡大率
	 */
	inline DirectX::SimpleMath::Vector3 GetAxisScales(const DirectX::SimpleMath::Matrix& matrix)
	{
		return DirectX::SimpleMath::Vector3(
			DirectX::SimpleMath::Vector3(matrix._11, matrix._12, matrix._13).Length(),
			DirectX::SimpleMath::Vector3(matrix._21, matrix._22, matrix._23).Length(),
			DirectX::SimpleMath::Vector3(matrix._31, matrix._32, matrix._33).Length());
	}

	/**
	 * @brief 度で表したオイラー角から回転のクォータニオンを作る
	 *
	 * Inspectorで編集する回転は、Xにピッチ、Yにヨー、Zにロールを度で持つ。
	 * CreateFromYawPitchRollはヨー・ピッチ・ロールの順に引数を取るため、Y・X・Zの順に並べ替えて渡す。
	 * 並べ方を1か所にまとめ、同じ角度を書いた部品どうしで向きが食い違わないようにする。
	 * @param degrees Xにピッチ、Yにヨー、Zにロールを入れた角度（度）
	 * @return 指定した角度の回転を表すクォータニオン
	 */
	inline DirectX::SimpleMath::Quaternion CreateRotationFromDegrees(const DirectX::SimpleMath::Vector3& degrees)
	{
		return DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
			DirectX::XMConvertToRadians(degrees.y),
			DirectX::XMConvertToRadians(degrees.x),
			DirectX::XMConvertToRadians(degrees.z));
	}
}
