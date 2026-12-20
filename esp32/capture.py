import os,time,tty,termios,select,sys,re,csv
from datetime import datetime
from pathlib import Path
root=Path(__file__).parent/'captures'/datetime.now().strftime('%Y%m%d-%H%M%S')
root.mkdir(parents=True)
print(root,flush=True)
fd=os.open(sys.argv[1],os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
old=termios.tcgetattr(fd)
log=(root/'usb.log').open('w',buffering=1)
out=(root/'samples.csv').open('w',buffering=1)
csvout=csv.writer(out)
csvout.writerow(['time','elapsed_s','phase','frame','temp_C','RH_percent','eCO2_ppm','TVOC_ug_m3','HCHO_ug_m3'])
buf=b''
start=time.monotonic()
def capture(phase,cmd,seconds):
 global buf
 t=time.monotonic()
 os.write(fd,cmd+b'?')
 n=0
 first=None
 state=''
 queried=False
 while time.monotonic()-t<seconds:
  if not queried and time.monotonic()-t>seconds-.6:
   os.write(fd,b'?')
   queried=True
  if not select.select([fd],[],[],.1)[0]: continue
  data=os.read(fd,4096)
  if not data: raise IOError('USB disconnected')
  buf+=data
  while b'\n' in buf:
   row,buf=buf.split(b'\n',1)
   line=row.decode(errors='replace').strip()
   now=time.monotonic()
   print(f'{now-start:.3f}',phase,line,file=log)
   if 'EN=' in line: state=line
   if line.startswith('#'):
    vals=re.findall(r'-?\d+(?:\.\d+)?',line.replace('eCO2','CO').replace('ug/m3',''))
    if len(vals)!=6: raise ValueError(line)
    csvout.writerow([datetime.now().astimezone().isoformat(timespec='milliseconds'),round(now-start,3),phase,*vals])
    n+=1
    if first is None: first=round(now-t,3)
 print(phase,n,first,state,flush=True)
 if cmd==b'd' and 'listening while off' not in state: raise RuntimeError('diagnostic unavailable')
try:
 tty.setraw(fd)
 termios.tcflush(fd,termios.TCIFLUSH)
 capture('baseline',b'1',5)
 for i in range(1,4):
  capture('off'+str(i),b'd',8)
  capture('on'+str(i),b'1',6)
 capture('continuous',b'1',120)
finally:
 os.write(fd,b'1')
 termios.tcsetattr(fd,termios.TCSANOW,old)
 os.close(fd)
 out.close()
 log.close()
