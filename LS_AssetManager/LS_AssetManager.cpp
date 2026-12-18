/* LS_AssetManager.cpp */


#include "framework.h"
#include <cstdlib>
#include "AppConfig.h"
#include "MainWindow.h"
#include "resource.h"

int APIENTRY wWinMain(
	_In_ HINSTANCE instance,
	_In_opt_ HINSTANCE previousInstance,
	_In_ LPWSTR commandLine,
	_In_ int showCommand) {
	UNREFERENCED_PARAMETER(previousInstance);
	UNREFERENCED_PARAMETER(commandLine);

	AppConfig config;

	if (!LoadAppConfig(config)) {
		MessageBoxW(nullptr, L"Could not read LSAM.cfg. Using default settings.", L"LS Asset Manager", MB_OK | MB_ICONWARNING);
	}

	const HWND mainWindow = CreateMainWindow(instance, showCommand, config);
	if (!mainWindow) {
		return EXIT_FAILURE;
	}

	const HACCEL accelerators = LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDC_LSASSETMANAGER));

	MSG message{};
	BOOL result;

	while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
		if (accelerators && TranslateAcceleratorW(mainWindow, accelerators, &message)) {
			continue;
		}

		TranslateMessage(&message);
		DispatchMessageW(&message);
	}

	return result == -1 ? EXIT_FAILURE : static_cast<int>(message.wParam);
}