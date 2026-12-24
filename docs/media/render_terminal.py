"""Draw saved terminal output as a terminal-window picture (PNG) and,
optionally, an animated GIF. Made the images in this folder for the README.

How to update them (macOS: it uses the Menlo font; needs: pip install pillow):

    ./run.sh demo > /tmp/demo.txt
    ./run.sh test > /tmp/test.txt
    python3 docs/media/render_terminal.py /tmp/demo.txt "./run.sh demo" docs/media/phase2-demo --gif
    python3 docs/media/render_terminal.py /tmp/test.txt "./run.sh test" docs/media/phase2-tests

(The phase1-* images were made the same way from the phase1-step5 firmware.)
The plot, docs/media/phase2-plot.png, comes from the same demo run:

    python3 host/telemetry_plot.py build/uart.bin --save docs/media/phase2-plot.png

The text is the real captured output. Only the pace of the animation is
chosen here (captions stay up long enough to read).
"""
import re
import sys
import textwrap

from PIL import Image, ImageDraw, ImageFont

COLS = 96
ROWS = 30
FONT_SIZE = 15
PAD = 18
TITLE_H = 34

BG = (30, 31, 41)
TITLE_BG = (52, 53, 65)
FG = (220, 223, 228)
DIM = (128, 134, 150)
PROMPT = (126, 211, 141)
CAPTION = (240, 198, 116)
OK = (126, 211, 141)
FAIL = (237, 110, 110)
TIME = (110, 170, 230)

font = ImageFont.truetype("/System/Library/Fonts/Menlo.ttc", FONT_SIZE, index=0)
bold = ImageFont.truetype("/System/Library/Fonts/Menlo.ttc", FONT_SIZE, index=1)
CW = font.getlength("M")
LH = int(FONT_SIZE * 1.45)
W = int(PAD * 2 + CW * COLS)
H = TITLE_H + PAD * 2 + LH * ROWS


def styled(line):
    """Split one line into (text, colour, font) segments."""
    if line.startswith("$ "):
        return [("$ ", PROMPT, bold), (line[2:], FG, bold)]
    if line.startswith(">>") or line.startswith("   ") and line.strip() and line.lstrip().startswith("~"):
        return [(line, CAPTION, bold)]
    m = re.match(r"^(   )(\[[^\]]+\])( .*)$", line)
    if m:
        return [(m.group(1) + m.group(2), TIME, font), (m.group(3), FG, font)]
    m = re.match(r"^(.*  -> )(OK|failed)$", line)
    if m:
        return [(m.group(1), FG, font), (m.group(2), OK if m.group(2) == "OK" else FAIL, bold)]
    if line.startswith("All tests passed") or line.startswith("Tests finished"):
        return [(line, OK, bold)]
    if line.startswith(("[", "Memory", "   text", "  2", "           FLASH", "             RAM")):
        return [(line, DIM, font)]
    return [(line, FG, font)]


def frame(lines, title, cursor=False, rows=ROWS):
    H = TITLE_H + PAD * 2 + LH * rows
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, W, TITLE_H], fill=TITLE_BG)
    for i, c in enumerate([(237, 106, 94), (245, 191, 79), (98, 197, 84)]):
        cx = 20 + i * 20
        d.ellipse([cx - 6, TITLE_H / 2 - 6, cx + 6, TITLE_H / 2 + 6], fill=c)
    tw = font.getlength(title)
    d.text(((W - tw) / 2, TITLE_H / 2), title, fill=DIM, font=font, anchor="lm")
    visible = lines[-rows:]
    y = TITLE_H + PAD
    for i, line in enumerate(visible):
        x = PAD
        for text, colour, f in styled(line):
            d.text((x, y), text, fill=colour, font=f)
            x += CW * len(text)
        if cursor and i == len(visible) - 1:
            d.rectangle([x, y + 2, x + CW - 1, y + LH - 4], fill=FG)
        y += LH
    return img


def wrap(raw_lines):
    out = []
    for raw in raw_lines:
        raw = raw.rstrip("\n").expandtabs(8)
        if raw.startswith(">> ") and len(raw) > COLS:
            parts = textwrap.wrap(raw[3:], COLS - 3)
            out.append(">> " + parts[0])
            out.extend(">> " + p for p in parts[1:])
        else:
            out.append(raw[:COLS])
    return out


def main():
    capture, command, base = sys.argv[1:4]
    make_gif = "--gif" in sys.argv
    title = "Terminal - " + command
    lines = wrap(open(capture, encoding="utf-8").readlines())

    final = [f"$ {command}"] + lines
    frame(final, title, rows=len(final)).save(base + ".png", optimize=True)
    if not make_gif:
        return

    frames, durations = [], []
    # type the command
    for n in range(0, len(command) + 1, 2):
        frames.append(frame([f"$ {command[:n]}"], title, cursor=True))
        durations.append(60)
    frames.append(frame([f"$ {command}"], title, cursor=True))
    durations.append(700)

    shown = [f"$ {command}"]
    for i, line in enumerate(lines):
        shown.append(line)
        nxt = lines[i + 1] if i + 1 < len(lines) else ""
        if nxt.startswith(">>") and line.startswith(">>"):
            continue  # show a wrapped caption in one go
        if line.startswith(">>"):
            ms = 2600   # time to read the caption
        elif "imu: acc" in line:
            ms = 1300   # one report per (simulated) second (Phase 1)
        elif " roll " in line:
            ms = 650    # two orientation lines per second (Phase 2)
        elif line.strip() == "":
            ms = 150
        else:
            ms = 220
        frames.append(frame(shown, title))
        durations.append(ms)
    durations[-1] = 5000  # hold the end

    palette_src = frame(final[-ROWS:], title).quantize(colors=128, method=Image.Quantize.MAXCOVERAGE)
    pframes = [f.quantize(palette=palette_src, dither=Image.Dither.NONE) for f in frames]
    pframes[0].save(base + ".gif", save_all=True, append_images=pframes[1:],
                    duration=durations, loop=0, optimize=True, disposal=1)


main()
