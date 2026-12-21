#!/usr/bin/env python3
"""Draw the white transport pictograms shown at the left of the glance title row.

Writes one 20 x 24 PNG per mode into a folder; convert them for the watch with
the SDK's png2abgr2222.py:

    python3 tools/make_mode_icons.py watch/Resources
    python3 "$UNA_SDK/Utilities/Scripts/png2abgr2222/png2abgr2222.py" \\
        --inputs watch/Resources/mode_*.png -o watch/Software/Libs/Header/ModeIcons.h
"""
import os
import sys

from PIL import Image, ImageDraw

W, H = 20, 24
S = 8  # supersampling factor, for smooth edges
WHITE = (255, 255, 255, 255)
CLEAR = (0, 0, 0, 0)


class Pen:
    def __init__(self):
        self.img = Image.new("RGBA", (W * S, H * S), CLEAR)
        self.d = ImageDraw.Draw(self.img)

    def box(self, x0, y0, x1, y1, fill=WHITE, r=0):
        self.d.rounded_rectangle([x0 * S, y0 * S, x1 * S - 1, y1 * S - 1], radius=r * S, fill=fill)

    def line(self, points, width, fill=WHITE):
        self.d.line([(x * S, y * S) for x, y in points], fill=fill, width=int(width * S))

    def poly(self, points, fill=WHITE):
        self.d.polygon([(x * S, y * S) for x, y in points], fill=fill)

    def ellipse(self, x0, y0, x1, y1, fill=WHITE):
        self.d.ellipse([x0 * S, y0 * S, x1 * S - 1, y1 * S - 1], fill=fill)

    def image(self):
        return self.img.resize((W, H), Image.LANCZOS)


def bus():
    p = Pen()
    p.box(1, 0, 19, 21, r=3)                # body
    p.box(3, 2, 17, 4, CLEAR, r=0.5)        # destination sign
    p.box(3, 5, 17, 12, CLEAR, r=1)         # windscreen
    p.box(3.5, 15, 6.5, 18, CLEAR, r=1.5)   # headlights
    p.box(13.5, 15, 16.5, 18, CLEAR, r=1.5)
    p.box(2, 20, 6, 24, r=1)                # wheels
    p.box(14, 20, 18, 24, r=1)
    p.box(0, 6, 1, 10)                      # mirrors
    p.box(19, 6, 20, 10)
    return p.image()


def tram():
    p = Pen()
    p.line([(6, 0.75), (14, 0.75)], 1.5)    # pantograph
    p.line([(10, 1), (10, 4)], 1.5)
    p.box(2, 4, 18, 20, r=3)                # body
    p.box(4, 6, 16, 12, CLEAR, r=1)         # windscreen
    p.box(4.5, 14.5, 7.5, 17.5, CLEAR, r=1.5)
    p.box(12.5, 14.5, 15.5, 17.5, CLEAR, r=1.5)
    p.line([(6, 19), (3, 23)], 2)           # legs on the rail
    p.line([(14, 19), (17, 23)], 2)
    p.line([(0, 23.25), (20, 23.25)], 1.5)  # rail
    return p.image()


def train():
    p = Pen()
    p.box(2, 0, 18, 19, r=6)                # rounded nose
    p.box(4, 4, 16, 10, CLEAR, r=1.5)       # windscreen
    p.box(4.5, 13, 7.5, 16, CLEAR, r=1.5)
    p.box(12.5, 13, 15.5, 16, CLEAR, r=1.5)
    p.line([(6, 18), (2, 23.5)], 2)         # legs
    p.line([(14, 18), (18, 23.5)], 2)
    p.line([(4.5, 21), (15.5, 21)], 1.5)    # sleepers
    return p.image()


def metro():
    p = Pen()
    p.ellipse(0, 2, 20, 22)                 # disc with a cut-out M
    p.poly([(4.5, 17), (4.5, 7), (7, 7), (10, 11.5), (13, 7), (15.5, 7), (15.5, 17),
            (13, 17), (13, 11), (10, 15), (7, 11), (7, 17)], CLEAR)
    return p.image()


def ferry():
    p = Pen()
    p.box(9, 2, 11, 6)                      # funnel
    p.box(5, 6, 15, 12, r=1)                # cabin
    p.box(7, 8, 9, 10, CLEAR)               # windows
    p.box(11, 8, 13, 10, CLEAR)
    p.poly([(0, 13), (20, 13), (17, 19), (3, 19)])  # hull
    for x in (0, 5, 10, 15):                # waves
        p.d.arc([x * S, 20 * S, (x + 5) * S, 24 * S], 180, 360, fill=WHITE, width=int(1.5 * S))
    return p.image()


MODES = {"bus": bus, "tram": tram, "metro": metro, "train": train, "ferry": ferry}


def main(folder):
    os.makedirs(folder, exist_ok=True)
    for name, draw in MODES.items():
        draw().save(os.path.join(folder, f"mode_{name}.png"))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ".")
