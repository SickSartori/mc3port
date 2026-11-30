# Makes res/mc3.ico and docs/logo.png (the Linux menu icon) from res/icon.png, the badge with "MC3" and "PC Port"
# (generated with Magnific from mc3port's logo, 30 Nov 2026). It replaces tools/make_icon.py's drawn icon.
#   python tools/icon_from_picture.py            (from the repository's root)
# The picture's faint glow outside the badge is cut away, so the badge fills the icon at small sizes.
from PIL import Image

src = Image.open("res/icon.png").convert("RGBA")
alpha = src.getchannel("A").point(lambda a: 255 if a > 96 else 0)
left, top, right, bottom = alpha.getbbox()
side = max(right - left, bottom - top)
cx, cy = (left + right) // 2, (top + bottom) // 2
square = src.crop((cx - side // 2, cy - side // 2, cx - side // 2 + side, cy - side // 2 + side))
sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]  # each size made from the large picture, as Windows picks them
frames = [square.resize((n, n), Image.LANCZOS) for n in sizes]
frames[-1].save("res/mc3.ico", format="ICO", sizes=[(n, n) for n in sizes], append_images=frames[:-1])
frames[-1].save("docs/logo.png", optimize=True)
print("badge", (left, top, right, bottom), "->", sizes)
