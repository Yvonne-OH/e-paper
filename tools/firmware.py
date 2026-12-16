"""Build just the nRF52811 application. No probe access or flashing."""
from pathlib import Path
from xml.etree import ElementTree as ET
import os
import subprocess
import struct

target = ET.parse('Keil/EPD-nRF52.uvprojx').find(".//Target[TargetName='nRF52811_xxAA']")
settings = target.find('.//Cads/VariousControls')
defines = settings.findtext('Define').split()
defines.remove('DEVELOP_IN_NRF52840')
defines.remove('CONFIG_GPIO_AS_PINRESET')  # Do not program reset pins in UICR.
defines += ['HINK_029_ONLY', '__STARTUP_CLEAR_BSS']
def path(p):
    return os.path.normpath('Keil/' + p.replace('\\','/'))

includes = ['-I' + path(p) for p in settings.findtext('IncludePath').split(';') if p]
sources = ['EPD/VocUart.c']
for f in target.findall('.//FilePath'):
    src = path(f.text)
    if not src.endswith('.c') or 'Syscalls_KEIL' in src:
        continue
    sources.append(src.replace('app_error_handler_keil', 'app_error_handler_gcc'))
mdk = 'SDK/17.1.0_ddde560/modules/nrfx/mdk'
sources.append(mdk + '/gcc_startup_nrf52811.S')
prefix = os.environ.get('ARM_PREFIX', '.build/arm/bin/arm-none-eabi-')
out = '.build/ink029'
Path('.build').mkdir(exist_ok=True)
# Reuse the SDK observer sections, narrowing flash to the application partition.
ld = Path('SDK/17.1.0_ddde560/gcc_nrf52.ld').read_text()
region = 'ORIGIN = 0x19000, LENGTH = 0x17000'
if ld.count(region) != 1:
    raise ValueError('Review the new SDK flash layout before building')
Path(out+'.ld').write_text(ld.replace(region, 'ORIGIN = 0x19000, LENGTH = 0xd000'))
flags = ['-mcpu=cortex-m4', '-mthumb', '-mfloat-abi=soft', '-std=gnu11',
         '-Os', '-ffunction-sections', '-fdata-sections', '-fno-strict-aliasing',
         '-fshort-enums', '-fno-builtin', '-fno-common', '-flto', '-g',
         '--specs=nano.specs', '--specs=nosys.specs', '-L'+mdk, '-T'+out+'.ld',
         '-Wl,--gc-sections,--print-memory-usage,-Map='+out+'.map']
result = subprocess.run([prefix+'gcc', *flags, *includes, *['-D'+d for d in defines], *sources,
                '-lm','-o',out+'.elf'])
if result.returncode:
    raise SystemExit(result.returncode)
subprocess.run([prefix+'size',out+'.elf'],check=True)
subprocess.run([prefix+'objcopy','-O','ihex',out+'.elf',out+'.hex'],check=True)

# Check every emitted Intel HEX data record, including the load image for RAM.
base, image = 0, {}
for line in Path(out+'.hex').read_text().splitlines():
    rec = bytes.fromhex(line[1:])
    if len(rec) != rec[0]+5 or sum(rec) % 256:
        raise ValueError('Invalid HEX record')
    kind, data = rec[3], rec[4:-1]
    if kind in (2, 4):
        base = int.from_bytes(data, 'big') << (4 if kind == 2 else 16)
    elif kind == 0:
        addr = base + int.from_bytes(rec[1:3], 'big')
        if not 0x19000 <= addr < addr+len(data) <= 0x26000:
            raise ValueError('Image outside application partition')
        image.update(enumerate(data,addr))
sp, reset = struct.unpack('<II',bytes(image[a] for a in range(0x19000,0x19008)))
if sp != 0x20006000 or not (reset & 1) or reset-1 not in image:
    raise ValueError('Invalid vector table')
print(f'App only: {len(image)} bytes, {min(image):#x}..{max(image):#x}. '
      f'{0x26000-max(image)-1} bytes before FDS.')
