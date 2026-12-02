"""Plot a reconstructed local surface inside the active sensor hull and its center history."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

from wave_process import load_layout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("surface", type=Path)
    parser.add_argument("layout", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--seq", type=int, help="round to plot (default: last fit)")
    parser.add_argument("--title", default="Local wave surface")
    args = parser.parse_args()
    with args.surface.open() as stream:
        rows = list(csv.DictReader(stream))
    selected = [r for r in rows if args.seq is None or int(r["seq"]) == args.seq]
    if not selected:
        parser.error("no spatial fit for the selected round")
    row = selected[-1]
    ids = [int(s) for s in row["sensor_ids"].split()]
    layout = load_layout(args.layout)
    xy = np.array([layout[i] for i in ids])
    z = float(row["center_eta_m"]) + xy @ np.array([float(row["slope_x"]),float(row["slope_y"])])
    t0 = float(rows[0]["filter_time_s"])
    snapshot = float(row["filter_time_s"])-t0
    fig, (plan, trace) = plt.subplots(1,2,figsize=(10.5,4),layout="constrained")
    limit = max(abs(1000*z).max(),1e-6)
    color = plan.tricontourf(*(100*xy).T,1000*z,levels=np.linspace(-limit,limit,81),cmap="RdBu_r")
    fig.colorbar(color,ax=plan,label="Elevation (mm)",shrink=.84,ticks=np.linspace(-limit,limit,5),
                 format="%.1f")
    plan.scatter(*(100*xy).T,s=18,color="#253846")
    for sid, (x,y) in zip(ids,100*xy):
        plan.annotate(str(sid),(x,y),xytext=(4,5),textcoords="offset points")
    plan.margins(.18)
    plan.set(aspect="equal",xlabel="Pod x (cm)",ylabel="Pod y (cm)",title=f"Active array at {snapshot:.1f} s")
    series_t, series_z = [], []
    last_seq = None
    for r in rows:
        seq = int(r["seq"])
        if last_seq is not None and (seq-last_seq)%2**32 != 1:
            series_t.append(np.nan)
            series_z.append(np.nan)
        series_t.append(float(r["filter_time_s"])-t0)
        series_z.append(1000*float(r["center_eta_m"]))
        last_seq = seq
    trace.plot(series_t,series_z,color="#286077",lw=1.4)
    trace.scatter(snapshot,1000*float(row["center_eta_m"]),color="#a54a20",zorder=3)
    trace.set(xlabel="Time since first fitted surface (s)",ylabel="Center elevation (mm)",title="Pod center")
    trace.grid(axis="y",alpha=.23)
    for ax in (plan,trace):
        ax.spines[["top","right"]].set_visible(False)
    fig.suptitle(args.title,fontweight="semibold")
    fig.savefig(args.output,dpi=160)
    plt.close(fig)


if __name__ == "__main__":
    main()
