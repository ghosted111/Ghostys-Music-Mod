// File-system helpers with UTF-8 paths on every platform.
#pragma once

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace gmm::platform {

std::FILE* open_file_utf8(const std::string& path, const char* mode);
std::optional<std::string> read_text_file(const std::string& path, std::size_t max_bytes = 1u << 20);
bool write_text_file(const std::string& path, const std::string& content);
bool file_exists(const std::string& path);
bool dir_exists(const std::string& path);
bool create_dirs(const std::string& path);
bool remove_file(const std::string& path);
std::optional<std::int64_t> file_mtime(const std::string& path);   // microseconds, any epoch; compare only
std::optional<std::uint64_t> file_size(const std::string& path);

struct DirEntry {
    std::string path;
    std::uint64_t size = 0;
    std::int64_t mtime = 0;
};
std::vector<DirEntry> list_files(const std::string& dir);

// Folder holding this plugin module (…/plugins), without a trailing slash.
std::string module_directory();
std::string join(const std::string& a, const std::string& b);
std::string parent_dir(const std::string& path);
bool is_absolute(const std::string& path);

} // namespace gmm::platform
