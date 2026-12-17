/*
* TODO:
*
*/

#include "framework.h"
#include <cstdlib>
#include "MainWindow.h"
#include "resource.h"

int APIENTRY wWinMain(
	_In_ HINSTANCE instance,
	_In_opt_ HINSTANCE previousInstance,
	_In_ LPWSTR commandLine,
	_In_ int showCommand) {
	UNREFERENCED_PARAMETER(previousInstance);
	UNREFERENCED_PARAMETER(commandLine);

	const HWND mainWindow = CreateMainWindow(instance, showCommand);
	if (!mainWindow) {
		return EXIT_FAILURE;
	}

	const HACCEL accelerators = LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDC_LSASSETMANAGER));

	MSG message{};
	BOOL result;

	while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
		if (accelerators &&
			TranslateAcceleratorW(mainWindow, accelerators, &message)) {
			continue;
		}

		TranslateMessage(&message);
		DispatchMessageW(&message);
	}

	if (result == -1) {
		return EXIT_FAILURE;
	}

	return static_cast<int>(message.wParam);
}