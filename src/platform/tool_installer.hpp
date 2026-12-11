// Downloads the YouTube playback tools from their official release pages.
// Runs on a worker thread only.
#pragma once

#include <string>

namespace gmm::platform {

bool download_file(const std::string& url, const std::string& dest_path);
// Extracts every file whose name is `member_name` (any folder inside the zip) into dest_dir.
bool extract_zip_member(const std::string& zip_path, const std::string& member_name, const std::string& dest_dir);

} // namespace gmm::platform
