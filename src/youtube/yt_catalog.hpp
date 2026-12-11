// Track lists as yt-dlp reports them (and as cached on disk).
#pragma once

#include "audio/playback.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace gmm::yt {

struct Catalog {
    std::vector<TrackInfo> tracks;
    std::size_t skipped = 0;   // private / deleted / unavailable entries
};

// Parses list_playlist_args() output. `collection` names the playlist.
Catalog parse_print_output(std::string_view out, const std::string& collection);

// On-disk cache: same field layout, one track per line.
std::string serialize_catalog(const Catalog& c);
Catalog parse_catalog_cache(std::string_view text, const std::string& collection);

// Merges catalogs, dropping repeated video ids (Random Mix).
Catalog merge_unique(const std::vector<const Catalog*>& parts, const std::string& collection);

} // namespace gmm::yt
