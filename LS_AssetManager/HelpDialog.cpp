/* HelpDialog.cpp */
#include "framework.h"
#include "HelpDialog.h"
#include "resource.h"

namespace {
	INT_PTR CALLBACK Help(HWND dialog, UINT message, WPARAM wParam, LPARAM) {
		switch (message) {
		case WM_INITDIALOG:
		{
			const wchar_t* customText =
				L"firstrow\r\n"
				L"secondrow\r\n";
			SetDlgItemTextW(dialog, IDC_HELP, customText);
			return TRUE;
		}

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

void ShowHelpDialog(HINSTANCE instance, HWND owner) {
	DialogBoxW(instance, MAKEINTRESOURCEW(IDD_HELP), owner, Help);
}