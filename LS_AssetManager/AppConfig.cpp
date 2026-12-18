/* AppConfig.cpp */
#include "framework.h"
#include "AppConfig.h"

#include <fstream>
#include <string>
#include <utility>

namespace {
	const std::filesystem::path& ConfigFile() {
		static const auto path = std::filesystem::absolute(L"LSAM.cfg");
		return path;
	}
}

bool LoadAppConfig(AppConfig& config) {
	const auto& file = ConfigFile();
	std::ifstream input(file, std::ios::binary);

	if (!input) {
		std::error_code error;
		const bool exists = std::filesystem::exists(file, error);
		return !error && !exists;
	}

	AppConfig loaded;
	std::string line;

	while (std::getline(input, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}

		const auto separator = line.find(':');
		if (separator == std::string::npos) {
			continue;
		}

		const auto key = line.substr(0, separator);
		const auto value = line.substr(separator + 1);
		const auto utf8 = std::u8string(value.begin(), value.end());

		if (key == "assetDirectory") {
			loaded.assetDirectory = std::filesystem::path(utf8);
		} else if (key == "assetFile") {
			loaded.assetFile = std::filesystem::path(utf8);
		} else if (key == "monsterFile") {
			loaded.monsterFile = std::filesystem::path(utf8);
		} else if (key == "mapFile") {
			loaded.mapFile = std::filesystem::path(utf8);
		} else if (key == "deleteFiles") {
			loaded.deleteFiles = (value == "true");
		}
	}

	if (input.bad() || !input.eof()) {
		return false;
	}

	config = std::move(loaded);
	return true;
}

bool SaveAppConfig(const AppConfig& config) {
	const auto& file = ConfigFile();
	wchar_t temporaryFile[MAX_PATH]{};

	if (!GetTempFileNameW(file.parent_path().c_str(), L"LSA", 0, temporaryFile)) {
		return false;
	}

	std::ofstream output(
		std::filesystem::path(temporaryFile), std::ios::binary | std::ios::trunc);

	const auto writePath = [&output](const char* key,
		const std::filesystem::path& path) {
			const auto utf8 = path.u8string();
			output << key << ':' << std::string(utf8.begin(), utf8.end()) << '\n';
		};

	writePath("assetDirectory", config.assetDirectory);
	writePath("assetFile", config.assetFile);
	writePath("monsterFile", config.monsterFile);
	writePath("mapFile", config.mapFile);
	output << "deleteFiles:" << (config.deleteFiles ? "true" : "false") << '\n';
	output.close();

	if (output && MoveFileExW(temporaryFile, file.c_str(), MOVEFILE_REPLACE_EXISTING)) {
		return true;
	}

	DeleteFileW(temporaryFile);
	return false;
}