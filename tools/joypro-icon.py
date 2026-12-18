"""Export an original JoyPro monogram, not the upstream official-build icon."""
from pathlib import Path
from math import cos, sin, pi
from random import Random
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
img = Image.new("RGBA", (1024, 1024))
pen = ImageDraw.Draw(img)
pen.rounded_rectangle((30, 30, 994, 994), 218, fill="#f3f0e5")
rng = Random(21)
for _ in range(19500):
    x, y = rng.randrange(1024), rng.randrange(1024)
    if img.getpixel((x, y))[3]:
        pen.point((x, y), fill="#ddd9cb")
# Broken sumi-e circle, rising sun and the angular JoyPro mark.
pen.ellipse((572, 117, 872, 417), fill="#cf3921")
for i in range(54):
    radius = 354 + rng.uniform(-24, 28)
    start = rng.uniform(-.45, .27)
    points = []
    for j in range(108):
        a = start + j / 107 * 1.64 * pi
        r = radius + rng.uniform(-3, 3) + sin(a * 2) * 9
        points.append((510 + cos(a) * r, 516 + sin(a) * r))
    pen.line(points, fill="#20211e", width=rng.randrange(2, 9))
for _ in range(65):
    a = rng.uniform(0, 2 * pi)
    r = rng.uniform(375, 420)
    x, y = 510 + cos(a) * r, 516 + sin(a) * r
    size = rng.random() ** 3 * 11
    pen.ellipse((x-size, y-size, x+size, y+size), fill="#20211e")
for path in [
    [(5, 4), (24, 4), (14, 26), (8, 22), (13, 11), (2, 11)],
    [(27, 4), (39, 4), (25, 32), (13, 32), (17, 25), (21, 25), (28, 11), (24, 11)],
]:
    pen.polygon([(208 + x * 15, 243 + y * 15) for x, y in path], fill="#191a18")
img.resize((256,256), Image.Resampling.LANCZOS).save(root / "textures/joypro/icon.png")
for suffix in ("ico", "icns"):
    img.save(root / "gframe" / ("joypro." + suffix))
