"""Compare SDL software-rendered smoke frames against checked-in PNGs."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops


def compare(reference, captures):
    actual = captures / f"{reference.stem}.bmp"
    if not actual.is_file():
        print(f"{actual}: missing capture")
        return False

    with Image.open(reference) as expected, Image.open(actual) as observed:
        if expected.size != observed.size:
            print(f"{actual}: expected {expected.size}, found {observed.size}")
            return False
        difference = ImageChops.difference(expected.convert("RGB"), observed.convert("RGB"))

    # Apply tolerance per tile so small, localized regressions still fail.
    for top in range(0, difference.height, 32):
        for left in range(0, difference.width, 32):
            tile = difference.crop((left, top, min(left + 32, difference.width),
                                    min(top + 32, difference.height)))
            red, green, blue = tile.split()
            largest = ImageChops.lighter(ImageChops.lighter(red, green), blue)
            changed = sum(largest.histogram()[13:])
            fraction = changed / (tile.width * tile.height)
            if fraction > 0.06:
                print(f"{actual}: {fraction:.1%} of pixels differ near ({left}, {top})")
                return False
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("references", type=Path)
    parser.add_argument("captures", type=Path)
    args = parser.parse_args()
    frames = sorted(args.references.glob("*.png"))
    if not frames:
        parser.error("no reference frames found")
    recorded = {frame.stem for frame in frames}
    new_captures = sorted(set(p.stem for p in args.captures.glob("*.bmp")) - recorded)
    if new_captures:
        print(f"Reference frames missing for: {', '.join(new_captures)}")
    results = [compare(frame, args.captures) for frame in frames]
    print(f"{sum(results)}/{len(results)} reference frames matched")
    return 0 if all(results) and not new_captures else 1


if __name__ == "__main__":
    raise SystemExit(main())
