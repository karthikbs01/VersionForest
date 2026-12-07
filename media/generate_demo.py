"""Build a concept GIF and a replay of captured VersionForest stdout.

Run from any directory with Python and Pillow. Pass the built executable path.
If FFmpeg is on PATH, also write an H.264 MP4 of the terminal replay.
"""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageFont


MEDIA = Path(__file__).resolve().parent
SAMPLE = MEDIA.parent / "datasets" / "sample_files"
INK, DEEP, LEAF, MIST = "#0D1512", "#1D3328", "#70C99B", "#E1F5E8"
SECONDARY, LINE = "#A9C7B6", "#3B594B"


def font(size, role="regular"):
    windows = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
    names = {"regular": ("arial.ttf", "DejaVuSans.ttf"),
             "bold": ("arialbd.ttf", "DejaVuSans-Bold.ttf"),
             "mono": ("consola.ttf", "DejaVuSansMono.ttf")}
    native, fallback = names[role]
    return ImageFont.truetype(str(windows / native) if (windows / native).is_file() else fallback, size)


def text(draw, position, value, size, color=MIST, role="regular"):
    draw.text(position, value, fill=color, font=font(size, role), anchor="lt")


def proof_frame(title, inputs, lines, foot):
    image = Image.new("RGB", (1440, 700), DEEP)
    draw = ImageDraw.Draw(image)
    text(draw, (54, 42), "VERSIONFOREST  /  CAPTURED APPLICATION OUTPUT", 20, LEAF, "bold")
    text(draw, (51, 84), title, 50, MIST, "bold")
    draw.rounded_rectangle((54, 163, 1386, 614), radius=19, fill=INK, outline=LINE, width=2)
    text(draw, (80, 190), inputs, 20, LEAF, "mono")
    draw.line((80, 227, 1359, 227), fill=LINE, width=2)
    for index, line in enumerate(lines):
        color = LEAF if line.startswith(("Recovered", "Analysis complete")) else MIST
        f = font(20, "mono")
        assert f.getlength(line) < 1282, line
        text(draw, (80, 251 + index * 35), line, 20, color, "mono")
    text(draw, (54, 655), foot, 19, SECONDARY)
    return image


def capture(executable):
    with tempfile.TemporaryDirectory(prefix="versionforest-demo-") as temporary:
        root = Path(temporary)
        fixture = root / "datasets" / "sample_files"
        shutil.copytree(SAMPLE, fixture)
        # Equal timestamps make the example independent of checkout times and OS time precision.
        for path in fixture.iterdir():
            os.utime(path, (1704067200, 1704067200))
        (root / "exports").mkdir()
        commands = "1\ndatasets/sample_files\n5\n\n6\n11\n1\nexports/report.recovered.txt\n0\n"
        result = subprocess.run([str(executable)], cwd=root, input=commands, capture_output=True,
                                text=True, encoding="utf-8", check=True, timeout=30)
        assert (root / "exports" / "report.recovered.txt").read_bytes() == (fixture / "report.txt").read_bytes()
    segments = result.stdout.split("Select an option > ")[1:]
    outputs = [segment.partition("\n\nVersionForest")[0].strip() for segment in segments[:4]]
    assert len(outputs) == 4 and "aliases: #4 report_final_copy.txt" in outputs[2]
    assert "Recovered #1" in outputs[3] and "Verified" in outputs[3]
    (MEDIA / "terminal-transcript.txt").write_text(
        "Captured VersionForest stdout. Repeated menus omitted. Inputs are listed above each excerpt.\n\n"
        + "\n\n".join(f"INPUT {command}\n{output}" for command, output in zip(
            ("1 / datasets/sample_files", "5 / default threshold", "6", "11 / 1 / exports/report.recovered.txt"), outputs))
        + "\n", encoding="utf-8")
    return outputs


def render_capture(outputs):
    scan, stats, tree, recovery = outputs
    frames = [
        proof_frame("Scan and analyze", "Inputs  1 / datasets/sample_files   5 / default threshold",
                    [scan.split("Directory path > ")[-1]] + stats.split("Similarity threshold [0.50] > ")[-1].splitlines(),
                    "The bundled six-file dataset is staged in a private temporary directory."),
        proof_frame("Inspect the inferred branches", "Input  6 / Version trees", tree.splitlines(),
                    "The final copy appears as alias #4. Uncertain edges keep their scores and labels."),
        proof_frame("Recover an available version", "Inputs  11 / file #1 / exports/report.recovered.txt",
                    recovery.split("\n")[0:1] + [recovery[recovery.index("Recovered #1"):]],
                    "The demo also compares the exported bytes against the fixture after the process exits.")]
    frames[1].save(MEDIA / "terminal-tree.png", optimize=True)
    frames[2].save(MEDIA / "terminal-recovery.png", optimize=True)
    frames[0].save(MEDIA / "terminal-demo.gif", save_all=True, append_images=frames[1:],
                   duration=[2500, 5600, 4100], loop=0, optimize=True, disposal=2)
    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg:
        subprocess.run([ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-i",
                        str(MEDIA / "terminal-demo.gif"), "-vf", "fps=24", "-c:v", "libx264", "-pix_fmt",
                        "yuv420p", "-movflags", "+faststart", str(MEDIA / "terminal-demo.mp4")], check=True)


def concept():
    scattered = [(105, 162), (526, 131), (807, 237), (490, 337), (168, 315), (891, 389)]
    grouped = [(142, 179), (384, 179), (632, 179), (632, 256), (384, 337), (865, 337)]
    forest = [(78, 221), (318, 221), (565, 148), (817, 148), (565, 303), (817, 390)]
    names = ("report.txt", "report_v2.txt", "report_final.txt", "final_copy.txt", "report_alternative.txt", "shopping_list.txt")
    images = []
    durations = []
    for stage, points, start in ((0, scattered, scattered), (1, grouped, scattered), (2, forest, grouped)):
        for index in range(1 if stage == 0 else 12):
            t = 1 if stage == 0 else min(1, (index + 1) / 10)
            ease = t*t*(3 - 2*t)
            locations = [(int(a + (x-a)*ease), int(b + (y-b)*ease)) for (a,b),(x,y) in zip(start, points)]
            image = Image.new("RGB", (1120, 510), INK)
            draw = ImageDraw.Draw(image)
            text(draw, (48, 33), "CONCEPT ILLUSTRATION", 16, LEAF, "bold")
            title = ("A directory of similar filenames", "Group byte-identical copies", "Keep the individual branches")[stage]
            text(draw, (47, 67), title, 39, MIST, "bold")
            if stage == 1 and t == 1:
                draw.rounded_rectangle((618, 166, 852, 325), radius=12, outline=LEAF, width=2)
                text(draw, (646, 312), "same bytes", 16, LEAF, "bold")
            if stage == 2 and t > .45:
                for source, target in ((0,1),(1,2),(1,4),(2,3)):
                    x,y = locations[source]
                    end_x,end_y = locations[target]
                    middle = (x+209+end_x)//2
                    color = SECONDARY if source == 2 else LEAF
                    draw.line((x+209,y+25,middle,y+25,middle,end_y+25,end_x,end_y+25), fill=color, width=3)
            for j, (x,y) in enumerate(locations):
                outline = LEAF if stage and j in (2,3) else LINE
                draw.rounded_rectangle((x,y,x+209,y+50), radius=8, fill=DEEP, outline=outline, width=2)
                text(draw, (x+11,y+17), names[j], 16, MIST, "mono")
            if stage == 2 and t == 1:
                text(draw, (830, 211), "exact duplicate alias", 16, SECONDARY)
                text(draw, (830, 450), "independent root", 16, SECONDARY)
            text(draw, (48, 470), ("Separate paths", "Compare bytes within hash groups", "Infer one parent per revision")[stage], 17, SECONDARY)
            images.append(image)
            durations.append(1350 if stage == 0 else 2100 if index == 11 else 65)
    images[0].save(MEDIA / "files-to-forest.gif", save_all=True, append_images=images[1:],
                   duration=durations, loop=0, optimize=True, disposal=2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    arguments = parser.parse_args()
    render_capture(capture(arguments.executable.resolve(strict=True)))
    concept()
