"""Plot absolute pressure and temperature from wave_capture.py's decoded CSV."""
import argparse
import csv
import math
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import MaxNLocator, ScalarFormatter


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--title", default="MS5837 pressure and temperature")
    args = parser.parse_args()
    with args.csv.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if not rows:
        parser.error("empty CSV")

    series = {}
    start = int(rows[0]["round_local_us"])
    for row in rows:
        key = int(row["node_id"]), int(row["sensor_id"])
        times, pressure, temperature, sequences = series.setdefault(key, ([], [], [], []))
        seq = int(row["seq"])
        t = (int(row["round_local_us"]) - start) / 1e6
        if sequences and seq != (sequences[-1] + 1) % 2**32:
            times.append(float("nan"))
            pressure.append(float("nan"))
            temperature.append(float("nan"))
        valid = row["valid"] == "1"
        times.append(t)
        pressure.append(float(row["pressure_Pa"]) / 1000 if valid else float("nan"))
        temperature.append(float(row["temperature_mC"]) / 1000 if valid else float("nan"))
        sequences.append(seq)

    fig, axes = plt.subplots(2, 1, sharex=True, figsize=(9, 5.5), layout="constrained")
    colors = ["#176788", "#993e65", "#6e6811", "#15725c", "#874a16", "#665c9c"]
    for index, ((node, sensor), (times, pressure, temperature, _)) in enumerate(sorted(series.items())):
        if not any(math.isfinite(value) for value in pressure):
            continue
        color = colors[index % len(colors)]
        label = f"Node {node} / ID {sensor}"
        for axis, values in zip(axes, (pressure, temperature)):
            axis.plot(times, values, color=color, linewidth=1.3, marker=".", markersize=2.7, label=label)
    if not axes[0].lines:
        parser.error("no valid samples to plot")
    fig.suptitle(args.title, fontsize=16, fontweight="semibold")
    axes[0].set_ylabel("Absolute pressure (kPa)")
    axes[1].set_ylabel("Temperature (°C)")
    axes[1].set_xlabel("Elapsed sample time (s)")
    axes[0].legend(loc="upper left", bbox_to_anchor=(1.0, 1.0), frameon=False)
    for axis in axes:
        axis.grid(axis="y", color="#d5dce0", linewidth=0.7)
        axis.spines[["top", "right"]].set_visible(False)
        axis.yaxis.set_major_locator(MaxNLocator(nbins=5))
        axis.yaxis.set_major_formatter(ScalarFormatter(useOffset=False))
        axis.margins(x=0.01, y=0.12)
    fig.savefig(args.output, dpi=160)
    plt.close(fig)


if __name__ == "__main__":
    main()
