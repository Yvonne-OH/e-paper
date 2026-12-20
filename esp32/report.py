"""Build an offline interactive report from capture.py output."""
import csv,json,sys
from pathlib import Path
folder=Path(sys.argv[1])
with (folder/'samples.csv').open() as f:
 rows=list(csv.reader(f))[1:]
data=[[float(r[1]),r[0][11:23],*map(float,r[4:])] for r in rows]
events=[]
for s in (folder/'usb.log').read_text().splitlines():
 if '21VOC power ' in s:
  events.append([float(s.split()[0]),s.endswith('ON')])
assert [v for _,v in events]==[False,True]*3
off=[[events[i][0],events[i+1][0]] for i in (0,2,4)]
run=[r for r in rows if r[2]=='continuous']
assert run
for i in range(3):
 a,b=off[i]
 seq=[r for r in data if b<=r[0]<(off[i+1][0] if i<2 else 1e6)]
 print('off s, off valid, recovery s:',round(b-a,3),sum(a<=r[0]<b for r in data),round(seq[0][0]-b,3))
print('continuous',len(run),run[0][0],run[-1][0])
for j in range(4,9):
 vals=[float(r[j]) for r in run]
 print(j,min(vals),max(vals),sum(vals)/len(vals))
page="""<!DOCTYPE html><html lang="zh"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>21VOC · 供电与读数</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:26px 4%;max-width:1200px;color:#14222c;font:14px -apple-system,BlinkMacSystemFont,sans-serif;font-variant-numeric:tabular-nums}
header,nav,.row,footer{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap}
h1{font-size:25px;margin:6px 0}b{font-size:16px}small,footer{color:#50616a;font-size:12px}
nav{border-block:1px solid #dae0e4;padding:12px 0;margin:14px 0}
button{font:inherit;border:0;padding:7px 13px;border-radius:20px;background:#f1f4f5;color:inherit;cursor:pointer}
.active{color:white;background:#172631}
.row{flex-wrap:nowrap;border-bottom:1px solid #e1e6e9;padding:8px 0}
.row div{width:130px;flex-shrink:0}strong{display:block;font-size:22px;margin:4px 0}
canvas{display:block;width:calc(100% - 140px);height:94px;cursor:crosshair;touch-action:pan-y}
footer{margin-top:16px}i{display:inline-block;background:#fbe1d5;width:10px;height:10px;margin-right:6px}
@media(max-width:600px){.row div{width:86px}canvas{width:calc(100% - 96px)}b{font-size:13px}strong{font-size:18px}}
</style>
<header><div><small>ESP32-C3　/　21VOC　 ·　DATEHERE</small><h1>传感器开关与连续采集</h1></div><div><button class="active">全部</button> <button>开关测试</button> <button>连续采集</button></div></header>
<nav><span id="detail"></span><small><i></i>关断指令期间　·　空白表示无有效帧</small></nav>
<main></main><footer><span id="stamp"></span><span>横轴为采集开始后的秒数　·　移动指针查看每一帧　·　<a href="samples.csv">CSV</a></span></footer>
<script>
const data=DATAHERE,off=OFFHERE,start=STARTHERE;
const fields=[['温度','°C','#bc4b25'],['相对湿度','%','#147e91'],['eCO₂','ppm','#335bbc'],['TVOC','µg/m³','#7650a5'],['HCHO','µg/m³','#00745c']];
let section=0;
const rows=fields.map(([name,unit,color])=>{
 const el=document.createElement('section');el.className='row';
 el.innerHTML='<div><b>'+name+'</b><strong style="color:'+color+'"></strong><small></small></div><canvas></canvas>';
 document.querySelector('main').append(el);
 const c=el.lastChild;
 c.onpointermove=c.onpointerdown=e=>draw(e.clientX-c.getBoundingClientRect().left);
 c.onpointerleave=()=>draw();
 return el;
});
function draw(px){
 const a=section===2?start:0,b=section===1?data.filter(r=>r[0]<start).at(-1)[0]:data.at(-1)[0];
 const samples=data.filter(r=>r[0]>=a&&r[0]<=b);
 const w=rows[0].lastChild.clientWidth,h=94,d=devicePixelRatio;
 const x=t=>10+(w-20)*(t-a)/(b-a);
 const time=px===undefined?b:a+(px-10)*(b-a)/(w-20);
 let hit=samples.reduce((p,r)=>Math.abs(r[0]-time)<Math.abs(p[0]-time)?r:p);
 if(px!==undefined&&(Math.abs(hit[0]-time)>.6||off.some(([l,r])=>time>=l&&time<r)))hit=null;
 document.getElementById('detail').textContent=samples.length+' 帧　·　'+(hit?hit[1]:'无有效帧')+'　·　'+(hit?hit[0]:time).toFixed(1)+' s';
 document.getElementById('stamp').textContent='范围为当前视图最小值至最大值，读数未经平滑处理';
 rows.forEach((el,i)=>{
 const c=el.lastChild,ctx=c.getContext('2d'),color=fields[i][2];
 c.width=w*d;c.height=h*d;ctx.scale(d,d);
 const values=samples.map(r=>r[i+2]),lo=Math.min(...values),hi=Math.max(...values);
 const fmt=n=>n.toFixed(i<2?1:0);
 el.querySelector('strong').innerHTML=(hit?fmt(hit[i+2]):'—')+' <small>'+fields[i][1]+'</small>';
 el.firstChild.lastChild.textContent=fmt(lo)+' – '+fmt(hi);
 const y=v=>hi===lo?36:65-56*(v-lo)/(hi-lo);
 ctx.fillStyle='#fbe1d5';off.forEach(([l,r])=>{if(r>a&&l<b)ctx.fillRect(x(l),0,x(r)-x(l),72)});
 ctx.font='11px system-ui';ctx.textAlign='center';
 for(let k=Math.ceil(a/([20,5,20][section]))*[20,5,20][section];k<=b;k+=[20,5,20][section]){
 ctx.fillStyle='#e7ecef';ctx.fillRect(x(k),0,1,72);ctx.fillStyle='#65737b';ctx.fillText(k,x(k),89)}
 ctx.strokeStyle=color;ctx.lineWidth=1.65;ctx.beginPath();
 samples.forEach((r,j)=>{const f=!j||r[0]-samples[j-1][0]>1.6?'moveTo':'lineTo';ctx[f](x(r[0]),y(r[i+2]))});ctx.stroke();
 if(hit){ctx.fillStyle=color;ctx.beginPath();ctx.arc(x(hit[0]),y(hit[i+2]),3.5,0,7);ctx.fill()}
 });
}
document.querySelectorAll('button').forEach((bt,i)=>bt.onclick=()=>{section=i;document.querySelector('.active').className='';bt.className='active';draw()});
window.onresize=()=>draw();draw();
</script></html>"""
(folder/'report.html').write_text(page.replace('DATEHERE',rows[0][0][:10]+'　'+rows[0][0][11:19]+' – '+rows[-1][0][11:19]).replace('DATAHERE',json.dumps(data)).replace('OFFHERE',json.dumps(off)).replace('STARTHERE',run[0][1]))
