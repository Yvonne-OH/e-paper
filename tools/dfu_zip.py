"""Build an application-only Nordic Secure DFU ZIP for Paper (S112 7.3.0)."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import zipfile
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils

def varint(n):
    if not 0 <= n <= 0xffffffff:
        raise ValueError("uint32 required")
    return bytes([n]) if n < 128 else bytes([128 | (n & 127)]) + varint(n >> 7)

def field(index, value):
    if isinstance(value, int):
        return varint(index << 3) + varint(value)
    return varint(index << 3 | 2) + varint(len(value)) + value

def package(app, version, key):
    sp, pc = struct.unpack_from('<II', app)
    if len(app)>0xd000 or sp!=0x20006000 or not (pc&1 and 0x19000<=pc<0x19000+len(app)):
        raise ValueError('Not a Paper nRF52811 application')
    if not isinstance(key.curve, ec.SECP256R1):
        raise ValueError("Use the bootloader's P-256 signing key")
    # Nordic SDK dfu-cc.proto. The digest and each ECDSA component are little endian.
    digest=field(1,3)+field(2,hashlib.sha256(app).digest()[::-1])
    init=(field(1,version)+field(2,52)+field(3,varint(0x126))+field(4,0)+
          field(7,len(app))+field(8,digest)+field(9,0)+field(10,field(1,1)+field(2,b'')))
    command=field(1,1)+field(2,init)
    alg=ec.ECDSA(hashes.SHA256())
    # Nordic Secure DFU signs the serialized InitCommand, without its Command wrapper.
    sig=key.sign(init,alg)
    key.public_key().verify(sig,init,alg)
    raw=b''.join(x.to_bytes(32,'little') for x in utils.decode_dss_signature(sig))
    return field(2,field(1,command)+field(2,0)+field(3,raw))

if __name__=='__main__':
    arg=argparse.ArgumentParser()
    arg.add_argument('--key',type=Path,required=True)
    arg.add_argument('--version',type=int,required=True)
    args=arg.parse_args()
    out=Path('.build')
    subprocess.run([out/'arm/bin/arm-none-eabi-objcopy','-O','binary',out/'ink029.elf',out/'ink029.bin'],check=True)
    app=(out/'ink029.bin').read_bytes()
    dat=package(app,args.version,serialization.load_pem_private_key(args.key.read_bytes(),None))
    path=out/f'Paper-nRF52811-v{args.version}.zip'
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('manifest.json',json.dumps({'manifest':{'application':{'bin_file':'paper.bin','dat_file':'paper.dat'}}}))
        z.writestr('paper.bin',app)
        z.writestr('paper.dat',dat)
    print(path,len(app),'bytes')
