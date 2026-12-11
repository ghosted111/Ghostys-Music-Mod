// The YouTube tools are Windows downloads; on Linux they must be installed by
// the user (yt-dlp, ffmpeg and deno on PATH or in the tools folder).
#include "platform/tool_installer.hpp"

namespace gmm::platform {

bool download_file(const std::string&, const std::string&, const std::atomic<bool>*)
{
    return false;
}

bool extract_zip_member(const std::string&, const std::string&, const std::string&, const std::atomic<bool>*)
{
    return false;
}

} // namespace gmm::platform
