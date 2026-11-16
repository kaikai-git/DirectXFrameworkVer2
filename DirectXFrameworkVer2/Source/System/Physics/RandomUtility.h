#pragma once

#include <cstddef>
#include <cstdint>
#include <random>

/**
 * @brief ゲーム全体で共有する乱数の関数群
 *
 * 呼び出し側ごとに乱数生成器を持つと、種の初期化を各所で書く必要があり、生成器の状態もメンバとして抱えることになる。
 * 再現性の要らない乱数はすべてここから取り出し、生成器は1か所にまとめる。
 * 表示順を種で再現したいテストのように、決まった並びが必要な場合は呼び出し側で生成器を持つこと。
 */
namespace RandomUtility
{
	/**
	 * @brief 共有の乱数生成器を返す
	 *
	 * ナビメッシュの探索など別スレッドから呼ばれても状態を取り合わないよう、スレッドごとに1つ持つ。
	 * @return このスレッドの乱数生成器
	 */
	inline std::mt19937& GetEngine()
	{
		static thread_local std::mt19937 engine(std::random_device{}());
		return engine;
	}

	/**
	 * @brief 配列の添字として使える乱数を返す
	 * @param count 要素数。0であってはならない
	 * @return 0以上count未満の整数
	 */
	inline std::size_t Index(std::size_t count)
	{
		std::uniform_int_distribution<std::size_t> distribution(0, count - 1);
		return distribution(GetEngine());
	}

	/**
	 * @brief 0以上1未満の乱数を返す
	 *
	 * 引数を取らない関数ポインタを要求するDetourのランダム地点検索へも、そのまま渡せる形にしている。
	 * @return 0.0以上1.0未満の値
	 */
	inline float Float01()
	{
		std::uniform_real_distribution<float> distribution(0.0f, 1.0f);
		return distribution(GetEngine());
	}

	/**
	 * @brief 2つの値の間から一様に選んだ乱数を返す
	 *
	 * InspectorやJSONで下限と上限が逆に設定されても範囲外の値を返さないよう、小さい順に並べ替えてから補間する。
	 * @param first 範囲の一端
	 * @param second 範囲のもう一端
	 * @return 2つの値の間の乱数
	 */
	inline float Between(float first, float second)
	{
		const float minimum = first < second ? first : second;
		const float maximum = first < second ? second : first;
		return minimum + (maximum - minimum) * Float01();
	}

	/**
	 * @brief 32ビットの範囲全体から一様に選んだ乱数を返す
	 * @return 符号なし32ビット整数
	 */
	inline std::uint32_t UInt32()
	{
		std::uniform_int_distribution<std::uint32_t> distribution;
		return distribution(GetEngine());
	}
}
