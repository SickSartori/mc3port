# Makes res/mc3.ico and docs/logo.png (the Linux menu icon) from two pictures generated with Magnific from mc3port's
# logo (30 Nov 2026). It replaces tools/make_icon.py's drawn icon.
#   python tools/icon_from_picture.py            (from the repository's root)
# From 64 pixels up the icon is res/icon.png, the badge with "MC3" over "PC PORT" in the logo's style, its faint glow cut
# away outside the badge. Below that the badge shrunk was blurred in the taskbar, so the small sizes are
# res/icon-small.png: the same badge plainer, without "PC PORT", and the same "MC3" taller, as wide as the icon.
from PIL import Image, ImageFilter

src = Image.open("res/icon.png").convert("RGBA")
alpha = src.getchannel("A").point(lambda a: 255 if a > 96 else 0)
left, top, right, bottom = alpha.getbbox()
side = max(right - left, bottom - top)
cx, cy = (left + right) // 2, (top + bottom) // 2
square = src.crop((cx - side // 2, cy - side // 2, cx - side // 2 + side, cy - side // 2 + side))
small = Image.open("res/icon-small.png").convert("RGBA")


def small_frame(n):
    frame = small.resize((n, n), Image.LANCZOS)
    return frame.filter(ImageFilter.UnsharpMask(radius=0.6, percent=90, threshold=0))  # the shrink softens the edges


sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]  # each size made on its own, as Windows picks them
frames = [small_frame(n) if n < 64 else square.resize((n, n), Image.LANCZOS) for n in sizes]
frames[-1].save("res/mc3.ico", format="ICO", sizes=[(n, n) for n in sizes], append_images=frames[:-1])
frames[-1].save("docs/logo.png", optimize=True)
print("badge", (left, top, right, bottom), "->", sizes)
