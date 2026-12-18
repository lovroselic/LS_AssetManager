/* AppConfig.h */
#pragma once

#include <filesystem>

struct AppConfig {
    std::filesystem::path assetDirectory;
    std::filesystem::path assetFile;
    std::filesystem::path monsterFile;
    std::filesystem::path mapFile;
    bool deleteFiles = false;
};

bool LoadAppConfig(AppConfig& config);
bool SaveAppConfig(const AppConfig& config);