#include "framework.h"

#include "AboutDialog.h"
#include "AppInfo.h"
#include "resource.h"

namespace {
    INT_PTR CALLBACK About(
        HWND dialog, UINT message, WPARAM wParam, LPARAM) {
        switch (message) {
        case WM_INITDIALOG:
            SetDlgItemTextW(dialog, ABOUT_VERSION, VERSION);
            return TRUE;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
            case IDOK:
            case IDCANCEL:
                EndDialog(dialog, LOWORD(wParam));
                return TRUE;
            }
            break;
        }

        return FALSE;
    }
}

void ShowAboutDialog(HINSTANCE instance, HWND owner) {
    DialogBoxW(instance, MAKEINTRESOURCEW(IDD_ABOUTBOX), owner, About);
}