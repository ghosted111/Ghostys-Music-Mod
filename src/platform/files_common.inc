// Shared by files_posix.cpp and files_win.cpp (std::filesystem based).
namespace gmm::platform {

namespace fs = std::filesystem;

std::optional<std::string> read_text_file(const std::string& path, std::size_t max_bytes)
{
    std::FILE* f = open_file_utf8(path, "rb");
    if (!f)
        return std::nullopt;
    std::string out;
    char buf[8192];
    while (out.size() < max_bytes) {
        const std::size_t n = std::fread(buf, 1, sizeof(buf), f);
        if (n == 0)
            break;
        out.append(buf, n);
    }
    std::fclose(f);
    if (out.size() > max_bytes)
        out.resize(max_bytes);
    return out;
}

bool write_text_file(const std::string& path, const std::string& content)
{
    std::FILE* f = open_file_utf8(path, "wb");
    if (!f)
        return false;
    const bool ok = std::fwrite(content.data(), 1, content.size(), f) == content.size();
    return std::fclose(f) == 0 && ok;
}

bool file_exists(const std::string& path)
{
    std::error_code ec;
    return fs::is_regular_file(to_path(path), ec);
}

bool dir_exists(const std::string& path)
{
    std::error_code ec;
    return fs::is_directory(to_path(path), ec);
}

bool create_dirs(const std::string& path)
{
    std::error_code ec;
    fs::create_directories(to_path(path), ec);
    return dir_exists(path);
}

bool remove_file(const std::string& path)
{
    std::error_code ec;
    return fs::remove(to_path(path), ec);
}

std::optional<std::int64_t> file_mtime(const std::string& path)
{
    std::error_code ec;
    const auto t = fs::last_write_time(to_path(path), ec);
    if (ec)
        return std::nullopt;
    // Microseconds: whole seconds would hide two writes within one second, and
    // nanoseconds overflow int64 on Windows' 1601 epoch.
    return static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count());
}

std::optional<std::uint64_t> file_size(const std::string& path)
{
    std::error_code ec;
    const auto s = fs::file_size(to_path(path), ec);
    if (ec)
        return std::nullopt;
    return static_cast<std::uint64_t>(s);
}

std::vector<DirEntry> list_files(const std::string& dir)
{
    std::vector<DirEntry> out;
    std::error_code ec;
    for (fs::directory_iterator it(to_path(dir), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2))
            continue;
        DirEntry d;
        d.path = from_path(it->path());
        d.size = static_cast<std::uint64_t>(it->file_size(e2));
        const auto t = it->last_write_time(e2);
        d.mtime = static_cast<std::int64_t>(std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count());
        out.push_back(std::move(d));
    }
    return out;
}

std::string join(const std::string& a, const std::string& b)
{
    if (a.empty())
        return b;
    if (b.empty())
        return a;
    const char last = a.back();
    if (last == '/' || last == '\\')
        return a + b;
    return a + kSep + b;
}

std::string parent_dir(const std::string& path)
{
    std::string p = path;
    while (!p.empty() && (p.back() == '/' || p.back() == '\\'))
        p.pop_back();
    const auto pos = p.find_last_of("/\\");
    if (pos == std::string::npos)
        return std::string();
    return p.substr(0, pos);
}

bool is_absolute(const std::string& path)
{
    if (path.empty())
        return false;
    if (path[0] == '/' || path[0] == '\\')
        return true;
    return path.size() > 2 && path[1] == ':' && (path[2] == '\\' || path[2] == '/');
}

} // namespace gmm::platform
