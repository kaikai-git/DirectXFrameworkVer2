#include <iostream>
#include <Windows.h>
#include    "Application.h"
#include "imgui_impl_win32.h"

int main()
{
	// /utf-8でビルドしているため、ログの日本語はUTF-8のバイト列で出力される。
	// コンソールの既定のCP932のまま表示すると文字化けするため、コンソールの出力もUTF-8として解釈させる。
	SetConsoleOutputCP(CP_UTF8);

	ImGui_ImplWin32_EnableDpiAwareness();	//描画座標とマウス座標を一致させる。Windowを作成する前に呼ぶ必要がある。これを呼ばないと、DPIスケーリングが有効な環境でウィンドウが小さく表示される。
	//メモリリーク検出機能デバッグモードの時のみ有効
#if defined(DEBUG) || defined(_DEBUG)
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif//defined(DEBUG) || defined(_DEBUG)

	//FreeConsole();

	// アプリケーション実行
	Application app;
	app.Run();

	return 0;
}