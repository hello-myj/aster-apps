"""Convert the host tour's PPMs to PNGs and assemble a labeled contact sheet."""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


SCENE_ORDER = ("title", "hub", "loadout", "upgrade", "codex", "story", "run", "result", "ending")


def main() -> int:
    tour = Path(__file__).resolve().parents[1] / "build" / "host" / "tour"
    order = {name: index for index, name in enumerate(SCENE_ORDER)}
    paths = sorted(
        tour.glob("*.ppm"),
        key=lambda path: (order.get(path.stem.split("_", 1)[0], len(order)), path.stem),
    )
    if not paths:
        raise SystemExit(f"No PPM snapshots found in {tour}")

    images = []
    for path in paths:
        with Image.open(path) as ppm:
            image = ppm.convert("RGB")
        image.save(path.with_suffix(".png"))
        images.append(image)

    columns = min(4, len(images))
    rows = (len(images) + columns - 1) // columns
    width = max(image.width for image in images)
    height = max(image.height for image in images)
    gap = 12
    label_height = 36
    sheet = Image.new("RGB", (columns * (width + gap) + gap,
                              rows * (height + label_height + gap) + gap), "#151922")
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.load_default(size=20)
    except TypeError:
        font = ImageFont.load_default()
    for index, (path, image) in enumerate(zip(paths, images)):
        row, column = divmod(index, columns)
        x = gap + column * (width + gap)
        y = gap + row * (height + label_height + gap)
        sheet.paste(image, (x + (width - image.width) // 2,
                            y + (height - image.height) // 2))
        draw.text((x + 8, y + height + 8), path.stem, fill="#f0f3fa", font=font)

    output = tour / "sheet.png"
    sheet.save(output)
    print(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
