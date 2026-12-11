// youtube.txt: one playlist per line, "Name=URL". Same format as YT Playlist
// Radio, so an existing youtube.txt can be copied over unchanged.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace gmm {

struct PlaylistEntry {
    std::string name;
    std::string url;
    bool single_video = false;   // a /watch?v= link without list=
};

struct PlaylistFile {
    std::vector<PlaylistEntry> entries;
    std::vector<std::string> warnings;
};

PlaylistFile parse_playlist_file(std::string_view text);
bool is_youtube_url(std::string_view url);
std::string default_playlist_file_text();

} // namespace gmm
