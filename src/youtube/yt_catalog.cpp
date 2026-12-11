#include "youtube/yt_catalog.hpp"

#include "core/text.hpp"
#include "youtube/yt_commands.hpp"

#include <unordered_set>

namespace gmm::yt {

namespace {

bool unavailable_title(std::string_view t)
{
    return t == "[Private video]" || t == "[Deleted video]" || t == "[Unavailable video]";
}

bool unavailable_availability(std::string_view a)
{
    return a == "private" || a == "needs_auth" || a == "subscriber_only" || a == "premium_only";
}

} // namespace

Catalog parse_print_output(std::string_view out, const std::string& collection)
{
    Catalog c;
    std::unordered_set<std::string> seen;
    for (const auto& raw_line : text::split(out, '\n')) {
        const std::string_view line = text::trim(raw_line);
        if (line.empty())
            continue;
        const auto f = text::split(line, kFieldSep);
        if (f.size() < 3 || !is_valid_video_id(text::trim(f[0]))) {
            continue;   // yt-dlp error lines and anything else that is not a track
        }
        TrackInfo t;
        t.id = std::string(text::trim(f[0]));
        const auto dur = text::parse_double(f[1]);
        t.duration = dur && *dur > 0 ? *dur : 0.0;
        t.title = text::sanitize_display(text::trim(f[2]), 200);
        t.artist = f.size() > 3 ? text::sanitize_display(text::trim(f[3]), 120) : std::string();
        if (t.artist == "NA")
            t.artist.clear();
        const std::string avail = f.size() > 4 ? std::string(text::trim(f[4])) : std::string();
        t.collection = collection;
        if (unavailable_title(t.title) || unavailable_availability(avail)) {
            ++c.skipped;
            continue;
        }
        if (!seen.insert(t.id).second)
            continue;
        c.tracks.push_back(std::move(t));
    }
    return c;
}

std::string serialize_catalog(const Catalog& c)
{
    std::string out;
    for (const auto& t : c.tracks) {
        out += t.id;
        out += kFieldSep;
        out += std::to_string(static_cast<long long>(t.duration));
        out += kFieldSep;
        out += t.title;
        out += kFieldSep;
        out += t.artist;
        out += kFieldSep;
        out += '\n';
    }
    return out;
}

Catalog parse_catalog_cache(std::string_view text_in, const std::string& collection)
{
    return parse_print_output(text_in, collection);
}

Catalog merge_unique(const std::vector<const Catalog*>& parts, const std::string& collection)
{
    Catalog out;
    std::unordered_set<std::string> seen;
    for (const Catalog* p : parts) {
        if (!p)
            continue;
        for (const auto& t : p->tracks) {
            if (seen.insert(t.id).second) {
                out.tracks.push_back(t);
            }
        }
    }
    (void)collection;   // each track keeps the name of the playlist it came from
    return out;
}

} // namespace gmm::yt
