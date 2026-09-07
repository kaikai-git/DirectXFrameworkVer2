#include "WindowManager.h"
#include "SceneManager.h"
#include "PlatformWindows.h"
#include <iostream>
#include "Scene.h"
#include "Debugger.h"
#include "InputSystem.h"
#include <algorithm>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

 bool WindowManager::isOnec = false;
 std::vector<WindowManager*> WindowManager::sWindows;

bool WindowManager::MakeWindow(WindowDesc _windowDesc)
{
	windowDesc = _windowDesc;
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

	if (std::find(sWindows.begin(), sWindows.end(), this) == sWindows.end())
	{
		sWindows.push_back(this);
	}
	
	
	return true;
}

//フォーカス中のウィンドウを取得して、sWindowsの中から一致するものを探す
WindowManager* WindowManager::GetFocusedWindow()
{
	const HWND foregroundWindow = ::GetForegroundWindow();
	for (WindowManager* window : sWindows)
	{
		if (window && window->GetWindowHandle() == foregroundWindow)
		{
			return window;
		}
	}

	return nullptr;
}

LRESULT CALLBACK WindowManager::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	//具体的な入力デバイスへ直接依存せず、入力システムへメッセージを渡す
	if (InputSystem* inputSystem = InputSystem::GetCurrent())
	{
		inputSystem->ProcessWindowMessage(hWnd, uMsg, wParam, lParam);
	}

	//座標の基準が一致するよう、操作中のウィンドウから届いたメッセージだけをImGuiへ渡す
	if (Debugger::GetInstance().IsActiveWindow(hWnd) &&
		ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
		return true;

	switch (uMsg)
	{
	case WM_CLOSE:
		//閉じるボタンでは、まず対象のWin32ウィンドウを正式に破棄する。
		DestroyWindow(hWnd);
		return 0;

	case WM_DESTROY:// ウィンドウ破棄のメッセージ
		PostQuitMessage(0);// 「WM_QUIT」メッセージを送る　→　アプリ終了
		return 0;
	default:
		// 受け取ったメッセージに対してデフォルトの処理を実行、これがなかったらウィンドウ出てこない
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
		break;
	}
	return 0;
}


void WindowManager::UninitWindow()
{
	sWindows.erase(
		std::remove(sWindows.begin(), sWindows.end(), this),
		sWindows.end());

	//ウィンドウ固有のDirectXリソースを先に解放する。
	renderer.UninitWindow();
	mTargetCamera = nullptr;

	//閉じるボタンで既に破棄済みの場合は、再度DestroyWindowしない。
	if (m_hWnd && IsWindow(m_hWnd))
	{
		DestroyWindow(m_hWnd);
	}

	m_hWnd = nullptr;
	m_hInst = nullptr;
}
