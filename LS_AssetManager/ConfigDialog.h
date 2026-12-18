/* ConfigDialog.h */
#pragma once

#include <Windows.h>

struct AppConfig;
void ShowConfigDialog(HINSTANCE instance, HWND owner, AppConfig& config);