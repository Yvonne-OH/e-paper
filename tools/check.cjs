// Compare complete browser frames to native C, including 4, 5 and 6 week months.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {execFileSync} = require('node:child_process');
const js = fs.readFileSync('html/js/ink.js','utf8');
const bytes = Buffer.from(js.match(/"([^"]+)"/)[1], 'base64');
const {exports: ink} = new WebAssembly.Instance(new WebAssembly.Module(bytes), {
  wasi_snapshot_preview1:{random_get(ptr,len) {
    require('node:crypto').randomFillSync(new Uint8Array(ink.memory.buffer,ptr,len));
    return 0;
  }}
});
ink._initialize();
ink.setAir(-1,0,0,0,0,0);
let count = 0;
for(const date of ['2026-12-16','2026-02-17','2026-08-31','2027-02-01','2028-02-29','2030-01-01']) {
  for(const [mode,week] of [[1,0],[1,1],[2,1]]) {
    for(const mv of [0, 2320, 2940, 3300]) {
    ink.setAir(mode===1?-1:0,0,0,0,0,0);
    const epoch = Date.parse(date+'T08:36:00Z')/1000;
    const native = execFileSync('.build/preview',[epoch,mode,week,mv].map(String));
    const ptr = ink.render(epoch,mode,week,mv);
    const web = Buffer.from(ink.memory.buffer,ptr,296*128);
    assert.deepEqual(native,web);
    assert.deepEqual(new Set(web),new Set([0,1,2]));
    count++;
    }
  }
}
console.log(count+' pixel-identical C and WebAssembly previews');
for(const sample of [[4,0,358,271,331],[653,12,1332,-10,995]]) {
 const t=1797449460;
 ink.setAir(1,...sample);
 const ptr=ink.render(t,2,0,3350);
 assert.deepEqual(Buffer.from(ink.memory.buffer,ptr,296*128),execFileSync('.build/preview',[t,2,0,3350,...sample].map(String)));
}
console.log('Air dashboard matches firmware');

// Split clock header, including the battery terminal and empty interior.
for(const mv of [0,2500,2940]) {
 const ptr=ink.render(1797410160,2,0,mv);
 const frame=Buffer.from(ink.memory.buffer,ptr,296*128);
 function region(x,y,w,h) {
   const colors=new Set();
   for(let j=y;j<y+h;j++) for(let i=x;i<x+w;i++) colors.add(frame[j*296+i]);
   return colors;
 }
 assert.deepEqual(region(225,0,71,128),new Set([0,1]));
 assert.deepEqual(region(0,0,120,24),new Set([0,2]));
 assert.deepEqual(region(130,0,92,24),new Set([0,mv===2500?2:1]));
 const inside=region(mv?191:185,11,16,7);
 if(mv===2940) assert(inside.has(1));
 else assert.deepEqual(inside,new Set([0]));
}

// Independently check month layout and selected day against the UTC calendar.
let calendars=0;
for(let year=2025;year<=2050;year++) for(let m=year===2025?1:0;m<12;m++) {
 const days=new Date(Date.UTC(year,m+1,0)).getUTCDate();
 for(const enabled of [false,true]) for(const week of [0,1]) for(const day of [1,days]) {
  ink.setAir(enabled?1:-1,4,0,358,271,331);
  const start=(new Date(Date.UTC(year,m,1)).getUTCDay()+7-week)%7;
  const rows=Math.ceil((days+start)/7);
  const ptr=ink.render(Date.UTC(year,m,day,12)/1000,1,week,3300);
  const img=Buffer.from(ink.memory.buffer,ptr,296*128);
  for(let i=0;i<rows*7;i++) {
   const x=120+(i%7)*26, y=(enabled?18:26)+Math.floor((Math.floor(i/7)+0.5)*(enabled?80:98)/rows);
   const n=i-start+1;
   const colors=new Set();
   for(let r=y-5;r<=y+5;r++) for(let c=x-11;c<=x+11;c++) colors.add(img[r*296+c]);
   assert.equal(colors.has(2),n===day);
   assert.equal(colors.has(1),n>=1&&n<=days&&n!==day);
   assert(colors.has(0));
  }
  calendars++;
 }
}
console.log(calendars+' calendar layouts checked');

for(const sample of [[4,0,358,271,331],[65535,65535,65535,-123,1000]]) {
 ink.setAir(1,...sample);
 const ptr=ink.render(1797410160,1,0,2940);
 const buf=Buffer.from(ink.memory.buffer,ptr,296*128);
 assert.deepEqual(buf,execFileSync('.build/preview',[1797410160,1,0,2940,...sample].map(String)));
 assert(!buf.subarray(296*100).includes(2));
}

// City and weather strip must stay outside the clock update and month grid.
for(const enabled of [false,true]) for(const mode of [1,2]){
 ink.setAir(enabled?1:-1,4,0,358,271,331);
 ink.setLinks(31,0,0,-18,2);ink.setLinks(31,1,63,-7,3);ink.setLinks(31,2,73,-6,4);
 const frame=(city,sky)=>{
   ink.setWeather(-39,sky,city);
   const ptr=ink.render(Date.UTC(2026,7,31,22,48)/1000,mode,0,3339);
   return Buffer.from(new Uint8Array(ink.memory.buffer,ptr,296*128));
 };
 const bj=frame(0x4a42,0),sh=frame(0x4853,0);
 assert.deepEqual(bj.subarray(0,296*99),sh.subarray(0,296*99));
 assert.notDeepEqual(bj,sh);
 if(mode===1){
   const top=enabled?109:99;
   for(const x of [27,115,203,291])
     for(let y=top+3;y<=124;y++) assert.equal(bj[y*296+x],1);
   for(const x of [3,101])
     for(let y=17;y<(enabled?80:92);y++) assert.equal(bj[y*296+x],1);
 }
 const shapes=new Set();
 for(const code of [0,3,45,63,73,95]){
   ink.setLinks(31,0,code,-18,2);
   const shape=frame(0x4a42,code);
   assert.deepEqual(bj.subarray(0,296*99),shape.subarray(0,296*99));
   shapes.add(shape.subarray(296*100).toString('base64'));
 }
 assert.equal(shapes.size,6);
}
console.log('City and weather strip verified in 4 layouts');
