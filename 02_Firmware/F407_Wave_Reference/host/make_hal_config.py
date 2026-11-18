"""Use the installed SDK's template and settings; select only the required drivers."""
import re, sys
from pathlib import Path
keep = set('RCC GPIO DMA CORTEX FLASH PWR TIM UART CAN'.split())
text = Path(sys.argv[1]).read_text(encoding='utf-8-sig')
seen = set()
pat = r'(?m)^[ \t]*(?:/\*\s*)?#\s*define\s+HAL_(\w+)_MODULE_ENABLED\b[^\n]*$'
def mod(m):
    name=m.group(1)
    if name in keep:
        seen.add(name)
        return '#define HAL_'+name+'_MODULE_ENABLED'
    return '/* Disabled for wave bench: HAL_'+name+'_MODULE_ENABLED */'
text = re.sub(pat,mod,text)
if keep!=seen: raise SystemExit('Unsupported HAL configuration template; missing: '+str(keep-seen))
Path(sys.argv[2]).write_text(text,encoding='utf-8')
