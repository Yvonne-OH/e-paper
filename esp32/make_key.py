"""Create the local provisioning key once. Never put it in the web assets."""
from pathlib import Path
import os,secrets
os.umask(0o077)
d=Path(__file__).resolve().parents[1]/'.build'
d.mkdir(exist_ok=True)
p=d/'paper.key'
if not p.exists():
    with p.open('x') as f: f.write(secrets.token_hex(32))
key=bytes.fromhex(p.read_text().strip())
assert len(key)==32
(d/'PaperKey.h').write_text('static const unsigned char paperKey[32]={'+','.join(map(str,key))+'};\n')

# A device-specific transport key. Only the public half goes on the nRF.
import subprocess
private=d/'provision.pem'
if not private.exists():
    pem=subprocess.check_output(['openssl','genrsa','2048'],stderr=subprocess.DEVNULL)
    with private.open('xb') as f: f.write(pem)
for public in (True,False):
    cmd=['openssl','rsa','-in',str(private),'-outform','DER']
    if public: cmd.append('-pubout')
    raw=subprocess.check_output(cmd,stderr=subprocess.DEVNULL)
    name='PaperPublic' if public else 'PaperPrivate'
    (d/(name+'.h')).write_text('static const unsigned char '+name+'[]={'+','.join(map(str,raw))+'};\n')
