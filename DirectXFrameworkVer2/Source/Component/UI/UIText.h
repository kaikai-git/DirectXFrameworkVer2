#pragma once
#include "Component.h"
#include "System/Render/Text/TextRenderer.h"
#include "VertexTypes.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <SimpleMath.h>
#include <vector>
//UI用のテキストを表示する
class RectTransform;
class UIText : public Component
{
	DECLARE_COMPONENT(UIText)


private:
	std::vector<Vertex2D> mVertices;
	std::vector<unsigned short> mIndices;

	// Imageと同じUI用の四角形を使い、文字テクスチャを表示する。
	VertexBuffer<Vertex2D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	Shader mShader;

	std::string mText = "Text";	//表示するテキスト

	TextTexture mTextTexture;
	TextRenderSettings mSettings;

	UINT mTextureWidth = 0;
	UINT mTextureHeight = 0;

	bool mTextDirty = true;
	// 原文と表示範囲を分け、文字送り中の取得・保存でも全文を失わないようにする。
	size_t mVisibleByteCount = 0;		//表示済みの範囲（UTF-8のバイト数）
	float mTypewriterTimer = 0.0f;		//次の文字を出すまでにたまった時間（秒）
	float mCharacterInterval = 0.06f;	//1文字を出すごとの待ち時間（秒）。StartTypewriterで上書きする
	bool mIsTyping = false;				//文字送りの再生中か。falseの間は全文を表示する
	bool mTypewriterSoundEnabled = true;	//文字送りの間に打鍵音を鳴らすか。無音で出したい文章ではfalseにする

public:

	UIText(GameObject* owner, int updateOrder = 100);
	/** @brief 文章の表示先を破棄した後に打鍵音だけが残らないよう停止する */
	~UIText() override;

	void UpdateRuntime(float deltaTime) override;
	void DrawUI(Renderer* renderer) override;
	/**
	 * @brief 原文を変更し、再生中の文字送りを終了して全文表示へ戻す
	 * @param text 表示する全文（UTF-8）。同じ文章の再設定では再生状態を維持する
	 */
	void SetText(const std::string text);
	const std::string& GetText() const { return mText; }
	/**
	 * @brief 設定済みの全文を保持したまま、先頭から文字送りを開始する
	 *
	 * 打鍵音が有効なら、文字送りが終わるまでループ再生する。
	 * @param characterInterval 1文字ごとの待ち時間（秒）。0以下または非有限値なら即座に全文表示する
	 */
	void StartTypewriter(float characterInterval = 0.06f);
	/** @brief 文字送りと打鍵音を終了し、残りの文章を即座に全文表示する */
	void CompleteTypewriter();
	bool IsTyping() const { return mIsTyping; }
	/**
	 * @brief 原文を変更せず、文字送りの現在の表示範囲を取得する
	 * @return 現在描画する文字列（UTF-8）。GetTextは再生中も全文を返す
	 */
	std::string GetDisplayedText() const;
	void SetFontFamily(const std::string fontFamily);
	/**
	 * @brief 文字テクスチャを作り直さずに文字全体の不透明度を変える
	 * @param opacity 不透明度（0～1）
	 */
	void SetOpacity(float opacity);
	float GetOpacity() const { return mVertices[0].color.w; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

