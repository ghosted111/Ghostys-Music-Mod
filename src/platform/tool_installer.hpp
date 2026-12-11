// Downloads the YouTube playback tools from their official release pages.
// Runs on a worker thread only.
#pragma once

#include <atomic>
#include <string>

namespace gmm::platform {

// Both give up (returning false) as soon as `cancel`, when given, becomes true,
// so that shutting the game down never waits for a download.
// download_file also gives up on a stalled connection.
bool download_file(const std::string& url, const std::string& dest_path, const std::atomic<bool>* cancel = nullptr);
// Extracts the file named `member_name` (any folder inside the zip) into dest_dir.
bool extract_zip_member(const std::string& zip_path, const std::string& member_name, const std::string& dest_dir,
                        const std::atomic<bool>* cancel = nullptr);

} // namespace gmm::platform
