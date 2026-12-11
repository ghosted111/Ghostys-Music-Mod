// Argument lists for the external tools. Pure functions (unit tested).
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace gmm::yt {

struct ToolPaths {
    std::string yt_dlp;   // yt-dlp(.exe)
    std::string ffmpeg;   // ffmpeg(.exe)
    std::string deno;     // deno(.exe); empty = let yt-dlp find a JS runtime itself
    std::string ffmpeg_dir;
};

// Official download locations (fetched on the player's PC at first start; nothing is bundled).
inline constexpr std::string_view kYtDlpUrl = "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe";
inline constexpr std::string_view kDenoZipUrl =
    "https://github.com/denoland/deno/releases/latest/download/deno-x86_64-pc-windows-msvc.zip";
inline constexpr std::string_view kFfmpegZipUrl =
    "https://github.com/yt-dlp/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip";

// Field separator in --print output (ASCII unit separator: never in titles).
inline constexpr char kFieldSep = '\x1f';

bool is_valid_video_id(std::string_view id) noexcept;
std::string watch_url(std::string_view video_id);

std::vector<std::string> list_playlist_args(const ToolPaths& t, const std::string& playlist_url);
std::vector<std::string> download_audio_args(const ToolPaths& t, std::string_view video_id,
                                             const std::string& output_template);
std::vector<std::string> decode_args(const std::string& input_file, double start_seconds, int sample_rate);
std::vector<std::string> update_args();

} // namespace gmm::yt
