'use strict';
const $ = id => document.getElementById(id);
const view = $('view'), pen = view.getContext('2d', {willReadFrequently:true});
const W = view.width, H = view.height;
const inks = [[255,255,255,255], [0,0,0,255], [194,32,24,255]];
const serviceID = '62750001-d828-918d-fb46-b6c11c675aec';
const charID = '62750002-d828-918d-fb46-b6c11c675aec';
let wasm, mode = Number(document.querySelector('#modes [aria-pressed="true"]').dataset.mode), live = true, chart=true, photo, device, channel, compatible = false, busy = false;
const toggle=$('airToggle'), led=$('ledToggle');
let supportsLed=false, ledApplied=null;
let supportsAir=false, schedules=false;
const interval=$('interval');
const settings=[null,{on:true,min:60},{on:true,min:0}];
let saved=[null,null,null];
const scheduled=()=>mode===1 || mode===2;
function loadSettings() {
  if(!scheduled()) return;
  toggle.checked=settings[mode].on;
  interval.options[0].disabled=mode===1;
  interval.options[0].hidden=mode===1;
  interval.value=String(settings[mode].min);
}
function airLayout() {
  const enabled=toggle.checked;
  const legacyCalendar=mode===1 && compatible && !schedules;
  const sync=mode===1?'Sync Calendar to apply':'Sync Clock to apply';
  const pending=scheduled() && (saved[mode]?.on!==enabled || saved[mode]?.min!==settings[mode].min);
  $('layoutName').textContent=['Photo','Calendar','Clock','Text'][mode];
  $('airrow').hidden=!scheduled();
  document.querySelector('.air').hidden=!enabled || !scheduled();
  toggle.disabled=busy || legacyCalendar || (compatible&&!supportsAir);
  $('intervalRow').hidden=!enabled;
  interval.disabled=busy || (compatible&&!schedules);
  led.disabled=busy || legacyCalendar || (compatible&&!supportsLed);
  $('lednote').textContent=legacyCalendar || (compatible&&!supportsLed) ? 'Firmware update required' :
    led.checked!==ledApplied ? sync :
    !led.checked ? 'Disabled' : enabled ? 'Air quality indicator' : 'Paused · Air quality off';
  $('airnote').textContent=legacyCalendar || (compatible&&!supportsAir) ? 'Firmware update required' :
    pending ? sync : enabled?'Enabled':'Disabled';
  if(mode===1) $('hint').textContent=legacyCalendar ?
    'Update firmware for calendar readings. This device supports a plain calendar only.' :
    'Sync uses today’s date. '+(enabled?'Readings update on the selected schedule.':'Updates at midnight.');
  if(mode===2) $('hint').textContent=!enabled?
    'Large clock. Sync to stop automatic sensor requests.' :
    compatible&&!schedules ? 'Update firmware for adjustable sensor refresh.' :
    'Time updates every minute. Sensor refresh schedules measurements and network updates on PaperLink.';
}
led.onchange=airLayout;
toggle.onchange=()=>{settings[mode].on=toggle.checked;paint()};
interval.onchange=()=>{settings[mode].min=Number(interval.value);airLayout()};
let millivolts = 0, air = null, airExpiry;
function showAir(sample,status) {
  clearTimeout(airExpiry);
  air=sample;
  indicators();
  $('fresh').textContent=status;
  $('fresh').classList.toggle('online',!!air);
  ['voc','hcho','co2','temp','rh'].forEach((key,i)=>{
    $(key).textContent=air ? (i<3 ? String(air[i]) : (air[i]/10).toFixed(1)) : '—';
  });
  if (air) airExpiry=setTimeout(()=>showAir(null,'No recent data'),9000);
  if (scheduled()) paint();
}
function indicators() {
  const flags=air && wasm ? wasm.setAir(1,...air) : 0;
  const mood=flags&3;
  $('comfort').dataset.mood=mood;
  $('mood').textContent=['Room climate','Comfortable','Fair comfort','Uncomfortable'][mood];
  $('mouth').setAttribute('d',['M12 23h12','M11 21Q18 30 25 21','M12 23h12','M11 26Q18 17 25 26'][mood]);
  const high=[];
  ['co2','voc','hcho'].forEach((key,i)=>{
    const el=$(key).parentElement, warn=!!(flags&(4<<i));
    el.classList.toggle('high',warn);
    if(warn) high.push(el.querySelector('dt').textContent);
  });
  $('alert').hidden=!high.length;
  $('alert').textContent=high.length ? 'Elevated '+high.join(' · ')+' — check ventilation.' : '';
}
function readAir(v) {
  if (v.getUint8(0)!==44 || v.getUint16(9)>1000) return;
  let sum=0;
  for(let i=0;i<12;i++) sum+=v.getUint8(i);
  if(sum%256) return;
  showAir([v.getUint16(1),v.getUint16(3),v.getUint16(5),v.getInt16(7),v.getUint16(9)],nodeSupported?'Last sample':'Live · 21VOC');
}
function updatePower(cfg) {
  const mv = cfg?.byteLength >= 16 ? cfg.getUint16(13, true) : 0;
  const pct = mv ? cfg.getUint8(15) : 255;
  millivolts = (pct <= 100 && mv <= 3600) ? mv : 0;
  $('fill').style.width = millivolts ? pct + '%' : '0%';
  $('fill').classList.toggle('low', pct <= 15);
  $('power').textContent = millivolts ? 'Battery ' + (Math.round(mv / 10) / 100).toFixed(2) + ' V' : 'Battery —';
  $('source').textContent = millivolts
    ? 'Measured at connection. External power can affect the reading.'
    : cfg ? 'No voltage reading available.' : 'Connect to see the battery voltage.';
}
const say = text => $('message').textContent = text;

const monthTitle=new Intl.DateTimeFormat('en-US',{month:'long',year:'numeric',timeZone:'UTC'});
function monthStep(delta) {
  if(!validDate()) return null;
  const date=$('day').valueAsDate;
  const day=date.getUTCDate();
  date.setUTCMonth(date.getUTCMonth()+delta,1);
  const last=new Date(Date.UTC(date.getUTCFullYear(),date.getUTCMonth()+1,0));
  date.setUTCDate(Math.min(day,last.getUTCDate()));
  const iso=date.toISOString().slice(0,10);
  return iso<$('day').min||iso>$('day').max ? null : iso;
}
function browse(delta) {
  const target=monthStep(delta);
  if(!target||busy) return;
  live=false;
  $('day').value=target;
  paint();
}
$('prevMonth').onclick=()=>browse(-1);
$('nextMonth').onclick=()=>browse(1);
function controls() {
  if(typeof nodeControls==='function') nodeControls();
  const ready=scheduled() ? wasm && validDate() : mode===3 ? textReady : chart || photo;
  $('send').disabled = busy || !compatible || !channel || !ready;
  $('save').disabled = !ready;
  $('connect').disabled = busy;
  airLayout();
  document.querySelectorAll('#modes button,.fields input,.fields button,.fields select,.fields textarea').forEach(e=>e.disabled=busy);
  $('monthnav').hidden=mode!==1;
  if(mode===1) {
    $('monthName').textContent=validDate()?monthTitle.format($('day').valueAsDate):'Choose date';
    $('prevMonth').disabled=busy||!monthStep(-1);
    $('nextMonth').disabled=busy||!monthStep(1);
  }

}
function validDate() {
  return !!$('day').value && $('day').validity.valid && (mode !== 2 || !!$('time').value);
}
function now() {
  const date = new Date();
  const iso = new Date(date.getTime() - date.getTimezoneOffset()*60000).toISOString();
  $('day').value = iso.slice(0,10);
  $('time').value = iso.slice(11,16);
  live = true;
  paint();
}
function paint() {
  if(mode===3) renderText();
  controls();
  if(mode===3) return;
  if (!mode) return paintPhoto();
  if (!wasm) return;
  if ($('message').textContent==='Choose a valid date and time.') say('');
  if (!validDate()) {
    pen.clearRect(0,0,W,H);
    say('Choose a valid date and time.');
    return;
  }
  const time = mode === 2 ? $('time').value : '12:00';
  const seconds = Date.parse($('day').value+'T'+time+':00Z')/1000;
  wasm.setAir(toggle.checked?(air?1:0):-1,...(air||[0,0,0,0,0]));
  const ptr = wasm.render(seconds, mode, Number($('week').value), millivolts);
  const pixels = new Uint8Array(wasm.memory.buffer, ptr, W*H);
  const frame = pen.createImageData(W,H);
  pixels.forEach((index,i)=>frame.data.set(inks[index],4*i));
  pen.putImageData(frame,0,0);
}
// Text is rasterized locally. The device receives the same two planes as a photo.
const typefaces={
  sans:'system-ui, "PingFang SC", "Microsoft YaHei", sans-serif',
  serif:'Georgia, "Songti SC", SimSun, serif',
  mono:'Menlo, Consolas, "PingFang SC", monospace',
  kai:'"Kaiti SC", KaiTi, STKaiti, cursive'
};
const mask=document.createElement('canvas');
const pad=32;
mask.width=W+2*pad;
mask.height=H+2*pad;
const brush=mask.getContext('2d',{willReadFrequently:true});
let textReady=false, centered=true, drag=null;
function renderText(){
  const fg=inks[$('foreground').value], bg=inks[$('background').value];
  const size=$('fontPx').valueAsNumber, width=$('wrapPx').valueAsNumber;
  const message=$('copyText').value;
  const invalid=note=>{
    $('hint').textContent=note;
    textReady=false;
    pen.fillStyle='rgb('+bg.slice(0,3).join(',')+')';
    pen.fillRect(0,0,W,H);
  };
  if(!message.trim()) return invalid('Type a message to preview it.');
  if(!['fontPx','wrapPx'].every(id=>$(id).value && $(id).validity.valid))
    return invalid('Choose a font size of 8–128 px and a width of 8–296 px.');
  brush.font=$('weight').value+' '+size+'px '+typefaces[$('face').value];
  const measure=line=>brush.measureText(line).width;
  const lines=[];
  for(const paragraph of message.split('\n')){
    let line='';
    for(const ch of paragraph){
      if(line && measure(line+ch)>width){
        lines.push(line);
        line='';
      }
      if(measure(ch)>width) return invalid('Increase the width or reduce the font size.');
      line+=ch;
    }
    lines.push(line);
  }
  const step=Math.round(size*1.2);
  const tooBig='Text exceeds the display. Reduce the size or shorten the message.';
  if((lines.length-1)*step>=H) return invalid(tooBig);
  const metrics=lines.map(line=>brush.measureText(line));
  const baseline=Math.ceil(metrics[0].actualBoundingBoxAscent);
  const bottom=baseline+(lines.length-1)*step+metrics.at(-1).actualBoundingBoxDescent;
  if(bottom>H+1) return invalid(tooBig);
  const longest=Math.max(...metrics.map(m=>m.width));
  const factor={Left:0,Center:0.5,Right:1}[$('alignment').value];
  brush.clearRect(0,0,mask.width,mask.height);
  lines.forEach((line,i)=>brush.fillText(line,pad+Math.round((longest-metrics[i].width)*factor),pad+baseline+i*step));
  // Threshold coverage once. Position by visible pixels, including glyph overhang.
  const alpha=brush.getImageData(0,0,mask.width,mask.height).data;
  let l=mask.width,t=mask.height,r=-1,b=-1;
  const pixels=[];
  for(let i=0;i<alpha.length/4;i++) if(alpha[i*4+3]>=112){
    const x=i%mask.width,y=Math.floor(i/mask.width);
    l=Math.min(l,x); t=Math.min(t,y); r=Math.max(r,x); b=Math.max(b,y);
    pixels.push(i);
  }
  if(!pixels.length) return invalid('No visible characters. Try another font or size.');
  const dx=W-(r-l+1),dy=H-(b-t+1);
  if(dx<0 || dy<0) return invalid(tooBig);
  function offset(id,max){
    const el=$(id);
    el.max=max;
    const n=centered?Math.floor(max/2):Math.min(max,Math.max(0,Math.round(el.valueAsNumber||0)));
    if(document.activeElement!==el || centered) el.value=n;
    return n;
  }
  const x=offset('leftPx',dx),y=offset('topPx',dy);
  const frame=pen.createImageData(W,H);
  for(let i=0;i<frame.data.length;i+=4) frame.data.set(bg,i);
  for(const i of pixels) frame.data.set(fg,4*((y+Math.floor(i/mask.width)-t)*W+x+i%mask.width-l));
  pen.putImageData(frame,0,0);
  textReady=true;
  $('hint').textContent='Drag the preview to move the text. X and Y mark its top-left corner.';
}
$('letter').oninput=event=>{
  const id=event.target.id;
  if(id==='leftPx'||id==='topPx') centered=false;
  if($('foreground').value===$('background').value){
    $(id==='foreground'?'background':'foreground').value=$('foreground').value==='0'?'1':'0';
  }
  paint();
};
for(const id of ['leftPx','topPx']) $(id).onblur=()=>{if(mode===3) paint()};
$('centerText').onclick=()=>{centered=true;paint()};
view.onpointerdown=e=>{
  if(mode!==3 || busy || !textReady || !e.isPrimary || e.button!==0) return;
  view.setPointerCapture(e.pointerId);
  drag={id:e.pointerId,x:e.clientX,y:e.clientY,left:Number($('leftPx').value),top:Number($('topPx').value)};
};
view.onpointermove=e=>{
  if(!drag || e.pointerId!==drag.id || mode!==3 || busy) return;
  centered=false;
  const box=view.getBoundingClientRect();
  $('leftPx').value=drag.left+Math.round((e.clientX-drag.x)*W/box.width);
  $('topPx').value=drag.top+Math.round((e.clientY-drag.y)*H/box.height);
  paint();
};
view.onlostpointercapture=()=>{drag=null};

// One 8×8 Bayer tile repeats exactly 16 times per 32×32 patch.
// Coverage changes between patches. No intermediate pigment levels are assumed.
function paintChart() {
  const rank=(x,y)=>{
    let value=0;
    for(let bit=0;bit<3;bit++)
      value=4*value+2*((x^y)>>bit&1)+(y>>bit&1);
    return value;
  };
  pen.save();
  pen.font='bold 11px Arial, sans-serif';
  pen.textAlign='left';
  pen.fillStyle='#000';
  pen.fillText('BLACK',6,14);
  pen.fillStyle='#c22018';
  pen.fillText('RED',6,81);
  pen.textAlign='right';
  pen.fillStyle='#000';
  pen.fillText('INK COVERAGE  /  %',290,14);
  pen.textAlign='center';
  for(let i=0;i<8;i++){
    const x=6+36*i;
    pen.fillText(String(Math.round(i*100/7)),x+16,64);
    for(const y of [19,86]){
      pen.fillRect(x-1,y-1,34,34);
      pen.fillStyle='#fff';
      pen.fillRect(x,y,32,32);
      pen.fillStyle='#000';
    }
  }
  pen.restore();
  const frame=pen.getImageData(0,0,W,H);
  const pixels=frame.data;
  for(let i=0;i<pixels.length;i+=4)
    pixels.set(inks[pixels[i+1]>150 ? 0 : pixels[i]>145 ? 2 : 1],i);
  for(let i=0;i<8;i++){
    const count=Math.round(i*64/7);
    for(let y=0;y<32;y++) for(let x=0;x<32;x++){
      if(rank(x,y)>=count) continue;
      const col=6+i*36+x;
      pixels.set(inks[1],4*((19+y)*W+col));
      pixels.set(inks[2],4*((86+y)*W+col));
    }
  }
  pen.putImageData(frame,0,0);
}
$('chart').onclick=()=>{chart=!chart;paint()};

function paintPhoto() {
  $('chart').hidden=!photo;
  $('chart').setAttribute('aria-pressed',String(chart));
  $('chart').textContent=chart?'Back to photo':'Black & red · 8-step test';
  for(const id of ['fit','dither']) $(id).parentElement.hidden=chart;
  $('send').textContent=chart?'Send test card':'Send Photo';
  $('hint').textContent=chart?'Eight dithered steps per row. Percentages show approximate ink coverage. Sync Clock to restore the clock.':'Photos stay on this device. The display keeps the image until your next sync.';
  pen.fillStyle = '#fff';
  pen.fillRect(0,0,W,H);
  if (chart) return paintChart();
  if (!photo) {
    pen.fillStyle='#252521';
    pen.textAlign='center';
    pen.font='14px system-ui';
    pen.fillText('Choose a photo to preview',148,69);
    return;
  }
  const scale = ($('fit').value==='cover' ? Math.max : Math.min)(W/photo.width,H/photo.height);
  const w=photo.width*scale,h=photo.height*scale;
  pen.drawImage(photo,(W-w)/2,(H-h)/2,w,h);
  const frame = ditherImage(pen.getImageData(0,0,W,H),$('dither').value,1,'threeColor');
  for(let i=0;i<frame.data.length;i+=4) {
    const [r,g]=[frame.data[i],frame.data[i+1]];
    frame.data.set(inks[r===0 ? 1 : g===0 ? 2 : 0],i);
  }
  pen.putImageData(frame,0,0);
}
function choose(n) {
  mode=n;
  loadSettings();
  for (const button of document.querySelectorAll('[data-mode]'))
    button.setAttribute('aria-pressed', Number(button.dataset.mode)===mode);
  $('dates').hidden=!scheduled();
  $('photo').hidden=!!mode;
  $('letter').hidden=mode!==3;
  view.classList.toggle('movable',mode===3);
  $('weekrow').hidden=mode!==1;
  $('now').textContent=mode===1?'Today':'Use current time';
  $('timerow').hidden=mode!==2;
  $('send').textContent=['Send Photo','Sync Calendar','Sync Clock','Send Text'][mode];
  $('hint').textContent=[
    '',
    'Preview any date. Sync uses today’s date and updates at midnight.',
    'Time updates every minute.', ''
  ][mode];
  paint();
}
$('modes').onclick=e=>{if(e.target.dataset.mode) choose(Number(e.target.dataset.mode))};
$('day').oninput=$('time').oninput=()=>{live=false;paint()};
$('week').onchange=$('fit').onchange=$('dither').onchange=paint;
$('now').onclick=now;
$('choose').onclick=()=>$('file').click();
$('file').onchange=async e=>{
  const f=e.target.files[0];
  if(!f) return;
  try {
    const bitmap=await createImageBitmap(f);
    photo?.close();
    chart=false;
    photo=bitmap;
    $('choose').textContent='Replace photo';
    paint();
  } catch {say('Unable to open this photo. Try a PNG or JPEG.')}
};
$('save').onclick=()=>{
  const a=document.createElement('a');
  a.download=!mode && chart?'ink-steps.png':'ink-'+['photo','calendar','clock','text'][mode]+(scheduled()?'-'+$('day').value:'')+'.png';
  a.href=view.toDataURL('image/png');
  a.click();
};

// Logical landscape to the controller's two portrait, MSB-first, active-low planes.
function planes(rgba) {
  const result=[new Uint8Array(W*H/8).fill(255),new Uint8Array(W*H/8).fill(255)];
  for(let y=0;y<H;y++) for(let x=0;x<W;x++) {
    const i=(y*W+x)*4;
    if(rgba[i+1]===255) continue;
    const physical=x*H+H-1-y;
    result[rgba[i]===0?0:1][physical>>3] &= ~(128>>(physical&7));
  }
  return result;
}
function offline() {
  device=channel=null;
  resetNode();
  compatible=false; supportsAir=false; schedules=false; saved=[null,null,null]; supportsLed=false; ledApplied=null;
  updatePower(null);
  showAir(null,"Offline");
  paint();
  $('state').className='';
  $('state').textContent='Not connected';
  $('connect').querySelector('span').textContent='Connect';
  say('Disconnected. You can still preview and export.');
  controls();
}
let reconnectUntil=0, reconnectTask=0;
async function connect(previous=null,attempt=0) {
  if(!previous){
    clearTimeout(reconnectTask);
    reconnectUntil=0;
    if(device?.gatt.connected) {device.gatt.disconnect();return}
  }
  if(!navigator.bluetooth) return say('For Bluetooth, open this page in Edge or Chrome on your computer. Offline preview still works here.');
  busy=true;
  controls();
  say(previous?'Reconnecting to Paper…':'Select your e-ink display.');
  try {
    const selected=previous || await navigator.bluetooth.requestDevice({filters:[{services:[serviceID]}],optionalServices:[0xfe59]});
    device=selected;
    function dropped(){
      if(device!==selected) return;
      const retry=Date.now()<reconnectUntil && attempt<2;
      offline();
      if(retry){
        clearTimeout(reconnectTask);
        $('pairState').textContent='Bluetooth dropped. Reconnecting to the same Paper…';
        reconnectTask=setTimeout(()=>{if(!device) connect(selected,attempt+1)},1200*(attempt+1));
      }
    }
    selected.addEventListener('gattserverdisconnected',dropped,{once:true});
    const server=await selected.gatt.connect();
    const service=await server.getPrimaryService(serviceID);
    const ch=await service.getCharacteristic(charID);
    if(device!==selected || !selected.gatt.connected) return;
    channel=ch;
    say('Reading display settings…');
    let unsupported=false;
    const label=selected.name||'Display';
    $('nodeState').textContent='Reading settings from '+label+'…';
    ch.addEventListener('characteristicvaluechanged',event=>{
      if(channel!==ch) return;
      const cfg=event.target.value;
      if(nodeMessage(cfg)) return;
      if(cfg.byteLength===12) {if(compatible) readAir(cfg);return}
      if(![13,16,17,18,20].includes(cfg.byteLength)) return;
      if(cfg.getUint8(7)!==0x12) {
        if(compatible) return;
        unsupported=true;
        $('nodeState').textContent=label+' reported a different display model.';
        say('Unsupported display. You can still save a PNG.');
        return;
      }
      const initial=!compatible;
      compatible=true;
      $('state').className='ready';
      if(initial && !nodeSupported){
        $('nodeState').textContent=label+' connected.';
        if(!busy) setTimeout(checkNode,100);
      }
      supportsAir=cfg.byteLength>=17;
      supportsLed=cfg.byteLength>=18;
      schedules=cfg.byteLength===20;
      ledApplied=supportsLed && cfg.getUint8(17)===1;
      led.checked=ledApplied;
      const cal=schedules?cfg.getUint8(19):0x80|60;
      saved[1]={on:!(cal&128),min:cal&127};
      saved[2]={on:supportsAir&&cfg.getUint8(16)===1,min:schedules?cfg.getUint8(18):0};
      for(const n of [1,2]) if(initial || n===cfg.getUint8(11)) settings[n]={...saved[n]};
      loadSettings();
      updatePower(cfg);
      showAir(null,"Waiting for sensor");
      if(cfg.getUint8(12)<=1) $('week').value=cfg.getUint8(12);
      say('');
      paint();
    });
    await ch.startNotifications();
    if(channel!==ch) return;
    setTimeout(checkNode,100);
    if(previous) $('pairState').textContent='Reconnected. Check pairing or save again. No settings were resent.';
    $('state').textContent=label;
    $('state').className=compatible?'ready':'';
    $('connect').querySelector('span').textContent='Disconnect';
    // A full display refresh can delay the scheduler's 20-byte configuration.
    // Re-subscribe to request another copy without writing any device settings.
    async function retry(attempt){
      if(channel!==ch || compatible || unsupported) return;
      if(attempt===3){
        const msg='No settings from '+label+'. Disconnect and select the name on your Paper board.';
        say(msg);
        $('nodeState').textContent=msg;
        return;
      }
      say('Waiting for '+label+' settings… Retry '+attempt+' of 2.');
      try{
        await ch.stopNotifications();
        if(channel!==ch) return;
        await ch.startNotifications();
      }catch{
        if(channel!==ch) return;
        say('Could not subscribe to '+label+'. Disconnect and reconnect.');
      }
      setTimeout(()=>retry(attempt+1),attempt===1?7000:22000);
    }
    setTimeout(()=>retry(1),3500);
  } catch(e) {
    device?.gatt.disconnect();
    offline();
    say(e.name==='NotFoundError'?'Selection canceled.':'Check Bluetooth permissions and try again.');
  } finally {busy=false;controls()}
}
async function send() {
  if(busy||!channel||!compatible) return;

  const ch=channel;
  const write=bytes=>ch.writeValueWithResponse(Uint8Array.from(bytes));
  busy=true;
  controls();
  try {
    if(scheduled()) {
      const date=new Date(), zone=-date.getTimezoneOffset()/60;
      if(!Number.isInteger(zone)) throw new Error('This firmware only supports whole-hour time zones.');
      const t=Math.floor(date.getTime()/1000);
      if(mode===1 && !schedules) await write([0x21,Number($('week').value)]);
      const command=[0x20,t>>>24,t>>>16,t>>>8,t,zone,mode];
      const sendAir=schedules || (mode===2 && supportsAir);
      if(sendAir) command.push(Number(toggle.checked));
      if(sendAir && supportsLed) command.push(Number(led.checked));
      if(schedules) {
        command.push(settings[mode].min);
        if(mode===1) command.push(Number($('week').value));
      }
      await write(command);
      if(sendAir && channel===ch) {
        saved[mode]={...settings[mode]};
        if(supportsLed) ledApplied=led.checked;
        if(!toggle.checked) showAir(null,'Off');
      }
      now();
    } else {
      const data=planes(pen.getImageData(0,0,W,H).data);
      await write([1]);
      for(let plane=0;plane<2;plane++) {
        for(let i=0;i<data[plane].length;i+=18) {
          say((mode===3?'Sending text… ':chart?'Sending test card… ':'Sending photo… ')+Math.floor(50*(plane+i/data[plane].length))+'%');
          await write([0x30,plane|(i===0?2:0),...data[plane].subarray(i,i+18)]);
        }
      }
      await write([5]);
    }
    say('Sent. Allow a moment for the display to refresh.');
  } catch(e) {say('Transfer failed. '+e.message)}
  finally {busy=false;controls()}
}
$('connect').onclick=()=>connect();
$('send').onclick=send;
now();
choose(mode);
setInterval(()=>{if(live&&scheduled()&&!busy&&!document.hidden)now()},30000);
document.addEventListener('visibilitychange',()=>{if(live&&!document.hidden)now()});
const imports={wasi_snapshot_preview1:{random_get(ptr,n){
  crypto.getRandomValues(new Uint8Array(wasm.memory.buffer,ptr,n));
  return 0;
}}};
WebAssembly.instantiate(Uint8Array.from(atob(INK_WASM),c=>c.charCodeAt(0)),imports)
  .then(({instance})=>{wasm=instance.exports;wasm._initialize();indicators();paint()})
  .catch(e=>{console.error(e);say('Preview unavailable. Open the complete html folder in a recent browser.')});
