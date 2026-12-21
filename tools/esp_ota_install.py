"""One-time, USB-only PaperNode migration from the known 4 MiB single-slot layout."""
import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import time

build=Path('.build/bleota')
stem=build/'PaperNode.ino'

def require(ok, reason):
    if not ok:
        raise SystemExit(reason)

def layout(table):
    parts=[]
    for i in range(0,len(table),32):
        if table[i:i+2]==b'\xeb\xeb':
            require(table[i+16:i+32]==hashlib.md5(table[:i]).digest(),'Invalid partition checksum')
            return parts
        magic,kind,sub,addr,n,label,flags=struct.unpack_from('<HBBII16sI',table,i)
        require(magic==0x50aa and not flags,'Unexpected partition or encryption flags')
        parts.append((kind,sub,addr,n,label.rstrip(b'\0').decode()))
    raise SystemExit('No partition checksum')

def check(data):
    require(len(data)==4194304,'Expected a complete 4 MiB backup')
    boot=Path(str(stem)+'.bootloader.bin').read_bytes()
    require(data[:len(boot)]==boot,'Bootloader differs. Review board before migrating.')
    old=layout(data[0x8000:0x9000])
    new=layout(Path(str(stem)+'.partitions.bin').read_bytes())
    common=[(1,2,0x9000,0x5000,'nvs'),(1,0,0xe000,8192,'otadata')]
    tail=[(1,3,0x3f0000,65536,'coredump')]
    require(old==common+[(0,16,0x10000,0x280000,'app0'),(1,130,0x290000,0x160000,'spiffs')]+tail,'Not the original PaperNode layout')
    require(new==common+[(0,16,0x10000,0x1f0000,'app0'),(0,17,0x200000,0x1f0000,'app1')]+tail,'Unexpected target layout')
    require(data[0xe000:0x10000]==(build/'boot_app0.bin').read_bytes(),'Unexpected OTA metadata')
    require(set(data[0x200000:0x3f0000])=={255},'Nonempty second slot or filesystem. Stop and inspect backup.')
    app=Path(str(stem)+'.bin').read_bytes()
    require(1024<=len(app)<=0x1f0000 and app[0]==233 and app[12:14]==b'\x05\0' and
            hashlib.sha256(app[:-32]).digest()==app[-32:] and b'PaperC3-OTA1-' in app,'Wrong ESP application')
    # Never migrate a different board with this installation's private image.
    for name in ['PaperKey','PaperPrivate']:
        s=Path('.build/'+name+'.h').read_text()
        material=bytes(map(int,s.split('{')[1].split('}')[0].split(',')))
        require(len(material)>=32 and material in data[0x10000:0x200000] and material in app,
                'Build and board provisioning keys do not match')
    print('Bootloader, keys, partition boundaries, blank space and application verified.')

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    group=cli.add_mutually_exclusive_group(required=True)
    group.add_argument('--check-backup',type=Path)
    group.add_argument('--port')
    cli.add_argument('--install',action='store_true',help='Write app0 and partition table after backup and all checks')
    args=cli.parse_args()
    os.umask(0o077)
    if args.check_backup:
        check(args.check_backup.read_bytes())
        sys.exit(0)
    root=Path('backups')/('before-ble-ota-'+str(time.time_ns()))
    root.mkdir(parents=True)
    backup=root/'esp.bin'
    def run(*cmd):
        subprocess.run([sys.executable,'-m','esptool','--chip','esp32c3','--port',args.port,'--baud','921600',*cmd],check=True)
    run('read_flash','0','0x400000',str(backup))
    raw=backup.read_bytes()
    (root/'SHA256SUMS').write_text(hashlib.sha256(raw).hexdigest()+'  esp.bin\n')
    print('Private backup:',backup)
    check(raw)
    if args.install:
        run('write_flash','0x8000',str(stem)+'.partitions.bin','0x10000',str(stem)+'.bin')
