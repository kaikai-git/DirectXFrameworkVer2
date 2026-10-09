#include "WindowManager.h"
#include "SceneManager.h"
#include "PlatformWindows.h"
#include <iostream>
#include "Scene.h"
#include "Debugger.h"
#include "InputSystem.h"
#include <algorithm>
#include <cmath>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

 bool WindowManager::isOnec = false;
 std::vector<WindowManager*> WindowManager::sWindows;

/**
 * @brief 作業領域に収まるクライアントサイズと外寸を求めてウィンドウを生成する
 * @param _windowDesc 希望するクライアントサイズとウィンドウ設定
 * @return ウィンドウを生成できた場合はtrue
 */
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

	//現在のマウスのスクリーン座標を取得
	POINT cursorPosition{};
	GetCursorPos(&cursorPosition);

	//カーソルがある位置から、対応するモニターを取得
	MONITORINFO monitorInfo{ sizeof(MONITORINFO) };
	const HMONITOR monitor = MonitorFromPoint(cursorPosition, MONITOR_DEFAULTTOPRIMARY);
	RECT workArea{};
	if (monitor && GetMonitorInfo(monitor, &monitorInfo))
	{
		workArea = monitorInfo.rcWork;
	}
	else if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0))
	{
		return false;
	}

	const int workWidth = workArea.right - workArea.left;
	const int workHeight = workArea.bottom - workArea.top;
	if (workWidth <= 0 || workHeight <= 0)
	{
		return false;
	}

	const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
	constexpr DWORD extendedStyle = 0;
	const int monitorCenterX = workArea.left + workWidth / 2;
	const int monitorCenterY = workArea.top + workHeight / 2;

	// DPIはウィンドウ作成後に確定するため、対象モニターの中央に非表示で仮作成する。
	m_hWnd = CreateWindowEx
	(
		extendedStyle,
		//        WS_EX_TOPMOST,
		className.c_str(),
		className.c_str(),
		style,
		monitorCenterX,
		monitorCenterY,
		1,
		1,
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

	const UINT windowDpi = GetDpiForWindow(m_hWnd);
	const UINT dpi = windowDpi != 0 ? windowDpi : USER_DEFAULT_SCREEN_DPI;
	RECT unitClient{ 0, 0, 1, 1 };
	if (!AdjustWindowRectExForDpi(&unitClient, style, FALSE, extendedStyle, dpi))
	{
		// DPI別の枠計算が失敗した場合も、同じスタイルの枠寸法は取得する。
		unitClient = { 0, 0, 1, 1 };
		AdjustWindowRectEx(&unitClient, style, FALSE, extendedStyle);
	}
	const int frameWidth = unitClient.right - unitClient.left - 1;
	const int frameHeight = unitClient.bottom - unitClient.top - 1;
	const int margin = MulDiv(48, dpi, USER_DEFAULT_SCREEN_DPI);
	const int maxClientWidth = (std::max)(1, workWidth - 2 * margin - frameWidth);
	const int maxClientHeight = (std::max)(1, workHeight - 2 * margin - frameHeight);
	const uint32_t requestedWidth = (std::max)(1u, windowDesc.width);
	const uint32_t requestedHeight = (std::max)(1u, windowDesc.height);

	// 幅と高さを同率で縮め、1920x1080等の希望サイズより小さい画面でも縦横比を保つ。
	const double scale = (std::min)({
		1.0,
		static_cast<double>(maxClientWidth) / requestedWidth,
		static_cast<double>(maxClientHeight) / requestedHeight
	});
	const int clientWidth = (std::max)(1, static_cast<int>(std::floor(requestedWidth * scale)));
	const int clientHeight = (std::max)(1, static_cast<int>(std::floor(requestedHeight * scale)));
	RECT windowRect{ 0, 0, clientWidth, clientHeight };
	if (!AdjustWindowRectExForDpi(&windowRect, style, FALSE, extendedStyle, dpi))
	{
		windowRect = { 0, 0, clientWidth, clientHeight };
		AdjustWindowRectEx(&windowRect, style, FALSE, extendedStyle);
	}
	const int outerWidth = windowRect.right - windowRect.left;
	const int outerHeight = windowRect.bottom - windowRect.top;
	// SceneViewを少しずらし、先に作ったGameViewのタイトルバーを操作できるようにする。
	const int offset = windowDesc.windowType == WindowType::Scene ? margin : 0;
	const int windowX = std::clamp(workArea.left + (workWidth - outerWidth) / 2 + offset,
		workArea.left, (std::max)(workArea.left, workArea.right - outerWidth));
	const int windowY = std::clamp(workArea.top + (workHeight - outerHeight) / 2 + offset,
		workArea.top, (std::max)(workArea.top, workArea.bottom - outerHeight));
	if (!SetWindowPos(m_hWnd, nullptr, windowX, windowY, outerWidth, outerHeight,
		SWP_NOZORDER | SWP_NOACTIVATE))
	{
		return false;
	}

	// 実際のクライアント寸法を描画先へ渡し、SwapChainとViewportの大きさを一致させる。
	RECT actualClient{};
	if (!GetClientRect(m_hWnd, &actualClient) || actualClient.right <= 0 || actualClient.bottom <= 0)
	{
		return false;
	}
	windowDesc.width = static_cast<uint32_t>(actualClient.right);
	windowDesc.height = static_cast<uint32_t>(actualClient.bottom);

	// ウィンドウを表示
	ShowWindow(m_hWnd, SW_SHOWNORMAL);

	// ウィンドウを更新
	UpdateWindow(m_hWnd);

	// ウィンドウにフォーカスを設定
	SetFocus(m_hWnd);

	//描画初期化
	if (FAILED(renderer.InitWIndow(windowDesc.width, windowDesc.height, m_hWnd)))
	{
		return false;
	}
	mRendererReady = true;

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

/**
 * @brief ウィンドウの入力とサイズ通知を対象インスタンスへ振り分ける
 * @param hWnd 通知元ウィンドウ
 * @param uMsg Win32メッセージ
 * @param wParam メッセージ固有の値
 * @param lParam メッセージ固有の値
 * @return 各メッセージに応じたWin32処理結果
 */
LRESULT CALLBACK WindowManager::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (uMsg == WM_NCCREATE)
	{
		// 生成直後から各メッセージを正しいWindowManagerへ届けるため、作成引数を結び付ける。
		auto* create = reinterpret_cast<CREATESTRUCT*>(lParam);
		SetWindowLongPtr(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
	}

	auto* window = reinterpret_cast<WindowManager*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));

	//具体的な入力デバイスへ直接依存せず、入力システムへメッセージを渡す
	if (InputSystem* inputSystem = InputSystem::GetCurrent())
	{
		inputSystem->ProcessWindowMessage(hWnd, uMsg, wParam, lParam);
	}

	// ImGuiが入力を受け取る場合も、キーを受け取ったウィンドウ自身の表示切り替えを優先する。
	if (window &&
		!(lParam & (static_cast<LPARAM>(1) << 30)) &&
		((uMsg == WM_KEYDOWN && wParam == VK_F11) ||
			(uMsg == WM_SYSKEYDOWN && wParam == VK_RETURN && (lParam & (static_cast<LPARAM>(1) << 29)))))
	{
		window->SetFullscreen(!window->IsFullscreen());
		return 0;
	}

	// 生成中と最小化中は有効な描画寸法を持たないため、再生成を待つ。
	if (uMsg == WM_SIZE && window && window->mRendererReady && wParam != SIZE_MINIMIZED)
	{
		RECT clientRect{};
		if (GetClientRect(hWnd, &clientRect) && clientRect.right > 0 && clientRect.bottom > 0)
		{
			// Win32の実クライアント寸法を唯一の描画サイズとして使う。
			if (SUCCEEDED(window->renderer.ResizeWindow(clientRect.right, clientRect.bottom)))
			{
				window->windowDesc.width = static_cast<uint32_t>(clientRect.right);
				window->windowDesc.height = static_cast<uint32_t>(clientRect.bottom);
			}
		}
		// ImGuiの複数Viewportにもサイズ通知が必要なので、後続のメッセージ処理へ渡す。
	}

	// SceneViewをホストに固定し、GameViewの入力がImGuiへ混入しないようにする。
	if (Debugger::GetInstance().IsHostWindow(hWnd) &&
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

/**
 * @brief 表示中のモニター全体へ枠なしで広げ、解除時は元の外寸と位置へ戻す
 * @param fullscreen 枠なしフルスクリーンにする場合はtrue
 */
void WindowManager::SetFullscreen(bool fullscreen)
{
	if (!m_hWnd || !mRendererReady || mFullscreen == fullscreen)
	{
		return;
	}

	if (fullscreen)
	{
		MONITORINFO monitorInfo{ sizeof(MONITORINFO) };
		if (!GetMonitorInfo(MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo) ||
			!GetWindowRect(m_hWnd, &mWindowedRect))
		{
			return;
		}

		mWindowedStyle = static_cast<DWORD>(GetWindowLongPtr(m_hWnd, GWL_STYLE));
		// 排他モードへ切り替えず、現在のモニターの画面全体を通常のWin32ウィンドウで覆う。
		SetWindowLongPtr(m_hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
		const RECT& monitorRect = monitorInfo.rcMonitor;
		if (!SetWindowPos(m_hWnd, nullptr, monitorRect.left, monitorRect.top,
			monitorRect.right - monitorRect.left, monitorRect.bottom - monitorRect.top,
			SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED))
		{
			SetWindowLongPtr(m_hWnd, GWL_STYLE, mWindowedStyle);
			return;
		}
	}
	else
	{
		SetWindowLongPtr(m_hWnd, GWL_STYLE, mWindowedStyle);
		if (!SetWindowPos(m_hWnd, nullptr, mWindowedRect.left, mWindowedRect.top,
			mWindowedRect.right - mWindowedRect.left,
			mWindowedRect.bottom - mWindowedRect.top,
			SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED))
		{
			SetWindowLongPtr(m_hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
			return;
		}
	}

	mFullscreen = fullscreen;
}


/**
 * @brief サイズ通知を止め、描画リソースを解放してからウィンドウを破棄する
 */
void WindowManager::UninitWindow()
{
	mRendererReady = false;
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
