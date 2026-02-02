#include "WindowManager.h"
#include "PlatformWindows.h"
#include <iostream>
//
//HINSTANCE  WindowManager::m_hInst;   // インスタンスハンドル
//HWND       WindowManager::m_hWnd;		// ウィンドウハンドル
 bool WindowManager::isOnec = false;

bool WindowManager::MakeWindow(WindowDesc windowDesc)
{
	//インスタンスハンドルを取得
	auto hInst = GetModuleHandle(nullptr);

	if (hInst == nullptr)
	{
		return false;
	}

	std::wstring className = std::wstring(windowDesc.title.begin(), windowDesc.title.end());


	//ウィンドウの設定
	WNDCLASSEX wc = {};

	if (isOnec)
	{
		wc.cbSize = sizeof(WNDCLASSEX);							//この構造体のサイズ
		wc.style = CS_HREDRAW | CS_VREDRAW;						//サイズ変更が起きたときに描画しなおし
		wc.lpfnWndProc = WndProc;								//ウィンドウに来るメッセージを処理する関数を指定
		wc.hIcon = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの大きいアイコン？を設定
		wc.hCursor = LoadCursor(hInst, IDC_ARROW);				//ウィンドウで使うカーソルを指定、アプリ独自カーソルを使うことも
		wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);	//ウィンドウの背景色を指定
		wc.lpszMenuName = nullptr;								//ウィンドウにメニューを持たせるかどうか
		wc.lpszClassName = className.c_str();		//ウィンドウクラスのナマエ
		wc.hIconSm = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの小さいアイコンを設定します

	}
	else
	{
		wc.cbSize = sizeof(WNDCLASSEX);							//この構造体のサイズ
		wc.style = CS_HREDRAW | CS_VREDRAW;						//サイズ変更が起きたときに描画しなおし
		wc.lpfnWndProc = WndProc2;								//ウィンドウに来るメッセージを処理する関数を指定
		wc.hIcon = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの大きいアイコン？を設定
		wc.hCursor = LoadCursor(hInst, IDC_ARROW);				//ウィンドウで使うカーソルを指定、アプリ独自カーソルを使うことも
		wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);	//ウィンドウの背景色を指定
		wc.lpszMenuName = nullptr;								//ウィンドウにメニューを持たせるかどうか
		wc.lpszClassName = className.c_str();		//ウィンドウクラスのナマエ
		wc.hIconSm = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの小さいアイコンを設定します
		isOnec = true;
	}
	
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

	SetWindowLongPtr(m_hWnd, GWLP_USERDATA, (LONG_PTR)this);	//ここ追加しt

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

	return true;
}

LRESULT CALLBACK WindowManager::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	//自分自身のインスタンスを取得できるらしい
	WindowManager* pThis = (WindowManager*)GetWindowLongPtr(hWnd, GWLP_USERDATA);

	switch (uMsg)
	{

	default:
		// 受け取ったメッセージに対してデフォルトの処理を実行、これがなかったらウィンドウ出てこない
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
		break;
	}
	return 0;
}


LRESULT CALLBACK WindowManager::WndProc2(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	//自分自身のインスタンスを取得できるらしい
	WindowManager* pThis = (WindowManager*)GetWindowLongPtr(hWnd, GWLP_USERDATA);

	switch (uMsg)
	{

	default:
		// 受け取ったメッセージに対してデフォルトの処理を実行、これがなかったらウィンドウ出てこない
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
		break;
	}
	return 0;
}