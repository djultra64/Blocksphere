#pragma once

#include "tetrisphere/settings_store.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace tetrisphere {

class DiagnosticLog {
public:
    bool start(const std::filesystem::path& path, const std::string& run_id,
               const std::string& build_id, const std::string& rom_sha256,
               const Settings& settings, std::string& error);
    void gpu(const std::string& name);
    void error(const char* code);
    void audio(const char* status);

private:
    void append_locked(const std::string& line);
    std::mutex mutex_;
    std::ofstream stream_;
};

DiagnosticLog& diagnostic_log();

// Runs whose diagnostics stay on disk, including the current one.
inline constexpr std::size_t kDiagnosticLogsKept = 10;

// Deletes the oldest run logs (*.log, and legacy *.jsonl) in `directory` so at
// most `keep` remain. Names start with a fixed-width timestamp, so name order
// is age order. Missing directories and removal errors are ignored.
void prune_diagnostic_logs(const std::filesystem::path& directory, std::size_t keep);

} // namespace tetrisphere
