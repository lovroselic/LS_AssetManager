/* DeleteUnused.cpp */
#include "framework.h"
#include "DeleteUnused.h"
#include "AppConfig.h"
#include "resource.h"

#include <objbase.h>
#include <shellapi.h>
#include <ShObjIdl.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <format>

#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Shell32.lib")

namespace {
	namespace fs = std::filesystem;
	using Microsoft::WRL::ComPtr;

	// Paths are relative to AppConfig::assetDirectory.
	// Only files directly inside each listed folder are scanned.
	const std::vector<fs::path> SUBDIRS = {
		L"Fonts",
		L"Objects",
		L"Sounds",
		L"Graphics/Textures/Wall",
		L"Graphics/Textures/ObjectTextures",
		L"Graphics/Textures/Panorama",
		L"Graphics/Textures/Sky",
		L"Graphics/Sprites/ActionMovables",
		L"Graphics/Sprites/EntityPictures",
		L"Graphics/Sprites/Items",
		L"Graphics/Sprites/Keys",
		L"Graphics/Sprites/Lairs",
		L"Graphics/Sprites/Lights",
		L"Graphics/Sprites/ObjDecals",
		L"Graphics/Sprites/PicDecals",
		L"Graphics/Sprites/Scrolls",
		L"Graphics/Sprites/Skills",
		L"Graphics/Sprites/Slides",
		L"Graphics/Sprites/Status",
		L"Graphics/Sprites/Triggers",
		L"Graphics/Sprites/UI",
		};

	constexpr std::array<std::wstring_view, 9> AssetExtensions = {
		 L".otf", L".obj", L".gltf", L".jpg", L".png", L".webp", L".mp3",
		};

	struct IgnoreCase {
		bool operator()(const std::wstring& left, const std::wstring& right) const {
			return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
			}
		};

	using Names = std::set<std::wstring, IgnoreCase>;

	struct ScanError {
		std::wstring message;
		};

	struct Candidate {
		fs::path path;
		std::uintmax_t bytes;
		fs::file_time_type modified;
		};

	// Reads the literal loader declarations used by assets_FearTheFear.js.
	// It rejects unsupported loader entries before any candidates are recycled.
	class ManifestReader {
		public:
		explicit ManifestReader(std::string_view source) : source_(source) {
			if (source_.starts_with("\xef\xbb\xbf")) {
				source_.remove_prefix(3);
				}
			}

		Names ReadNames() {
			struct Loader {
				std::string_view name;
				bool objectEntries;
				bool seen = false;
				};

			std::array loaders{
				Loader{"LoadFonts", true},
				Loader{"LoadObjects", false},
				Loader{"LoadModels", false},
				Loader{"LoadTextures", true},
				Loader{"LoadAudio", true},
				Loader{"LoadShaders", false},
				Loader{"LoadSprites", true},
				};

			Names names;
			for (Token token = Next(); token.kind != Kind::End; token = Next()) {
				if (token.kind != Kind::Word) {
					continue;
					}

				for (auto& loader : loaders) {
					if (token.text != loader.name) {
						continue;
						}
					if (loader.seen) {
						throw ScanError{ L"A loader occurs more than once in the asset manifest." };
						}
					loader.seen = true;
					Expect(Next(), "=");
					Expect(Next(), "[");
					ReadArray(names, loader.objectEntries);
					Expect(Next(), ";");
					break;
					}
				}

			for (const auto& loader : loaders) {
				if (!loader.seen) {
					throw ScanError{ L"The asset manifest is missing an expected loader array." };
					}
				}

			if (names.empty()) {
				throw ScanError{ L"The asset manifest contains no declared filenames." };
				}
			return names;
			}

		private:
		enum class Kind { End, Word, String, Symbol };

		struct Token {
			Kind kind;
			std::string_view text;
			};

		static bool IsWord(char value) {
			return std::isalnum(static_cast<unsigned char>(value))
				|| value == '_' || value == '$';
			}

		Token Next() {
			while (!source_.empty()) {
				if (std::isspace(static_cast<unsigned char>(source_.front()))) {
					source_.remove_prefix(1);
					} else if (source_.starts_with("//")) {
						const auto end = source_.find_first_of("\r\n");
						source_.remove_prefix(end == source_.npos ? source_.size() : end);
						} else if (source_.starts_with("/*")) {
							const auto end = source_.find("*/", 2);
							if (end == source_.npos) {
								throw ScanError{ L"The asset manifest contains an unterminated comment." };
								}
							source_.remove_prefix(end + 2);
							} else {
							break;
							}
				}

			if (source_.empty()) {
				return { Kind::End, {} };
				}

			const char first = source_.front();
			if (first == '"' || first == '\'') {
				const auto end = source_.find(first, 1);
				if (end == source_.npos ||
					source_.substr(1, end - 1).find_first_of("\\\r\n") != source_.npos) {
					throw ScanError{ L"The asset manifest contains an unsupported string literal." };
					}
				const auto value = source_.substr(1, end - 1);
				source_.remove_prefix(end + 1);
				return { Kind::String, value };
				}

			if (first == '`' || first == '/') {
				throw ScanError{ L"The asset manifest contains unsupported JavaScript syntax." };
				}

			if (IsWord(first)) {
				std::size_t length = 1;
				while (length < source_.size() && IsWord(source_[length])) {
					++length;
					}
				const auto word = source_.substr(0, length);
				source_.remove_prefix(length);
				return { Kind::Word, word };
				}

			const auto symbol = source_.substr(0, 1);
			source_.remove_prefix(1);
			return { Kind::Symbol, symbol };
			}

		static bool IsSymbol(Token token, std::string_view value) {
			return token.kind == Kind::Symbol && token.text == value;
			}

		static void Expect(Token token, std::string_view symbol) {
			if (!IsSymbol(token, symbol)) {
				throw ScanError{ L"A loader in the asset manifest has an unexpected format." };
				}
			}

		static void AddName(Names& names, Token token) {
			if (token.kind != Kind::String || token.text.empty()) {
				throw ScanError{ L"A loader entry must contain a literal asset filename." };
				}

			const auto slash = token.text.find_last_of('/');
			const auto filename = token.text.substr(
				slash == token.text.npos ? 0 : slash + 1);
			if (filename.empty()) {
				throw ScanError{ L"A loader entry contains a path without a filename." };
				}

			const std::u8string utf8(filename.begin(), filename.end());
			names.insert(fs::path(utf8).wstring());
			}

		void ReadObject(Names& names) {
			bool hasSource = false;
			Token key = Next();
			while (!IsSymbol(key, "}")) {
				if (key.kind != Kind::Word && key.kind != Kind::String) {
					throw ScanError{ L"An asset entry has an invalid property name." };
					}
				Expect(Next(), ":");
				const Token value = Next();
				if (key.text == "srcName") {
					AddName(names, value);
					hasSource = true;
					} else if (value.kind != Kind::String) {
						throw ScanError{ L"An asset entry contains an unsupported property value." };
						}

					const Token separator = Next();
					if (IsSymbol(separator, "}")) {
						break;
						}
					Expect(separator, ",");
					key = Next();
				}

			if (!hasSource) {
				throw ScanError{ L"An asset entry is missing its srcName." };
				}
			}

		void ReadArray(Names& names, bool objectEntries) {
			Token item = Next();
			while (!IsSymbol(item, "]")) {
				if (objectEntries) {
					Expect(item, "{");
					ReadObject(names);
					} else {
					AddName(names, item);
					}

				const Token separator = Next();
				if (IsSymbol(separator, "]")) {
					return;
					}
				Expect(separator, ",");
				item = Next();
				}
			}

		std::string_view source_;
		};

	Names ReadDeclaredNames(const fs::path& manifest) {
		std::ifstream input(manifest, std::ios::binary);
		if (!input) {
			throw ScanError{ L"Could not open the asset file:\r\n" + manifest.wstring() };
			}

		const std::string source{
			std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()
			};
		return ManifestReader(source).ReadNames();
		}

	bool IsPlainDirectory(fs::path directory) {
		for (;;) {
			const DWORD attributes = GetFileAttributesW(directory.c_str());
			if (attributes == INVALID_FILE_ATTRIBUTES ||
				!(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
				(attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
				return false;
				}

			const auto parent = directory.parent_path();
			if (parent == directory) {
				return true;
				}
			directory = parent;
			}
		}

	bool IsPlainFile(const fs::path& path) {
		const DWORD attributes = GetFileAttributesW(path.c_str());
		return attributes != INVALID_FILE_ATTRIBUTES &&
			!(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
		}

	bool IsAsset(const fs::path& path) {
		const auto extension = path.extension().wstring();
		for (const auto allowed : AssetExtensions) {
			if (CompareStringOrdinal(extension.c_str(), -1, allowed.data(), -1, TRUE)
				== CSTR_EQUAL) {
				return true;
				}
			}
		return false;
		}

	std::vector<Candidate> FindCandidates(const AppConfig& config) {
		if (config.assetDirectory.empty() || config.assetFile.empty()) {
			throw ScanError{ L"Choose the Main asset directory and Asset file in Config first." };
			}
		if (SUBDIRS.empty()) {
			throw ScanError{ L"Add the folders you want to scan to SUBDIRS in DeleteUnused.cpp." };
			}

		const fs::path root = fs::absolute(config.assetDirectory).lexically_normal();
		const auto declared = ReadDeclaredNames(config.assetFile);
		Names visited;
		std::vector<Candidate> candidates;

		for (const auto& subdir : SUBDIRS) {
			if (subdir.empty() || subdir.has_root_path()) {
				throw ScanError{ L"Each entry in SUBDIRS must be a nonempty relative path." };
				}
			for (const auto& part : subdir) {
				if (part == L"." || part == L"..") {
					throw ScanError{ L"Use named folders in SUBDIRS without . or .. segments." };
					}
				}

			const auto folder = (root / subdir).lexically_normal();
			if (folder == root || !IsPlainDirectory(folder)) {
				throw ScanError{ L"Could not safely scan this configured folder:\r\n"
								+ folder.wstring() };
				}

			for (const auto& entry : fs::directory_iterator(folder)) {
				const auto& path = entry.path();
				if (IsAsset(path) && IsPlainFile(path) &&
					!declared.contains(path.filename().wstring()) &&
					visited.insert(path.wstring()).second) {
					candidates.push_back({ path, entry.file_size(), entry.last_write_time() });
					}
				}
			}
		return candidates;
		}

	struct ComApartment {
		HRESULT result = CoInitializeEx(
			nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

		~ComApartment() {
			if (SUCCEEDED(result)) {
				CoUninitialize();
				}
			}
		};

	class RecycleResult final : public Microsoft::WRL::RuntimeClass<
		Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
		IFileOperationProgressSink> {
		public:
		bool recycled = false;

		STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT result, IShellItem* recycledItem) override {
			recycled = SUCCEEDED(result) && recycledItem != nullptr;
			return S_OK;
			}

		STDMETHODIMP StartOperations() override { return S_OK; }
		STDMETHODIMP FinishOperations(HRESULT) override { return S_OK; }
		STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
		STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
			return S_OK;
			}
		STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override {
			return S_OK;
			}
		STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
			return S_OK;
			}
		STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override {
			return S_OK;
			}
		STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
			return S_OK;
			}
		STDMETHODIMP PreDeleteItem(DWORD, IShellItem*) override { return S_OK; }
		STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
		STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override {
			return S_OK;
			}
		STDMETHODIMP UpdateProgress(UINT, UINT) override { return S_OK; }
		STDMETHODIMP ResetTimer() override { return S_OK; }
		STDMETHODIMP PauseTimer() override { return S_OK; }
		STDMETHODIMP ResumeTimer() override { return S_OK; }
		};

	bool RecycleFile(HWND owner, const Candidate& candidate) {
		std::error_code error;
		if (!IsPlainDirectory(candidate.path.parent_path()) ||
			!IsPlainFile(candidate.path) ||
			fs::last_write_time(candidate.path, error) != candidate.modified || error ||
			fs::file_size(candidate.path, error) != candidate.bytes || error) {
			return false;
			}

		ComPtr<IShellItem> item;
		if (FAILED(SHCreateItemFromParsingName(
			candidate.path.c_str(), nullptr, IID_PPV_ARGS(item.GetAddressOf())))) {
			return false;
			}

		ComPtr<IFileOperation> operation;
		if (FAILED(CoCreateInstance(__uuidof(FileOperation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(operation.GetAddressOf())))) {
			return false;
			}

		auto result = Microsoft::WRL::Make<RecycleResult>();
		if (!result) {
			return false;
			}

		const DWORD flags = FOFX_RECYCLEONDELETE | FOFX_ADDUNDORECORD | FOF_SILENT | FOF_NOERRORUI | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING;

		if (FAILED(operation->SetOwnerWindow(owner)) ||
			FAILED(operation->SetOperationFlags(flags)) ||
			FAILED(operation->DeleteItem(item.Get(), result.Get()))) {
			return false;
			}

		operation->PerformOperations();
		return result->recycled;
		}

	INT_PTR CALLBACK ResultsDialog(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
		switch (message) {
				case WM_INITDIALOG:
					SetDlgItemTextW(dialog, IDC_DELETE_UNUSED_REPORT,
						reinterpret_cast<const wchar_t*>(lParam));
					return TRUE;

				case WM_COMMAND:
					if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
						EndDialog(dialog, LOWORD(wParam));
						return TRUE;
						}
					break;
			}
		return FALSE;
		}

	void ShowResults(HWND owner, const std::wstring& report) {
		const auto instance = reinterpret_cast<HINSTANCE>(
			GetWindowLongPtrW(owner, GWLP_HINSTANCE));

		if (DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_DELETE_UNUSED_RESULTS),
			owner, ResultsDialog,
			reinterpret_cast<LPARAM>(report.c_str())) == -1) {
			MessageBoxW(owner, report.c_str(), L"Delete Unused Results", MB_OK);
			}
		}

	std::wstring FormatSize(std::uintmax_t bytes) {
		return std::format(L"{:.2f} MB", static_cast<double>(bytes) / 1'000'000.0);
		}
	}

void RunDeleteUnused(HWND owner, const AppConfig& config) {
	std::vector<Candidate> candidates;
	try {
		candidates = FindCandidates(config);
		} catch (const ScanError& error) {
			MessageBoxW(owner, error.message.c_str(), L"Delete Unused", MB_OK | MB_ICONERROR);
			return;
			} catch (const std::exception&) {
				MessageBoxW(owner, L"Could not read the asset manifest or scan the selected folders.",
					L"Delete Unused", MB_OK | MB_ICONERROR);
				return;
				}

			std::uintmax_t candidateBytes = 0;
			for (const auto& candidate : candidates) {
				candidateBytes += candidate.bytes;
				}

			const std::wstring summary = L"Undeclared files: " + std::to_wstring(candidates.size())
				+ L" (" + FormatSize(candidateBytes) + L")";
			bool proceed = false;
			if (config.deleteFiles && !candidates.empty()) {
				const std::wstring question = summary + L"\r\n\r\nAsset directory:\r\n"
					+ config.assetDirectory.wstring() + L"\r\n\r\nAsset manifest:\r\n"
					+ config.assetFile.wstring() + L"\r\n\r\nMove these files to the Recycle Bin?";
				proceed = MessageBoxW(owner, question.c_str(), L"Delete Unused", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
				}

			std::size_t recycledCount = 0;
			std::uintmax_t recycledBytes = 0;
			std::wstring report = summary + L"\r\n\r\n";

			if (proceed) {
				const ComApartment apartment;
				if (FAILED(apartment.result)) {
					report += L"Could not initialize the Recycle Bin operation.\r\n";
					}

				for (const auto& candidate : candidates) {
					if (SUCCEEDED(apartment.result) && RecycleFile(owner, candidate)) {
						++recycledCount;
						recycledBytes += candidate.bytes;
						report += L"Recycled: ";
						} else {
						report += L"Could not recycle: ";
						}
					report += candidate.path.wstring() + L"\r\n";
					}
				} else {
				for (const auto& candidate : candidates) {
					report += L"Undeclared: " + candidate.path.wstring() + L"\r\n";
					}
				}

			if (recycledCount == 0) {
				report += L"\r\nNo files were deleted.\r\n";
				}

			report += L"\r\nFiles moved to the Recycle Bin: " + std::to_wstring(recycledCount)
				+ L"\r\nTotal size moved: " + FormatSize(recycledBytes);
			ShowResults(owner, report);
	}
