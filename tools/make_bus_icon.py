#!/usr/bin/env python3
"""Draw the white bus pictogram shown at the left of the glance title row.

Writes a PNG; convert it for the watch with the SDK's png2abgr2222.py:

    python3 tools/make_bus_icon.py watch/Resources/bus_glance.png
    python3 "$UNA_SDK/Utilities/Scripts/png2abgr2222/png2abgr2222.py" \
        --inputs watch/Resources/bus_glance.png --name BUS_ICON \
        -o watch/Software/Libs/Header/BusIcon.h
"""
import sys

from PIL import Image, ImageDraw

W, H = 20, 24
S = 8  # supersampling factor, for smooth edges


def main(out):
    img = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    white = (255, 255, 255, 255)
    clear = (0, 0, 0, 0)

    def box(x0, y0, x1, y1, fill, r=0):
        d.rounded_rectangle([x0 * S, y0 * S, x1 * S - 1, y1 * S - 1], radius=r * S, fill=fill)

    box(1, 0, 19, 21, white, r=3)        # body
    box(3, 2, 17, 4, clear, r=0.5)       # destination sign
    box(3, 5, 17, 12, clear, r=1)        # windscreen
    box(3.5, 15, 6.5, 18, clear, r=1.5)  # headlights
    box(13.5, 15, 16.5, 18, clear, r=1.5)
    box(2, 20, 6, 24, white, r=1)        # wheels
    box(14, 20, 18, 24, white, r=1)
    box(0, 6, 1, 10, white)              # mirrors
    box(19, 6, 20, 10, white)

    img.resize((W, H), Image.LANCZOS).save(out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "bus_glance.png")
