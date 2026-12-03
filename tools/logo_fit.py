# Makes textures_port's three logo pictures from the logo's picture (with transparency):
#   python tools/logo_fit.py <logo.png> textures_port
# The logo placed in a 1536x384 picture as the game's own sits in its 512x128 texture (bbox 9..478 x 7..120):
# centred on the same point across, from the same top edge down to the bottom (the "PC Port" row is extra), as wide
import os, sys
from PIL import Image, ImageChops, ImageFilter
src = Image.open(sys.argv[1]).convert("RGBA")
c = src.crop(src.getchannel("A").getbbox())
W, H = 1536, 384
top, bottom = round(7 / 128 * H), round(127 / 128 * H)
h = bottom - top
# Widened to the game's logo shape (469x113 texels of 512x128, about 4.15:1 on screen) measured on the logo without the
# "PC Port" row: the rows used by its left three quarters, which the row under "REMIX" does not reach.
main = c.getchannel("A").crop((0, 0, c.width * 3 // 4, c.height)).point(lambda v: 255 if v > 128 else 0).getbbox()[3]
w = round(469 / 512 / (113 / 128) * 4 * h * main / c.height)
centre = (9 + 478) / 2 / 512 * W
c = c.resize((w, h), Image.LANCZOS)
out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
out.alpha_composite(c, (round(centre - w / 2), top))
d = sys.argv[2]
for n in ("4B08E442017FBC3F", "913FE3ADDE762A6F"):
    out.save(os.path.join(d, n + ".png"), optimize=True)
r, g, b, a = out.split()
pm = Image.merge("RGBA", (ImageChops.multiply(r, a), ImageChops.multiply(g, a), ImageChops.multiply(b, a), a))
bl = pm.filter(ImageFilter.BoxBlur((54, 6)))
px = bl.load()
res = Image.new("RGBA", (W, H)); rp = res.load()
for y in range(H):
    for x in range(W):
        R, G, B, A = px[x, y]
        rp[x, y] = (min(255, R * 255 // A), min(255, G * 255 // A), min(255, B * 255 // A), A) if A else (0, 0, 0, 0)
res.save(os.path.join(d, "0A8654940F6DD42F.png"), optimize=True)
print("logo", (w, h), "at x", round(centre - w / 2), "y", top)
