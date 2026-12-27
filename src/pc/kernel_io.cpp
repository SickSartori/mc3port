// Xbox file system on the host.
//
//   \Device\CdRom0                  -> the disc image, read-only, served straight from the .iso
//   \Device\Harddisk0\PartitionN    -> <host data directory>\PartitionN (saves, title data, caches)
//
// Drive letters (D:, T:, U:, Z: ...) are symbolic links to those devices, created by the kernel (D:) or by
// XAPI at startup through IoCreateSymbolicLink.

#include <windows.h>
#include <intrin.h>
#include <malloc.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "pc/achievements.h"
#include "pc/archive_mods.h"
#include "pc/handles.h"
#include "pc/kernel_internal.h"
#include "pc/launcher_ui.h"
#include "pc/legal_screen.h"
#include "pc/loading_screen.h"
#include "pc/log.h"
#include "pc/profile.h"
#include "pc/input_hle.h"
#include "pc/paths.h"
#include "pc/physical_memory.h"
#include "pc/read_ahead.h"
#include "pc/settings.h"
#include "pc/translation.h"

namespace xport::pc {

namespace fs = std::filesystem;

namespace {

constexpr uint32_t kFileOpen = 1;
constexpr uint32_t kFileCreate = 2;
constexpr uint32_t kFileOpenIf = 3;
constexpr uint32_t kFileOverwrite = 4;
constexpr uint32_t kFileOverwriteIf = 5;
constexpr uint32_t kFileSupersede = 0;

constexpr uint32_t kFileDirectoryFile = 0x1;
constexpr uint32_t kFileNonDirectoryFile = 0x40;
constexpr uint32_t kFileDeleteOnClose = 0x1000;

constexpr uint32_t kInfoSuperseded = 0;
constexpr uint32_t kInfoOpened = 1;
constexpr uint32_t kInfoCreated = 2;
constexpr uint32_t kInfoOverwritten = 3;

constexpr uint32_t kWriteAccessMask = 0x2 | 0x4 | 0x100 | 0x10000 | 0x10000000 | 0x40000000;

constexpr uint32_t kAttributeReadOnly = 0x01;
constexpr uint32_t kAttributeDirectory = 0x10;
constexpr uint32_t kAttributeNormal = 0x80;

constexpr int64_t kUseFilePointerPosition = -2;  // ByteOffset {0xFFFFFFFE, -1}
constexpr int64_t kWriteToEndOfFile = -1;        // ByteOffset {0xFFFFFFFF, -1}

constexpr uint32_t kClusterSize = 16 * 1024;
constexpr uint32_t kBytesPerSector = 512;

enum class Device { None, Disc, Partition };

struct Location {
    Device device = Device::None;
    uint32_t partition = 0;
    std::vector<std::string> components;  // below the device root
    std::string xbox_path;                // canonical: device path + components
};

struct FileInfo {
    int64_t creation_time = 0;
    int64_t last_access_time = 0;
    int64_t last_write_time = 0;
    int64_t change_time = 0;
    uint64_t end_of_file = 0;
    uint64_t allocation_size = 0;
    uint32_t attributes = kAttributeNormal;
    bool directory = false;
};

struct DirectoryItem {
    std::string name;
    FileInfo info;
};

// Xbox FILE_OBJECT address -> our file, for the Io* functions that receive the object instead of a handle.
std::mutex g_file_objects_mutex;
std::unordered_map<uint32_t, FileObject*> g_file_objects;

void unregister_file_object(uint32_t address) {
    std::lock_guard<std::mutex> lock(g_file_objects_mutex);
    g_file_objects.erase(address);
}

}  // namespace

struct FileObject {
    enum class Kind { DiscFile, DiscDirectory, HostFile, HostDirectory, Volume } kind = Kind::Volume;
    Location location;
    XdvdfsImage::Entry disc_entry;
    HANDLE host = INVALID_HANDLE_VALUE;
    fs::path host_path;
    uint64_t position = 0;
    bool delete_on_close = false;
    std::mutex mutex;
    std::shared_ptr<const ArchiveOverlay> archive_mods;  // one of the game's archives with entries from mods
    uint64_t legal_fade = ~0ull;                         // the legal screen's byte to change (legal_fade_byte)

    std::vector<DirectoryItem> listing;
    size_t next_item = 0;
    bool listed = false;

    // A file handle can be waited on: the file object is signalled when its I/O completes (the game issues
    // asynchronous reads and then waits on the handle). Every request here completes before returning, so the
    // event is always signalled.
    XDispatcherHeader completion{};

    // What ObReferenceObjectByHandle hands out: the start of an Xbox FILE_OBJECT, for the XAPI code that reads
    // it. XGetFilePhysicalSortKey reads FsContext: the file's first sector on the disc (GDFX), or a flags byte
    // and an identifier at +0x1C on the hard disk (FATX).
    struct {
        uint16_t type = 5;  // IO_TYPE_FILE
        uint16_t flags = 0;
        uint32_t device_object = 0;
        uint32_t fs_context = 0;
        uint32_t fs_context2 = 0;
        uint32_t reserved[12] = {};
    } xbox;
    uint32_t fcb[8] = {};

    FileObject() {
        completion.type = kEventNotificationObject;
        completion.size = sizeof(XDispatcherHeader) / 4;
        completion.signal_state = 1;
        completion.wait_list_head = {address_of(&completion.wait_list_head), address_of(&completion.wait_list_head)};
        xbox.fs_context = address_of(fcb);
    }

    ~FileObject() {
        unregister_file_object(address_of(&xbox));
        if (host != INVALID_HANDLE_VALUE) CloseHandle(host);
        if (delete_on_close) {
            std::error_code ignored;
            fs::remove(host_path, ignored);
        }
    }
};

namespace {

const XdvdfsImage* g_disc = nullptr;
fs::path g_host_root;

bool tracing_saves() {
    static const bool on = GetEnvironmentVariableW(L"MC3_TRACE_SAVES", nullptr, 0) != 0;
    return on;
}

// MC3_TRACE_SAVES=1: what the game asks the file system and what it gets, with the game's address that asked, to compare
// a run that stops at "Checking for saved files" with one that goes on. Up to 3000 lines.
void trace_saves(void* caller, const char* format, ...) {
    static std::atomic<int> lines{0};
    if (!tracing_saves() || lines.fetch_add(1) >= 3000) return;
    char text[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    log_line("saves: from %08X: %s", static_cast<uint32_t>(reinterpret_cast<uintptr_t>(caller)), text);
}

// With it, every file on the disc: size and a hash of its first megabyte, to compare with a known good image (the check
// of the disc covers default.xbe only). No file's contents reach the log.
void log_disc_files(const XdvdfsImage& disc) {
    struct Item {
        std::string path;
        uint32_t size;
        uint64_t hash;
    };
    std::vector<Item> items;
    std::vector<uint8_t> buffer(1024 * 1024);
    const auto walk = [&](const auto& self, const XdvdfsImage::Entry& directory, const std::string& prefix) -> void {
        for (const XdvdfsImage::Entry& entry : disc.list(directory)) {
            const std::string path = prefix + entry.name;
            if (entry.is_directory) {
                self(self, entry, path + "\\");
                continue;
            }
            const size_t read = disc.read(entry, 0, buffer.data(), buffer.size());
            uint64_t hash = 0xCBF29CE484222325ull;
            for (size_t i = 0; i < read; ++i) hash = (hash ^ buffer[i]) * 0x100000001B3ull;
            items.push_back({path, entry.size, hash});
        }
    };
    walk(walk, disc.root(), "");
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.path < b.path; });
    for (const Item& item : items) {
        log_line("disc file: %s %u %016llX", item.path.c_str(), item.size, static_cast<unsigned long long>(item.hash));
    }
    log_line("disc file: %zu files", items.size());
}

std::mutex g_links_mutex;
std::unordered_map<std::string, std::string> g_symbolic_links;  // lower-case "\??\x:" -> device path

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool starts_with_ignore_case(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() && lower(text.substr(0, prefix.size())) == lower(prefix);
}

std::string ansi_string(const XAnsiString* string) {
    if (!string || !string->buffer) return {};
    return std::string(guest<const char>(string->buffer), string->length);
}

std::vector<std::string> split_path(const std::string& path) {
    std::vector<std::string> components;
    std::string current;
    for (char c : path) {
        if (c == '\\' || c == '/') {
            if (!current.empty()) components.push_back(std::move(current));
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) components.push_back(std::move(current));
    std::vector<std::string> normalized;
    for (std::string& component : components) {
        if (component == ".") continue;
        if (component == "..") {
            if (!normalized.empty()) normalized.pop_back();
            continue;
        }
        normalized.push_back(std::move(component));
    }
    return normalized;
}

std::string join_xbox(const std::string& device, const std::vector<std::string>& components) {
    std::string path = device;
    for (const std::string& component : components) path += "\\" + component;
    return path;
}

std::optional<Location> resolve_path(std::string path) {
    std::replace(path.begin(), path.end(), '/', '\\');

    // Drive letters: "\??\D:\x", also accepted without the "\??\" prefix.
    std::string link;
    if (starts_with_ignore_case(path, "\\??\\")) {
        const size_t end = path.find('\\', 4);
        link = path.substr(0, end);
        path = end == std::string::npos ? std::string{} : path.substr(end);
    } else if (path.size() >= 2 && path[1] == ':') {
        link = "\\??\\" + path.substr(0, 2);
        path = path.substr(2);
    }
    if (!link.empty()) {
        std::lock_guard<std::mutex> lock(g_links_mutex);
        const auto it = g_symbolic_links.find(lower(link));
        if (it == g_symbolic_links.end()) return std::nullopt;
        path = it->second + path;
    }

    Location location;
    const std::string kDisc = "\\Device\\CdRom0";
    const std::string kPartition = "\\Device\\Harddisk0\\Partition";
    std::string device;
    std::string rest;
    if (starts_with_ignore_case(path, kDisc)) {
        location.device = Device::Disc;
        device = kDisc;
        rest = path.substr(kDisc.size());
    } else if (starts_with_ignore_case(path, kPartition)) {
        size_t end = kPartition.size();
        while (end < path.size() && std::isdigit(static_cast<unsigned char>(path[end]))) ++end;
        if (end == kPartition.size()) return std::nullopt;
        location.device = Device::Partition;
        location.partition = static_cast<uint32_t>(std::stoul(path.substr(kPartition.size(), end - kPartition.size())));
        device = path.substr(0, end);
        rest = path.substr(end);
    } else {
        return std::nullopt;
    }
    if (!rest.empty() && rest[0] != '\\') return std::nullopt;
    location.components = split_path(rest);
    // FATX names have none of these: a component with a colon ("E:x") would replace the whole host path in
    // host_path_of, wildcards reach the Win32 calls, and bytes over 0x7F are not UTF-8 (fs::path would throw).
    for (const std::string& component : location.components) {
        if (component.find_first_of(":\"<>|*?") != std::string::npos) return std::nullopt;
        for (const char c : component) {
            if (static_cast<unsigned char>(c) >= 0x80) return std::nullopt;
        }
    }
    location.xbox_path = join_xbox(device, location.components);
    return location;
}

std::optional<Location> resolve_attributes(const XObjectAttributes* attributes) {
    constexpr uint32_t kDosDevicesDirectory = 0xFFFFFFFD;  // ObDosDevicesDirectory(): the "\??\" namespace
    std::string name = ansi_string(guest<XAnsiString>(attributes->object_name));
    if (attributes->root_directory == kDosDevicesDirectory) {
        // A name without a drive ("resources\vehicle\...", used for the car models) is relative to the title's
        // directory, D:.
        const bool has_drive = name.size() >= 2 && name[1] == ':';
        name = (has_drive || (!name.empty() && name[0] == '\\')) ? "\\??\\" + name : "\\??\\D:\\" + name;
    } else if (attributes->root_directory) {
        const std::optional<HandleEntry> root = lookup_handle(attributes->root_directory);
        if (!root || !root->file) return std::nullopt;
        name = root->file->location.xbox_path + "\\" + name;
    }
    return resolve_path(name);
}

fs::path host_path_of(const Location& location) {
    fs::path path = g_host_root / ("Partition" + std::to_string(location.partition));
    for (const std::string& component : location.components) {
        path /= fs::path(std::u8string(component.begin(), component.end()));
    }
    return path;
}

std::optional<XdvdfsImage::Entry> disc_entry_of(const Location& location) {
    std::string path;
    for (const std::string& component : location.components) path += "\\" + component;
    return g_disc->find(path);
}

int64_t file_time_of(const FILETIME& time) {
    return (static_cast<int64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

FileInfo disc_info(const XdvdfsImage::Entry& entry) {
    FileInfo info;
    info.directory = entry.is_directory;
    info.attributes = kAttributeReadOnly | (entry.is_directory ? kAttributeDirectory : 0);
    info.end_of_file = entry.is_directory ? 0 : entry.size;
    info.allocation_size = (info.end_of_file + 2047) & ~uint64_t{2047};
    return info;
}

std::optional<FileInfo> host_info(const fs::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return std::nullopt;
    FileInfo info;
    info.creation_time = file_time_of(data.ftCreationTime);
    info.last_access_time = file_time_of(data.ftLastAccessTime);
    info.last_write_time = file_time_of(data.ftLastWriteTime);
    info.change_time = info.last_write_time;
    info.directory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    info.attributes = info.directory ? kAttributeDirectory : kAttributeNormal;
    info.end_of_file = info.directory ? 0 : (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    info.allocation_size = (info.end_of_file + kClusterSize - 1) & ~uint64_t{kClusterSize - 1};
    return info;
}

std::optional<FileInfo> info_of(FileObject& file) {
    if (file.archive_mods) {
        std::optional<FileInfo> base = file.kind == FileObject::Kind::DiscFile ? disc_info(file.disc_entry)
                                                                               : host_info(file.host_path);
        if (!base) return base;
        FileInfo info = *base;
        info.end_of_file = file.archive_mods->size;
        info.allocation_size = (info.end_of_file + 2047) & ~uint64_t{2047};
        return info;
    }
    switch (file.kind) {
        case FileObject::Kind::DiscFile:
        case FileObject::Kind::DiscDirectory:
            return disc_info(file.disc_entry);
        case FileObject::Kind::HostFile:
        case FileObject::Kind::HostDirectory:
            return host_info(file.host_path);
        case FileObject::Kind::Volume: {
            FileInfo info;
            info.directory = true;
            info.attributes = kAttributeDirectory;
            return info;
        }
    }
    return std::nullopt;
}

// shortcut: by path, a disc file's size is the disc's even when mods or an archive's entries change it; the game opens
// the archives and the files it reads, which go through info_of(FileObject&).
std::optional<FileInfo> info_of(const Location& location) {
    if (location.device == Device::Disc) {
        const std::optional<XdvdfsImage::Entry> entry = disc_entry_of(location);
        if (!entry) return std::nullopt;
        return disc_info(*entry);
    }
    return host_info(host_path_of(location));
}

NTSTATUS status_from_win32(DWORD error) {
    switch (error) {
        case ERROR_FILE_NOT_FOUND: return kStatusObjectNameNotFound;
        case ERROR_PATH_NOT_FOUND: return kStatusObjectPathNotFound;
        case ERROR_FILE_EXISTS:
        case ERROR_ALREADY_EXISTS: return kStatusObjectNameCollision;
        case ERROR_ACCESS_DENIED:
        case ERROR_SHARING_VIOLATION: return kStatusAccessDenied;
        case ERROR_DISK_FULL: return kStatusDiskFull;
        case ERROR_DIR_NOT_EMPTY: return kStatusDirectoryNotEmpty;
        default: return kStatusUnsuccessful;
    }
}

std::shared_ptr<FileObject> file_from_handle(uint32_t handle) {
    const std::optional<HandleEntry> entry = lookup_handle(handle);
    return entry ? entry->file : nullptr;
}

void complete(XIoStatusBlock* io_status, NTSTATUS status, uint32_t information) {
    if (io_status) {
        io_status->status = status;
        io_status->information = information;
    }
}

// Asynchronous requests complete synchronously: signal the event and run the APC right away.
void finish_request(uint32_t event, uint32_t apc_routine, uint32_t apc_context, XIoStatusBlock* io_status) {
    if (event) {
        if (const uint32_t object = object_from_handle(event)) set_event(object);
    }
    if (apc_routine) {
        reinterpret_cast<void(__stdcall*)(uint32_t, XIoStatusBlock*, uint32_t)>(static_cast<uintptr_t>(apc_routine))(
            apc_context, io_status, 0);
    }
}

// mods\<path on the disc> in the data folder: a file read instead of the disc's, read-only. It replaces a file of the
// disc only: the game's directory listings stay the disc's.
const fs::path& mods_folder() {
    static const fs::path folder = [] {
        const fs::path path = data_directory() / "mods";
        std::error_code error;
        if (fs::is_directory(path, error)) log_line("mods: folder %s in use", path.string().c_str());
        return path;
    }();
    return folder;
}

// Then the translation's files (translation.cpp), when one is on: a mod of the player's comes first.
bool open_mod(const Location& location, FileObject& file) {
    std::error_code error;
    static const bool any = fs::is_directory(mods_folder(), error);
    fs::path path;
    for (const fs::path* folder : {any ? &mods_folder() : nullptr, &translation_folder()}) {
        if (!folder || folder->empty()) continue;
        path = *folder;
        for (const std::string& component : location.components) {
            path /= fs::path(std::u8string(component.begin(), component.end()));
        }
        if (fs::is_regular_file(path, error)) break;
        path.clear();
    }
    if (path.empty()) return false;
    file.host = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file.host == INVALID_HANDLE_VALUE) {
        log_line("mods: cannot open %s (error %lu): reading the disc's file", path.string().c_str(), GetLastError());
        return false;
    }
    file.host_path = path;
    file.kind = FileObject::Kind::HostFile;
    log_line("mods: %s", path.string().c_str());
    return true;
}

NTSTATUS open_disc(const Location& location, uint32_t disposition, uint32_t options, FileObject& file,
                   uint32_t* information) {
    if (location.components.empty() && !(options & kFileDirectoryFile)) {
        file.kind = FileObject::Kind::Volume;
        *information = kInfoOpened;
        return kStatusSuccess;
    }
    if (disposition == kFileOpen && !(options & kFileDirectoryFile) && open_mod(location, file)) {
        *information = kInfoOpened;
        return kStatusSuccess;
    }
    const std::optional<XdvdfsImage::Entry> entry = disc_entry_of(location);
    if (!entry) {
        if (disposition == kFileCreate || disposition == kFileOpenIf || disposition == kFileOverwriteIf ||
            disposition == kFileSupersede) {
            return kStatusAccessDenied;  // read-only media
        }
        Location parent = location;
        parent.components.pop_back();
        return parent.components.empty() || disc_entry_of(parent) ? kStatusObjectNameNotFound
                                                                  : kStatusObjectPathNotFound;
    }
    if ((options & kFileDirectoryFile) && !entry->is_directory) return kStatusNotADirectory;
    if ((options & kFileNonDirectoryFile) && entry->is_directory) return kStatusFileIsADirectory;
    if (disposition == kFileCreate) return kStatusObjectNameCollision;
    if (disposition == kFileOverwrite || disposition == kFileOverwriteIf || disposition == kFileSupersede) {
        return kStatusAccessDenied;
    }
    file.kind = entry->is_directory ? FileObject::Kind::DiscDirectory : FileObject::Kind::DiscFile;
    file.disc_entry = *entry;
    *information = kInfoOpened;
    return kStatusSuccess;
}

// The file's bytes as opened, before the mods of its entries: the disc's or the host file's (mods, translation).
size_t read_unmodded(const FileObject& file, uint64_t offset, void* destination, size_t size) {
    if (file.kind == FileObject::Kind::DiscFile) return g_disc->read(file.disc_entry, offset, destination, size);
    OVERLAPPED overlapped{};
    overlapped.Offset = static_cast<DWORD>(offset);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    DWORD count = 0;
    ReadFile(file.host, destination, static_cast<DWORD>(size), &count, &overlapped);
    return count;
}

uint64_t unmodded_size(const FileObject& file) {
    if (file.kind == FileObject::Kind::DiscFile) return file.disc_entry.size;
    LARGE_INTEGER size{};
    return GetFileSizeEx(file.host, &size) ? static_cast<uint64_t>(size.QuadPart) : 0;
}

// assets_x.dat and assets_x.dat_1 to _5 (archive_mods.h), whichever copy is open: the disc's, mods' or the
// translation's. Each copy's overlay is made once, at its first opening, and kept.
void attach_archive_mods(FileObject& file) {
    if (file.location.components.empty() || file.kind == FileObject::Kind::DiscDirectory) return;
    const std::string name = lower(file.location.components.back());
    if (name != "assets_x.dat" && !name.starts_with("assets_x.dat_")) return;
    static const std::map<std::string, fs::path> mods = [] {
        std::error_code error;
        return fs::is_directory(mods_folder(), error) ? mod_files(mods_folder()) : std::map<std::string, fs::path>{};
    }();
    if (mods.empty()) return;
    static std::mutex mutex;
    static std::unordered_map<std::string, std::shared_ptr<const ArchiveOverlay>> overlays;
    const std::string key = file.kind == FileObject::Kind::DiscFile ? "disc:" + name : file.host_path.string();
    std::lock_guard<std::mutex> lock(mutex);
    if (const auto known = overlays.find(key); known != overlays.end()) {
        file.archive_mods = known->second;
        return;
    }
    // New files go to the archive with the deepest folder of their path, from the names of the disc's six archives.
    static const std::map<std::string, std::vector<std::string>> additions = [] {
        static const char* const kArchives[] = {"assets_x.dat",   "assets_x.dat_1", "assets_x.dat_2",
                                                "assets_x.dat_3", "assets_x.dat_4", "assets_x.dat_5"};
        std::vector<std::vector<std::string>> archives;
        for (const char* archive : kArchives) {
            std::vector<uint8_t> head;
            if (const std::optional<XdvdfsImage::Entry> entry = g_disc->find(std::string("\\") + archive)) {
                head.resize(16);
                if (g_disc->read(*entry, 0, head.data(), 16) == 16 && std::memcmp(head.data(), "Dave", 4) == 0) {
                    uint32_t sizes[2];
                    std::memcpy(sizes, &head[8], sizeof(sizes));
                    head.resize(0x800 + static_cast<size_t>(sizes[0]) + sizes[1]);
                    if (head.size() > entry->size || g_disc->read(*entry, 0, head.data(), head.size()) != head.size()) head.clear();
                }
            }
            archives.push_back(dave_entry_names(head));
        }
        const auto on_disc = [](const std::string& path) {
            std::string xbox = "\\" + path;
            std::replace(xbox.begin(), xbox.end(), '/', '\\');
            return g_disc->find(xbox).has_value();
        };
        std::map<std::string, std::vector<std::string>> result;
        const std::vector<std::vector<std::string>> assigned = assign_additions(archives, mods, on_disc);
        for (size_t i = 0; i < assigned.size(); ++i) result[kArchives[i]] = assigned[i];
        return result;
    }();
    const ArchiveRead base = [&file](uint64_t offset, void* destination, size_t size) {
        return read_unmodded(file, offset, destination, size);
    };
    const auto gains = additions.find(name);
    std::shared_ptr<const ArchiveOverlay> overlay = make_archive_overlay(
        base, unmodded_size(file), mods, gains != additions.end() ? gains->second : std::vector<std::string>{});
    if (overlay) {
        log_line("mods: %s: %zu entries from mods", key.c_str(), overlay->replaced.size());
        for (const std::string& entry : overlay->replaced) log_line("mods:   %s", entry.c_str());
    }
    overlays.emplace(key, overlay);
    file.archive_mods = std::move(overlay);
}

// A raw partition (Partition0 holds XAPI's cache database) can be held by another program, for a moment or for good:
// cloud sync with the data folder in OneDrive, an antivirus; or be read-only. The game quits if it does not open
// (mc3port issue 42). So: share everything, wait a little, and else use an empty one in the temporary folder, which
// the game fills in as on a first start.
HANDLE open_raw_partition(const fs::path& raw, uint32_t partition) {
    const auto open = [](const fs::path& path) {
        return CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    };
    // The partitions given up on: the rest of the session stays on the spare, never half on each file.
    static std::atomic<uint32_t> spared{0};
    const uint32_t bit = 1u << (partition & 31);
    const std::string name = raw.filename().string();
    std::error_code ignored;
    const fs::path spare = fs::temp_directory_path(ignored) /
                           ("mc3port-" + std::to_string(GetCurrentProcessId()) + "-" + name);
    DWORD error = ERROR_SUCCESS;  // the game only gets "access denied", the log says which it was
    if (!(spared & bit)) {
        HANDLE handle = open(raw);
        if (handle != INVALID_HANDLE_VALUE) return handle;
        error = GetLastError();
        for (int attempt = 0; attempt < 30 && handle == INVALID_HANDLE_VALUE; ++attempt) {
            Sleep(100);
            handle = open(raw);
        }
        if (handle != INVALID_HANDLE_VALUE) {
            log_line("files: %s was busy (Windows error %lu), opened after waiting", name.c_str(), error);
            return handle;
        }
        spared |= bit;
        log_line("files: cannot open %s (Windows error %lu): using an empty one in the temporary folder",
                 name.c_str(), error);
    } else {
        log_line("files: %s: the one in the temporary folder again", name.c_str());
    }
    const HANDLE handle = open(spare);
    if (handle == INVALID_HANDLE_VALUE) {
        if (error == ERROR_SUCCESS) error = GetLastError();
        log_line("files: no spare %s either (Windows error %lu)", name.c_str(), GetLastError());
        SetLastError(error);
    }
    return handle;
}

NTSTATUS open_host(const Location& location, uint32_t access, uint32_t disposition, uint32_t options, FileObject& file,
                   uint32_t* information) {
    file.host_path = host_path_of(location);
    if (location.components.empty() && !(options & kFileDirectoryFile)) {
        // Raw sector access to a partition (Partition0 is the whole disk: XAPI keeps its cache partition
        // database there). Backed by a sparse file; never-written sectors read as zeros.
        const fs::path raw = g_host_root / ("Partition" + std::to_string(location.partition) + ".raw");
        file.host = open_raw_partition(raw, location.partition);
        if (file.host == INVALID_HANDLE_VALUE) return status_from_win32(GetLastError());
        file.kind = FileObject::Kind::Volume;
        *information = kInfoOpened;
        return kStatusSuccess;
    }
    std::error_code error;
    const bool exists = fs::exists(file.host_path, error);
    const bool is_directory = exists && fs::is_directory(file.host_path, error);

    if (is_directory || (!exists && (options & kFileDirectoryFile))) {
        if ((options & kFileNonDirectoryFile) && is_directory) return kStatusFileIsADirectory;
        if (exists) {
            if (disposition == kFileCreate) return kStatusObjectNameCollision;
            *information = kInfoOpened;
        } else {
            if (disposition != kFileCreate && disposition != kFileOpenIf) return kStatusObjectNameNotFound;
            if (!fs::exists(file.host_path.parent_path(), error)) return kStatusObjectPathNotFound;
            if (!CreateDirectoryW(file.host_path.c_str(), nullptr)) return status_from_win32(GetLastError());
            *information = kInfoCreated;
        }
        file.kind = FileObject::Kind::HostDirectory;
        return kStatusSuccess;
    }
    if (exists && (options & kFileDirectoryFile)) return kStatusNotADirectory;

    DWORD creation = OPEN_EXISTING;
    switch (disposition) {
        case kFileSupersede: creation = CREATE_ALWAYS; break;
        case kFileOpen: creation = OPEN_EXISTING; break;
        case kFileCreate: creation = CREATE_NEW; break;
        case kFileOpenIf: creation = OPEN_ALWAYS; break;
        case kFileOverwrite: creation = TRUNCATE_EXISTING; break;
        case kFileOverwriteIf: creation = CREATE_ALWAYS; break;
        default: return kStatusInvalidParameter;
    }
    const bool writable = (access & kWriteAccessMask) != 0 || creation != OPEN_EXISTING;
    file.host = CreateFileW(file.host_path.c_str(), GENERIC_READ | (writable ? GENERIC_WRITE : 0) | DELETE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, creation,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file.host == INVALID_HANDLE_VALUE) return status_from_win32(GetLastError());
    const bool existed = GetLastError() == ERROR_ALREADY_EXISTS;
    switch (creation) {
        case CREATE_ALWAYS: *information = existed ? (disposition == kFileSupersede ? kInfoSuperseded : kInfoOverwritten)
                                                   : kInfoCreated; break;
        case OPEN_ALWAYS: *information = existed ? kInfoOpened : kInfoCreated; break;
        case CREATE_NEW: *information = kInfoCreated; break;
        case TRUNCATE_EXISTING: *information = kInfoOverwritten; break;
        default: *information = kInfoOpened; break;
    }
    file.kind = FileObject::Kind::HostFile;
    file.delete_on_close = (options & kFileDeleteOnClose) != 0;
    return kStatusSuccess;
}

// skip_intro: the films at start (Rockstar, Rockstar San Diego, the game's intro) are reported missing and the game
// goes on to the next one, then to its legal screen. The logos ignore the controller; the intro ends with A, but half
// a second of its sound was heard before a scripted A ended it. The game plays the intro again when the title screen
// is left alone: that one is shown, so the film is missing only until the legal screen has opened.
std::atomic<bool> g_start_films_over{false};
bool skip_intro_video(const std::string& xbox_path) {
    if (setting("skip_intro") == 0) return false;
    const std::string path = lower(xbox_path);
    return path == "\\device\\cdrom0\\video\\rockstar.bik" || path == "\\device\\cdrom0\\video\\sdlogo.bik" ||
           (path == "\\device\\cdrom0\\video\\mc3intro.bik" && !g_start_films_over);
}

// A loading screen missing from the disc image (issue 52: an image without loadscreen_career_tournament_AtlDubOne.xbck).
// The game does not check that the file opened and crashes at 0x66A04 reading an empty movie. Another one is opened
// instead: one of the game's plain city pictures, of the same city when the name tells it (..._d05, ..._AtlDubOne).
// The files are the same movie with another picture.
NTSTATUS open_other_loading_screen(Location& location, uint32_t disposition, uint32_t options, FileObject& file,
                                   uint32_t* information) {
    const std::string path = lower(location.xbox_path);
    if (path.find("\\flash\\loadscreen_") == std::string::npos) return kStatusObjectNameNotFound;
    char city = path[path.rfind('_') + 1];
    if (city != 'a' && city != 'd' && city != 't') city = 's';
    for (const char* kind : {"loadscreen_career_filler_", "loadscreen_arcade_"}) {
        Location other = location;
        other.components.back() = std::string(kind) + city + ".xbck";
        other.xbox_path = location.xbox_path.substr(0, path.rfind('\\') + 1) + other.components.back();
        if (open_disc(other, disposition, options, file, information) < 0) continue;
        log_line("disc: %s is not in the disc image, %s shown instead", location.components.back().c_str(),
                 other.components.back().c_str());
        location = file.location = other;
        return kStatusSuccess;
    }
    return kStatusObjectNameNotFound;
}

NTSTATUS __stdcall NtCreateFile(uint32_t* file_handle, uint32_t desired_access, const XObjectAttributes* attributes,
                                XIoStatusBlock* io_status, const int64_t* /*allocation_size*/,
                                uint32_t /*file_attributes*/, uint32_t /*share_access*/, uint32_t disposition,
                                uint32_t options) {
    hold_loading_screen();
    const std::string name = ansi_string(guest<XAnsiString>(attributes->object_name));
    std::optional<Location> location = resolve_attributes(attributes);
    if (!location) {
        log_line("NtCreateFile: cannot resolve '%s' (root directory %08X)", name.c_str(), attributes->root_directory);
        complete(io_status, kStatusObjectPathNotFound, 0);
        return kStatusObjectPathNotFound;
    }
    auto file = std::make_shared<FileObject>();
    file->location = *location;
    uint32_t information = 0;
    NTSTATUS status = location->device == Device::Disc
                          ? open_disc(*location, disposition, options, *file, &information)
                          : open_host(*location, desired_access, disposition, options, *file, &information);
    if (status == kStatusObjectNameNotFound && location->device == Device::Disc) {
        status = open_other_loading_screen(*location, disposition, options, *file, &information);
    }
    if (status >= 0 && skip_intro_video(location->xbox_path)) status = kStatusObjectNameNotFound;
    if (status >= 0 && location->device == Device::Disc) attach_archive_mods(*file);
    log_line("NtCreateFile('%s' -> %s, disposition %u, options %X) = %08X", name.c_str(),
             location->xbox_path.c_str(), disposition, options, static_cast<uint32_t>(status));
    if (status >= 0) input_note_file_opened(location->xbox_path);
    if (status >= 0 && lower(location->xbox_path).find("\\flash\\loadscreen_") != std::string::npos) note_loading_screen();
    if (status >= 0) {  // the legal screen, until the game opens another screen or a film
        const std::string path = lower(location->xbox_path);
        if (path.find("\\flash\\legal") != std::string::npos && path.ends_with("_x.xbck")) {
            std::vector<uint8_t> bytes;
            if (file->kind == FileObject::Kind::DiscFile) {
                bytes.resize(static_cast<size_t>(std::min<uint64_t>(unmodded_size(*file), 1 << 20)));
                bytes.resize(read_unmodded(*file, 0, bytes.data(), bytes.size()));
                if (const size_t at = legal_fade_byte(bytes); at != SIZE_MAX) file->legal_fade = at;
            }
            legal_screen_opened(path, bytes);
            g_start_films_over = true;
        } else if (path.find("\\flash\\") != std::string::npos || path.find("\\video\\") != std::string::npos) {
            legal_screen_closed();
        }
    }
    complete(io_status, status, information);
    if (status < 0) return status;
    if (location->device == Device::Disc) {
        file->fcb[0] = file->disc_entry.sector;
    } else {
        file->fcb[7] = static_cast<uint32_t>(std::hash<std::string>{}(location->xbox_path));
    }
    const uint32_t xbox_object = address_of(&file->xbox);
    {
        std::lock_guard<std::mutex> lock(g_file_objects_mutex);
        g_file_objects[xbox_object] = file.get();
    }
    HandleEntry entry{xbox_object, std::move(file)};
    entry.wait_object = address_of(&entry.file->completion);
    *file_handle = create_handle(std::move(entry));
    return status;
}

NTSTATUS __stdcall NtOpenFile(uint32_t* file_handle, uint32_t desired_access, const XObjectAttributes* attributes,
                              XIoStatusBlock* io_status, uint32_t share_access, uint32_t open_options) {
    return NtCreateFile(file_handle, desired_access, attributes, io_status, nullptr, 0, share_access, kFileOpen,
                        open_options);
}

// MC3_DISC_MBPS=<MB/s> (and MC3_DISC_SEEK_MS, 80 by default): disc reads take as long as from a DVD drive, about
// 6 MB/s on the Xbox, plus a seek away from where the last read ended. A disc image reads at once: this finds the
// bugs that hides, such as the game's wait for XACT's reads.
void slow_disc_read(uint64_t position, uint32_t bytes) {
    static const double rate = [] {
        char value[16] = {};
        return GetEnvironmentVariableA("MC3_DISC_MBPS", value, sizeof(value)) ? std::atof(value) : 0.0;
    }();
    if (rate <= 0) return;
    static const double seek = [] {
        char value[16] = {};
        return GetEnvironmentVariableA("MC3_DISC_SEEK_MS", value, sizeof(value)) ? std::atof(value) : 80.0;
    }();
    static std::atomic<uint64_t> next{0};
    const double ms = bytes / (rate * 1000.0) + (next.exchange(position + bytes) != position ? seek : 0.0);
    ProfileScope scope(ProfileTime::file_reads);
    Sleep(static_cast<DWORD>(ms));
}

// The music's next piece, read ahead by a thread of its own (read_ahead.h). Only the pieces a song goes on with, 360 KB
// one after the other: a song's first one is not known before, and the short reads (voices, the banks' headers) jump.
// Two of them: a song that fades out is still read to its end while the next one starts.
ReadAhead g_music_ahead[2];
std::atomic<int> g_music_last{0};  // the one used last: a new song takes the other
constexpr uint32_t kMusicPiece = 0x10000;  // the shorter ones are not a song's

bool is_music(const FileObject& file, uint32_t length) {
    return length >= kMusicPiece && lower(file.location.xbox_path).find("\\audio\\xstreams\\") != std::string::npos;
}

void read_music_ahead(int song, const XdvdfsImage::Entry& entry, uint64_t offset, uint32_t length) {
    static std::once_flag started;
    std::call_once(started, [] {
        for (ReadAhead& ahead : g_music_ahead) {
            std::thread([&ahead] {
                if (const unsigned long cores = emulation_cores()) SetThreadAffinityMask(GetCurrentThread(), cores);
                for (;;) ahead.read_next();
            }).detach();
        }
    });
    g_music_last = song;
    g_music_ahead[song].ask(entry.sector, offset, length, [entry](uint64_t at, void* destination, size_t size) {
        LARGE_INTEGER start, end, frequency;
        QueryPerformanceCounter(&start);
        const size_t read = g_disc->read(entry, at, destination, size);
        QueryPerformanceCounter(&end);
        QueryPerformanceFrequency(&frequency);
        slow_disc_read(entry.sector * 2048ull + at, static_cast<uint32_t>(read));
        const double ms = static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
        if (ms >= 20) {
            log_line("disc: music read ahead in %.1f ms, off the game's thread (offset %llX, %X bytes)", ms,
                     static_cast<unsigned long long>(at), static_cast<uint32_t>(size));
        }
        return read;
    });
}

NTSTATUS __stdcall NtReadFile(uint32_t handle, uint32_t event, uint32_t apc_routine, uint32_t apc_context,
                              XIoStatusBlock* io_status, void* buffer, uint32_t length, const int64_t* byte_offset) {
    ProfileScope scope(ProfileTime::file_reads);
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    std::lock_guard<std::mutex> lock(file->mutex);
    uint64_t offset = file->position;
    if (byte_offset && *byte_offset != kUseFilePointerPosition) offset = static_cast<uint64_t>(*byte_offset);

    NTSTATUS status = kStatusSuccess;
    uint32_t read = 0;
    if (file->archive_mods) {
        const ArchiveRead base = [&file](uint64_t at, void* destination, size_t size) {
            const size_t done = read_unmodded(*file, at, destination, size);
            if (file->kind == FileObject::Kind::DiscFile) slow_disc_read(file->disc_entry.sector * 2048ull + at, done);
            return done;
        };
        read = static_cast<uint32_t>(read_archive_overlay(*file->archive_mods, base, offset, buffer, length));
        if (read == 0 && length) status = offset >= file->archive_mods->size ? kStatusEndOfFile : kStatusUnsuccessful;
    } else if (file->kind == FileObject::Kind::DiscFile) {
        const bool music = is_music(*file, length);
        const auto in_memory = [&](int i) { return music && g_music_ahead[i].take(file->disc_entry.sector, offset, buffer, length); };
        const int song = in_memory(0) ? 0 : in_memory(1) ? 1 : -1;
        if (offset >= file->disc_entry.size && length) {
            status = kStatusEndOfFile;
        } else if (song >= 0) {
            read = length;
        } else {
            // Timed with the performance counter (GetTickCount64 moves in steps of 15.6 ms), with the thread's own CPU
            // time over the read: a read that is slow while the thread ran is the drive or Windows, one where the
            // thread hardly ran waited to be scheduled (issue 29: reads of 80-200 ms on an NVMe drive in 0.4.2, none
            // of it waiting for another read).
            LARGE_INTEGER start, end, frequency;
            FILETIME created, exited, kernel_before, user_before, kernel_after, user_after;
            GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel_before, &user_before);
            QueryPerformanceCounter(&start);
            read = static_cast<uint32_t>(g_disc->read(file->disc_entry, offset, buffer, length));
            QueryPerformanceCounter(&end);
            GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel_after, &user_after);
            if (read == 0 && length) {
                status = kStatusUnsuccessful;
                // The game goes on with whatever the buffer held, so a damaged or incomplete image shows only as a
                // crash later, in the game's code (issue #22): the first ones are named here.
                static std::atomic<int> failures{0};
                if (failures++ < 20) {
                    log_line("disc: read of %s failed (offset %llX, %X bytes, file of %llX bytes): the disc image is "
                             "incomplete or cannot be read",
                             file->location.xbox_path.c_str(), static_cast<unsigned long long>(offset), length,
                             static_cast<unsigned long long>(file->disc_entry.size));
                }
            }
            slow_disc_read(file->disc_entry.sector * 2048ull + offset, read);
            // A read the game waits on shows as a hitch: which file, and whether the game asked for it to be
            // asynchronous (an event or an APC), which a disc image answers at once anyway.
            // Of that, how long it waited for another thread's read of the image (the reads take turns): a short read
            // of the music behind a long one of the city is a wait, a slow drive is a read (issue 29).
            QueryPerformanceFrequency(&frequency);
            const double ms = static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
            if (ms >= 20) {
                const auto ticks = [](const FILETIME& t) { return (static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
                const double cpu_ms = static_cast<double>(ticks(kernel_after) + ticks(user_after) - ticks(kernel_before) -
                                                          ticks(user_before)) / 10000.0;
                const unsigned long long waited = XdvdfsImage::last_read_wait_us() / 1000;
                log_line("disc: read of %s took %.1f ms (thread %lu, priority %d, ran %.1f ms of it), %llu waiting for "
                         "another read (offset %llX, %X bytes%s)",
                         file->location.xbox_path.c_str(), ms, GetCurrentThreadId(), GetThreadPriority(GetCurrentThread()),
                         cpu_ms, waited, static_cast<unsigned long long>(offset), length,
                         event || apc_routine ? ", asked async" : "");
            }
        }
        if (music && read == length) read_music_ahead(song >= 0 ? song : 1 - g_music_last, file->disc_entry, offset + read, length);
    } else if (file->host != INVALID_HANDLE_VALUE) {
        OVERLAPPED overlapped{};
        overlapped.Offset = static_cast<DWORD>(offset);
        overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
        DWORD count = 0;
        const bool ok = ReadFile(file->host, buffer, length, &count, &overlapped) != 0;
        if (file->kind == FileObject::Kind::Volume) {
            std::memset(static_cast<uint8_t*>(buffer) + count, 0, length - count);
            count = length;
            log_line("raw read %s offset %llX length %X", file->location.xbox_path.c_str(),
                     static_cast<unsigned long long>(offset), length);
        } else if (!ok) {
            status = GetLastError() == ERROR_HANDLE_EOF ? kStatusEndOfFile : status_from_win32(GetLastError());
        } else if (count == 0 && length) {
            status = kStatusEndOfFile;
        }
        read = count;
    } else {
        log_line("NtReadFile on %s: not readable", file->location.xbox_path.c_str());
        status = kStatusInvalidParameter;
    }
    file->position = offset + read;
    if (file->legal_fade >= offset && file->legal_fade < offset + read)
        static_cast<uint8_t*>(buffer)[file->legal_fade - offset] = kLegalFadeUntil;
    if (file->kind != FileObject::Kind::DiscFile) {
        if (read) achievements_file_read(file->location.xbox_path);
        trace_saves(_ReturnAddress(), "read %s offset %llX length %X -> %08X, %X bytes", file->location.xbox_path.c_str(),
                    static_cast<unsigned long long>(offset), length, static_cast<uint32_t>(status), read);
    }
    // Windows' write watch does not see what its own I/O writes; textures loaded from disc must be re-read.
    mark_physical_written(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buffer)), read);
    complete(io_status, status, read);
    finish_request(event, apc_routine, apc_context, io_status);
    return status;
}

NTSTATUS __stdcall NtWriteFile(uint32_t handle, uint32_t event, uint32_t apc_routine, uint32_t apc_context,
                               XIoStatusBlock* io_status, const void* buffer, uint32_t length,
                               const int64_t* byte_offset) {
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    if (file->host == INVALID_HANDLE_VALUE) {
        log_line("NtWriteFile on %s: read-only", file->location.xbox_path.c_str());
        complete(io_status, kStatusAccessDenied, 0);
        return kStatusAccessDenied;
    }
    std::lock_guard<std::mutex> lock(file->mutex);
    uint64_t offset = file->position;
    if (byte_offset && *byte_offset == kWriteToEndOfFile) {
        LARGE_INTEGER size;
        GetFileSizeEx(file->host, &size);
        offset = static_cast<uint64_t>(size.QuadPart);
    } else if (byte_offset && *byte_offset != kUseFilePointerPosition) {
        offset = static_cast<uint64_t>(*byte_offset);
    }
    OVERLAPPED overlapped{};
    overlapped.Offset = static_cast<DWORD>(offset);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    DWORD written = 0;
    const NTSTATUS status =
        WriteFile(file->host, buffer, length, &written, &overlapped) ? kStatusSuccess : status_from_win32(GetLastError());
    file->position = offset + written;
    trace_saves(_ReturnAddress(), "write %s offset %llX length %X -> %08X, %X bytes", file->location.xbox_path.c_str(),
                static_cast<unsigned long long>(offset), length, static_cast<uint32_t>(status), written);
    if (file->kind == FileObject::Kind::Volume) {
        log_line("raw write %s offset %llX length %X", file->location.xbox_path.c_str(),
                 static_cast<unsigned long long>(offset), length);
    }
    complete(io_status, status, written);
    finish_request(event, apc_routine, apc_context, io_status);
    return status;
}

#pragma pack(push, 1)
struct XFileBasicInformation {
    int64_t creation_time, last_access_time, last_write_time, change_time;
    uint32_t file_attributes;
    uint32_t padding;
};
struct XFileStandardInformation {
    uint64_t allocation_size, end_of_file;
    uint32_t number_of_links;
    uint8_t delete_pending, directory;
    uint8_t padding[2];
};
struct XFileNetworkOpenInformation {
    int64_t creation_time, last_access_time, last_write_time, change_time;
    uint64_t allocation_size, end_of_file;
    uint32_t file_attributes;
    uint32_t padding;
};
struct XFileDirectoryInformation {
    uint32_t next_entry_offset, file_index;
    int64_t creation_time, last_access_time, last_write_time, change_time;
    uint64_t end_of_file, allocation_size;
    uint32_t file_attributes, file_name_length;
    char file_name[1];
};
struct XFileFsSizeInformation {
    uint64_t total_allocation_units, available_allocation_units;
    uint32_t sectors_per_allocation_unit, bytes_per_sector;
};
struct XFileFsFullSizeInformation {
    uint64_t total_allocation_units, caller_available_allocation_units, actual_available_allocation_units;
    uint32_t sectors_per_allocation_unit, bytes_per_sector;
};
struct XFileFsDeviceInformation {
    uint32_t device_type, characteristics;
};
#pragma pack(pop)

void fill_network_open(XFileNetworkOpenInformation* out, const FileInfo& info) {
    *out = XFileNetworkOpenInformation{info.creation_time, info.last_access_time, info.last_write_time,
                                       info.change_time,   info.allocation_size,  info.end_of_file,
                                       info.attributes,    0};
}

enum : uint32_t {
    kFileDirectoryInformationClass = 1,
    kFileBasicInformationClass = 4,
    kFileStandardInformationClass = 5,
    kFileDispositionInformationClass = 13,
    kFilePositionInformationClass = 14,
    kFileAllocationInformationClass = 19,
    kFileEndOfFileInformationClass = 20,
    kFileNetworkOpenInformationClass = 34,
};

NTSTATUS __stdcall NtQueryInformationFile(uint32_t handle, XIoStatusBlock* io_status, void* information,
                                          uint32_t length, uint32_t information_class) {
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    std::lock_guard<std::mutex> lock(file->mutex);
    const std::optional<FileInfo> info = info_of(*file);
    if (file->kind != FileObject::Kind::DiscFile) {
        trace_saves(_ReturnAddress(), "information %s class %u -> %s, size %llu", file->location.xbox_path.c_str(),
                    information_class, info ? "found" : "not found",
                    static_cast<unsigned long long>(info ? info->end_of_file : 0));
    }
    if (!info) {
        complete(io_status, kStatusUnsuccessful, 0);
        return kStatusUnsuccessful;
    }
    uint32_t size = 0;
    switch (information_class) {
        case kFileBasicInformationClass:
            size = sizeof(XFileBasicInformation);
            if (length < size) break;
            *static_cast<XFileBasicInformation*>(information) = XFileBasicInformation{
                info->creation_time, info->last_access_time, info->last_write_time, info->change_time,
                info->attributes, 0};
            break;
        case kFileStandardInformationClass:
            size = sizeof(XFileStandardInformation);
            if (length < size) break;
            *static_cast<XFileStandardInformation*>(information) = XFileStandardInformation{
                info->allocation_size, info->end_of_file, 1, file->delete_on_close ? uint8_t{1} : uint8_t{0},
                info->directory ? uint8_t{1} : uint8_t{0}, {}};
            break;
        case kFilePositionInformationClass:
            size = sizeof(uint64_t);
            if (length < size) break;
            std::memcpy(information, &file->position, size);
            break;
        case kFileNetworkOpenInformationClass:
            size = sizeof(XFileNetworkOpenInformation);
            if (length < size) break;
            fill_network_open(static_cast<XFileNetworkOpenInformation*>(information), *info);
            break;
        default:
            log_line("NtQueryInformationFile: class %u not implemented", information_class);
            complete(io_status, kStatusInvalidParameter, 0);
            return kStatusInvalidParameter;
    }
    if (length < size) {
        complete(io_status, kStatusBufferTooSmall, 0);
        return kStatusBufferTooSmall;
    }
    complete(io_status, kStatusSuccess, size);
    return kStatusSuccess;
}

NTSTATUS __stdcall NtSetInformationFile(uint32_t handle, XIoStatusBlock* io_status, const void* information,
                                        uint32_t /*length*/, uint32_t information_class) {
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    std::lock_guard<std::mutex> lock(file->mutex);
    NTSTATUS status = kStatusSuccess;
    switch (information_class) {
        case kFilePositionInformationClass:
            std::memcpy(&file->position, information, sizeof(uint64_t));
            break;
        case kFileEndOfFileInformationClass: {
            if (file->kind != FileObject::Kind::HostFile) {
                status = kStatusAccessDenied;
                break;
            }
            LARGE_INTEGER end;
            std::memcpy(&end.QuadPart, information, sizeof(end.QuadPart));
            if (!SetFilePointerEx(file->host, end, nullptr, FILE_BEGIN) || !SetEndOfFile(file->host)) {
                status = status_from_win32(GetLastError());
            }
            break;
        }
        case kFileDispositionInformationClass:
            if (file->kind == FileObject::Kind::DiscFile || file->kind == FileObject::Kind::DiscDirectory) {
                status = kStatusCannotDelete;
            } else {
                file->delete_on_close = *static_cast<const uint8_t*>(information) != 0;
            }
            break;
        case kFileBasicInformationClass:
        case kFileAllocationInformationClass:
            break;  // timestamps and preallocation do not matter on the host
        default:
            log_line("NtSetInformationFile: class %u not implemented", information_class);
            status = kStatusInvalidParameter;
            break;
    }
    complete(io_status, status, 0);
    return status;
}

// FileFsAttributeInformation; Xbox file system names are 8-bit: "GDFX" for the disc, "FATX" for the hard disk.
struct XFileFsAttributeInformation {
    uint32_t attributes;
    int32_t maximum_component_name_length;
    uint32_t name_length;
    char name[4];
};

// Shared by NtQueryVolumeInformationFile and IoQueryVolumeInformation.
NTSTATUS query_volume(const FileObject& file, XIoStatusBlock* io_status, void* information, uint32_t length,
                      uint32_t information_class) {
    const bool disc = file.location.device == Device::Disc;
    // Plenty of room on the "hard disk", reported in 16 KB clusters like FATX.
    const uint64_t total_units = disc ? 0x4000000000ull / kClusterSize / 16 : 0x100000000ull / kClusterSize;
    const uint64_t free_units = disc ? 0 : 0x40000000ull / kClusterSize;
    uint32_t size = 0;
    switch (information_class) {
        case 3:  // FileFsSizeInformation
            size = sizeof(XFileFsSizeInformation);
            if (length >= size) {
                *static_cast<XFileFsSizeInformation*>(information) =
                    XFileFsSizeInformation{total_units, free_units, kClusterSize / kBytesPerSector, kBytesPerSector};
            }
            break;
        case 7:  // FileFsFullSizeInformation
            size = sizeof(XFileFsFullSizeInformation);
            if (length >= size) {
                *static_cast<XFileFsFullSizeInformation*>(information) = XFileFsFullSizeInformation{
                    total_units, free_units, free_units, kClusterSize / kBytesPerSector, kBytesPerSector};
            }
            break;
        case 4:  // FileFsDeviceInformation
            size = sizeof(XFileFsDeviceInformation);
            if (length >= size) {
                constexpr uint32_t kDeviceTypeCdRom = 0x02;
                constexpr uint32_t kDeviceTypeDisk = 0x07;
                *static_cast<XFileFsDeviceInformation*>(information) =
                    XFileFsDeviceInformation{disc ? kDeviceTypeCdRom : kDeviceTypeDisk, 0};
            }
            break;
        case 5:  // FileFsAttributeInformation
            size = sizeof(XFileFsAttributeInformation);
            if (length >= size) {
                XFileFsAttributeInformation attributes{0, 42, 4, {}};
                std::memcpy(attributes.name, disc ? "GDFX" : "FATX", 4);
                *static_cast<XFileFsAttributeInformation*>(information) = attributes;
            }
            break;
        default:
            log_line("query volume information: class %u not implemented", information_class);
            complete(io_status, kStatusInvalidParameter, 0);
            return kStatusInvalidParameter;
    }
    if (length < size) {
        complete(io_status, kStatusBufferTooSmall, 0);
        return kStatusBufferTooSmall;
    }
    complete(io_status, kStatusSuccess, size);
    return kStatusSuccess;
}

NTSTATUS __stdcall NtQueryVolumeInformationFile(uint32_t handle, XIoStatusBlock* io_status, void* information,
                                                uint32_t length, uint32_t information_class) {
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    const NTSTATUS status = query_volume(*file, io_status, information, length, information_class);
    trace_saves(_ReturnAddress(), "volume %s class %u length %X -> %08X", file->location.xbox_path.c_str(), information_class,
                length, static_cast<uint32_t>(status));
    return status;
}

// The same on a FILE_OBJECT (from ObReferenceObjectByHandle) instead of a handle; the returned length is a pointer.
NTSTATUS __stdcall IoQueryVolumeInformation(uint32_t file_object, uint32_t information_class, uint32_t length,
                                            void* information, uint32_t* returned_length) {
    FileObject* file = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_file_objects_mutex);
        const auto it = g_file_objects.find(file_object);
        if (it != g_file_objects.end()) file = it->second;
    }
    if (!file) return kStatusInvalidHandle;
    XIoStatusBlock status{};
    const NTSTATUS result = query_volume(*file, &status, information, length, information_class);
    if (returned_length) *returned_length = status.information;
    return result;
}

NTSTATUS __stdcall NtQueryFullAttributesFile(const XObjectAttributes* attributes,
                                             XFileNetworkOpenInformation* information) {
    const std::optional<Location> location = resolve_attributes(attributes);
    if (!location) return kStatusObjectPathNotFound;
    const std::optional<FileInfo> info = info_of(*location);
    trace_saves(_ReturnAddress(), "attributes %s -> %s", location->xbox_path.c_str(), info ? "found" : "not found");
    if (!info) return kStatusObjectNameNotFound;
    fill_network_open(information, *info);
    return kStatusSuccess;
}

bool matches_mask(const std::string& name, const std::string& mask) {
    // '*' any run, '?' one character, case-insensitive; "*.*" matches names without a dot too.
    if (mask.empty() || mask == "*" || mask == "*.*") return true;
    const std::string n = lower(name);
    const std::string m = lower(mask);
    size_t ni = 0, mi = 0, star = std::string::npos, mark = 0;
    while (ni < n.size()) {
        if (mi < m.size() && (m[mi] == '?' || m[mi] == n[ni])) {
            ++ni;
            ++mi;
        } else if (mi < m.size() && m[mi] == '*') {
            star = mi++;
            mark = ni;
        } else if (star != std::string::npos) {
            mi = star + 1;
            ni = ++mark;
        } else {
            return false;
        }
    }
    while (mi < m.size() && m[mi] == '*') ++mi;
    return mi == m.size();
}

void build_listing(FileObject& file, const std::string& mask) {
    file.listing.clear();
    file.next_item = 0;
    file.listed = true;
    if (file.kind == FileObject::Kind::DiscDirectory) {
        for (const XdvdfsImage::Entry& entry : g_disc->list(file.disc_entry)) {
            if (matches_mask(entry.name, mask)) file.listing.push_back({entry.name, disc_info(entry)});
        }
    } else if (file.kind == FileObject::Kind::HostDirectory) {
        std::error_code error;
        for (const auto& item : fs::directory_iterator(file.host_path, error)) {
            const std::u8string name8 = item.path().filename().u8string();
            const std::string name(name8.begin(), name8.end());
            if (!matches_mask(name, mask)) continue;
            if (const std::optional<FileInfo> info = host_info(item.path())) file.listing.push_back({name, *info});
        }
    }
}

NTSTATUS __stdcall NtQueryDirectoryFile(uint32_t handle, uint32_t event, uint32_t apc_routine, uint32_t apc_context,
                                        XIoStatusBlock* io_status, void* information, uint32_t length,
                                        uint32_t information_class, const XAnsiString* file_name, uint8_t restart_scan) {
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    if (information_class != kFileDirectoryInformationClass) {
        log_line("NtQueryDirectoryFile: class %u not implemented", information_class);
        return kStatusInvalidParameter;
    }
    std::lock_guard<std::mutex> lock(file->mutex);
    const bool first = !file->listed || restart_scan;
    if (first) {
        build_listing(*file, ansi_string(file_name));
        // Always, once per listing: a player's log then shows what the save scan found (issue #6 stops there).
        if (!tracing_saves()) {
            log_line("saves: list %s mask '%s': %zu items", file->location.xbox_path.c_str(), ansi_string(file_name).c_str(),
                     file->listing.size());
        }
    }

    NTSTATUS status = kStatusSuccess;
    uint32_t size = 0;
    if (file->next_item >= file->listing.size()) {
        status = first ? kStatusNoSuchFile : kStatusNoMoreFiles;
    } else {
        const DirectoryItem& item = file->listing[file->next_item];
        size = static_cast<uint32_t>(offsetof(XFileDirectoryInformation, file_name) + item.name.size());
        if (length < size) {
            status = kStatusBufferTooSmall;
            size = 0;
        } else {
            auto* out = static_cast<XFileDirectoryInformation*>(information);
            out->next_entry_offset = 0;
            out->file_index = static_cast<uint32_t>(file->next_item);
            out->creation_time = item.info.creation_time;
            out->last_access_time = item.info.last_access_time;
            out->last_write_time = item.info.last_write_time;
            out->change_time = item.info.change_time;
            out->end_of_file = item.info.end_of_file;
            out->allocation_size = item.info.allocation_size;
            out->file_attributes = item.info.attributes;
            out->file_name_length = static_cast<uint32_t>(item.name.size());
            std::memcpy(out->file_name, item.name.data(), item.name.size());
            ++file->next_item;
            trace_saves(_ReturnAddress(), "list %s item '%s' attributes %X size %llu", file->location.xbox_path.c_str(),
                        item.name.c_str(), item.info.attributes, static_cast<unsigned long long>(item.info.end_of_file));
        }
    }
    trace_saves(_ReturnAddress(), "list %s mask '%s' first %d length %X -> %08X", file->location.xbox_path.c_str(),
                ansi_string(file_name).c_str(), first ? 1 : 0, length, static_cast<uint32_t>(status));
    complete(io_status, status, size);
    finish_request(event, apc_routine, apc_context, io_status);
    return status;
}

NTSTATUS __stdcall NtDeleteFile(const XObjectAttributes* attributes) {
    const std::optional<Location> location = resolve_attributes(attributes);
    if (!location) return kStatusObjectPathNotFound;
    if (location->device != Device::Partition) return kStatusCannotDelete;
    const fs::path path = host_path_of(*location);
    std::error_code ignored;
    const BOOL done = fs::is_directory(path, ignored) ? RemoveDirectoryW(path.c_str()) : DeleteFileW(path.c_str());
    return done ? kStatusSuccess : status_from_win32(GetLastError());
}

NTSTATUS __stdcall NtFlushBuffersFile(uint32_t handle, XIoStatusBlock* io_status) {
    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    if (file->host != INVALID_HANDLE_VALUE) FlushFileBuffers(file->host);
    complete(io_status, kStatusSuccess, 0);
    return kStatusSuccess;
}

NTSTATUS __stdcall NtFsControlFile(uint32_t handle, uint32_t event, uint32_t apc_routine, uint32_t apc_context,
                                   XIoStatusBlock* io_status, uint32_t control_code, void*, uint32_t, void* output,
                                   uint32_t output_length) {
    log_line("NtFsControlFile(handle %08X, code %08X): accepted", handle, control_code);
    if (output && output_length) std::memset(output, 0, output_length);
    complete(io_status, kStatusSuccess, 0);
    finish_request(event, apc_routine, apc_context, io_status);
    return kStatusSuccess;
}

// Sizes of the retail Xbox hard disk layout (bytes).
uint64_t partition_length(uint32_t partition) {
    switch (partition) {
        case 0: return 8ull * 1024 * 1024 * 1024;  // whole disk
        case 1: return 0x1312D6000ull;              // E: user data
        case 2: return 0x1F400000ull;               // C: system
        default: return 0x2EE00000ull;              // X: Y: Z: caches, F: G: extended
    }
}

#pragma pack(push, 1)
struct XDiskGeometry {
    int64_t cylinders;
    uint32_t media_type;
    uint32_t tracks_per_cylinder;
    uint32_t sectors_per_track;
    uint32_t bytes_per_sector;
};
struct XPartitionInformation {
    int64_t starting_offset;
    int64_t partition_length;
    uint32_t hidden_sectors;
    uint32_t partition_number;
    uint8_t partition_type;
    uint8_t boot_indicator;
    uint8_t recognized_partition;
    uint8_t rewrite_partition;
};
#pragma pack(pop)

NTSTATUS __stdcall NtDeviceIoControlFile(uint32_t handle, uint32_t event, uint32_t apc_routine, uint32_t apc_context,
                                         XIoStatusBlock* io_status, uint32_t control_code, void*, uint32_t,
                                         void* output, uint32_t output_length) {
    constexpr uint32_t kIoctlDiskGetDriveGeometry = 0x00070000;
    constexpr uint32_t kIoctlDiskGetPartitionInfo = 0x00074004;
    constexpr uint32_t kFixedMedia = 12;

    const std::shared_ptr<FileObject> file = file_from_handle(handle);
    if (!file) return kStatusInvalidHandle;
    const uint64_t length = partition_length(file->location.partition);
    if (output && output_length) std::memset(output, 0, output_length);
    uint32_t size = 0;
    if (control_code == kIoctlDiskGetDriveGeometry && output_length >= sizeof(XDiskGeometry)) {
        size = sizeof(XDiskGeometry);
        *static_cast<XDiskGeometry*>(output) =
            XDiskGeometry{static_cast<int64_t>(length / kBytesPerSector), kFixedMedia, 1, 1, kBytesPerSector};
    } else if (control_code == kIoctlDiskGetPartitionInfo && output_length >= sizeof(XPartitionInformation)) {
        size = sizeof(XPartitionInformation);
        *static_cast<XPartitionInformation*>(output) = XPartitionInformation{
            0, static_cast<int64_t>(length), 0, file->location.partition, 0x0E, 0, 1, 0};
    } else {
        log_line("NtDeviceIoControlFile(%s, code %08X): accepted with empty output", file->location.xbox_path.c_str(),
                 control_code);
    }
    complete(io_status, kStatusSuccess, size);
    finish_request(event, apc_routine, apc_context, io_status);
    return kStatusSuccess;
}

NTSTATUS __stdcall IoCreateSymbolicLink(const XAnsiString* link_name, const XAnsiString* device_name) {
    const std::string link = ansi_string(link_name);
    const std::string device = ansi_string(device_name);
    log_line("IoCreateSymbolicLink('%s' -> '%s')", link.c_str(), device.c_str());
    // XAPI recreates D: itself at startup; the latest definition wins.
    std::lock_guard<std::mutex> lock(g_links_mutex);
    g_symbolic_links[lower(link)] = device;
    return kStatusSuccess;
}

NTSTATUS __stdcall IoDeleteSymbolicLink(const XAnsiString* link_name) {
    std::lock_guard<std::mutex> lock(g_links_mutex);
    return g_symbolic_links.erase(lower(ansi_string(link_name))) ? kStatusSuccess : kStatusObjectNameNotFound;
}

NTSTATUS __stdcall NtOpenSymbolicLinkObject(uint32_t* link_handle, const XObjectAttributes* attributes) {
    const std::string name = ansi_string(guest<XAnsiString>(attributes->object_name));
    std::string target;
    {
        std::lock_guard<std::mutex> lock(g_links_mutex);
        const auto it = g_symbolic_links.find(lower(name));
        if (it == g_symbolic_links.end()) {
            log_line("NtOpenSymbolicLinkObject('%s'): not found", name.c_str());
            return kStatusObjectNameNotFound;
        }
        target = it->second;
    }
    HandleEntry entry;
    entry.symbolic_link_target = target;
    *link_handle = create_handle(std::move(entry));
    return kStatusSuccess;
}

NTSTATUS __stdcall NtQuerySymbolicLinkObject(uint32_t link_handle, XAnsiString* link_target, uint32_t* returned_length) {
    const std::optional<HandleEntry> entry = lookup_handle(link_handle);
    if (!entry || entry->symbolic_link_target.empty()) return kStatusInvalidHandle;
    const std::string& target = entry->symbolic_link_target;
    if (returned_length) *returned_length = static_cast<uint32_t>(target.size());
    if (link_target->maximum_length < target.size()) return kStatusBufferTooSmall;
    std::memcpy(guest<char>(link_target->buffer), target.data(), target.size());
    link_target->length = static_cast<uint16_t>(target.size());
    return kStatusSuccess;
}

// Driver objects (XAPI's USB peripheral driver creates some). Xbox DEVICE_OBJECT layout, extension right after.
#pragma pack(push, 1)
struct XDeviceObject {
    int16_t type;
    uint16_t size;
    int32_t reference_count;
    uint32_t driver_object;
    uint32_t mounted_or_self_device;
    uint32_t current_irp;
    uint32_t flags;
    uint32_t device_extension;
    uint8_t device_type;
    uint8_t start_io_flags;
    int8_t stack_size;
    uint8_t delete_pending;
    uint32_t sector_size;
    uint32_t alignment_requirement;
    uint8_t device_queue[20];
    uint8_t device_lock[16];
    uint32_t start_io_key;
};
#pragma pack(pop)

NTSTATUS __stdcall IoCreateDevice(uint32_t driver_object, uint32_t extension_size, const XAnsiString* name,
                                  uint32_t device_type, uint8_t /*exclusive*/, uint32_t* device_object) {
    constexpr int16_t kIoTypeDevice = 3;
    const uint32_t size = static_cast<uint32_t>(sizeof(XDeviceObject)) + extension_size;
    auto* device = static_cast<XDeviceObject*>(_aligned_malloc((size + 15) & ~15u, 16));
    std::memset(device, 0, size);
    device->type = kIoTypeDevice;
    device->size = static_cast<uint16_t>(sizeof(XDeviceObject));
    device->reference_count = 1;
    device->driver_object = driver_object;
    device->mounted_or_self_device = address_of(device);
    device->device_extension = extension_size ? address_of(device + 1) : 0;
    device->device_type = static_cast<uint8_t>(device_type);
    device->stack_size = 1;
    *device_object = address_of(device);
    log_line("IoCreateDevice('%s', type %X, extension %X) = %08X", ansi_string(name).c_str(), device_type,
             extension_size, *device_object);
    return kStatusSuccess;
}

}  // namespace

void configure_file_system(const XdvdfsImage* disc, const wchar_t* host_data_directory) {
    g_disc = disc;
    if (disc && tracing_saves()) log_disc_files(*disc);
    g_host_root = host_data_directory;
    std::error_code ignored;
    for (int partition = 1; partition <= 7; ++partition) {
        fs::create_directories(g_host_root / ("Partition" + std::to_string(partition)), ignored);
    }
    std::lock_guard<std::mutex> lock(g_links_mutex);
    g_symbolic_links[lower("\\??\\D:")] = "\\Device\\CdRom0";
}

// The library's dispatcher calls this where a thread waits, delays or yields. mc3port runs I/O APCs inside the call
// that finished the request (finish_request), so there is never one pending. (sm2port queues them: the Xbox
// delivers them after the call returns.)
void deliver_pending_apcs() {}

void register_io_functions() {
    register_kernel(190, &NtCreateFile);
    register_kernel(202, &NtOpenFile);
    register_kernel(219, &NtReadFile);
    register_kernel(236, &NtWriteFile);
    register_kernel(211, &NtQueryInformationFile);
    register_kernel(226, &NtSetInformationFile);
    register_kernel(218, &NtQueryVolumeInformationFile);
    register_kernel(76, &IoQueryVolumeInformation);
    register_kernel(210, &NtQueryFullAttributesFile);
    register_kernel(207, &NtQueryDirectoryFile);
    register_kernel(195, &NtDeleteFile);
    register_kernel(198, &NtFlushBuffersFile);
    register_kernel(200, &NtFsControlFile);
    register_kernel(196, &NtDeviceIoControlFile);
    register_kernel(67, &IoCreateSymbolicLink);
    register_kernel(69, &IoDeleteSymbolicLink);
    register_kernel(203, &NtOpenSymbolicLinkObject);
    register_kernel(215, &NtQuerySymbolicLinkObject);
    register_kernel(65, &IoCreateDevice);
}

}  // namespace xport::pc
