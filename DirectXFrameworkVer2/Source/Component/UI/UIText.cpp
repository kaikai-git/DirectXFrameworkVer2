#include "UIText.h"
#include "System/GameLoop/GameTime.h"

#include "GameObject.h"
#include "UI/RectTransform.h"
#include "SoundManager.h"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace
{
	//std::string の文字列を、DirectWriteで使える std::wstring に変換
	std::wstring UTF8ToUTF16(const std::string& text)
	{
		if (text.empty() || text.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return {};
		const int length = MultiByteToWideChar(
			CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
		if (length <= 0) return {};
		std::wstring result(static_cast<size_t>(length), L'\0');
		if (MultiByteToWideChar(
			CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), length) != length)
		{
			return {};
		}
		return result;
	}

	//UTF16の文字列を、std::string のUTF-8に変換する（JSONに保存用)
	std::string UTF16ToUTF8(const std::wstring& text)
	{
		if (text.empty() || text.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return {};
		const int length = WideCharToMultiByte(
			CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
		if (length <= 0) return {};
		std::string result(static_cast<size_t>(length), '\0');
		if (WideCharToMultiByte(
			CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), length, nullptr, nullptr) != length)
		{
			return {};
		}
		return result;
	}

	//floatをUINTに変換する
	UINT ToTextureSize(float value)
	{
		if (!std::isfinite(value) || value <= 0.0f) return 0;
		const float clamped = (std::min)(
			value, static_cast<float>((std::numeric_limits<UINT>::max)()));
		return static_cast<UINT>(std::ceil(clamped));
	}
}

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
UIText::UIText(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("FontSize", "フォントサイズ", mSettings.fontSize, 0.5f, 1.0f, 256.0f);
	RegisterBoolProperty("Centered", "中央揃え", mSettings.isCentered);
	RegisterBoolProperty("TypewriterSoundEnabled", "文字送り音", mTypewriterSoundEnabled);


	// Imageと同じUI用の四角形を作成し、文字テクスチャを貼り付ける。
	mVertices =
	{
		{ {}, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 1.0f } },
		{ {}, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f } },
		{ {}, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f } },
		{ {}, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.0f } }
	};
	mIndices = { 0, 1, 2, 3 };
	mVertexBuffer.Create(mVertices);
	mIndexBuffer.Create(mIndices);
	if (FAILED(mShader.Create("Shader/UI/UIVertexShader.hlsl", "Shader/UI/UIPixelShader.hlsl", InputElementType::Sprite)))
	{
		return;
	}
}

UIText::~UIText()
{
	CompleteTypewriter();
}

/**
 * @brief 経過時間に応じてUTF-8の文字境界まで表示範囲を進める
 */
void UIText::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	if (!mIsTyping) return;

	mTypewriterTimer += deltaTime;
	// 低いフレームレートでも同じ速さで読めるよう、たまった時間の分だけ文字をまとめて進める。
	// 進めた分の間隔を引いて端数だけを持ち越すため、文章が長くても時間の値が大きくならない。
	while (mIsTyping && mTypewriterTimer >= mCharacterInterval)
	{
		mTypewriterTimer -= mCharacterInterval;
		// 継続バイト（10xxxxxx）の途中で切ると日本語や補助文字が壊れるため、次の文字の先頭まで進める。
		++mVisibleByteCount;
		while (mVisibleByteCount < mText.size() && (static_cast<unsigned char>(mText[mVisibleByteCount]) & 0xc0) == 0x80)
		{
			++mVisibleByteCount;
		}
		mTextDirty = true;
		if (mVisibleByteCount >= mText.size())
		{
			CompleteTypewriter();
		}
	}
}

void UIText::DrawUI(Renderer* renderer)
{
	if (!renderer || !mRectTransform || !mShader.IsValid())
	{
		return;
	}

	const UIRect rect = mRectTransform->ResolveRect(static_cast<float>(renderer->GetWidth()), static_cast<float>(renderer->GetHeight()));

	// フォントサイズと同じレイアウト単位で文字を組み、描画時に矩形ごと拡縮して改行と字幅を保つ。
	const UINT textureWidth = ToTextureSize(rect.width / rect.scale);
	const UINT textureHeight = ToTextureSize(rect.height / rect.scale);

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
	if (!deviceContext)
	{
		return;
	}

	if (textureWidth == 0 || textureHeight == 0)
	{
		// サイズ0のRectTransformは表示対象がないため、直前のSRVを残さない。
		ID3D11ShaderResourceView* nullShaderResourceView = nullptr;
		deviceContext->PSSetShaderResources(0, 1, &nullShaderResourceView);
		return;
	}

	// 文字列、フォント設定、またはRectTransformの領域が変わった場合だけ再生成する。
	if (mTextDirty || !mTextTexture.shaderResourceView ||
		mTextureWidth != textureWidth || mTextureHeight != textureHeight)
	{
		TextTexture newTextTexture;
		const HRESULT result = TextRenderer::GetInstance().CreateTextTexture(
			UTF8ToUTF16(GetDisplayedText()), textureWidth, textureHeight, newTextTexture, mSettings);
		if (FAILED(result))
		{
			// 生成に失敗したフレームは表示をスキップし、保持中のテクスチャは破棄しない。
			ID3D11ShaderResourceView* nullShaderResourceView = nullptr;
			deviceContext->PSSetShaderResources(0, 1, &nullShaderResourceView);
			return;
		}

		mTextTexture = std::move(newTextTexture);
		mTextureWidth = textureWidth;
		mTextureHeight = textureHeight;
		mTextDirty = false;
	}

	ID3D11ShaderResourceView* shaderResourceView = mTextTexture.shaderResourceView.Get();
	deviceContext->PSSetShaderResources(0, 1, &shaderResourceView);

	const float right = rect.left + rect.width;
	const float bottom = rect.top + rect.height;

	//RectTransformから頂点位置を作る
	mVertices[0].position = { rect.left, bottom, 0.0f };
	mVertices[1].position = { rect.left, rect.top, 0.0f };
	mVertices[2].position = { right, bottom, 0.0f };
	mVertices[3].position = { right, rect.top, 0.0f };
	mVertexBuffer.Update(mVertices);

	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	// TextRendererのD2Dテクスチャは乗算済みアルファなので、専用の合成式を使う。
	Renderer::SetBlendState(BlendState::PremultipliedAlpha);
	mShader.SetGPU();
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();
	deviceContext->DrawIndexed(static_cast<UINT>(mIndices.size()), 0, 0);
	// Imageなど既存UIが前提とする通常のアルファ合成へ戻す。
	Renderer::SetBlendState(BlendState::AlphaBlend);

	// 次のUIコンポーネントへ文字テクスチャが残らないように解除する。
	ID3D11ShaderResourceView* nullShaderResourceView = nullptr;
	deviceContext->PSSetShaderResources(0, 1, &nullShaderResourceView);
}

void UIText::SetText(const std::string text)
{
	if (mText == text)
	{
		return;
	}

	mText = text;
	CompleteTypewriter();
}

void UIText::StartTypewriter(float characterInterval)
{
	CompleteTypewriter();
	if (!std::isfinite(characterInterval) || characterInterval <= 0.0f || mText.empty()) return;
	// 不正なUTF-8では描画側も変換できないため、途中のバイト列を表示する再生状態へ入れない。
	if (UTF8ToUTF16(mText).empty()) return;

	mCharacterInterval = characterInterval;
	mIsTyping = true;
	// 音源はループする打鍵音なので、文字ごとに鳴らさず文字送りの間だけ一つのVoiceを鳴らし続ける。
	if (mTypewriterSoundEnabled)
	{
		SoundManager::GetInstance().PlaySE(SELabel::TypeWrite, 1.0f, mOwner);
	}
}

void UIText::CompleteTypewriter()
{
	// 再生中に打鍵音の設定を切り替えられてもVoiceが残らないよう、設定に関係なく止める。
	if (mIsTyping)
	{
		SoundManager::GetInstance().StopSE(SELabel::TypeWrite, mOwner);
	}
	mIsTyping = false;
	mVisibleByteCount = 0;
	mTypewriterTimer = 0.0f;
	mTextDirty = true;
}

std::string UIText::GetDisplayedText() const
{
	return mIsTyping ? mText.substr(0, mVisibleByteCount) : mText;
}

void UIText::SetFontFamily(const std::string fontFamily)
{
	const std::wstring convertedFamily = UTF8ToUTF16(fontFamily);
	if (convertedFamily.empty() || mSettings.fontFamily == convertedFamily)
	{
		return;
	}

	mSettings.fontFamily = convertedFamily;
	mTextDirty = true;
}

void UIText::SetOpacity(float opacity)
{
	// 文字テクスチャは乗算済みアルファなので、RGBも同じ割合で弱めないと透明にならず光って見える。
	const float clampedOpacity = std::clamp(opacity, 0.0f, 1.0f);
	for (Vertex2D& vertex : mVertices)
	{
		vertex.color = DirectX::SimpleMath::Color(clampedOpacity, clampedOpacity, clampedOpacity, clampedOpacity);
	}
}

/**
 * @brief 複数行文字列の編集とフォント変更をテクスチャの再生成へ結び付ける
 */
void UIText::DebugComponent()
{
	const float previousFontSize = mSettings.fontSize;
	const bool previousCentered = mSettings.isCentered;
	Component::DebugComponent();
	// 文字の見た目に関わる設定の変更時だけテキストテクスチャを再生成する。
	if (previousFontSize != mSettings.fontSize || previousCentered != mSettings.isCentered) mTextDirty = true;

	std::array<char, 2048> textBuffer{};
	strncpy_s(textBuffer.data(), textBuffer.size(), mText.c_str(), _TRUNCATE);
	if (ImGui::InputTextMultiline(
		"Text", textBuffer.data(), textBuffer.size(), ImVec2(0.0f, 80.0f)))
	{
		SetText(textBuffer.data());
	}

	std::array<char, 256> fontFamilyBuffer{};
	const std::string fontFamily = UTF16ToUTF8(mSettings.fontFamily);
	strncpy_s(fontFamilyBuffer.data(), fontFamilyBuffer.size(), fontFamily.c_str(), _TRUNCATE);
	if (ImGui::InputText("フォント名", fontFamilyBuffer.data(), fontFamilyBuffer.size()))
	{
		SetFontFamily(fontFamilyBuffer.data());
	}

	const bool fontAvailable = TextRenderer::GetInstance().IsFontFamilyAvailable(mSettings.fontFamily);
	ImGui::Text("フォントの状態: %s", fontAvailable ? "読み込み済み" : "代わりのフォント");
}

/**
 * @brief 文字コード変換と、文字テクスチャを再生成する必要性を設定変更へ反映する
 * @param compJson 読込元のComponent設定
 */
void UIText::LoadComponent(const nlohmann::json& compJson)
{
	SetText(compJson.value("Text", mText));
	if (compJson.contains("FontFamily") && compJson["FontFamily"].is_string())
	{
		SetFontFamily(compJson["FontFamily"].get<std::string>());
	}
	const float previousFontSize = mSettings.fontSize;
	const bool previousCentered = mSettings.isCentered;
	Component::LoadComponent(compJson);
	if (previousFontSize != mSettings.fontSize || previousCentered != mSettings.isCentered) mTextDirty = true;
}

nlohmann::json UIText::SaveComponent()
{
	nlohmann::json compJson = Component::SaveComponent();
	compJson["Text"] = mText;
	compJson["FontFamily"] = UTF16ToUTF8(mSettings.fontFamily);
	return compJson;
}
