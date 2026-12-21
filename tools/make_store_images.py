#!/usr/bin/env python3
"""Make the store preview images from the simulator screenshots.

    python3 tools/make_store_images.py build/watch-sim \\
        "$UNA_SDK/Docs/Tutorials/HelloWorld/Software/Apps/TouchGFX-GUI/assets/fonts/Poppins-SemiBold.ttf"

Each image is square, because the store shows its previews cropped to a square: a caption
of up to two lines, then one glance enlarged without smoothing. The images go to
store/screenshots/, with demo.gif showing them in turn. They need Pillow (pip install pillow).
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

SIZE = 1024  # square; the store takes animated images up to 1024 x 2048 a frame
SCALE = 3  # the glance is 240 x 60
GIF_SIZE = 768
CAPTION_WIDTH = 820
LINE_HEIGHT = 84
GAP = 90  # between the caption and the frame
PAD = 28  # between the frame and the glance


def wrap(draw, text, font, width):
    """The words of the text in lines no wider than width."""
    lines = [""]
    for word in text.split():
        line = f"{lines[-1]} {word}".strip()
        if lines[-1] and draw.textlength(line, font=font) > width:
            lines.append(word)
        else:
            lines[-1] = line
    return lines


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("sim_dir", help="simulator build folder holding glance-<scenario>.bmp")
    parser.add_argument("font", help="TrueType font for the captions")
    parser.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "store", "screenshots"))
    args = parser.parse_args(argv)

    font = ImageFont.truetype(args.font, 60)
    os.makedirs(args.out, exist_ok=True)
    frames = []
    for number, (scenario, caption) in enumerate(SHOTS, 1):
        source = os.path.join(args.sim_dir, f"glance-{scenario}.bmp")
        if not os.path.exists(source):
            sys.exit(f"missing {source}: build and run the simulator tests first")
        glance = Image.open(source).convert("RGB")
        glance = glance.resize((glance.width * SCALE, glance.height * SCALE), Image.NEAREST)

        image = Image.new("RGB", (SIZE, SIZE), (0, 0, 0))
        draw = ImageDraw.Draw(image)
        lines = wrap(draw, caption, font, CAPTION_WIDTH)
        y = (SIZE - (len(lines) * LINE_HEIGHT + GAP + glance.height + 2 * PAD)) // 2
        for line in lines:
            draw.text(((SIZE - draw.textlength(line, font=font)) / 2, y), line, font=font,
                      fill=(230, 230, 230))
            y += LINE_HEIGHT
        top = y + GAP + PAD
        left = (SIZE - glance.width) // 2
        draw.rounded_rectangle((left - PAD, top - PAD, left + glance.width + PAD, top + glance.height + PAD),
                               radius=36, outline=(70, 70, 70), width=4)
        image.paste(glance, (left, top))

        path = os.path.join(args.out, f"{number}-{scenario.replace('_', '-')}.png")
        image.save(path, optimize=True)
        frames.append(image)
        print(path, os.path.getsize(path), "bytes")

    # The same images in turn, smaller and in 64 colours, for the store and the README.
    gif = [f.resize((GIF_SIZE, GIF_SIZE), Image.LANCZOS).quantize(colors=64) for f in frames]
    path = os.path.join(args.out, "demo.gif")
    gif[0].save(path, save_all=True, append_images=gif[1:], duration=2500, loop=0)
    print(path, os.path.getsize(path), "bytes")


if __name__ == "__main__":
    main()
