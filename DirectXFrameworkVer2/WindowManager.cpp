#include "WindowManager.h"
#include "SceneManager.h"
#include "PlatformWindows.h"
#include <iostream>
#include "Scene.h"
#include "Debugger.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

 bool WindowManager::isOnec = false;

bool WindowManager::MakeWindow(WindowDesc windowDesc)
{
	//インスタンスハンドルを取得
	auto hInst = GetModuleHandle(nullptr);

	if (hInst == nullptr)
	{
		return false;
	}

	std::string className = std::string(windowDesc.title.begin(), windowDesc.title.end());


	//ウィンドウの設定
	WNDCLASSEX wc = {};

	
	wc.cbSize = sizeof(WNDCLASSEX);							//この構造体のサイズ
	wc.style = CS_HREDRAW | CS_VREDRAW;						//サイズ変更が起きたときに描画しなおし
	wc.lpfnWndProc = WndProc;								//ウィンドウに来るメッセージを処理する関数を指定
	wc.hIcon = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの大きいアイコン？を設定
	wc.hCursor = LoadCursor(hInst, IDC_ARROW);				//ウィンドウで使うカーソルを指定、アプリ独自カーソルを使うことも
	wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);	//ウィンドウの背景色を指定
	wc.lpszMenuName = nullptr;								//ウィンドウにメニューを持たせるかどうか
	wc.lpszClassName = className.c_str();					//ウィンドウクラスのナマエ
	wc.hIconSm = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの小さいアイコンを設定します

	
	// ウィンドウの登録
	if (!RegisterClassEx(&wc))
	{
		return false;
	}

	// インスタンスハンドル設定
	m_hInst = hInst;

	// ウィンドウのサイズを設定
	RECT rc = {};
	rc.right = static_cast<LONG>(windowDesc.width);
	rc.bottom = static_cast<LONG>(windowDesc.height);

	// ウィンドウサイズを調整
	auto style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
	AdjustWindowRect(&rc, style, FALSE);

	// ウィンドウを生成
	m_hWnd = CreateWindowEx
	(
		0,
		//        WS_EX_TOPMOST,
		className.c_str(),
		className.c_str(),
		style,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		rc.right - rc.left,
		rc.bottom - rc.top,
		nullptr,
		nullptr,
		m_hInst,
		this		//ここかえた
	);

	//SetWindowLongPtr(m_hWnd, GWLP_USERDATA, (LONG_PTR)this);	//ここ追加しt

	if (m_hWnd == nullptr)
	{
		return false;
	}

	// ウィンドウを表示
	ShowWindow(m_hWnd, SW_SHOWNORMAL);

	// ウィンドウを更新
	UpdateWindow(m_hWnd);

	// ウィンドウにフォーカスを設定
	SetFocus(m_hWnd);


	//描画初期化
	renderer.InitWIndow(windowDesc.width, windowDesc.height, m_hWnd);
	
	
	return true;
}

LRESULT CALLBACK WindowManager::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	//Imguiへの入力を検知
	if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
		return true;

	switch (uMsg)
	{
	case WM_DESTROY:// ウィンドウ破棄のメッセージ
		PostQuitMessage(0);// 「WM_QUIT」メッセージを送る　→　アプリ終了
		break;
	default:
		// 受け取ったメッセージに対してデフォルトの処理を実行、これがなかったらウィンドウ出てこない
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
		break;
	}
	return 0;
}



void WindowManager::Draw()
{
	renderer.DrawStart();
	Debugger::GetInstance().BeginFrame();

	SceneManager::GetInstance().GetCurrentScene()->Draw(&renderer);

	Debugger::GetInstance().EndFrame();
	renderer.DrawEnd();
}

void WindowManager::Update()
{
	SceneManager::GetInstance().GetCurrentScene()->Update(0.016f);

}

void WindowManager::UninitWindow()
{

	//しなくてもいける？？

	//// ウィンドウの登録を解除
	// if (m_hInst != nullptr)
	//{
	//	UnregisterClass(ClassName, m_hInst);
	//}

	//m_hInst = nullptr;
	//m_hWnd = nullptr;
	renderer.UninitWindow();
}
