#include "pc/legal_screen.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <utility>

namespace xport::pc {
namespace {

// What differs from one language's movie to another's, and the port's credit in its words. Only letters that file
// has can be used (its font is cut to the ones its notices need).
struct Language {
    const char* file;
    const char* credit;  // UTF-8, ASCII only
    float star_x, dolby_y, end;
};
constexpr Language kLanguages[] = {
    {"legal_en_x.xbck", "Unofficial PC port by SickSartori.", 611.8f, 399.1f, 240},
    {"legal_de_x.xbck", "Inoffizielle PC-Portierung von SickSartori.", 610.0f, 418.1f, 249},
    {"legal_fr_x.xbck", "Portage PC non officiel par SickSartori.", 165.7f, 439.8f, 267},
    {"legal_es_x.xbck", "Port para PC no oficial de SickSartori.", 248.6f, 436.8f, 267},
    {"legal_it_x.xbck", "Port PC non ufficiale di SickSartori.", 187.4f, 426.4f, 268},
};

constexpr float kCentre = 365.2f;    // every line is centred here
constexpr float kAdvance = 0.952f;   // the file's advances to the 720 wide picture
constexpr float kScroll = 2.3f;      // the game's own, a frame
constexpr float kCreditRest = 392;   // where the credit's line stops, of 480 (the dark at the foot starts at 420)
constexpr float kStarAbove = 13.3f;  // the R* picture's top over its line's baseline

constexpr uint32_t kTextureCommon = 0x00040001;
constexpr uint32_t kFormatP8 = 0x0B, kFormatDxt5 = 0x0F;
constexpr size_t kHeaderBytes = 0x80;

struct Glyph {
    uint32_t left = 0, top = 0, right = 0, bottom = 0;  // in its atlas
};

struct Font {
    std::u16string characters;  // the font's table, in glyph order
    std::vector<Glyph> glyphs;  // as `characters`; empty box for the space
};

struct Character {
    size_t font;
    char16_t character;
    float advance;
};

struct Line {
    float y;  // baseline, before scrolling
    std::vector<Character> characters;
};

uint16_t word(const std::vector<uint8_t>& file, size_t at) {
    uint16_t value;
    std::memcpy(&value, file.data() + at, 2);
    return value;
}

uint32_t dword(const std::vector<uint8_t>& file, size_t at) {
    uint32_t value;
    std::memcpy(&value, file.data() + at, 4);
    return value;
}

// An Xbox swizzled 8 bit texture: the bits of x and y interleaved.
std::vector<uint8_t> unswizzle(const uint8_t* data, uint32_t side) {
    std::vector<uint8_t> out(static_cast<size_t>(side) * side);
    for (uint32_t y = 0; y < side; ++y) {
        for (uint32_t x = 0; x < side; ++x) {
            uint32_t at = 0;
            for (uint32_t bit = 0; bit < 16; ++bit) at |= ((x >> bit) & 1) << (2 * bit) | ((y >> bit) & 1) << (2 * bit + 1);
            out[y * side + x] = data[at];
        }
    }
    return out;
}

// The file is the movie's image as loaded at the address in its first dword; its textures are D3D resources (common,
// data, lock, format) whose data addresses point into the image, 0x80 bytes in.
void read_textures(const std::vector<uint8_t>& file, LegalPage& page) {
    const uint32_t load = dword(file, 0) & 0x7FFFFFFF;
    for (size_t at = 0; at + 16 <= file.size(); at += 4) {
        const uint32_t format = dword(file, at + 12);
        if (dword(file, at) != kTextureCommon || ((format >> 4) & 0xF) != 2) continue;
        const uint32_t kind = (format >> 8) & 0xFF, width = 1u << ((format >> 20) & 0xF), height = 1u << ((format >> 24) & 0xF);
        const uint64_t offset = static_cast<uint64_t>(dword(file, at + 4)) - load + kHeaderBytes;
        const uint64_t bytes = static_cast<uint64_t>(width) * height;  // both formats: a byte per pixel
        if (width > 1024 || height > 1024 || offset > file.size() || bytes > file.size() - offset) continue;
        const uint8_t* data = file.data() + offset;
        if (kind == kFormatP8 && width == height) {
            page.atlases.push_back({width, unswizzle(data, width)});
        } else if (kind == kFormatDxt5) {
            DxtImage* image = width == 32 && height == 32 ? &page.star : width == 128 && height == 64 ? &page.dolby
                              : width == 512 && height == 128 ? &page.logo : nullptr;
            if (image) *image = {width, height, std::vector<uint8_t>(data, data + bytes)};
        }
    }
}

// Each font object has its character table after it: rising UTF-16 codes, as many as its glyph count.
std::vector<Font> read_fonts(const std::vector<uint8_t>& file) {
    constexpr uint8_t kMarker[] = {0xA0, 0xD7, 0x08, 0x00, 0x05};
    std::vector<Font> fonts;
    for (size_t at = 0; at + 16 <= file.size(); at += 4) {
        if (std::memcmp(file.data() + at, kMarker, sizeof(kMarker)) != 0) continue;
        const size_t count = word(file, at + 8);
        if (count == 0 || count > 256) continue;
        for (size_t table = at + 12; table < at + 8192 && table + 2 * count <= file.size(); table += 4) {
            std::u16string characters(count, 0);
            std::memcpy(characters.data(), file.data() + table, 2 * count);
            if (characters[0] >= 0x20 && std::adjacent_find(characters.begin(), characters.end(), std::greater_equal<>()) == characters.end()) {
                fonts.push_back({characters, {}});
                break;
            }
        }
    }
    return fonts;
}

// The atlas has its glyphs in the table's order, in rows, with a clear column between two.
bool find_glyphs(const LegalPage::Atlas& atlas, Font& font) {
    const uint32_t side = atlas.side;
    const auto ink = [&](uint32_t x, uint32_t y) { return atlas.coverage[y * side + x] > 1; };
    std::vector<std::pair<uint32_t, uint32_t>> rows;
    for (uint32_t y = 0; y < side; ++y) {
        bool any = false;
        for (uint32_t x = 0; x < side && !any; ++x) any = ink(x, y);
        if (!any) continue;
        if (!rows.empty() && rows.back().second == y) {
            rows.back().second = y + 1;
        } else if (!rows.empty() && rows.back().second - rows.back().first < 5 && y - rows.back().second < 4) {
            rows.back().second = y + 1;  // an accent apart from its letter
        } else {
            rows.emplace_back(y, y + 1);
        }
    }
    std::vector<Glyph> found;
    for (const auto& [top, bottom] : rows) {
        Glyph glyph;
        bool open = false;
        for (uint32_t x = 0; x <= side; ++x) {
            uint32_t first = bottom, last = top;
            for (uint32_t y = top; y < bottom && x < side; ++y) {
                if (ink(x, y)) first = std::min(first, y), last = std::max(last, y + 1);
            }
            if (first < last) {
                if (!open) glyph = {x, first, x + 1, last}, open = true;
                glyph.right = x + 1, glyph.top = std::min(glyph.top, first), glyph.bottom = std::max(glyph.bottom, last);
            } else if (open) {
                found.push_back(glyph), open = false;
            }
        }
    }
    const auto spaces = static_cast<size_t>(std::count(font.characters.begin(), font.characters.end(), u' '));
    if (found.size() + spaces != font.characters.size()) return false;
    size_t next = 0;
    for (const char16_t c : font.characters) font.glyphs.push_back(c == u' ' ? Glyph{} : found[next++]);
    return true;
}

// The movie's text records: tags 1 font and height, 2 colour, 3 y, 4 x, 5 the glyphs and their advances (lengths in
// twentieths).
std::vector<Line> read_lines(const std::vector<uint8_t>& file, const std::vector<Font>& fonts) {
    struct Raw {
        uint16_t font, glyph;
        float advance;
    };
    std::vector<std::pair<float, std::vector<Raw>>> records;
    std::vector<uint16_t> ids;
    for (size_t at = 0; at + 12 < file.size();) {
        if (!(word(file, at) == 2 && file[at + 5] == 0xFF && word(file, at + 6) == 1)) {
            at += 2;
            continue;
        }
        size_t p = at;
        uint16_t font = 0;
        while (p + 6 <= file.size()) {
            const uint16_t tag = word(file, p);
            if (tag == 1) {
                font = word(file, p + 2);
                if (std::find(ids.begin(), ids.end(), font) == ids.end()) ids.push_back(font);
                p += 6;
            } else if (tag == 2) {
                p += 6;
            } else if (tag == 3) {
                records.push_back({static_cast<int16_t>(word(file, p + 2)) / 20.0f, {}});
                p += 4;
            } else if (tag == 4) {
                p += 4;
            } else if (tag == 5 && !records.empty()) {
                const size_t count = word(file, p + 2);
                if (p + 4 + count * 4 > file.size()) break;
                for (size_t i = 0; i < count; ++i) {
                    records.back().second.push_back({font, word(file, p + 4 + i * 4),
                                                     static_cast<int16_t>(word(file, p + 6 + i * 4)) / 20.0f});
                }
                p += 4 + count * 4;
            } else {
                break;
            }
        }
        at = std::max(p, at + 4) - 2;
    }
    std::sort(ids.begin(), ids.end());  // the ids rise as the font objects come
    std::vector<Line> lines;
    for (const auto& [y, raw] : records) {
        Line line{y, {}};
        for (const Raw& r : raw) {
            const auto index = static_cast<size_t>(std::find(ids.begin(), ids.end(), r.font) - ids.begin());
            if (index >= fonts.size() || r.glyph >= fonts[index].characters.size()) return {};
            line.characters.push_back({index, fonts[index].characters[r.glyph], r.advance});
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

bool blank(const Line& line) {
    return std::all_of(line.characters.begin(), line.characters.end(), [](const Character& c) { return c.character == u' '; });
}

// How far over the baseline a glyph's top is. The atlas gives each glyph's box only: most letters stand on the line.
float rise(const Font& main, char16_t c, const Glyph& glyph) {
    const auto height_of = [&](char16_t other) {
        const size_t at = main.characters.find(other);
        return at == std::u16string::npos ? 0.0f : static_cast<float>(main.glyphs[at].bottom - main.glyphs[at].top);
    };
    switch (c) {
        case u',': return 2;
        case u'-': return 6;
        case u'q': return 9;
        case u'\'':
        case u'®':                                     // registered
        case u'™': return height_of(u'I');             // trade mark: both hang from the capitals' height
        case u'ç': return height_of(u'c');             // c with cedilla
        default: return static_cast<float>(glyph.bottom - glyph.top);
    }
}

}  // namespace

bool legal_page_read(std::string_view path, const std::vector<uint8_t>& file, LegalPage& page, std::string& why) {
    const std::string_view name = path.substr(path.find_last_of('\\') + 1);
    const auto language = std::find_if(std::begin(kLanguages), std::end(kLanguages), [&](const Language& l) {
        return std::equal(name.begin(), name.end(), l.file, l.file + std::strlen(l.file),
                          [](char a, char b) { return (a >= 'A' && a <= 'Z' ? a + 32 : a) == b; });
    });
    if (language == std::end(kLanguages)) return why = "a file not measured", false;
    if (file.size() < 0x1000) return why = "the file is too short", false;
    read_textures(file, page);
    std::vector<Font> fonts = read_fonts(file);
    if (fonts.empty() || fonts.size() != page.atlases.size() || page.star.blocks.empty() || page.dolby.blocks.empty() ||
        page.logo.blocks.empty()) {
        return why = "its fonts or pictures are not as expected", false;
    }
    for (size_t i = 0; i < fonts.size(); ++i) {
        if (!find_glyphs(page.atlases[i], fonts[i])) return why = "a font's glyphs do not match its table", false;
    }
    std::vector<Line> lines = read_lines(file, fonts);
    std::vector<float> written;
    for (const Line& line : lines) {
        if (!blank(line)) written.push_back(line.y);
    }
    if (written.size() < 8 || written.back() <= written[written.size() - 2]) return why = "its lines are not as expected", false;

    // The credit: a paragraph of its own under the last, with the advances the file gives its characters.
    const float pitch = written.back() - written[written.size() - 2];
    Line credit{written.back() + 2 * pitch, {}};
    for (const char* c = language->credit; *c; ++c) {
        float advance = -1;  // the widest: a space's others close up or pad out a line
        for (const Line& line : lines) {
            for (const Character& other : line.characters) {
                if (other.font == 0 && other.character == static_cast<char16_t>(*c)) advance = std::max(advance, other.advance);
            }
        }
        if (advance < 0) return why = std::string("its font has no '") + *c + "'", false;
        credit.characters.push_back({0, static_cast<char16_t>(*c), advance});
    }
    lines.push_back(std::move(credit));

    bool star = false;
    for (const Line& line : lines) {
        float width = 0, trailing = 0;
        int spaces = 0;
        for (const Character& c : line.characters) {
            width += c.advance * kAdvance;
            trailing = c.character == u' ' ? trailing + c.advance * kAdvance : 0;
            spaces = c.character == u' ' ? spaces + 1 : 0;
            if (spaces == 4 && !star) page.star_y = line.y - kStarAbove, star = true;  // the room left for the R*
        }
        float pen = kCentre - (width - trailing) / 2;
        for (const Character& c : line.characters) {
            const float advance = c.advance * kAdvance;
            if (c.character != u' ') {
                const Font& font = fonts[c.font];
                const Glyph& glyph = font.glyphs[font.characters.find(c.character)];
                const auto w = static_cast<float>(glyph.right - glyph.left), h = static_cast<float>(glyph.bottom - glyph.top);
                const auto side = static_cast<float>(page.atlases[c.font].side);
                page.letters.push_back({static_cast<uint32_t>(c.font), pen + (advance - w) / 2, line.y - rise(fonts[0], c.character, glyph),
                                        w, h, glyph.left / side, glyph.top / side, glyph.right / side, glyph.bottom / side,
                                        &line == &lines.back()});
            }
            pen += advance;
        }
    }
    if (!star) return why = "no room for the R* in its lines", false;
    page.star_x = language->star_x;
    page.dolby_y = language->dolby_y;
    page.end = language->end;
    // The credit ends at kCreditRest, above the dark at the foot, after slowing down (legal_travel), so it stays readable
    // for a moment before the fade (it went by in half a second in the dark, in English the shortest: asked 8 Dec
    // 2026). At least the game's own speed.
    const float travel = written.back() + 2 * pitch + kLegalScrollStart - kCreditRest;
    page.speed = std::max(kScroll, (travel - kLegalSlow * kLegalHold / 2) / (language->end - kLegalHold / 2));
    return true;
}

size_t legal_fade_byte(const std::vector<uint8_t>& file) {
    // push name 6; get member; push 0.0; equal; not
    static constexpr uint8_t kCondition[] = {0x96, 2, 0, 8, 6, 0x4E, 0x96, 9, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0x49, 0x12};
    const auto at = std::search(file.begin(), file.end(), std::begin(kCondition), std::end(kCondition));
    return at == file.end() ? SIZE_MAX : static_cast<size_t>(at - file.begin()) + 4;
}

}  // namespace xport::pc
