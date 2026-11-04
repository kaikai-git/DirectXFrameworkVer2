#pragma once

#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string>
#include <vector>

/** @brief 文字テクスチャを生成するための設定 */
struct TextRenderSettings
{
    std::wstring fontFamily = L"DotGothic16"; // assets/Fontに同梱するフォントのファミリー名
    float fontSize = 32.0f;             // 96 DPIで描画するため、この段階ではピクセル相当
    D2D1_COLOR_F color{ 1.0f, 1.0f, 1.0f, 1.0f }; // 各成分は0～1、RGBは乗算前の色
    bool isCentered = false;           // 文字列の配置先をテクスチャの中央にするか。falseは左上揃え
};

/**
 * @brief UITextが保持する文字描画結果
 * SRVがテクスチャの参照を保持する。描画時はONE / INV_SRC_ALPHAで合成する。
 * 利用側でキャッシュし、文字や設定が変わったときだけ再生成する。
 */
struct TextTexture
{
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView;
    UINT width = 0;
    UINT height = 0;
};

/**
 * @brief 文字描画で共通使用するDirect2D・DirectWriteの基盤
 *
 * 全UITextでFactory・Device・Contextを共有するシングルトン。
 * Renderer::InitDevice()で初期化し、UninitDevice()で解放する。
 * assets/Font内のTTF/OTFをプロセス内フォントとして登録し、
 * 文字列から透明背景のテクスチャを生成する。
 * Direct2Dの操作は、初期化・描画・終了を行う同じスレッドから順番に実行する。
 */
class TextRenderer
{

public:
    // アプリ全体で共有する唯一のインスタンスを取得する。
    static TextRenderer& GetInstance()
    {
        static TextRenderer instance;
        return instance;
    }

    // 描画基盤のインスタンスがコピーによって増えないようにする。
    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;

    /**
     * @brief 作成済みのD3D11デバイスに接続して文字描画基盤を初期化する
     * @param device BGRA_SUPPORTを指定して作成したD3D11デバイス
     * @return 初期化成功はS_OK、初期化済みはS_FALSE、失敗時はエラーのHRESULT
     * @note 別のデバイスで作り直す場合は、利用側のリソースを解放してUninit()を先に呼ぶ。
     */
    HRESULT Init(ID3D11Device* device);

    /**
     * @brief UTF-16の文字列を透明なBGRAテクスチャへ描画する
     * @param text 表示する文字列。空文字列なら全面透明のテクスチャになる。
     * @param width テクスチャの横幅（ピクセル、1以上）
     * @param height テクスチャの高さ（ピクセル、1以上）
     * @param output 成功時に置き換える描画結果。失敗時は以前の結果を保持する。
     * @param settings フォントと色の設定。既定は左上揃えで折り返し、領域外はクリップする。
     * @return 成功時はS_OK、未初期化ならE_UNEXPECTED、引数不正ならE_INVALIDARG
     * @note 描画スレッドから、Direct2DのBeginDraw～EndDrawの外で呼ぶ。
     *       毎回新しいテクスチャを作るため、毎フレームの呼び出しは不要。
     */
    HRESULT CreateTextTexture(
        const std::wstring& text,
        UINT width,
        UINT height,
        TextTexture& output,
        const TextRenderSettings& settings = TextRenderSettings{});

    // 利用側の文字描画リソースを解放した後、D3D11デバイスより先に呼ぶ。
    // 未初期化の状態や、複数回の呼び出しでも安全に終了できる。
    void Uninit();

    // 最後に保持するContextの有無で、初期化がすべて成功したかを判定する。
    bool IsInitialized() const
    {
        return mD2DContext.Get() != nullptr;
    }

    // フォント設定や文字配置情報を作るためのFactoryを取得する。
    // 未初期化時はnullptr。所有権は渡さないため、呼び出し側でRelease()しない。
    IDWriteFactory* GetWriteFactory() const
    {
        return mWriteFactory.Get();
    }

    // 描画先の設定やDrawTextLayoutなどの描画命令に使うContextを取得する。
    // 未初期化時はnullptr。Uninit()後に取得済みのポインターを使用しない。
    // 所有権は渡さないため、呼び出し側でRelease()しない。
    ID2D1DeviceContext* GetD2DContext() const
    {
        return mD2DContext.Get();
    }

    /**
     * @brief 指定したファミリー名が、登録済みのDirectWriteコレクションに存在するか確認する
     * @param fontFamily TTF/OTFのnameテーブルに定義されたファミリー名
     * @return 存在すればtrue。未初期化、空文字列、未登録の場合はfalse
     */
    bool IsFontFamilyAvailable(const std::wstring& fontFamily) const;

private:
    // assets/Font内のフォントをプロセス内へ登録する（失敗時はシステムフォントへフォールバック）。
    void RegisterAssetFonts();

    // RegisterAssetFonts()で登録したファイルを解除する。
    void UnregisterAssetFonts();

    // 外部からの生成・破棄を禁止し、GetInstance()経由で利用する。
    TextRenderer() = default;
    ~TextRenderer() = default;

    // ComPtrがCOMオブジェクトの参照を管理し、Reset()や破棄時に解放する。
    Microsoft::WRL::ComPtr<ID3D11Device> mD3DDevice;           // 文字用テクスチャ・SRVの作成元
    Microsoft::WRL::ComPtr<IDWriteFactory> mWriteFactory;     // フォント設定・文字配置情報の作成元
    Microsoft::WRL::ComPtr<IDWriteFontCollection> mFontCollection; // 登録済みアセットを含むフォント一覧
    Microsoft::WRL::ComPtr<ID2D1Factory1> mD2DFactory;         // Direct2D Deviceなどの作成元
    Microsoft::WRL::ComPtr<ID2D1Device> mD2DDevice;            // D3D11と接続した2D描画リソースの管理元
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> mD2DContext;    // 描画先や描画状態を保持し、2D描画命令を実行

    // AddFontResourceExWで登録したフォントのパス（Uninit時に解除する）。
    std::vector<std::wstring> mRegisteredFontFiles;
};

