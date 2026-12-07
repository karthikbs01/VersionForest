"""Regenerate benchmark.svg from the checked-in VersionForest CSV."""

import csv
from pathlib import Path
from xml.sax.saxutils import escape


ASSETS = Path(__file__).resolve().parent
SOURCE = ASSETS.parent / "benchmarks" / "versionforest_benchmark.csv"
CASES = (("stable_names", "Stable names"), ("renamed_files", "Renamed files"),
         ("misleading_names", "Misleading names"))
METHODS = ("exhaustive", "trie_guided")
COLORS = ("#365C48", "#70C99B")


def label(x, y, value, size=15, fill="#0D1512", bold=False):
    weight = ' font-weight="bold"' if bold else ""
    return f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}"{weight}>{escape(str(value))}</text>'


def rect(x, y, width, height, color):
    return f'<rect x="{x}" y="{y}" width="{width:.2f}" height="{height}" rx="3" fill="{color}"/>'


def panel(rows, x, metric, title, scale, formatter):
    parts = [label(x, 138, title, 21, bold=True)]
    for position, (case, caption) in enumerate(CASES):
        y = 177 + position * 99
        parts.append(label(x, y, caption, 15, bold=True))
        for index, method in enumerate(METHODS):
            value = float(rows[case, method][metric])
            width = 375 * value / scale
            bar_y = y + 12 + index * 24
            parts.append(rect(x, bar_y, width, 16, COLORS[index]))
            parts.append(label(x + width + 9, bar_y + 13, formatter(value), 14, bold=True))
    return parts


def main():
    with SOURCE.open(encoding="utf-8", newline="") as source:
        rows = {(row["dataset"], row["method"]): row for row in csv.DictReader(source)}
    assert len(rows) == len(CASES) * len(METHODS)
    chart = ['<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="496" viewBox="0 0 1200 496" role="img" aria-labelledby="title desc">',
             '<title id="title">VersionForest synthetic benchmark</title>',
             '<desc id="desc">Grouped horizontal bars compare exhaustive and trie-guided similarity calls and measured median milliseconds across three datasets. Exact figures are also in the README table.</desc>',
             '<rect x="1" y="1" width="1198" height="494" rx="20" fill="#E1F5E8" stroke="#AFCCB9" stroke-width="2"/>',
             '<g font-family="Arial, Helvetica, sans-serif">',
             label(42, 54, "Work saved depends on filenames", 29, bold=True),
             label(42, 82, "Same Jaccard threshold of 0.50. Runtime is the median of five runs per method.", 15, "#405B4D"),
             rect(849, 56, 16, 16, COLORS[0]), label(873, 69, "Exhaustive"),
             rect(997, 56, 16, 16, COLORS[1]), label(1021, 69, "Trie guided"),
             '<path d="M600 116V450" stroke="#AFCCB9"/>']
    count_scale = max(float(row["similarity_comparisons"]) for row in rows.values())
    time_scale = max(float(row["median_ms"]) for row in rows.values())
    chart += panel(rows, 42, "similarity_comparisons", "Content similarity calls", count_scale, lambda x: f"{x:,.0f}")
    chart += panel(rows, 644, "median_ms", "Median analysis time (ms)", time_scale, lambda x: f"{x:.3f}")
    chart += [label(42, 467, "Source: benchmarks/versionforest_benchmark.csv", 13, "#405B4D"), '</g></svg>']
    (ASSETS / "benchmark.svg").write_text("\n".join(chart) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
