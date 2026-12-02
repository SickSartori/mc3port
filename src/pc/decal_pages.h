#pragma once

#include <cstdint>

#include "core/xdvdfs.h"
#include "pc/nv2a_texture.h"

namespace xport::pc {

// Setting sharp_2d: a car's vinyl in the city drawn from the garage's picture of it, four times the texels.
//
// A car's vinyl is one paletted picture over the whole car. The disc has each twice: 256x256 in
// resources\vehicle\decal.xbpf (the city and the races) and 512x512 in decal_g.xbpf (the garage); the .xbpmap beside
// each names its pictures. The game copies the picture into the car's texture as it is, then pastes the scratches of
// its "_dmg" twin over the zones that are hit, and works the palette out from the two colours the player chose.
// (Making the game load decal_g.xbpf in the city crashes it: its pools have no room for pages that large there.)

// Reads the two files' lists on a thread of its own; nothing is replaced until it is done.
void decal_pages_start(const XdvdfsImage& disc);

// `texels`: a 256x256 paletted texture as the console keeps it (swizzled), `palette` its 256 colours (B, G, R, A).
// If it shows a vinyl the garage has too, `image` becomes the garage's picture in the texture's colours.
bool decal_page_sharp(uint32_t address, const uint8_t* texels, const uint8_t* palette, TextureImage& image);

// The colours of the garage's palette as the game would tint them, from how it tinted the city's: `city` and `garage`
// as in the files (256 entries of mask 1, mask 2, grey, alpha), `shown` the texture's palette, `out` as `shown`.
// False if `shown` is not `city` tinted (another picture's palette).
bool decal_palette(const uint8_t* city, const uint8_t* shown, const uint8_t* garage, uint8_t* out);

}  // namespace xport::pc
