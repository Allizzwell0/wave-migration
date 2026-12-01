"""Optional ARM C front-end check (no linking/code generation). Target build is GNU Make.
Tested with Debian libclang 19 + GCC's compiler-provided freestanding standard headers.
Only external libc declarations are supplied in the temporary directory of this check.
"""
import ctypes as c,ctypes.util as util,os,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]; os.chdir(ROOT)
def bind(name,ret,args):
    f=getattr(lib,name);f.restype=ret;f.argtypes=args;return f
lib=c.CDLL(os.environ.get('LIBCLANG',util.find_library('clang-19') or 'libclang.so'));P=c.c_void_p;U=c.c_uint;I=c.c_int;S=c.c_char_p
class CX(c.Structure): _fields_=[('data',P),('flags',U)]
create=bind('clang_createIndex',P,[I,I]);index=create(0,0)
parse=bind('clang_parseTranslationUnit2',I,[P,S,c.POINTER(S),I,P,U,U,c.POINTER(P)])
count=bind('clang_getNumDiagnostics',U,[P]);diag=bind('clang_getDiagnostic',P,[P,U]);sev=bind('clang_getDiagnosticSeverity',U,[P]);fmt=bind('clang_formatDiagnostic',CX,[P,U]);cs=bind('clang_getCString',S,[CX]);dispose=bind('clang_disposeString',None,[CX]);dd=bind('clang_disposeDiagnostic',None,[P]);dt=bind('clang_disposeTranslationUnit',None,[P]);di=bind('clang_disposeIndex',None,[P]);
with tempfile.TemporaryDirectory() as d:
    tmp=Path(d);cube=Path(os.environ.get('CUBE_F4','vendor_cube'))/'Drivers';hal=cube/'STM32F4xx_HAL_Driver'; cms=cube/'CMSIS';dev=cms/'Device/ST/STM32F4xx'
    subprocess.run([sys.executable,'host/make_hal_config.py',str(hal/'Inc/stm32f4xx_hal_conf_template.h'),str(tmp/'stm32f4xx_hal_conf.h')],check=True)
    (tmp/'string.h').write_text('#include <stddef.h>\nvoid *memset(void*,int,size_t);\nvoid *memcpy(void*,const void*,size_t);\n')
    (tmp/'math.h').write_text('#define isfinite(x) __builtin_isfinite(x)\nlong long llround(double);\n')
    (tmp/'limits.h').write_text('#define CHAR_BIT __CHAR_BIT__\n')
    generic=subprocess.check_output(['gcc','-print-file-name=include'],text=True).strip();base=['-target','arm-none-eabihf','-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard','-std=gnu11','-ffreestanding','-nostdinc','-isystem',generic,'-DUSE_HAL_DRIVER','-DSTM32F407xx','-D__UINT32_C(x)=x##U','-DHSE_VALUE=8000000U','-I'+d,'-Isrc','-Itarget','-I'+str(hal/'Inc'),'-I'+str(hal/'Inc/Legacy'),'-I'+str(dev/'Include'),'-I'+str(cms/'Include')]
    tasks=[(p,[]) for p in list(Path('src').glob('*.c'))+list((hal/'Src').glob('*.c'))+[dev/'Source/Templates/system_stm32f4xx.c',Path('target/bench_clock.c')]]
    for n in (1,5,6):
        for mode in (0,1,2):
            for file in ('target/main.c','target/bench_link.c'):tasks.append((Path(file),['-DWAVE_ACTIVE='+str(n),'-DWAVE_LINK='+str(mode)]))
    err=0
    for path,extra in tasks:
        flags=[a.encode() for a in base+extra]; arr=(S*len(flags))(*flags); tu=P();rc=parse(index,str(path).encode(),arr,len(flags),None,0,0,c.byref(tu));
        if rc:raise RuntimeError((str(path),rc))
        for j in range(count(tu)):
            h=diag(tu,j)
            if sev(h)>=3:
                e=fmt(h,1);print(str(path),cs(e).decode());dispose(e);err+=1
            dd(h)
        dt(tu)
    di(index)
    if err:raise SystemExit(f'{err} ARM front-end diagnostics at error level')
    print(f'ARM Cortex-M4F C type/syntax checks PASS: {len(tasks)} translation-unit/profile combinations, pinned real ST HAL/CMSIS; no object generation, GNU ARM linking, or physical board execution.')
