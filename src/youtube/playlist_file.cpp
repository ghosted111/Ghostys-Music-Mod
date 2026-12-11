#include "youtube/playlist_file.hpp"

#include "core/text.hpp"

namespace gmm {

namespace {

std::string_view strip_scheme(std::string_view u)
{
    if (text::starts_with_i(u, "https://"))
        u.remove_prefix(8);
    else if (text::starts_with_i(u, "http://"))
        u.remove_prefix(7);
    if (text::starts_with_i(u, "www."))
        u.remove_prefix(4);
    else if (text::starts_with_i(u, "m."))
        u.remove_prefix(2);
    return u;
}

bool has_placeholder(std::string_view url)
{
    const std::string l = text::lower(url);
    return l.find("your_playlist_id") != std::string::npos || l.find("your_other_playlist_id") != std::string::npos;
}

} // namespace

bool is_youtube_url(std::string_view url)
{
    const std::string_view u = strip_scheme(text::trim(url));
    return text::starts_with_i(u, "youtube.com/") || text::starts_with_i(u, "music.youtube.com/") ||
           text::starts_with_i(u, "youtu.be/");
}

PlaylistFile parse_playlist_file(std::string_view text_in)
{
    PlaylistFile out;
    std::size_t line_no = 0;
    std::size_t pos = 0;
    while (pos <= text_in.size()) {
        const std::size_t nl = text_in.find('\n', pos);
        const std::string_view raw =
            text_in.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos);
        pos = nl == std::string_view::npos ? text_in.size() + 1 : nl + 1;
        ++line_no;
        const std::string_view line = text::trim(raw);
        if (line.empty() || line.front() == '#' || line.front() == ';')
            continue;

        PlaylistEntry e;
        // "Name=URL": the URL itself contains '=' (list=...), so split at the
        // first '=' that comes before "http" / a known host.
        std::string_view name, url;
        const std::size_t http = text::lower(line).find("http");
        const std::size_t eq = line.find('=');
        if (eq != std::string_view::npos && (http == std::string_view::npos || eq < http) &&
            !is_youtube_url(line)) {
            name = text::trim(line.substr(0, eq));
            url = text::trim(line.substr(eq + 1));
        } else {
            url = line;
        }
        if (!is_youtube_url(url)) {
            out.warnings.push_back("line " + std::to_string(line_no) + ": not a YouTube / YouTube Music link; skipped");
            continue;
        }
        if (has_placeholder(url))
            continue;   // the example lines shipped in the file
        e.url = std::string(url);
        const std::string lu = text::lower(url);
        const bool has_list = lu.find("list=") != std::string::npos;
        e.single_video = !has_list && (lu.find("watch?v=") != std::string::npos || lu.find("youtu.be/") != std::string::npos);
        if (e.single_video)
            out.warnings.push_back("line " + std::to_string(line_no) +
                                   ": a single-video link (/watch?v=); use the playlist page link (/playlist?list=) for a whole playlist");
        e.name = text::sanitize_display(name.empty() ? std::string_view("Playlist " + std::to_string(out.entries.size() + 1))
                                                     : name,
                                        64);
        if (e.name.empty())
            e.name = "Playlist " + std::to_string(out.entries.size() + 1);
        bool dup = false;
        for (const auto& prev : out.entries)
            if (prev.url == e.url)
                dup = true;
        if (dup) {
            out.warnings.push_back("line " + std::to_string(line_no) + ": duplicate link; skipped");
            continue;
        }
        out.entries.push_back(std::move(e));
    }
    return out;
}

std::string default_playlist_file_text()
{
    return "# Ghostys Music Mod - YouTube station playlists\n"
           "# One playlist per line: Name=URL\n"
           "# Use the PLAYLIST page link (https://www.youtube.com/playlist?list=...)\n"
           "# or a YouTube Music playlist link (https://music.youtube.com/playlist?list=...).\n"
           "# Public or unlisted playlists only. The station stays silent until a real link is here.\n"
           "My Playlist=https://www.youtube.com/playlist?list=YOUR_PLAYLIST_ID\n"
           "Another Playlist=https://music.youtube.com/playlist?list=YOUR_OTHER_PLAYLIST_ID\n";
}

} // namespace gmm
