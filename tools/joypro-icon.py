"""Export an original JoyPro monogram, not the upstream official-build icon."""
from pathlib import Path
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
img = Image.new("RGBA", (1024, 1024))
pen = ImageDraw.Draw(img)
pen.rounded_rectangle((24, 24, 1000, 1000), 222, fill="#191a18")
pen.ellipse((125, 125, 899, 899), fill="#c63820")
for path in [
    [(5, 4), (24, 4), (14, 26), (8, 22), (13, 11), (2, 11)],
    [(27, 4), (39, 4), (25, 32), (13, 32), (17, 25), (21, 25), (28, 11), (24, 11)],
]:
    pen.polygon([(76 + x * 21, 139 + y * 21) for x, y in path], fill="#fff9e9")
for suffix in ("ico", "icns"):
    img.save(root / "gframe" / ("joypro." + suffix))
