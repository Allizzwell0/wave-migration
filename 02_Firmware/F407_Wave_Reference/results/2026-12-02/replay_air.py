"""Replay the room-air captures. CSV and plot refer to the latest six-port run."""
import csv
from pathlib import Path
import subprocess
import sys
import tempfile

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[1]
G = 9.80665
fig, axes = plt.subplots(2, 1, sharex=True, figsize=(8.5,5.3), layout="constrained")
with tempfile.TemporaryDirectory() as tmp:
    for label in ('iic4-single','all-iic'):
        run = Path(tmp)/label
        src = ROOT/'results'/'2026-12-01'/label/'readings.csv'
        subprocess.run([sys.executable,'-B',str(ROOT/'host'/'wave_process.py'),'measure',str(src),str(run)],check=True)
        with (run/'points.csv').open() as stream:
            rows = [r for r in csv.DictReader(stream) if r['pressure_pa']]
        t = np.array([float(r['time_s']) for r in rows])
        pressure = np.array([float(r['pressure_pa']) for r in rows])
        filtered = [r for r in rows if r['filter_time_s']]
        tf = np.array([float(r['filter_time_s']) for r in filtered])
        head = np.array([float(r['relative_head_m'])*1000 for r in filtered])
        nearest = np.array([np.argmin(abs(t-ti)) for ti in tf])
        before = np.std(pressure[nearest])/G
        after = np.std(head)
        print(f'{label}: {len(rows)} samples, {len(tf)} aligned estimates; '
              f'equivalent head SD {before:.3f} -> {after:.3f} mm; '
              f'forecasts issued {sum(bool(r["forecast_time_s"]) for r in rows)}')
        if label == 'all-iic':
            fields = ['seq','time_s','pressure_pa','live_time_s','live_dynamic_pa','filter_time_s','relative_head_m']
            with (OUT/'air-iic4.csv').open('w',newline='') as stream:
                w=csv.DictWriter(stream,fieldnames=fields,extrasaction='ignore')
                w.writeheader()
                w.writerows(rows)
            axes[0].plot(t-t[0],pressure-np.median(pressure),color='#356886',lw=1.3)
            axes[0].set_ylabel('Pressure anomaly (Pa)')
            axes[1].plot(t-t[0],(pressure-np.median(pressure))/G,color='#879aaa',alpha=.65,lw=1,label='Raw, median removed')
            axes[1].plot(tf-t[0],head,color='#a24f24',lw=2,label='Band-limited, time aligned')
            axes[1].set_ylabel('Equivalent head (mm)')
            axes[1].set_xlabel('Board time since first round (s)')
            axes[1].legend(frameon=False,ncol=2,fontsize=9)
for a in axes:
    a.axhline(0,lw=.7,color='#59666b',zorder=0)
    a.grid(axis='y',alpha=.22)
    a.spines[['top','right']].set_visible(False)
fig.suptitle('IIC4 in room air  |  pressure noise and freshwater-equivalent head')
fig.savefig(OUT/'air-iic4.png',dpi=160)
