#!/usr/bin/env python3
"""Make the store preview images from the simulator screenshots.

    python3 tools/make_store_images.py build/watch-sim \\
        "$UNA_SDK/Docs/Tutorials/HelloWorld/Software/Apps/TouchGFX-GUI/assets/fonts/Poppins-SemiBold.ttf"

Each image shows one glance, enlarged without smoothing, under a caption. The images go
to store/screenshots/, with demo.gif showing them in turn. They need Pillow (pip install pillow).
"""
import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFont

# Scenario of the simulator tests, then the caption under which it is shown.
SHOTS = [
    ("leave", "When to leave, counting your walk to the stop"),
    ("variant", "The departure after it, with its own line"),
    ("legs_back", "Your way home after the time you set"),
    ("toolate", "Too late on foot: when the next buses depart"),
    ("timetable_later", "No more service today: the next one is shown"),
    ("stale", "Old data is flagged, never shown as fresh"),
]

WIDTH, HEIGHT = 1024, 512  # the store takes animated images up to 1024 x 2048
SCALE = 4  # the glance is 240 x 60


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("sim_dir", help="simulator build folder holding glance-<scenario>.bmp")
    parser.add_argument("font", help="TrueType font for the captions")
    parser.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "store", "screenshots"))
    args = parser.parse_args(argv)

    font = ImageFont.truetype(args.font, 40)
    os.makedirs(args.out, exist_ok=True)
    frames = []
    for number, (scenario, caption) in enumerate(SHOTS, 1):
        source = os.path.join(args.sim_dir, f"glance-{scenario}.bmp")
        if not os.path.exists(source):
            sys.exit(f"missing {source}: build and run the simulator tests first")
        glance = Image.open(source).convert("RGB")
        glance = glance.resize((glance.width * SCALE, glance.height * SCALE), Image.NEAREST)

        image = Image.new("RGB", (WIDTH, HEIGHT), (0, 0, 0))
        draw = ImageDraw.Draw(image)
        text_width = draw.textlength(caption, font=font)
        draw.text(((WIDTH - text_width) / 2, 70), caption, font=font, fill=(230, 230, 230))
        top = 200
        draw.rounded_rectangle((WIDTH // 2 - glance.width // 2 - 24, top - 24,
                                WIDTH // 2 + glance.width // 2 + 24, top + glance.height + 24),
                               radius=36, outline=(70, 70, 70), width=4)
        image.paste(glance, ((WIDTH - glance.width) // 2, top))

        path = os.path.join(args.out, f"{number}-{scenario.replace('_', '-')}.png")
        image.save(path, optimize=True)
        frames.append(image)
        print(path, os.path.getsize(path), "bytes")

    # The same images in turn, for the README.
    path = os.path.join(args.out, "demo.gif")
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=2500, loop=0, optimize=True)
    print(path, os.path.getsize(path), "bytes")


if __name__ == "__main__":
    main()
