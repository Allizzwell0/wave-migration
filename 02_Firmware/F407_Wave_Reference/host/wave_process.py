"""Calibrate, filter and reconstruct one stationary pod from decoded CSV or live R3 UART."""
import argparse
import csv
from collections import deque
from contextlib import ExitStack
from itertools import groupby
import json
import math
from pathlib import Path
import sys
import time

import numpy as np
from scipy.signal import butter, detrend, firwin2, sosfilt
from scipy.optimize import brentq

from wave_capture import MAGIC, PAYLOAD_LENGTHS, decode

G = 9.80665


def csv_rounds(path, node):
    with Path(path).open(newline="") as stream:
        rows = (r for r in csv.DictReader(stream) if int(r["node_id"]) == node)
        key = lambda r: (int(r["seq"]), int(r["round_local_us"]))
        for (seq, us), group in groupby(rows, key):
            samples = {}
            for r in group:
                sid = int(r["sensor_id"])
                if sid in samples:
                    raise ValueError(f"duplicate ID {sid} in round {seq}")
                flags = int(r["flags"])
                valid = int(r["valid"]) and flags & 0x1b == 3
                if valid:
                    temp = float(r["temperature_mC"])/1000 if r.get("temperature_mC") else None
                    samples[sid] = flags, float(r["pressure_Pa"]), int(r["D1_offset_us"]), temp
                else:
                    samples[sid] = flags, None, 0, None
            yield seq, us, samples


def serial_rounds(port, node, duration, raw):
    import serial
    buf = bytearray()
    deadline = time.monotonic() + duration
    with serial.Serial(port, 115200, timeout=0.1, exclusive=True) as stream:
        while time.monotonic() < deadline:
            chunk = stream.read(stream.in_waiting or 1)
            if raw is not None:
                raw.write(chunk)
            buf.extend(chunk)
            while len(buf) >= 6:
                start = buf.find(MAGIC)
                if start < 0:
                    del buf[:-1]
                    break
                del buf[:start]
                if len(buf) < 6:
                    break
                n = int.from_bytes(buf[4:6], "little")
                if n not in PAYLOAD_LENGTHS:
                    del buf[:1]
                    continue
                if len(buf) < n + 22:
                    break
                try:
                    address, seq, us, rows = decode(buf[:n+22])
                except ValueError:
                    del buf[:1]
                    continue
                del buf[:n+22]
                if address == node:
                    yield seq, us, {sid: (flags, pa if flags & 0x1b == 3 else None, d1, temp/1000)
                                    for sid, flags, d1, _, _, _, pa, temp in rows}


def input_rounds(args, raw=None):
    if args.serial:
        return serial_rounds(args.input, args.node, args.seconds, raw)
    return csv_rounds(args.input, args.node)


def calibrate(args):
    pressures = {}
    temperatures = {}
    wire_ids = None
    for _, _, samples in input_rounds(args):
        if wire_ids is None:
            wire_ids = sorted(samples)
        elif wire_ids != sorted(samples):
            raise ValueError("wire IDs changed during calibration; use one acquisition profile")
        for sid, (_, pa, _, temp) in samples.items():
            if pa is not None and math.isfinite(pa):
                pressures.setdefault(sid, []).append(pa)
                if temp is not None and math.isfinite(temp):
                    temperatures.setdefault(sid, []).append(temp)
    refs = {}
    for sid, values in pressures.items():
        if len(values) >= args.min_samples:
            p0 = float(np.median(values))
            refs[sid] = dict(p0_pa=p0, noise_mad_pa=float(1.4826*np.median(np.abs(np.array(values)-p0))),
                             samples=len(values))
            if sid in temperatures:
                temps = temperatures[sid]
                refs[sid]["temperature_range_c"] = [min(temps), max(temps)]
    if not refs:
        raise ValueError("no channel has enough valid air samples")
    with args.output.open("x") as out:
        json.dump(dict(version=1, node=args.node, wire_ids=wire_ids, sensors=refs), out, indent=2)
        out.write("\n")


def load_layout(path):
    if path is None:
        return {}
    xy = {}
    with path.open(newline="", encoding="utf-8-sig") as stream:
        for r in csv.DictReader(stream):
            sid = int(r["sensor_id"])
            pos = (float(r["x_m"]), float(r["y_m"]))
            if sid in xy or sid not in range(1, 7) or not np.isfinite(pos).all() or pos in xy.values():
                raise ValueError("invalid or duplicate sensor ID/position in layout")
            xy[sid] = pos
    if len(xy) < 3 or np.linalg.matrix_rank(np.c_[np.ones(len(xy)), list(xy.values())]) != 3:
        raise ValueError("layout requires at least three noncollinear positions")
    return xy


def wavenumber(f, h):
    omega2 = (2*np.pi*f)**2 / G
    if not omega2:
        return 0.
    return brentq(lambda k: k*np.tanh(k*h)-omega2, 0, 2*(omega2+np.sqrt(omega2/h)))


def inverse_gain(f, h, d, cap):
    k = wavenumber(f, h)
    a, b = k*h, k*(h-d)
    return np.exp(min(np.log(cap), np.logaddexp(a,-a)-np.logaddexp(b,-b)))


def fit_forecast(head, fs, lo, hi, ahead, noise):
    """Fit a regular wave using earlier samples and gate it on the trailing holdout."""
    t = (np.arange(len(head)) - len(head) + 1) / fs
    split = int(0.75*len(t))
    u = detrend(head[:split])
    nfft = max(256, 8*len(head))
    freq = np.fft.rfftfreq(nfft, 1/fs)
    band = (freq >= lo) & (freq <= hi) & (freq*(split-1)/fs >= 2)
    if not np.any(band):
        return None
    power = abs(np.fft.rfft(u*np.hanning(split), nfft))
    peak = np.flatnonzero(band)[np.argmax(power[band])]
    f = freq[peak]
    if 0 < peak < len(power)-1:
        left, mid, right = power[peak-1:peak+2]
        curvature = left - 2*mid + right
        if curvature < 0:
            shift = np.clip(0.5*(left-right)/curvature,-0.5,0.5)
            f = np.clip(f + shift*fs/nfft, freq[band][0], freq[band][-1])
    omega = 2*np.pi*f
    design = np.column_stack((np.ones(len(t)), t, np.cos(omega*t), np.sin(omega*t)))
    coeff = np.linalg.lstsq(design[:split], head[:split], rcond=None)[0]
    error = np.mean((design[split:] @ coeff - head[split:])**2)
    persist = np.mean((head[split:]-head[split-1])**2)
    total = np.mean(u**2)
    training_error = np.mean((design[:split] @ coeff - head[:split])**2)
    if total < 1e-16 or training_error > 0.25*total or error >= 0.8*persist:
        return None
    _, _, c, s = np.linalg.lstsq(design, head, rcond=None)[0]
    amplitude = np.hypot(c,s)
    if amplitude < 2*noise:
        return None
    return f, c*np.cos(omega*ahead) + s*np.sin(omega*ahead)


class WaveFilter:
    def __init__(self, args):
        self.fs, self.lo, self.hi = args.fs, args.low, args.high
        self.ahead, self.h, self.d, self.cap = args.ahead, args.water_depth, args.immersion, args.gain_cap
        self.n = 2*round(args.window*self.fs/2)+1
        self.lag = (self.n-1)/(2*self.fs)
        self.offsets = np.arange(1-self.n,1) / self.fs
        f = np.linspace(0, self.fs/2, 513)
        # Flat passband with cosine transitions: [0.5 lo, lo] and [hi, hi + margin].
        upper = min(self.fs/2, 1.25*self.hi)
        rise = np.clip((f-self.lo/2)/(self.lo/2),0,1)
        fall = np.clip((upper-f)/(upper-self.hi),0,1)
        band = (1-np.cos(np.pi*rise))*(1-np.cos(np.pi*fall))/4
        self.head_kernel = firwin2(self.n, f, band, fs=self.fs, window="hann")
        self.live_sos = butter(2, [self.lo,self.hi], btype="bandpass", fs=self.fs, output="sos")
        if self.h is not None:
            gain = [inverse_gain(v,self.h,self.d,self.cap) for v in f]
            self.eta_kernel = firwin2(self.n, f, band*gain, fs=self.fs, window="hann")

    def estimate(self, history, end, density, noise_pa):
        data = np.asarray(history)
        grid = end+self.offsets
        if data[0,0] > grid[0] or data[-1,0] < grid[-1]:
            return {}
        head = np.interp(grid, data[:,0], data[:,1])/(density*G)
        head -= head.mean()
        out = dict(filter_time_s=end-self.lag, relative_head_m=self.head_kernel @ head)
        out["dynamic_pa"] = out["relative_head_m"]*density*G
        if self.h is not None:
            out["eta_m"] = self.eta_kernel @ head
        forecast = fit_forecast(head,self.fs,self.lo,self.hi,self.ahead,noise_pa/(density*G))
        if forecast is not None:
            f, h_future = forecast
            out.update(frequency_hz=f, forecast_time_s=end+self.ahead, forecast_head_m=h_future)
            if self.h is not None:
                out["forecast_eta_m"] = h_future*inverse_gain(f,self.h,self.d,self.cap)
        return out


class WaveHeight:
    """Crest-to-trough height between successive upward zero crossings."""
    def __init__(self):
        self.previous = None
        self.extrema = None

    def update(self, value):
        height = None
        if self.previous is not None and self.previous <= 0 < value:
            if self.extrema:
                height = self.extrema[1]-self.extrema[0]
            self.extrema = [0., value]
        if self.extrema:
            self.extrema = [min(self.extrema[0],value), max(self.extrema[1],value)]
        self.previous = value
        return height


def surface_plane(xy, eta):
    ids = sorted(xy.keys() & eta.keys())
    if len(ids) < 3:
        return None
    coords = np.array([xy[s] for s in ids])
    major, minor = np.linalg.svd(coords-coords.mean(axis=0),compute_uv=False)
    if not major or minor < 0.05*major:
        return None
    design = np.c_[np.ones(len(ids)),coords]
    values = np.array([eta[s] for s in ids])
    fit = np.linalg.lstsq(design, values, rcond=None)[0]
    residual = np.sqrt(np.mean((design @ fit-values)**2)) if len(ids)>3 else None
    return ids, fit, residual


def propagation(history, fs, h, xy, ids, low, high):
    # A single progressive wave obeys grad(eta) = -slowness * d(eta)/dt.
    series = np.asarray(history)
    t, center = series[:,0], series[:,1]
    grad = series[1:-1,2:4].copy()
    grad -= grad.mean(axis=0)
    rate = (center[2:]-center[:-2])/(t[2:]-t[:-2])
    rate -= rate.mean()
    if np.dot(rate,rate)<1e-14 or np.sum(grad**2)<1e-14:
        return {}
    slow = -(rate @ grad)/(rate @ rate)
    quality = 1-np.sum((grad+rate[:,None]*slow)**2)/np.sum(grad**2)
    freqs = np.fft.rfftfreq(len(center), 1/fs)
    f = freqs[np.argmax(abs(np.fft.rfft(detrend(center)*np.hanning(len(center)))))]
    aperture = max(math.dist(xy[i],xy[j]) for i in ids for j in ids)
    if f < low or f > high or f*(t[-1]-t[0]) < 2 or quality < 0.85:
        return {}
    k = wavenumber(f,h)
    if not 0.15 <= k*aperture <= 1.5 or not 0.7 <= np.linalg.norm(slow)*2*np.pi*f/k <= 1.3:
        return {}
    return dict(direction_deg=float(np.degrees(np.arctan2(slow[1],slow[0]))%360), direction_r2=quality)


POINT_FIELDS = ('seq time_s sensor_id flags pressure_pa temperature_c depth_m live_time_s live_dynamic_pa live_head_m '
                'filter_time_s dynamic_pa relative_head_m '
                'eta_m wave_height_m forecast_time_s forecast_head_m forecast_eta_m frequency_hz').split()
SURFACE_FIELDS = 'seq filter_time_s sensor_ids center_eta_m slope_x slope_y residual_rms_m direction_deg direction_r2'.split()


def measure(args):
    filt = WaveFilter(args)
    xy = load_layout(args.layout)
    refs = {}
    wire_ids = None
    if args.reference:
        with args.reference.open() as stream:
            ref = json.load(stream)
        if ref["version"]!=1 or ref["node"]!=args.node:
            raise ValueError("reference file belongs to another node or version")
        refs = {int(s):r for s,r in ref["sensors"].items()}
        wire_ids = ref["wire_ids"]
        if not all(math.isfinite(r["p0_pa"]) and math.isfinite(r["noise_mad_pa"]) and r["noise_mad_pa"]>=0 for r in refs.values()):
            raise ValueError("invalid air reference")
    args.output.mkdir(parents=True,exist_ok=False)
    with ExitStack() as files:
        raw = files.enter_context((args.output/"uart.bin").open("wb")) if args.serial else None
        def writer(name, fields):
            stream = files.enter_context((args.output/name).open("w",newline="",buffering=1))
            result = csv.DictWriter(stream,fieldnames=fields)
            result.writeheader()
            return result
        points = writer("points.csv",POINT_FIELDS)
        surface = writer("surface.csv",SURFACE_FIELDS)
        history, heights, fast = {}, {}, {}
        planes = deque(maxlen=filt.n)
        previous_ids, prev_seq, prev_t = [], None, None
        frames = 0
        for seq, us, samples in input_rounds(args,raw):
            t = us*1e-6
            if wire_ids is not None and wire_ids != sorted(samples):
                raise ValueError("wire IDs differ from the air reference; calibrate this sensor mapping")
            if prev_seq is None or (seq-prev_seq)%2**32!=1 or abs((t-prev_t)*args.fs-1)>0.35:
                history.clear()
                heights.clear()
                fast.clear()
                planes.clear()
            prev_seq, prev_t = seq, t
            for missing in history.keys()-samples.keys():
                history.pop(missing)
                heights.pop(missing,None)
                fast.pop(missing,None)
            eta = {}
            for sid,(flags,pa,offset,temp) in samples.items():
                row = dict(seq=seq,time_s=t,sensor_id=sid,flags=flags)
                if pa is None or not np.isfinite(pa) or not 0<=offset<1e6/args.fs:
                    history.pop(sid,None)
                    heights.pop(sid,None)
                    fast.pop(sid,None)
                else:
                    row["pressure_pa"] = pa
                    row["temperature_c"] = temp
                    ref = refs.get(sid)
                    if ref:
                        row["depth_m"] = (pa-ref["p0_pa"])/(args.density*G)
                    hist = history.setdefault(sid,deque(maxlen=filt.n+3))
                    sample_time = (us+offset)*1e-6
                    if hist and not 0.5 < (sample_time-hist[-1][0])*args.fs < 1.5:
                        hist.clear()
                        heights.pop(sid,None)
                        fast.pop(sid,None)
                    hist.append((sample_time,pa))
                    if sid not in fast:
                        fast[sid] = (sample_time, pa, np.zeros((len(filt.live_sos),2)))
                    started, baseline, state = fast[sid]
                    live, state = sosfilt(filt.live_sos, [pa-baseline], zi=state)
                    fast[sid] = started, baseline, state
                    if sample_time-started >= 1/args.low:
                        row.update(live_time_s=sample_time,live_dynamic_pa=live[0],
                                   live_head_m=live[0]/(args.density*G))
                    if len(hist)>=filt.n:
                        row.update(filt.estimate(hist,t,args.density,ref["noise_mad_pa"] if ref else 0.))
                    if "eta_m" in row:
                        eta[sid] = row["eta_m"]
                        row["wave_height_m"] = heights.setdefault(sid, WaveHeight()).update(eta[sid])
                points.writerow(row)
            plane = surface_plane(xy,eta)
            if plane:
                ids, coef, residual = plane
                if ids != previous_ids:
                    planes.clear()
                previous_ids = ids
                planes.append((t-filt.lag,*coef))
                row = dict(seq=seq,filter_time_s=t-filt.lag,sensor_ids=" ".join(map(str,ids)),
                           center_eta_m=coef[0],slope_x=coef[1],slope_y=coef[2],residual_rms_m=residual)
                if len(ids)>=4 and len(planes)==filt.n:
                    row.update(propagation(planes,args.fs,args.water_depth,xy,ids,args.low,args.high))
                surface.writerow(row)
            else:
                planes.clear()
            frames += 1
        if not frames:
            raise ValueError("no decoded frames for this node")
        print(f"{frames} rounds; FIR group delay {filt.lag:g} s",file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    subs = parser.add_subparsers(dest="cmd",required=True)
    cal = subs.add_parser("calibrate")
    run = subs.add_parser("measure")
    for p in (cal,run):
        p.add_argument("input",help="decoded CSV, or UART device with --serial")
        p.add_argument("output",type=Path,help="new calibration JSON or new measurement directory")
        p.add_argument("--serial",action="store_true")
        p.add_argument("--seconds",type=float,default=30,help="serial capture duration")
        p.add_argument("--node",type=int,default=1)
    cal.add_argument("--min-samples",type=int,default=50)
    for name,default in (("fs",10),("low",0.3),("high",1.5),("window",8),("ahead",0.2),
                         ("density",1000),("water-depth",None),("immersion",None),("gain-cap",4)):
        run.add_argument("--"+name,type=float,default=default)
    run.add_argument("--layout",type=Path)
    run.add_argument("--reference",type=Path)
    a = parser.parse_args()
    try:
        if any(isinstance(v,float) and not math.isfinite(v) for v in vars(a).values()):
            raise ValueError("all numeric settings must be finite")
        if a.seconds<=0 or not 1<=a.node<=127:
            raise ValueError("invalid duration or node")
        if a.cmd=="calibrate":
            if a.min_samples<1:
                raise ValueError("min-samples must be positive")
            calibrate(a)
        else:
            if not (0<a.low<a.high<a.fs/2 and a.density>0 and a.gain_cap>=1 and
                    a.window*a.low>=2 and a.window*a.fs>=16 and 0<a.ahead<=1/(2*a.high)):
                raise ValueError("invalid band, window, density, horizon or gain cap")
            if (a.water_depth is None)!=(a.immersion is None) or (a.water_depth is not None and
                    not 0<=a.immersion<=a.water_depth) or a.water_depth==0:
                raise ValueError("supply both water-depth and immersion, with 0 <= immersion <= water-depth")
            measure(a)
    except (ValueError,OSError,KeyError) as exc:
        parser.exit(1,str(exc)+"\n")


if __name__ == "__main__":
    main()
