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

# One private Apple Home setup card per installation. Keep it across rebuilds.
import string
card=d/'homekit.txt'
if not card.exists():
    while True:
        code=f'{secrets.randbelow(100000000):08d}'
        if len(set(code))>1 and code not in ('12345678','87654321'): break
    tag=''.join(secrets.choice(string.ascii_uppercase+string.digits) for _ in range(4))
    with card.open('x') as f: f.write(code+' '+tag+'\n')
code,tag=card.read_text().split()
assert len(code)==8 and code.isdigit() and len(set(code))>1 and code not in ('12345678','87654321')
assert len(tag)==4 and all(c in string.ascii_uppercase+string.digits for c in tag)
(d/'PaperHomeKey.h').write_text(f'#define PAPER_PIN "{code}"\n#define PAPER_ID "{tag}"\n')

# Public installation identifier to reject builds made for another board.
import hashlib
pub=subprocess.check_output(['openssl','rsa','-in',str(private),'-pubout','-outform','DER'],stderr=subprocess.DEVNULL)
(d/'PaperTarget.h').write_text('#define PAPER_TARGET "PaperC3-OTA1-'+hashlib.sha256(pub).hexdigest()+'"\n')
