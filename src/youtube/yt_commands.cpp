#include "youtube/yt_commands.hpp"

#include <cstdio>

namespace gmm::yt {

namespace {

void common(std::vector<std::string>& a, const ToolPaths& t)
{
    a.insert(a.end(), {"--no-config", "--no-warnings", "--no-progress", "--encoding", "utf-8"});
    if (!t.deno.empty()) {
        a.push_back("--js-runtimes");
        a.push_back("deno:" + t.deno);
    }
    if (!t.ffmpeg_dir.empty()) {
        a.push_back("--ffmpeg-location");
        a.push_back(t.ffmpeg_dir);
    }
}

} // namespace

bool is_valid_video_id(std::string_view id) noexcept
{
    if (id.size() != 11)
        return false;
    for (char c : id) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok)
            return false;
    }
    return true;
}

std::string watch_url(std::string_view video_id)
{
    return "https://www.youtube.com/watch?v=" + std::string(video_id);
}

std::vector<std::string> list_playlist_args(const ToolPaths& t, const std::string& playlist_url)
{
    std::vector<std::string> a;
    common(a, t);
    const std::string sep(1, kFieldSep);
    a.insert(a.end(), {"--flat-playlist", "--ignore-errors", "--print",
                       "%(id)s" + sep + "%(duration|0)s" + sep + "%(title|)s" + sep + "%(channel,uploader|)s" + sep +
                           "%(availability|)s",
                       playlist_url});
    return a;
}

std::vector<std::string> download_audio_args(const ToolPaths& t, std::string_view video_id,
                                             const std::string& output_template)
{
    std::vector<std::string> a;
    common(a, t);
    a.insert(a.end(), {"--no-playlist", "-f", "bestaudio[ext=m4a]/bestaudio/best", "--no-mtime",
                       "-o", output_template, "--no-simulate", "--print", "after_move:filepath",
                       watch_url(video_id)});
    return a;
}

std::vector<std::string> decode_args(const std::string& input_file, double start_seconds, int sample_rate)
{
    std::vector<std::string> a = {"-hide_banner", "-loglevel", "error", "-nostdin"};
    if (start_seconds > 0.05) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.3f", start_seconds);
        a.push_back("-ss");
        a.push_back(buf);
    }
    a.insert(a.end(), {"-i", input_file, "-vn", "-sn", "-dn", "-ac", "2", "-ar", std::to_string(sample_rate), "-f",
                       "s16le", "pipe:1"});
    return a;
}

std::vector<std::string> update_args()
{
    return {"--no-config", "-U"};
}

} // namespace gmm::yt
