/* ConfigDialog.cpp */
#include "framework.h"
#include "ConfigDialog.h"
#include "AppConfig.h"
#include "resource.h"

#include <objbase.h>
#include <ShObjIdl.h>
#include <wrl/client.h>
#include <string>
#include <utility>

#pragma comment(lib, "Ole32.lib")

namespace {
	void BrowseForPath(HWND dialog, int pathControlId, bool pickFolder) {
		Microsoft::WRL::ComPtr<IFileOpenDialog> picker;
		if (FAILED(CoCreateInstance(
			__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(picker.GetAddressOf())))) {
			return;
		}

		FILEOPENDIALOGOPTIONS options{};
		if (FAILED(picker->GetOptions(&options))) {
			return;
		}

		options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST;
		options |= pickFolder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST;

		if (FAILED(picker->SetOptions(options))) {
			return;
		}

		if (!pickFolder) {
			const COMDLG_FILTERSPEC jsFiles[] = {
				{ L"JavaScript files", L"*.js" }
			};

			if (FAILED(picker->SetFileTypes(1, jsFiles))) {
				return;
			}
		}

		if (FAILED(picker->Show(dialog))) {
			return;
		}

		Microsoft::WRL::ComPtr<IShellItem> selection;
		if (FAILED(picker->GetResult(selection.GetAddressOf()))) {
			return;
		}

		PWSTR path = nullptr;
		if (SUCCEEDED(selection->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
			SetDlgItemTextW(dialog, pathControlId, path);
			CoTaskMemFree(path);
		}
	}

	std::filesystem::path ReadPathField(HWND dialog, int controlId) {
		const HWND edit = GetDlgItem(dialog, controlId);
		std::wstring text(GetWindowTextLengthW(edit) + 1, L'\0');

		const int copied = GetWindowTextW(edit, text.data(), static_cast<int>(text.size()));

		text.resize(copied);
		return std::filesystem::path(text);
	}

	INT_PTR CALLBACK Config(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
		switch (message) {
			case WM_INITDIALOG:
				{
					auto* config = reinterpret_cast<AppConfig*>(lParam);
					SetWindowLongPtrW(dialog, DWLP_USER, reinterpret_cast<LONG_PTR>(config));

					SetDlgItemTextW(dialog, IDC_ASSET_DIRECTORY, config->assetDirectory.c_str());
					SetDlgItemTextW(dialog, IDC_ASSET_FILE, config->assetFile.c_str());
					SetDlgItemTextW(dialog, IDC_MONSTER_FILE, config->monsterFile.c_str());
					SetDlgItemTextW(dialog, IDC_MAP_FILE, config->mapFile.c_str());

					CheckDlgButton(dialog, IDC_DELETE_FILES, config->deleteFiles ? BST_CHECKED : BST_UNCHECKED);
					return TRUE;
				}

			case WM_COMMAND:
				switch (LOWORD(wParam)) {
					case IDC_BROWSE_ASSET_DIRECTORY:
						BrowseForPath(dialog, IDC_ASSET_DIRECTORY, true);
						return TRUE;

					case IDC_BROWSE_ASSET_FILE:
						BrowseForPath(dialog, IDC_ASSET_FILE, false);
						return TRUE;

					case IDC_BROWSE_MONSTER_FILE:
						BrowseForPath(dialog, IDC_MONSTER_FILE, false);
						return TRUE;

					case IDC_BROWSE_MAP_FILE:
						BrowseForPath(dialog, IDC_MAP_FILE, false);
						return TRUE;

					case IDOK:
						{
							auto* config = reinterpret_cast<AppConfig*>(GetWindowLongPtrW(dialog, DWLP_USER));
							AppConfig edited;
							edited.assetDirectory = ReadPathField(dialog, IDC_ASSET_DIRECTORY);
							edited.assetFile = ReadPathField(dialog, IDC_ASSET_FILE);
							edited.monsterFile = ReadPathField(dialog, IDC_MONSTER_FILE);
							edited.mapFile = ReadPathField(dialog, IDC_MAP_FILE);
							edited.deleteFiles = IsDlgButtonChecked(dialog, IDC_DELETE_FILES) == BST_CHECKED;

							if (!SaveAppConfig(edited)) {
								MessageBoxW(dialog, L"Could not save LSAM.cfg.", L"Config", MB_OK | MB_ICONERROR);
								return TRUE;
							}

							*config = std::move(edited);
							EndDialog(dialog, IDOK);
							return TRUE;
						}

					case IDCANCEL:
						EndDialog(dialog, IDCANCEL);
						return TRUE;
				}
				break;
		}

		return FALSE;
	}
}

void ShowConfigDialog(HINSTANCE instance, HWND owner, AppConfig& config) {
	const HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

	if (FAILED(result)) {
		MessageBoxW(owner, L"Could not initialize the file and folder pickers.",
			L"Config", MB_OK | MB_ICONERROR);
		return;
	}

	DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_CONFIG), owner, Config, reinterpret_cast<LPARAM>(&config));
	CoUninitialize();
}