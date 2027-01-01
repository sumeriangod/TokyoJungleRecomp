/* Save backups. The save folder is copied to "savedata-backups" beside it at every start and after
 * every save, unless the newest copy is the same. Kept: the newest ten, and the newest of each of the
 * last seven days played. After tj_backup.cpp of kannibalk1w1's port (MIT, Copyright (c) 2026 kannibalk1w1; its terms are
 * the ones in LICENSE).
 *
 * Getting one back (Options page, F1) happens at the next start, before the game reads anything: a
 * running game would write its own state over it. What was there is copied first. Every folder is
 * complete before it gets its name and the request is removed last, so a crash or a full disk leaves
 * the old save or the new one. */
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <thread>
#include <time.h>
#include <vector>
namespace fs = std::filesystem;

/* ps3recomp: libs/system/cellSaveData.c and libs/input/cellPad.c */
extern "C" int  cellSaveData_busy(void);
extern "C" int  cellPad_overlay_register_option(const char* label, const char* help,
                    const char* const* values, int count, int (*get)(void), int (*set)(int));
extern "C" void cellPad_overlay_option_count(int index, int count);

namespace {
enum { NEWEST = 10, DAYS = 7, ROWS = NEWEST + DAYS + 2 };
fs::path s_saves, s_store;
std::mutex s_lock;                                      /* the store: the copying thread and the Options page */
typedef std::map<std::string, std::string> files;       /* path below the save folder -> contents */

bool is_ours(const std::string& n)                      /* 2026-12-31_18-20-05, perhaps with -2 */
{
    if (n.size() < 19 || n.size() > 22) return false;
    for (size_t i = 0; i < 19; i++)
        if (i == 4 || i == 7 || i == 13 || i == 16 ? n[i] != '-' : i == 10 ? n[i] != '_' : n[i] < '0' || n[i] > '9') return false;
    return n.size() == 19 || (n[19] == '-' && n.size() > 20 && n.find_first_not_of("0123456789", 20) == std::string::npos);
}
bool read_all(const fs::path& root, files& out)         /* false: something could not be read */
{
    std::error_code e;
    out.clear();
    if (!fs::is_directory(root, e)) return false;
    fs::recursive_directory_iterator i(root, e), end;
    for (; !e && i != end; i.increment(e)) {
        if (i->path().filename().string()[0] == '.') {  /* unfinished work: ours, or .savedata-recovery */
            if (i->is_directory(e)) i.disable_recursion_pending();
            continue;
        }
        if (i->is_symlink(e) || !i->is_regular_file(e)) continue;
        const auto size = i->file_size(e);
        if (e || size > 64u << 20) return false;
        std::ifstream f(i->path(), std::ios::binary);
        std::string s((std::istreambuf_iterator<char>(f)), {});
        if (!f || s.size() != size) return false;
        out[i->path().lexically_relative(root).generic_string()] = std::move(s);
    }
    return !e;
}
bool worth_it(const files& f)                           /* a save cut off while writing is not */
{
    for (const auto& x : f)
        if (fs::path(x.first).filename() == "SYS-DATA" && !x.second.empty()) return true;
    return false;
}
bool write_all(const fs::path& root, const files& f)
{
    std::error_code e;
    for (const auto& x : f) {
        fs::create_directories((root / x.first).parent_path(), e);
        if (e) return false;
        std::ofstream o(root / x.first, std::ios::binary | std::ios::trunc);
        o.write(x.second.data(), (std::streamsize)x.second.size());
        o.close();
        if (!o) return false;
    }
    return true;
}
std::vector<std::string> names()                        /* newest first */
{
    std::vector<std::string> v; std::error_code e;
    fs::directory_iterator i(s_store, e), end;
    for (; !e && i != end; i.increment(e)) {
        const std::string n = i->path().filename().string();
        if (is_ours(n) && i->is_directory(e)) v.push_back(n);
    }
    std::sort(v.rbegin(), v.rend());
    return v;
}
std::string asked()
{
    std::string n;
    std::ifstream f(s_store / "bring-back.txt");
    std::getline(f, n);
    return is_ours(n) ? n : "";
}
void prune()
{
    const std::string keep = asked();
    std::set<std::string> days; int n = 0;
    for (const std::string& b : names()) {
        const bool first = days.insert(b.substr(0, 10)).second;
        if (n++ < NEWEST || (first && days.size() <= DAYS) || b == keep) continue;
        std::error_code e; fs::remove_all(s_store / b, e);
    }
}
bool copy_now()
{
    files now, last;
    if (!read_all(s_saves, now) || !worth_it(now)) return false;
    const std::vector<std::string> have = names();
    if (!have.empty() && read_all(s_store / have[0], last) && last == now) return true;
    char stamp[32]; const time_t t = time(nullptr); struct tm d;
    if (localtime_s(&d, &t) || !strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &d)) return false;
    std::string name = stamp; std::error_code e;
    for (int i = 2; fs::exists(s_store / name, e) && i < 100; i++) name = std::string(stamp) + "-" + std::to_string(i);
    const fs::path part = s_store / ".unfinished";
    fs::remove_all(part, e);
    fs::create_directories(part, e);
    bool ok = !e && write_all(part, now);
    if (ok) { fs::rename(part, s_store / name, e); ok = !e; }
    if (!ok) { fs::remove_all(part, e); fprintf(stderr, "[TJ-BACKUP] could not copy the save\n"); return false; }
    fprintf(stderr, "[TJ-BACKUP] save copied: %s\n", name.c_str());
    prune();
    return true;
}
bool bring_back(const std::string& name)
{
    files f; std::error_code e;
    if (!read_all(s_store / name, f) || !worth_it(f)) return false;
    const fs::path fresh = s_saves / ".restore-new", old = s_saves / ".restore-old";
    fs::remove_all(fresh, e);
    fs::remove_all(old, e);
    if (!write_all(fresh, f)) { fs::remove_all(fresh, e); return false; }
    std::set<std::string> tops;
    for (const auto& x : f) tops.insert(x.first.substr(0, x.first.find('/')));
    fs::create_directories(old, e);
    for (const std::string& top : tops) {
        if (fs::exists(s_saves / top, e)) { fs::rename(s_saves / top, old / top, e); if (e) return false; }
        fs::rename(fresh / top, s_saves / top, e);
        if (e) { std::error_code x; fs::rename(old / top, s_saves / top, x); return false; }
    }
    fs::remove_all(fresh, e);
    fs::remove_all(old, e);
    return true;
}
fs::file_time_type newest_change()
{
    fs::file_time_type t = fs::file_time_type::min(); std::error_code e;
    fs::recursive_directory_iterator i(s_saves, e), end;
    for (; !e && i != end; i.increment(e)) {
        std::error_code x; const auto w = i->last_write_time(x);
        if (!x) t = std::max(t, w);
    }
    return t;
}
void start()
{
    std::error_code e;
    /* Stopped halfway through bringing a save back: what had been moved away belongs there, unless its place is taken. */
    fs::directory_iterator i(s_saves / ".restore-old", e), end;
    for (; !e && i != end; i.increment(e)) {
        std::error_code x; const fs::path home = s_saves / i->path().filename();
        if (!fs::exists(home, x)) fs::rename(i->path(), home, x);
    }
    const std::string name = asked();
    const bool copied = copy_now();
    if (name.empty()) return;
    files now;                          /* no copy of a save that is there: leave it alone */
    const bool safe = copied || !fs::exists(s_saves, e) || (read_all(s_saves, now) && !worth_it(now));
    const bool back = safe && bring_back(name);
    fprintf(stderr, "[TJ-BACKUP] %s %s\n", back ? "brought back" : "could not bring back", name.c_str());
    fs::remove(s_store / "bring-back.txt", e);
}

/* The Options page row: "No", then the copies, newest first. */
std::vector<std::string> s_rows;
char s_labels[ROWS][24] = { "No" };
const char* s_values[ROWS];
int s_option = -1;
void list_rows()
{
    static const char* const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    s_rows = names();
    if (s_rows.size() > ROWS - 1) s_rows.resize(ROWS - 1);
    for (size_t i = 0; i < s_rows.size(); i++) {
        const std::string& n = s_rows[i];
        const int m = atoi(n.substr(5, 2).c_str());
        snprintf(s_labels[i + 1], sizeof s_labels[0], "%s %s %s:%s:%s", n.substr(8, 2).c_str(), months[m >= 1 && m <= 12 ? m - 1 : 0],
                 n.substr(11, 2).c_str(), n.substr(14, 2).c_str(), n.substr(17, 2).c_str());
    }
    if (s_option >= 0) cellPad_overlay_option_count(s_option, (int)s_rows.size() + 1);
}
int row_get(void)
{
    std::lock_guard<std::mutex> hold(s_lock);
    const std::string name = asked();
    for (size_t i = 0; i < s_rows.size(); i++) if (s_rows[i] == name) return (int)i + 1;
    return 0;
}
int row_set(int row)
{
    std::lock_guard<std::mutex> hold(s_lock);
    const fs::path file = s_store / "bring-back.txt";
    std::error_code e;
    if (row < 1 || row > (int)s_rows.size()) { fs::remove(file, e); return !e; }
    std::ofstream f(file, std::ios::trunc);
    f << s_rows[row - 1] << "\n";
    f.close();
    return (bool)f;
}
}

#ifndef TJ_BACKUP_TEST
/* Before the game reads its save and before the window opens. */
void tj_backup_init()
{
    const char* saves = getenv("PS3_SAVEDATA_ROOT");
    if (!saves || !*saves) return;
    /* A narrow path in the ANSI code page, like cellSaveData's own (see tj_savedata_transaction.cpp). */
    s_saves = fs::path(saves);
    if (!s_saves.has_filename()) s_saves = s_saves.parent_path();
    s_store = s_saves.parent_path() / (s_saves.filename().string() + "-backups");
    try { start(); list_rows(); }
    catch (const std::exception& x) { fprintf(stderr, "[TJ-BACKUP] off: %s\n", x.what()); return; }
    for (int i = 0; i < ROWS; i++) s_values[i] = s_labels[i];
    s_option = cellPad_overlay_register_option("Bring back a save", "Copies kept by the game. The one you choose comes back at the next start.",
                                               s_values, (int)s_rows.size() + 1, row_get, row_set);
    std::thread([] {
        auto seen = newest_change(), waiting = seen;
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(5));
            if (cellSaveData_busy()) continue;
            try {
                const auto t = newest_change();
                if (t == seen) continue;
                if (t != waiting) { waiting = t; continue; }    /* wait for one quiet turn */
                seen = t;
                std::lock_guard<std::mutex> hold(s_lock);
                copy_now();
                list_rows();
            } catch (const std::exception& x) { fprintf(stderr, "[TJ-BACKUP] %s\n", x.what()); }
        }
    }).detach();
}
#endif
