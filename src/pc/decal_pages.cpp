// See decal_pages.h.
#include "pc/decal_pages.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "pc/log.h"
#include "pc/paths.h"

namespace xport::pc {
namespace {

constexpr uint32_t kCity = 256, kGarage = 512;

struct Pair {
    uint64_t hash;    // of the city's texels, in the file's order
    uint32_t city;    // where each picture's texels start in its file; its palette follows them
    uint32_t garage;
};

const XdvdfsImage* g_disc = nullptr;
XdvdfsImage::Entry g_city_file, g_garage_file;
std::unordered_map<uint64_t, Pair> g_pairs;
std::atomic<bool> g_ready{false};
std::unordered_map<uint32_t, Pair> g_shown;  // GPU thread: the vinyl last seen whole in the texture at this address

uint64_t hash_of(const uint8_t* data, size_t size) {  // FNV-1a over 8-byte words; size is a multiple of 8
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < size; i += 8) {
        uint64_t word;
        std::memcpy(&word, data + i, 8);
        hash = (hash ^ word) * 1099511628211ull;
    }
    return hash;
}

// The paletted pictures of `size` texels a side in a page file, by name: where their texels start. The .xbpmap is
// text, a line "page,offset,name,type,bytes" per picture; the .xbpf starts "pf05", the number of pages, a word, then
// a word per page whose low 20 bits are the page's first 2048-byte sector. A picture's header is 0x50 bytes: its
// width and height at 0x30, 0x105 (paletted) at 0x36.
std::unordered_map<std::string, uint32_t> pictures(const XdvdfsImage::Entry& file, const char* map_path, uint32_t size) {
    std::unordered_map<std::string, uint32_t> found;
    const std::optional<XdvdfsImage::Entry> map = g_disc->find(map_path);
    uint32_t head[3] = {};
    if (!map || g_disc->read(file, 0, head, sizeof(head)) != sizeof(head) || head[0] != 0x35306670) return found;
    std::vector<uint32_t> pages(std::min<uint32_t>(head[1], 1 << 16));
    if (g_disc->read(file, sizeof(head), pages.data(), pages.size() * 4) != pages.size() * 4) return found;
    std::vector<uint8_t> text = g_disc->read_all(*map);
    text.push_back(0);
    for (const char* line = reinterpret_cast<const char*>(text.data()); line && *line; line = std::strchr(line, '\n')) {
        line += *line == '\n';
        unsigned page = 0, offset = 0, bytes = 0;
        char name[64] = {}, type[16] = {};
        if (std::sscanf(line, "%u,%u,%63[^,],%15[^,],%u", &page, &offset, name, type, &bytes) != 5) continue;
        if (page >= pages.size() || bytes != 0x80 + size * size + 1024 || std::strcmp(type, "gfxImage") != 0) continue;
        const uint64_t at = (pages[page] & 0xFFFFFull) * 2048 + offset;
        uint16_t header[4] = {};
        if (at + 0x50 + size * size + 1024 > file.size || g_disc->read(file, at + 0x30, header, 8) != 8) continue;
        if (header[0] == size && header[1] == size && header[3] == 0x105) found[name] = static_cast<uint32_t>(at + 0x50);
    }
    return found;
}

// The list is kept in the data folder: making it reads every picture of the city's file (127 MB).
constexpr uint32_t kListMagic = 0x31504344;  // "DCP1"

bool load_list(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    uint32_t head[4] = {};
    if (!file.read(reinterpret_cast<char*>(head), sizeof(head)) || head[0] != kListMagic ||
        head[1] != g_city_file.size || head[2] != g_garage_file.size || head[3] > 1 << 16) {
        return false;
    }
    std::vector<Pair> pairs(head[3]);
    if (!file.read(reinterpret_cast<char*>(pairs.data()), pairs.size() * sizeof(Pair))) return false;
    for (const Pair& pair : pairs) {
        if (pair.city + kCity * kCity + 1024ull > g_city_file.size) return false;
        if (pair.garage + kGarage * kGarage + 1024ull > g_garage_file.size) return false;
        g_pairs[pair.hash] = pair;
    }
    return true;
}

void make_list() {
    const std::filesystem::path path = data_directory() / "decal_pages.bin";
    if (!load_list(path)) {
        g_pairs.clear();
        const auto city = pictures(g_city_file, "resources\\vehicle\\decal.xbpmap", kCity);
        const auto garage = pictures(g_garage_file, "resources\\vehicle\\decal_g.xbpmap", kGarage);
        std::vector<uint8_t> texels(kCity * kCity);
        std::vector<Pair> pairs;
        for (const auto& [name, at] : city) {
            const auto twin = garage.find(name);
            if (twin == garage.end() || g_disc->read(g_city_file, at, texels.data(), texels.size()) != texels.size()) continue;
            pairs.push_back({hash_of(texels.data(), texels.size()), at, twin->second});
            g_pairs[pairs.back().hash] = pairs.back();
        }
        const uint32_t head[4] = {kListMagic, g_city_file.size, g_garage_file.size, static_cast<uint32_t>(pairs.size())};
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(head), sizeof(head));
        file.write(reinterpret_cast<const char*>(pairs.data()), pairs.size() * sizeof(Pair));
    }
    log_line("decals: %zu vinyls have a 512x512 picture for sharp_2d", g_pairs.size());
    g_ready = !g_pairs.empty();
}

// The game's tint of one palette entry (its function at 0xF5830): two colours weighted by the first two masks, pulled
// towards mid grey and opaque by the third, the alpha scaled by the entry's own. Truncated, as the game does.
void tint(const uint8_t* entry, const double first[4], const double second[4], uint8_t* bgra) {
    const double m1 = entry[0] / 255.0, m2 = entry[1] / 255.0, grey = entry[2] / 255.0, alpha = entry[3] / 255.0;
    double c[4];
    for (int i = 0; i < 4; ++i) c[i] = std::clamp(first[i] * m1 + second[i] * m2, 0.0, 1.0);
    for (int i = 0; i < 3; ++i) bgra[2 - i] = static_cast<uint8_t>((c[i] + (0.5 - c[i]) * grey) * 255);
    bgra[3] = static_cast<uint8_t>((c[3] + (1 - c[3]) * grey) * alpha * 255);
}

}  // namespace

bool decal_palette(const uint8_t* city, const uint8_t* shown, const uint8_t* garage, uint8_t* out) {
    // A vinyl with its own colours (the police cars'): the entries as they are, red and blue swapped.
    const auto plain = [](const uint8_t* entry, uint8_t* bgra) {
        bgra[0] = entry[2], bgra[1] = entry[1], bgra[2] = entry[0], bgra[3] = entry[3];
    };
    bool as_it_is = true;
    for (int i = 0; i < 256 && as_it_is; ++i) {
        uint8_t bgra[4];
        plain(city + 4 * i, bgra);
        as_it_is = std::memcmp(bgra, shown + 4 * i, 4) == 0;
    }
    if (as_it_is) {
        for (int i = 0; i < 256; ++i) plain(garage + 4 * i, out + 4 * i);
        return true;
    }
    // The two colours are not known here, but the city's 256 entries show them: least squares per channel of
    // shown = first * u + second * v (the tint above without its clamp), half a step added for the truncation.
    double first[4], second[4];
    for (int channel = 0; channel < 4; ++channel) {
        double uu = 0, uv = 0, vv = 0, uy = 0, vy = 0;
        for (int i = 0; i < 256; ++i) {
            const uint8_t* e = city + 4 * i;
            const double grey = e[2] / 255.0, alpha = channel == 3 ? e[3] / 255.0 : 1.0;
            const double u = alpha * (1 - grey) * e[0] / 255.0, v = alpha * (1 - grey) * e[1] / 255.0;
            const double y = (shown[4 * i + (channel == 3 ? 3 : 2 - channel)] + 0.5) / 255.0 -
                             (channel == 3 ? grey * alpha : 0.5 * grey);
            uu += u * u, uv += u * v, vv += v * v, uy += u * y, vy += v * y;
        }
        const double det = uu * vv - uv * uv;
        if (det > 1e-6 * (uu * vv + 1e-9)) {
            first[channel] = (uy * vv - vy * uv) / det, second[channel] = (vy * uu - uy * uv) / det;
        } else {  // one mask only (or none): the other colour does not show
            first[channel] = uu > 1e-9 ? uy / uu : 0, second[channel] = vv > 1e-9 && uu <= 1e-9 ? vy / vv : 0;
        }
        first[channel] = std::clamp(first[channel], 0.0, 1.0), second[channel] = std::clamp(second[channel], 0.0, 1.0);
    }
    const auto fits = [&] {
        for (int i = 0; i < 256; ++i) {
            uint8_t bgra[4];
            tint(city + 4 * i, first, second, bgra);
            for (int k = 0; k < 4; ++k) {
                if (std::abs(bgra[k] - shown[4 * i + k]) > 3) return false;
            }
        }
        return true;
    };
    // Entries whose two masks add up to more than 1 are clamped by the game, which the fit above does not model: they
    // can throw the alpha pair off. A vinyl's colours are opaque, so try again with both alphas at 1.
    if (!fits()) {
        first[3] = second[3] = 1;
        if (!fits()) return false;
    }
    for (int i = 0; i < 256; ++i) tint(garage + 4 * i, first, second, out + 4 * i);
    return true;
}

void decal_pages_start(const XdvdfsImage& disc) {
    const auto city = disc.find("resources\\vehicle\\decal.xbpf"), garage = disc.find("resources\\vehicle\\decal_g.xbpf");
    if (!city || !garage) return;
    g_disc = &disc, g_city_file = *city, g_garage_file = *garage;
    // shortcut: detached, the disc is not kept open for it. Join it if the game can ever end within its first second.
    std::thread(make_list).detach();
}

bool decal_page_sharp(uint32_t address, const uint8_t* texels, const uint8_t* palette, TextureImage& image) {
    if (!g_ready) return false;
    static const auto spread = [] {  // a coordinate's bits on the even bits: a swizzled texel is at x | y << 1
        std::vector<uint32_t> bits(kCity);
        for (uint32_t i = 0; i < kCity; ++i) {
            for (uint32_t b = 0; b < 8; ++b) bits[i] |= (i >> b & 1) << (2 * b);
        }
        return bits;
    }();
    std::vector<uint8_t> shown(kCity * kCity);
    for (uint32_t y = 0; y < kCity; ++y) {
        for (uint32_t x = 0; x < kCity; ++x) shown[y * kCity + x] = texels[spread[x] | spread[y] << 1];
    }
    // Whole, the texture is one of the city's pictures. Scratched it is none: then it is the one seen whole there.
    Pair pair;
    const auto whole = g_pairs.find(hash_of(shown.data(), shown.size()));
    if (whole != g_pairs.end()) {
        pair = g_shown[address] = whole->second;
    } else if (const auto before = g_shown.find(address); before != g_shown.end()) {
        pair = before->second;
    } else {
        return false;
    }
    std::vector<uint8_t> city(kCity * kCity + 1024), garage(kGarage * kGarage + 1024);
    uint8_t colours[1024];
    uint32_t scratched = 0;
    const bool read = g_disc->read(g_city_file, pair.city, city.data(), city.size()) == city.size() &&
                      g_disc->read(g_garage_file, pair.garage, garage.data(), garage.size()) == garage.size();
    for (uint32_t i = 0; read && i < kCity * kCity; ++i) scratched += shown[i] != city[i];
    // The scratches' pictures differ from the clean ones in two texels of five; more is another vinyl.
    if (!read || scratched > kCity * kCity * 3 / 5 ||
        !decal_palette(city.data() + kCity * kCity, palette, garage.data() + kGarage * kGarage, colours)) {
        g_shown.erase(address);
        return false;
    }
    image.width = image.height = kGarage;
    image.layout = TextureLayout::Bgra8;
    image.row_pitch = kGarage * 4;
    image.data.resize(kGarage * kGarage * 4);
    for (uint32_t y = 0; y < kGarage; ++y) {
        for (uint32_t x = 0; x < kGarage; ++x) {
            // A scratched texel stays the game's, in the texture's own colours.
            const uint32_t i = y / 2 * kCity + x / 2;
            const uint8_t* colour = shown[i] != city[i] ? palette + 4 * shown[i] : colours + 4 * garage[y * kGarage + x];
            std::memcpy(&image.data[(y * kGarage + x) * 4], colour, 4);
        }
    }
    static uint32_t logged = 0;
    if (logged < 20 && ++logged) {
        log_line("decals: the vinyl at %08X from its 512x512 picture (%u scratched texels)", address, scratched);
    }
    return true;
}

}  // namespace xport::pc
