#pragma once
#include <magic_enum/magic_enum.hpp>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <type_traits>

/**
 * @brief magic_enumでenumの定義から名前・値の一覧・値の数を求める
 *
 * 名前の表や値の数（Count）をenumの隣に手書きすると、値を追加したときに書き忘れて表示や配列の大きさと値がずれる。
 * enumの定義から直接求めることで、更新漏れが起きないようにする。
 * 表示名は識別子そのもの（例: SquatWalk）になる。
 * magic_enumを直接呼ばず、このプロジェクトではここを入口にする。
 */
namespace EnumUtility
{
	/**
	 * @brief 定義されている値の数を返す
	 *
	 * コンパイル時に決まるため、配列の大きさにも使える。
	 * @return 値の数
	 */
	template<typename Enum>
	constexpr std::size_t GetCount()
	{
		static_assert(std::is_enum_v<Enum>, "Enum must be an enum type");
		return magic_enum::enum_count<Enum>();
	}

	/**
	 * @brief 定義されている値を、小さい順に返す
	 *
	 * 値が0から連続していないenumでも、定義された値だけを返す。
	 * @return 定義済みの値の一覧
	 */
	template<typename Enum>
	constexpr const std::array<Enum, GetCount<Enum>()>& GetValues()
	{
		static_assert(std::is_enum_v<Enum>, "Enum must be an enum type");
		return magic_enum::enum_values<Enum>();
	}

	/**
	 * @brief 値の表示名を返す
	 * @param value 名前を求める値
	 * @return 識別子の名前。enumに定義されていない値なら"Unknown"
	 */
	template<typename Enum>
	const char* GetName(Enum value)
	{
		static_assert(std::is_enum_v<Enum>, "Enum must be an enum type");
		const std::string_view name = magic_enum::enum_name(value);
		// 未定義の値ではmagic_enumは空の名前を返すため、ImGuiで空欄にならないよう"Unknown"にそろえる。
		// magic_enumの名前は静的な文字配列を指し、終端のヌル文字を含むため、そのままC文字列として渡せる。
		if (name.empty())
		{
			return "Unknown";
		}
		return name.data();
	}

	/**
	 * @brief 識別子の名前から値を求める
	 * @param name 識別子の名前
	 * @return 一致する値。見つからない場合は空
	 */
	template<typename Enum>
	std::optional<Enum> FromName(std::string_view name)
	{
		static_assert(std::is_enum_v<Enum>, "Enum must be an enum type");
		return magic_enum::enum_cast<Enum>(name);
	}

	/**
	 * @brief JSONなどに保存した番号が定義されている値なら、その値を返す
	 *
	 * 定義に無い番号を不正なデータとして扱いたい読み込み処理で使う。
	 * 範囲の端へ丸めたい場合は FromSavedValue を使う。
	 * @param savedValue 保存されていた番号
	 * @return 番号が一致する値。定義に無い番号なら空
	 * @details
	 * - 定義されている値を順に調べ、番号が一致した値を返す。
	 * - どの値とも一致しなければ空を返す。
	 */
	template<typename Enum>
	std::optional<Enum> TryFromSavedValue(long long savedValue)
	{
		// int より広い型で比べ、保存データの大きな整数が int へ切り詰められて定義済みの番号と一致しないようにする。
		for (Enum value : GetValues<Enum>())
		{
			if (static_cast<long long>(value) == savedValue)
			{
				return value;
			}
		}
		return std::nullopt;
	}

	/**
	 * @brief JSONなどに保存した番号を、定義されている値へ変換する
	 *
	 * 定義に無い番号は、enumを編集した後の古いデータや壊れたデータで起こりうる。
	 * 不正な値をそのまま入れないよう、定義されている値の範囲の端へ丸める。
	 * @param savedValue 保存されていた番号
	 * @param fallback 値が1つも定義されていない場合に返す値
	 * @return 番号が一致する値。無ければ範囲の端の値
	 */
	template<typename Enum>
	Enum FromSavedValue(int savedValue, Enum fallback)
	{
		const std::array<Enum, GetCount<Enum>()>& values = GetValues<Enum>();
		if (values.empty())
		{
			return fallback;
		}
		if (const std::optional<Enum> value = TryFromSavedValue<Enum>(savedValue))
		{
			return *value;
		}
		// GetValuesは値の小さい順に並ぶため、先頭が最小、末尾が最大になる。
		if (savedValue < static_cast<int>(values.front()))
		{
			return values.front();
		}
		return values.back();
	}
}
