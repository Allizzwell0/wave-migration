"""Decode CRC-checked R3 frames from saved UART bytes or classic CAN (standard IDs).
Usage: python3 host/wave_capture.py uart capture.bin > readings.csv
       python3 host/wave_capture.py can candump.log > readings.csv
CAN input: `candump -L can0`; a live SocketCAN device and pyserial are not required here.
"""
import argparse,binascii,csv,re,struct,sys
from pathlib import Path
HEADER=struct.Struct('<2sBBHHIQ'); REC=struct.Struct('<BBiiIIii'); MAGIC=b'\xa5\x5a'
MAX_SENSORS = 6
PAYLOAD_LENGTHS = {1 + REC.size * count for count in range(1, MAX_SENSORS + 1)}
MAX_FRAME = HEADER.size + max(PAYLOAD_LENGTHS) + 2
def decode(b):
    if len(b)<23: raise ValueError('short')
    magic,v,t,n,node,seq,us=HEADER.unpack_from(b); count=b[20]
    if (magic,v,t)!=(MAGIC,1,1) or not 1<=count<=MAX_SENSORS or n!=1+REC.size*count or len(b)!=22+n: raise ValueError('length/header')
    if binascii.crc_hqx(b[2:-2],0xffff)!=int.from_bytes(b[-2:],'little'): raise ValueError('CRC')
    rr=[REC.unpack_from(b,21+26*i) for i in range(count)]
    if len({r[0] for r in rr})!=count or any(not 1<=r[0]<=MAX_SENSORS or r[4]>0xffffff or r[5]>0xffffff for r in rr):raise ValueError('record')
    return node,seq,us,rr
def uart_frames(data):
    start=0
    while True:
        pos=data.find(MAGIC,start)
        if pos<0 or len(data)-pos<21:return
        n=int.from_bytes(data[pos+4:pos+6],'little'); end=pos+n+22
        start=pos+1
        if end>len(data) or n not in PAYLOAD_LENGTHS:continue
        try: item=decode(data[pos:end])
        except ValueError: continue
        yield item; start=end
class Reassembler:
    def __init__(self): self.part={};self.dropped=0
    def feed(self,addr,d,when):
        if not 0x501<=addr<=0x57f:return None
        def reject():self.part.pop(addr,None);self.dropped+=1
        if not 3<=len(d)<=8:reject();return None
        tag,idx=d[0],d[1]&0x7f;last=bool(d[1]&128)
        if idx==0:
            if addr in self.part:self.dropped+=1
            self.part[addr]=(tag,0,when,bytearray())
        state=self.part.get(addr)
        if not state or state[0]!=tag or state[1]!=idx or not 0<=when-state[2]<=.25 or (not last and len(d)!=8):reject();return None
        buf=state[3];buf.extend(d[2:]);
        if len(buf)>MAX_FRAME:reject();return None
        if last:
            self.part.pop(addr)
            try: item=decode(buf)
            except ValueError:self.dropped+=1;return None
            if item[0]!=addr-0x500 or item[1]&255!=tag:self.dropped+=1;return None
            return item
        self.part[addr]=(tag,idx+1,state[2],buf)
        return None
def can_frames(file):
    r=Reassembler(); exp=re.compile(r'^\s*\(([\d.]+)\)\s+\S+\s+([0-9a-fA-F]{3})#([0-9a-fA-F]{2,16})\s*$')
    with file.open(encoding='utf8') as f:
        for l in f:
            m=exp.match(l)
            if not m or len(m[3])%2:continue
            v=r.feed(int(m[2],16),bytes.fromhex(m[3]),float(m[1]));
            if v is not None:yield v
    print('CAN rejected/incomplete events:',r.dropped+len(r.part),file=sys.stderr)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('mode',choices=['uart','can']);p.add_argument('file',type=Path);a=p.parse_args()
    it=uart_frames(a.file.read_bytes()) if a.mode=='uart' else can_frames(a.file)
    out=csv.writer(sys.stdout);out.writerow('node_id seq round_local_us sensor_id flags valid D1_offset_us D2_offset_us D1 D2 pressure_Pa temperature_mC'.split());old={};total=0
    for node,seq,t,rows in it:
        if node in old and seq!=((old[node]+1)&0xffffffff): print(f'node {node}: sequence {old[node]} -> {seq} (check loss or reboot)',file=sys.stderr)
        old[node]=seq;total+=1
        for sid,flags,t1,t2,d1,d2,pa,temp in rows:
            valid=(flags&3)==3 and not (flags&0x18)
            out.writerow([node,seq,t,sid,flags,int(valid)]+([t1,t2,d1,d2,pa,temp] if valid else ['']*6))
    print('CRC-checked frames:',total,file=sys.stderr)
if __name__=='__main__':main()
