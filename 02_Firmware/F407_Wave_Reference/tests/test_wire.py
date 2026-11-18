import binascii, importlib.util, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'host'));import wave_capture as wc
lines=subprocess.check_output([sys.argv[1]],text=True).splitlines();blocks=[]
for line in lines:
    key,h=line.split();data=bytes.fromhex(h)
    if key=='F': blocks.append([data,[]])
    else: blocks[-1][1].append(data)
assert len(blocks)==5
for n,(f,pieces) in enumerate(blocks,1):
    rr=[(i+1,35,27+i,19100+i,4958179+i,6815414+i,100000+i,-5321+i) for i in range(n)]
    if n==5:rr[2]=(3,40,0,0,0,0,0,0)
    payload=bytes([n])+b''.join(struct.pack('<BBiiIIii',*r) for r in rr)
    ref=struct.pack('<2sBBHHIQ',b'\xa5\x5a',1,1,len(payload),42,0x10203,0x1fffffff0)+payload
    ref+=struct.pack('<H',binascii.crc_hqx(ref[2:],0xffff));assert ref==f
    assert list(wc.uart_frames(b'bad'+f[:-1]+b'\x00noise'+f))[-1]==(42,0x10203,0x1fffffff0,rr)
    def feed(parts,addr=0x52a,step=.001):
        r=wc.Reassembler();return [v for i,d in enumerate(parts) if (v:=r.feed(addr,d,i*step)) is not None]
    assert feed(pieces)==[(42,0x10203,0x1fffffff0,rr)];assert len(pieces)==(len(f)+5)//6
    assert not feed(pieces[:1]+pieces[2:]);assert not feed([pieces[0],pieces[2],pieces[1]]+pieces[3:]);assert not feed(pieces,0x52b);assert not feed(pieces,step=.1)
    corrupt=pieces.copy();d=bytearray(corrupt[-1]);d[-1]^=2;corrupt[-1]=d;assert not feed(corrupt)
print('UART/R3 bytes and CCITT CRC, 1..5 IDs, wrap offsets, fault clearing; CAN recovery rejects omission, reordered, wrong node, timeout and corrupt frames: PASS (5 sensors: 153 B / 26 fragments)')
