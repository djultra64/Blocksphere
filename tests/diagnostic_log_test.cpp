#include "tetrisphere/diagnostic_log.h"

#include <json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto path = std::filesystem::path(argv[1]) / "diagnostic.jsonl";
    std::filesystem::remove(path);
    tetrisphere::DiagnosticLog log;
    tetrisphere::Settings settings;
    settings.family_override = "nintendo-switch";
    settings.graphics.resolution = tetrisphere::GraphicsResolution::P2160;
    settings.graphics.aspect = tetrisphere::GraphicsAspect::Expand16x9;
    settings.graphics.refresh = tetrisphere::GraphicsRefresh::Fps120;
    std::string error;
    if (!log.start(path, "run-1", "build-1", std::string(64, 'a'), settings, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    log.gpu("AMD Radeon RX 7800 XT");
    log.error("audio_unavailable");
    log.audio("reopened");
    std::ifstream input(path);
    std::string line;
#ifdef __APPLE__
    constexpr auto expected_backend = "rt64-metal";
#else
    constexpr auto expected_backend = "rt64-vulkan";
#endif
    int lines = 0;
    while (std::getline(input, line)) {
        const auto document = nlohmann::json::parse(line);
        if (lines == 0 &&
            (document.at("build_id") != "build-1" ||
             document.at("rom_sha256") != std::string(64, 'a') ||
             document.at("settings").at("family_override") != "nintendo-switch" ||
             document.at("graphics").at("resolution") != "2160p" ||
             document.at("graphics").at("aspect") != "16:9" ||
             document.at("graphics").at("refresh") != "120" ||
             document.at("backend") != expected_backend)) return 1;
        if (lines == 1 && document.at("gpu") != "AMD Radeon RX 7800 XT") return 1;
        if (line.find("secret") != std::string::npos) return 1;
        ++lines;
    }
    if (lines != 4) return 1;

    // Rotation keeps the newest runs and ignores unrelated files.
    const auto rotated = std::filesystem::path(argv[1]) / "rotation";
    std::filesystem::remove_all(rotated);
    std::filesystem::create_directories(rotated);
    for (int index = 0; index < 12; ++index) {
        const auto stamp = std::to_string(1700000000000LL + index);
        std::ofstream(rotated / (stamp + (index < 2 ? "-old.jsonl" : "-run.log"))) << "{}\n";
    }
    std::ofstream(rotated / "keep.txt") << "x\n";
    tetrisphere::prune_diagnostic_logs(rotated, 3);
    int remaining = 0;
    for (const auto& entry : std::filesystem::directory_iterator(rotated)) {
        const auto name = entry.path().filename().string();
        if (name == "keep.txt") continue;
        if (name < "1700000000009") return 1;
        ++remaining;
    }
    if (remaining != 3 || !std::filesystem::exists(rotated / "keep.txt")) return 1;
    tetrisphere::prune_diagnostic_logs(rotated / "missing", 3);
}
