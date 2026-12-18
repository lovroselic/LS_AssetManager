/* MainWindow.h */
#pragma once

#include <Windows.h>

struct AppConfig;

[[nodiscard]] HWND CreateMainWindow(HINSTANCE instance, int showCommand, AppConfig& config);