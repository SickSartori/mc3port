# Makes res/mc3.ico and docs/logo.png (the Linux menu icon) from res/icon.png, the badge with "MC3" and "PC Port"
# (generated with Magnific from mc3port's logo, 30 Nov 2026). It replaces tools/make_icon.py's drawn icon.
#   python tools/icon_from_picture.py            (from the repository's root)
# From 64 pixels up the icon is the picture, its faint glow outside the badge cut away. Below that the picture
# shrunk was blurred beside the old drawn icon (seen in the taskbar), so the small sizes are drawn here: the same
# badge in flat colours, "MC3" in the launcher's heavy italic and a bar for the "PC Port" band.
from PIL import Image, ImageDraw, ImageFont

FONT = "third_party/fonts/BarlowSemiCondensed-BlackItalic.ttf"
RIM, FACE, RED = (214, 217, 224, 255), (16, 13, 15, 255), (214, 22, 28, 255)


def drawn(n, oversample=4):
    s = n * oversample
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    rim = max(oversample, round(s * 0.045))
    dr.rounded_rectangle((0, 0, s - 1, s - 1), radius=round(s * 0.2), fill=RIM)
    dr.rounded_rectangle((rim, rim, s - 1 - rim, s - 1 - rim), radius=round(s * 0.17), fill=FACE)
    size = s
    while True:  # the largest letters that fit across
        font = ImageFont.truetype(FONT, size)
        box = dr.textbbox((0, 0), "MC3", font=font, stroke_width=round(size * 0.045))
        if box[2] - box[0] <= s * 0.86 or size < 8:
            break
        size -= 2
    x = (s - (box[2] - box[0])) / 2 - box[0]
    y = s * 0.44 - (box[3] - box[1]) / 2 - box[1]
    dr.text((x, y), "MC3", font=font, fill=RED, stroke_width=max(1, round(size * 0.045)), stroke_fill=(240, 242, 246, 255))
    top, bottom = s * 0.70, s * 0.82
    dr.rounded_rectangle((s * 0.16, top, s * 0.84, bottom), radius=round(s * 0.05), fill=RIM)
    dr.rounded_rectangle((s * 0.16 + rim * 0.6, top + rim * 0.6, s * 0.84 - rim * 0.6, bottom - rim * 0.6),
                         radius=round(s * 0.04), fill=(200, 18, 24, 255))
    return im.resize((n, n), Image.LANCZOS)


src = Image.open("res/icon.png").convert("RGBA")
alpha = src.getchannel("A").point(lambda a: 255 if a > 96 else 0)
left, top, right, bottom = alpha.getbbox()
side = max(right - left, bottom - top)
cx, cy = (left + right) // 2, (top + bottom) // 2
square = src.crop((cx - side // 2, cy - side // 2, cx - side // 2 + side, cy - side // 2 + side))
sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]  # each size made on its own, as Windows picks them
frames = [drawn(n) if n < 64 else square.resize((n, n), Image.LANCZOS) for n in sizes]
frames[-1].save("res/mc3.ico", format="ICO", sizes=[(n, n) for n in sizes], append_images=frames[:-1])
frames[-1].save("docs/logo.png", optimize=True)
print("badge", (left, top, right, bottom), "->", sizes)
