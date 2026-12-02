"""Physical-unit, timing and array regressions using a known travelling wave."""
import csv
import io
import itertools
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'host'))
from wave_process import G, load_layout, propagation, serial_rounds, surface_plane


def cli(*args):
    subprocess.run([sys.executable,'-B',str(ROOT/'host/wave_process.py'), *map(str,args)],
                   check=True,capture_output=True,text=True)


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f))


class Waves(unittest.TestCase):
    def test_live_byte_stream(self):
        raw = (ROOT/'results/2026-12-01/iic4-single/uart.bin').read_bytes()
        broken = bytearray(raw[:49])
        broken[-1] ^= 1
        stream = io.BytesIO(b'noise'+broken+raw[:98])
        stream.in_waiting = 7
        stored = io.BytesIO()
        with patch.dict(sys.modules,serial=SimpleNamespace(Serial=lambda *a,**kw:stream)):
            rounds = serial_rounds('fake',1,1,stored)
            frames = list(itertools.islice(rounds,2))
            rounds.close()
        self.assertEqual([s for s,_,_ in frames],[1673,1674])
        self.assertEqual(frames[0][2][1],(35,102806,231,26.677))
        self.assertEqual(stored.getvalue(),b'noise'+broken+raw[:98])

    def test_air_and_relative_only(self):
        with tempfile.TemporaryDirectory() as temp:
            tmp=Path(temp)
            src=ROOT/'results/2026-12-01/all-iic/readings.csv'
            cli('calibrate',src,tmp/'air.json')
            cli('measure',src,tmp/'relative')
            cli('measure',src,tmp/'referenced','--reference',tmp/'air.json')
            rel=read(tmp/'relative/points.csv')
            cal=read(tmp/'referenced/points.csv')
            self.assertTrue(all(not r['depth_m'] and not r['eta_m'] and not r['forecast_head_m'] for r in rel))
            for a,b in zip(rel,cal):
                self.assertEqual(a['relative_head_m'],b['relative_head_m'])
                if a['sensor_id']=='4':
                    self.assertAlmostEqual(float(b['depth_m']), (float(a['pressure_pa'])-102785)/(1000*G))
                else:
                    self.assertFalse(b['depth_m'] or b['relative_head_m'])
            self.assertEqual(read(tmp/'relative/surface.csv'),[])

    def test_travelling_wave_and_dropout(self):
        with tempfile.TemporaryDirectory() as temp:
            tmp=Path(temp)
            layout=ROOT/'host/pod_r2_layout.csv'
            xy=load_layout(layout)
            h, d, amplitude, wavelength, angle = .6,.12,.020,1.30,37
            k=2*np.pi/wavelength
            w=np.sqrt(G*k*np.tanh(k*h))
            gain=np.cosh(k*(h-d))/np.cosh(k*h)
            normal=np.array([np.cos(np.radians(angle)),np.sin(np.radians(angle))])

            def eta(t,pos):
                return amplitude*np.cos(w*t-k*np.dot(normal,pos))

            with (tmp/'input.csv').open('w',newline='') as stream:
                writer=csv.writer(stream)
                writer.writerow('node_id seq round_local_us sensor_id flags valid pressure_Pa D1_offset_us'.split())
                for j in range(420):
                    for sid,pos in xy.items():
                        us=j*100000
                        offset=sid*330
                        if j==330 and sid==4:
                            writer.writerow([1,j,us,sid,0x28,0,'',''])
                            continue
                        p0=100000+80*sid
                        p=p0+1000*G*(d+gain*eta((us+offset)*1e-6,pos))
                        writer.writerow([1,j,us,sid,0x23,1,round(p),offset])
            cli('measure',tmp/'input.csv',tmp/'out','--water-depth',h,'--immersion',d,'--layout',layout)
            rows=read(tmp/'out/points.csv')
            s4=[r for r in rows if r['sensor_id']=='4']
            self.assertTrue(all(not r['eta_m'] for r in s4[330:410]))
            self.assertTrue(s4[-1]['eta_m'])
            self.assertTrue(all(not r['depth_m'] for r in rows))
            heights=[float(r['wave_height_m']) for r in s4 if r['wave_height_m']]
            self.assertGreater(len(heights),20)
            self.assertAlmostEqual(np.mean(heights),2*amplitude,delta=.0015)
            errors=[float(r['eta_m'])-eta(float(r['filter_time_s']),xy[4]) for r in s4 if r['eta_m']]
            rmse=lambda xs:np.sqrt(np.mean(np.square(xs)))
            self.assertLess(rmse(errors),.0005)
            predictions=[r for r in s4 if r['forecast_eta_m']]
            self.assertGreater(len(predictions),100)
            forecast_error=rmse([float(r['forecast_eta_m'])-eta(float(r['forecast_time_s']),xy[4]) for r in predictions])
            persistence=rmse([eta(float(r['time_s']),xy[4])-eta(float(r['forecast_time_s']),xy[4]) for r in predictions])
            self.assertLess(forecast_error,.002)
            self.assertLess(forecast_error,persistence)
            centers=read(tmp/'out/surface.csv')
            if os.environ.get('WAVE_SYNTHETIC_PLOT'):
                subprocess.run([sys.executable,'-B',str(ROOT/'host/plot_surface.py'),
                                str(tmp/'out/surface.csv'),str(layout),os.environ['WAVE_SYNTHETIC_PLOT'],
                                '--seq','230','--title','Synthetic 40 mm travelling wave | R2 pentagon'],check=True)
            five=[r for r in centers if len(r['sensor_ids'].split())==5]
            center_error=rmse([float(r['center_eta_m'])-eta(float(r['filter_time_s']),(0,0)) for r in five])
            self.assertLess(center_error,.001)
            angles=[float(r['direction_deg']) for r in five if r['direction_deg']]
            self.assertGreater(len(angles),50)
            self.assertLess(max(abs(a-angle) for a in angles),2)
            print(f'Synthetic: eta RMSE {rmse(errors)*1000:.3f} mm; mean H {np.mean(heights)*1000:.2f} mm; '
                  f'forecast RMSE {forecast_error*1000:.3f} mm vs persistence {persistence*1000:.2f} mm; '
                  f'center RMSE {center_error*1000:.3f} mm; '
                  f'direction {min(angles):.2f}..{max(angles):.2f} degrees')

    def test_geometry_and_standing_wave(self):
        self.assertIsNone(surface_plane({1:(0,0),2:(1,0),3:(2,0)},{1:0,2:1,3:2}))
        self.assertIsNone(surface_plane({1:(0,0),2:(1,.001),3:(2,0)},{1:0,2:1,3:2}))
        xy=load_layout(ROOT/'host/pod_r2_layout.csv')
        t=np.arange(81)/10
        z=np.cos(2*np.pi*t)
        standing=np.c_[t,z,.4*z,-.5*z]
        self.assertEqual(propagation(standing,10,.6,xy,list(xy),.3,1.5),{})


if __name__=='__main__':
    unittest.main()
