// mc3port.ini: defaults written when missing, values and comments read back, MC3_<KEY> over the file, a saved value
// replacing its line and keeping the others.
#include <windows.h>

#include <cmath>
#include <cstring>
#include <string>
#include <thread>

#include "pc/launcher_style.h"
#include "pc/settings.h"
#include "test.h"

using namespace xport::pc;

namespace {
bool same(float a, float b) { return std::fabs(a - b) < 0.001f; }
}  // namespace

int main() {
    TemporaryFolder folder("mc3port-test-settings");
    // In a folder no code page has all the letters of, as a player's name can be: its path as plain text throws.
    const std::filesystem::path file = folder.path / L"Игры ゲーム" / "mc3port.ini", temporary = file.parent_path() / "mc3port.ini.tmp";
    std::filesystem::create_directories(file.parent_path());

    // No file: the defaults, and a file holding them.
    settings_load(file);
    CHECK(std::filesystem::exists(file));
    CHECK(same(setting("frame_rate"), setting_default("frame_rate")));

    // Values, with spaces, a trailing comment, a commented-out line and an unknown key.
    write_file(file, std::string("# a comment\n"
                                 "frame_rate = 30   # thirty\n"
                                 "#sharpen = 0.9\n"
                                 "  sharpen=0.25\n"
                                 "no_such_key = 7\n"));
    settings_load(file);
    CHECK(same(setting("frame_rate"), 30));
    CHECK(same(setting("sharpen"), 0.25f));
    CHECK(same(setting("bloom"), setting_default("bloom")));  // not in the file
    CHECK(setting("no_such_key") == 0);

    // The environment wins over the file.
    SetEnvironmentVariableA("MC3_FRAME_RATE", "60");
    settings_load(file);
    CHECK(same(setting("frame_rate"), 60));
    SetEnvironmentVariableA("MC3_FRAME_RATE", nullptr);

    // Saving replaces the key's line only, through a temporary file that does not stay behind.
    setting_save("sharpen", 0.75f);
    const std::string saved = read_file(file);
    CHECK(saved.find("# a comment") != std::string::npos);
    CHECK(saved.find("#sharpen = 0.9") != std::string::npos);
    CHECK(saved.find("  sharpen=0.25") == std::string::npos);
    CHECK(!std::filesystem::exists(temporary));
    settings_load(file);
    CHECK(same(setting("sharpen"), 0.75f));
    CHECK(same(setting("frame_rate"), 30));

    // A file from before 0.4.4 (no settings_revision) gets revision 1; its port_logo line, a choice gone since, is
    // not read.
    write_file(file, std::string("port_logo = 0\n"));
    settings_load(file);
    CHECK(read_file(file).find("settings_revision = 1") != std::string::npos);
    CHECK(same(setting("port_logo"), 0));
    CHECK(same(setting("headlights"), 120));

    // Style Original from before 0.4.5 has no headlights line: it gets the Xbox's 100, and stays Original. With another
    // value of its own it is Custom, and gets the default.
    const auto original = [](const char* skip) {
        std::string text = "settings_revision = 1\n";
        for (const StyleValue& v : kStyleValues) {
            if (std::strcmp(v.key, "headlights") && std::strcmp(v.key, skip)) text += std::string(v.key) + " = " + std::to_string(v.original) + "\n";
        }
        return text;
    };
    write_file(file, original(""));
    settings_load(file);
    CHECK(same(setting("headlights"), 100));
    CHECK(style_of([](const char* key) { return setting(key); }, false) == kStyleOriginal);
    CHECK(read_file(file).find("headlights = 100") != std::string::npos);
    write_file(file, original("anisotropy"));
    settings_load(file);
    CHECK(same(setting("headlights"), 120));

    // A disk that fills up while the file's last part is written (a lock on that part stands for it): the player's file
    // stays as it was, not replaced by one cut short.
    std::string long_file = "settings_revision = 1\nheadlights = 120\nsharpen = 0.5\n";
    while (long_file.size() < 7000) long_file += "# one of many lines\n";
    write_file(file, long_file);
    settings_load(file);
    const HANDLE full = CreateFileW(temporary.c_str(), GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, 0, nullptr);
    CHECK(LockFile(full, 5000, 0, 0x7FFFFFFF, 0));
    setting_save("sharpen", 0.25f);
    CloseHandle(full);
    CHECK(read_file(file) == long_file);

    // The file held by another program: this setting is not saved, and the others stay in it.
    const HANDLE held = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    setting_save("sharpen", 0.25f);
    CloseHandle(held);
    CHECK(read_file(file) == long_file);

    // The window saves its place while the launcher saves a setting, from two threads: nothing in the file gets lost.
    {
        std::thread window([] { for (int i = 0; i < 100; ++i) setting_save("window_left", static_cast<float>(i)); });
        for (int i = 0; i < 100; ++i) setting_save("volume", static_cast<float>(i));
        window.join();
        const std::string both = read_file(file);
        CHECK(both.find("# one of many lines") != std::string::npos);
        CHECK(both.find("window_left = 99") != std::string::npos);
        CHECK(both.find("volume = 99") != std::string::npos);
        CHECK(both.find("sharpen = 0.5") != std::string::npos);
    }

    return test_result();
}
