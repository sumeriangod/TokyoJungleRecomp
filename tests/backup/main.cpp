// Self-check of src/tj_backup.cpp: copy, no double copy, pruning, bringing back, interrupted restore.
#define TJ_BACKUP_TEST
#include "tj_backup.cpp"
extern "C" int cellSaveData_busy(void) { return 0; }
static int shown;
extern "C" int cellPad_overlay_register_option(const char*, const char*, const char* const*, int, int (*)(void), int (*)(int)) { return 0; }
extern "C" void cellPad_overlay_option_count(int, int n) { shown = n; }
static void put(const fs::path& p, const std::string& s) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << s; }
static std::string got(const fs::path& p) { std::ifstream f(p, std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)), {}); }
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main() {
    const fs::path root = fs::temp_directory_path() / "tj backup test"; fs::remove_all(root);
    s_saves = root / "savedata"; s_store = root / "savedata-backups"; s_option = 0;
    const fs::path dat = s_saves / "NPEA00275-AUTO-" / "SYS-DATA";
    start(); CHECK(names().empty());                                  // no save at all
    put(dat, std::string("one\0\r\n\x1a!", 8)); put(s_saves / ".savedata-recovery" / "x" / "SYS-DATA", "junk");
    start(); CHECK(names().size() == 1); start(); CHECK(names().size() == 1);   // the same save once
    CHECK(!fs::exists(s_store / names()[0] / ".savedata-recovery"));
    put(dat, "two"); CHECK(copy_now()); CHECK(names().size() == 2);
    list_rows(); CHECK(shown == 3); CHECK(row_get() == 0);
    CHECK(row_set(2)); CHECK(row_get() == 2); CHECK(row_set(0)); CHECK(row_get() == 0);
    CHECK(row_set(2)); put(dat, "three");                             // "one" asked for; "three" not copied yet
    start(); CHECK(got(dat) == std::string("one\0\r\n\x1a!", 8)); CHECK(asked().empty());
    CHECK(names().size() == 3); CHECK(got(s_store / names()[0] / "NPEA00275-AUTO-" / "SYS-DATA") == "three");
    CHECK(!fs::exists(s_saves / ".restore-old") && !fs::exists(s_saves / ".restore-new"));
    fs::create_directories(s_saves / ".restore-old"); fs::rename(s_saves / "NPEA00275-AUTO-", s_saves / ".restore-old" / "NPEA00275-AUTO-");
    start(); CHECK(fs::exists(dat));                                  // stopped halfway: back in place
    put(dat, ""); CHECK(!copy_now());                                 // a save cut off is not copied
    fs::remove_all(s_store);
    for (int d = 1; d <= 9; d++) for (int h = 0; h < 4; h++) { char n[40]; snprintf(n, sizeof n, "2026-12-0%d_0%d-00-00", d, h); put(s_store / n / "a" / "SYS-DATA", n); }
    put(s_store / "my own notes" / "a", "x"); prune();
    CHECK(names().size() == 10 + 4);   // three of the seven days are among the newest ten CHECK(fs::exists(s_store / "my own notes" / "a"));
    put(s_store / "bring-back.txt", "..\\..\\evil\n"); CHECK(asked().empty());
    fs::remove_all(root); puts("backup: ok"); return 0;
}
