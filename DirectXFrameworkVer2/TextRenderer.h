#pragma once

#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>

/**
 * @brief 文字描画で共通使用するDirect2D・DirectWriteの基盤
 *
 * 全UITextでFactory・Device・Contextを共有するシングルトン。
 * Renderer::InitDevice()で初期化し、UninitDevice()で解放する。
 * 現段階では描画基盤のみを管理し、フォントファイルや文字テクスチャは作成しない。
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
     * @note 別のデバイスで作り直す場合は、利用側のリソースを解放してShutdown()を先に呼ぶ。
     */
    HRESULT Initialize(ID3D11Device* device);

    // 利用側の文字描画リソースを解放した後、D3D11デバイスより先に呼ぶ。
    // 未初期化の状態や、複数回の呼び出しでも安全に終了できる。
    void Shutdown();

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
    // 未初期化時はnullptr。Shutdown()後に取得済みのポインターを使用しない。
    // 所有権は渡さないため、呼び出し側でRelease()しない。
    ID2D1DeviceContext* GetD2DContext() const
    {
        return mD2DContext.Get();
    }

private:
    // 外部からの生成・破棄を禁止し、GetInstance()経由で利用する。
    TextRenderer() = default;
    ~TextRenderer() = default;

    // ComPtrがCOMオブジェクトの参照を管理し、Reset()や破棄時に解放する。
    Microsoft::WRL::ComPtr<IDWriteFactory> mWriteFactory;     // フォント設定・文字配置情報の作成元
    Microsoft::WRL::ComPtr<ID2D1Factory1> mD2DFactory;         // Direct2D Deviceなどの作成元
    Microsoft::WRL::ComPtr<ID2D1Device> mD2DDevice;            // D3D11と接続した2D描画リソースの管理元
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> mD2DContext;    // 描画先や描画状態を保持し、2D描画命令を実行
};

