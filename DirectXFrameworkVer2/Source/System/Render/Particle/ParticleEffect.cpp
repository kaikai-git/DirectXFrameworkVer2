#include "ParticleEffect.h"
#include "Physics/MathUtility.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <utility>

using DirectX::SimpleMath::Color;

namespace
{
	const char* const RenderModeNames[] = { "Billboard", "Streak" };
	const char* const BlendModeNames[] = { "Additive", "Alpha Blend" };
	// 終盤の消え方の指数がこれより小さいと、発生直後から一気に暗くなり粒がほとんど見えなくなるため下限とする。
	constexpr float MinFadeOutExponent = 0.1f;
	// 寿命が0に近い粒は1フレームも描かれずに消えるため、編集中に0へ寄せても見える長さを残す。
	constexpr float MinLifetime = 0.01f;
	// 画像を分けるタイルの数の上限。細かく分けすぎると1枚が数ピクセルになり、形として見分けられないため。
	constexpr int MaxTextureTiles = 16;

	/**
	 * @brief JSONに有限な数値があるときだけ読み込む
	 * @param json 読み込み元
	 * @param key キー
	 * @param value 読み込み先。キーが無い・壊れた値の場合は変更しない
	 */
	void ReadFloat(const nlohmann::json& json, const char* key, float& value)
	{
		if (json.contains(key) && json[key].is_number())
		{
			value = MathUtility::FiniteOr(json[key].get<float>(), value);
		}
	}

	/**
	 * @brief JSONに真偽値があるときだけ読み込む
	 * @param json 読み込み元
	 * @param key キー
	 * @param value 読み込み先。キーが無い場合は変更しない
	 */
	void ReadBool(const nlohmann::json& json, const char* key, bool& value)
	{
		if (json.contains(key) && json[key].is_boolean())
		{
			value = json[key].get<bool>();
		}
	}

	/**
	 * @brief JSONに整数があるときだけ読み込む
	 * @param json 読み込み元
	 * @param key キー
	 * @param value 読み込み先。キーが無い場合は変更しない
	 */
	void ReadInt(const nlohmann::json& json, const char* key, int& value)
	{
		if (json.contains(key) && json[key].is_number_integer())
		{
			value = json[key].get<int>();
		}
	}

	/**
	 * @brief RGBAの4要素の配列を色として読み込む
	 * @param json 読み込み元
	 * @param key キー
	 * @param value 読み込み先。キーが無い・要素が足りない場合は変更しない
	 */
	void ReadColor(const nlohmann::json& json, const char* key, Color& value)
	{
		if (!json.contains(key) || !json[key].is_array() || json[key].size() < 4)
		{
			return;
		}
		const nlohmann::json& array = json[key];
		float channels[4] = { value.R(), value.G(), value.B(), value.A() };
		for (std::size_t index = 0; index < 4; ++index)
		{
			if (array[index].is_number())
			{
				channels[index] = MathUtility::FiniteOr(array[index].get<float>(), channels[index]);
			}
		}
		value = Color(channels[0], channels[1], channels[2], channels[3]);
	}

	/**
	 * @brief 選択肢の番号として保存したenumを読み込む
	 * @param json 読み込み元
	 * @param key キー
	 * @param value 読み込み先。キーが無い場合は変更しない
	 * @param optionCount 選択肢の数。範囲外の番号は端の値へ丸める
	 */
	template<typename Enum>
	void ReadEnum(const nlohmann::json& json, const char* key, Enum& value, int optionCount)
	{
		if (json.contains(key) && json[key].is_number_integer())
		{
			value = static_cast<Enum>(std::clamp(json[key].get<int>(), 0, optionCount - 1));
		}
	}

	/** @return RGBAの4要素の配列 */
	nlohmann::json SaveColor(const Color& color)
	{
		return nlohmann::json{ color.R(), color.G(), color.B(), color.A() };
	}

	/**
	 * @brief 下限と上限を0以上にそろえ、逆転していれば入れ替える
	 * @param minimum 下限
	 * @param maximum 上限
	 * @param lowest 下限・上限に許す最小値
	 */
	void SanitizeRange(float& minimum, float& maximum, float lowest)
	{
		minimum = (std::max)(MathUtility::FiniteOr(minimum, lowest), lowest);
		maximum = (std::max)(MathUtility::FiniteOr(maximum, lowest), lowest);
		if (minimum > maximum)
		{
			std::swap(minimum, maximum);
		}
	}

	/**
	 * @brief enumをImGuiのComboで編集する
	 * @param label 表示名
	 * @param value 編集するenum
	 * @param names 選択肢の表示名
	 * @param count 選択肢の数
	 * @return 変更した場合はtrue
	 */
	template<typename Enum>
	bool ComboEnum(const char* label, Enum& value, const char* const* names, int count)
	{
		int index = std::clamp(static_cast<int>(value), 0, count - 1);
		if (ImGui::Combo(label, &index, names, count))
		{
			value = static_cast<Enum>(index);
			return true;
		}
		return false;
	}
}

void ParticleEffect::Load(const nlohmann::json& json)
{
	ReadFloat(json, "MinLifetime", minLifetime);
	ReadFloat(json, "MaxLifetime", maxLifetime);
	ReadFloat(json, "MinSpeed", minSpeed);
	ReadFloat(json, "MaxSpeed", maxSpeed);
	ReadFloat(json, "SpreadAngle", spreadAngle);
	ReadFloat(json, "MinSize", minSize);
	ReadFloat(json, "MaxSize", maxSize);
	ReadFloat(json, "EndSizeScale", endSizeScale);
	ReadBool(json, "RandomRotation", randomRotation);
	ReadFloat(json, "MinAngularSpeed", minAngularSpeed);
	ReadFloat(json, "MaxAngularSpeed", maxAngularSpeed);

	ReadFloat(json, "Gravity", gravity);
	ReadFloat(json, "AirDrag", airDrag);
	ReadBool(json, "CollideWithFloor", collideWithFloor);
	ReadFloat(json, "BounceRestitution", bounceRestitution);
	ReadFloat(json, "BounceFriction", bounceFriction);

	ReadEnum(json, "RenderMode", renderMode, static_cast<int>(std::size(RenderModeNames)));
	ReadEnum(json, "BlendMode", blendMode, static_cast<int>(std::size(BlendModeNames)));
	if (json.contains("Texture") && json["Texture"].is_string())
	{
		textureKey = json["Texture"].get<std::string>();
	}
	ReadInt(json, "TextureColumns", textureColumns);
	ReadInt(json, "TextureRows", textureRows);
	ReadFloat(json, "StreakSeconds", streakSeconds);
	ReadColor(json, "StartColor", startColor);
	ReadColor(json, "EndColor", endColor);
	ReadFloat(json, "Brightness", brightness);
	ReadFloat(json, "FadeInRatio", fadeInRatio);
	ReadFloat(json, "FadeOutExponent", fadeOutExponent);
	Sanitize();
}

nlohmann::json ParticleEffect::Save() const
{
	nlohmann::json json;
	json["MinLifetime"] = minLifetime;
	json["MaxLifetime"] = maxLifetime;
	json["MinSpeed"] = minSpeed;
	json["MaxSpeed"] = maxSpeed;
	json["SpreadAngle"] = spreadAngle;
	json["MinSize"] = minSize;
	json["MaxSize"] = maxSize;
	json["EndSizeScale"] = endSizeScale;
	json["RandomRotation"] = randomRotation;
	json["MinAngularSpeed"] = minAngularSpeed;
	json["MaxAngularSpeed"] = maxAngularSpeed;

	json["Gravity"] = gravity;
	json["AirDrag"] = airDrag;
	json["CollideWithFloor"] = collideWithFloor;
	json["BounceRestitution"] = bounceRestitution;
	json["BounceFriction"] = bounceFriction;

	json["RenderMode"] = static_cast<int>(renderMode);
	json["BlendMode"] = static_cast<int>(blendMode);
	json["Texture"] = textureKey;
	json["TextureColumns"] = textureColumns;
	json["TextureRows"] = textureRows;
	json["StreakSeconds"] = streakSeconds;
	json["StartColor"] = SaveColor(startColor);
	json["EndColor"] = SaveColor(endColor);
	json["Brightness"] = brightness;
	json["FadeInRatio"] = fadeInRatio;
	json["FadeOutExponent"] = fadeOutExponent;
	return json;
}

bool ParticleEffect::DrawInspector()
{
	bool changed = false;

	ImGui::SeparatorText("Spawn");
	changed |= ImGui::DragFloatRange2("Lifetime", &minLifetime, &maxLifetime, 0.01f, MinLifetime, 10.0f, "%.2f s");
	changed |= ImGui::DragFloatRange2("Speed", &minSpeed, &maxSpeed, 0.5f, 0.0f, 500.0f, "%.1f");
	changed |= ImGui::DragFloat("Spread Angle", &spreadAngle, 0.5f, 0.0f, 180.0f, "%.1f deg");
	changed |= ImGui::DragFloatRange2("Size", &minSize, &maxSize, 0.005f, 0.0f, 50.0f, "%.3f");
	changed |= ImGui::DragFloat("End Size Scale", &endSizeScale, 0.01f, 0.0f, 20.0f, "%.2f");
	changed |= ImGui::Checkbox("Random Rotation", &randomRotation);
	changed |= ImGui::DragFloatRange2("Angular Speed", &minAngularSpeed, &maxAngularSpeed, 1.0f, 0.0f, 3600.0f, "%.0f deg/s");

	ImGui::SeparatorText("Motion");
	changed |= ImGui::DragFloat("Gravity", &gravity, 1.0f, -1000.0f, 1000.0f, "%.1f");
	changed |= ImGui::DragFloat("Air Drag", &airDrag, 0.05f, 0.0f, 50.0f, "%.2f");
	changed |= ImGui::Checkbox("Collide With Floor", &collideWithFloor);
	// 床と跳ね返らない間は使われない値なので、編集しても見た目が変わらないことを無効表示で示す。
	ImGui::BeginDisabled(!collideWithFloor);
	changed |= ImGui::SliderFloat("Bounce Restitution", &bounceRestitution, 0.0f, 1.0f);
	changed |= ImGui::SliderFloat("Bounce Friction", &bounceFriction, 0.0f, 1.0f);
	ImGui::EndDisabled();

	ImGui::SeparatorText("Appearance");
	changed |= ComboEnum("Render Mode", renderMode, RenderModeNames, static_cast<int>(std::size(RenderModeNames)));
	ImGui::BeginDisabled(renderMode != ParticleRenderMode::Streak);
	changed |= ImGui::DragFloat("Streak Seconds", &streakSeconds, 0.001f, 0.0f, 0.5f, "%.3f s");
	ImGui::EndDisabled();
	changed |= ComboEnum("Blend Mode", blendMode, BlendModeNames, static_cast<int>(std::size(BlendModeNames)));
	char textureBuffer[256]{};
	strncpy_s(textureBuffer, textureKey.c_str(), _TRUNCATE);
	if (ImGui::InputText("Texture", textureBuffer, sizeof(textureBuffer)))
	{
		textureKey = textureBuffer;
		changed = true;
	}
	// タイルは画像を貼るときだけ使われるため、画像が無い間は編集しても見た目が変わらないことを無効表示で示す。
	ImGui::BeginDisabled(textureKey.empty());
	changed |= ImGui::DragInt("Texture Columns", &textureColumns, 0.05f, 1, MaxTextureTiles);
	changed |= ImGui::DragInt("Texture Rows", &textureRows, 0.05f, 1, MaxTextureTiles);
	ImGui::EndDisabled();
	// 加算では1を超える色で芯を白く飛ばすため、色の上限を設けずに編集できるようにする。
	constexpr ImGuiColorEditFlags ColorFlags = ImGuiColorEditFlags_Float | ImGuiColorEditFlags_AlphaBar;
	changed |= ImGui::ColorEdit4("Start Color", &startColor.x, ColorFlags);
	changed |= ImGui::ColorEdit4("End Color", &endColor.x, ColorFlags);
	changed |= ImGui::DragFloat("Brightness", &brightness, 0.05f, 0.0f, 20.0f, "%.2f");
	changed |= ImGui::SliderFloat("Fade In Ratio", &fadeInRatio, 0.0f, 1.0f);
	changed |= ImGui::DragFloat("Fade Out Exponent", &fadeOutExponent, 0.05f, MinFadeOutExponent, 20.0f, "%.2f");

	if (changed)
	{
		Sanitize();
	}
	return changed;
}

void ParticleEffect::Sanitize()
{
	SanitizeRange(minLifetime, maxLifetime, MinLifetime);
	SanitizeRange(minSpeed, maxSpeed, 0.0f);
	SanitizeRange(minSize, maxSize, 0.0f);
	SanitizeRange(minAngularSpeed, maxAngularSpeed, 0.0f);
	spreadAngle = std::clamp(MathUtility::FiniteOr(spreadAngle, 0.0f), 0.0f, 180.0f);
	endSizeScale = (std::max)(MathUtility::FiniteOr(endSizeScale, 1.0f), 0.0f);
	gravity = MathUtility::FiniteOr(gravity, 0.0f);
	airDrag = (std::max)(MathUtility::FiniteOr(airDrag, 0.0f), 0.0f);
	bounceRestitution = std::clamp(MathUtility::FiniteOr(bounceRestitution, 0.0f), 0.0f, 1.0f);
	bounceFriction = std::clamp(MathUtility::FiniteOr(bounceFriction, 0.0f), 0.0f, 1.0f);
	textureColumns = std::clamp(textureColumns, 1, MaxTextureTiles);
	textureRows = std::clamp(textureRows, 1, MaxTextureTiles);
	streakSeconds = (std::max)(MathUtility::FiniteOr(streakSeconds, 0.0f), 0.0f);
	brightness = (std::max)(MathUtility::FiniteOr(brightness, 1.0f), 0.0f);
	fadeInRatio = std::clamp(MathUtility::FiniteOr(fadeInRatio, 0.0f), 0.0f, 1.0f);
	fadeOutExponent = (std::max)(MathUtility::FiniteOr(fadeOutExponent, 1.0f), MinFadeOutExponent);
}

float ParticleEffect::CalculateFade(float lifeRatio) const
{
	const float ratio = std::clamp(MathUtility::FiniteOr(lifeRatio, 1.0f), 0.0f, 1.0f);
	float fadeIn = 1.0f;
	// 割合が0の場合は割り算できないため、発生直後から不透明にする。
	if (fadeInRatio > MathUtility::ZeroEpsilon)
	{
		fadeIn = (std::min)(ratio / fadeInRatio, 1.0f);
	}
	// 寿命の終わりで必ず0になる曲線にし、指数で途中の明るさの保ち方だけを変える。
	const float fadeOut = 1.0f - std::pow(ratio, (std::max)(fadeOutExponent, MinFadeOutExponent));
	return fadeIn * (std::max)(fadeOut, 0.0f);
}

int ParticleEffect::GetTextureTileCount() const
{
	if (textureKey.empty())
	{
		return 1;
	}
	return std::clamp(textureColumns, 1, MaxTextureTiles) * std::clamp(textureRows, 1, MaxTextureTiles);
}
