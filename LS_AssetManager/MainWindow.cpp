#include "framework.h"
#include "MainWindow.h"
#include "AboutDialog.h"
#include "HelpDialog.h"
#include "AppInfo.h"
#include "resource.h"

namespace {
	void CloseMainWindow(HWND window) {
		const int choice = MessageBoxW(
			window,
			L"Really quit?",
			NAME,
			MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2
		);

		if (choice == IDYES) {
			DestroyWindow(window);
		}
	}

	LRESULT CALLBACK WndProc(
		HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
		switch (message) {
		case WM_COMMAND:
			switch (LOWORD(wParam)) {
			case IDM_ABOUT:
			{
				const auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
				ShowAboutDialog(instance, window);
				return 0;
			}
			case MENU_HELP:
			{
				const auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
				ShowHelpDialog(instance, window);
				return 0;
			}

			case IDM_EXIT:
				SendMessageW(window, WM_CLOSE, 0, 0);
				return 0;
			}
			break;

		case WM_PAINT:
		{
			PAINTSTRUCT paint{};
			BeginPaint(window, &paint);
			EndPaint(window, &paint);
			return 0;
		}

		case WM_CLOSE:
			CloseMainWindow(window);
			return 0;

		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}

		return DefWindowProcW(window, message, wParam, lParam);
	}
}

HWND CreateMainWindow(HINSTANCE instance, int showCommand) {
	wchar_t className[100]{};
	if (LoadStringW(instance, IDC_LSASSETMANAGER, className, 100) == 0) {
		return nullptr;
	}

	WNDCLASSEXW windowClass{};
	windowClass.cbSize = sizeof(windowClass);
	windowClass.style = CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = WndProc;
	windowClass.hInstance = instance;
	windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_LSASSETMANAGER));
	windowClass.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_SMALL));
	windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	windowClass.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
	windowClass.lpszMenuName = MAKEINTRESOURCEW(IDC_LSASSETMANAGER);
	windowClass.lpszClassName = className;

	if (!RegisterClassExW(&windowClass)) {
		return nullptr;
	}

	const HWND window = CreateWindowW(
		className,
		NAME,
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, 0,
		CW_USEDEFAULT, 0,
		nullptr, nullptr, instance, nullptr
	);

	if (!window) {
		return nullptr;
	}

	ShowWindow(window, showCommand);
	UpdateWindow(window);
	return window;
}