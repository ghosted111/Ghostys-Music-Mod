// Writes the default ghostys-music.ini and youtube.txt (the same text the plugin
// writes on first start) so the release package ships them ready to edit.
//   gmm_defaults <output dir>
#include "core/config.hpp"
#include "platform/files.hpp"
#include "youtube/playlist_file.hpp"

#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: gmm_defaults <output dir>\n");
        return 2;
    }
    const std::string dir = argv[1];
    gmm::platform::create_dirs(dir);
    // CRLF: these are opened in Notepad on Windows.
    const auto crlf = [](const std::string& s) {
        std::string o;
        for (char c : s) {
            if (c == '\n')
                o += '\r';
            o += c;
        }
        return o;
    };
    const bool ok = gmm::platform::write_text_file(gmm::platform::join(dir, "ghostys-music.ini"),
                                                   crlf(gmm::default_config_text())) &&
                    gmm::platform::write_text_file(gmm::platform::join(dir, "youtube.txt"),
                                                   crlf(gmm::default_playlist_file_text()));
    return ok ? 0 : 1;
}
