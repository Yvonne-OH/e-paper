// Only the nRF exposes GATT. The provisioning public key requires authenticated pairing.
// Network settings are a write-only encrypted profile for the ESP32.
let nodeSupported=false, waiting=null, pairing=false;
$('offset').value=-new Date().getTimezoneOffset();
let linkBits=0, weatherNow='', daily='', ageNote='';
const condition=w=>w===0?'Clear':w<=3?'Cloudy':w<=48?'Fog':w<=67?'Rain':w<=77?'Snow':w<=82?'Rain':w<=86?'Snow':'Storm';
function nodeControls(){
 const connected=!!channel;
 $('bleLink').textContent=connected?'Connected':'Disconnected';
 for(const id of ['bleLink','uartLink','wifiLink']){
   const el=$(id);
   el.closest('div').hidden=!connected || !/^(Verified|Connected)/.test(el.textContent);
 }
 $("connections").hidden=!connected;
 const outlook=mode===1?daily:weatherNow;
 $('forecastBox').hidden=!scheduled() || !outlook;
 if($('forecast').dataset.text!==outlook){
   $('forecast').dataset.text=outlook;
   $('forecast').replaceChildren(...outlook.split('\n').map(t=>{const el=document.createElement('span');el.textContent=t;return el}));
 }
 $('forecast').title=ageNote;
 wasm?.setLinks(linkBits|(connected?16:0),-1,0,0,0);
 $('homeToggle').disabled=$('pairMac').disabled=$('sampleNow').disabled=$('saveNode').disabled=pairing || busy || !channel || !compatible || !nodeSupported;
}
let homeOn=false;
function showHome(on,label){
 homeOn=on;
 $('homeToggle').checked=on;
 $('homeState').textContent=label;
 $('homeHelp').hidden=!on;
 $('homeCard').hidden=!on || location.protocol!=='file:';
}
function resetNode(){
 showHome(false,'Off by default');
 $('homeNote').textContent='Save Wi-Fi first. This switch preserves your network settings.';
 nodeSupported=false;
 linkBits=0; daily=weatherNow=ageNote='';
 $('uartLink').textContent='Not checked';
 $('wifiLink').textContent='Unknown';
 waiting?.reject(Error('Disconnected.'));
 $('nodeState').textContent='Connect to Paper first.';
 $('profileState').textContent='';
 $('pairState').textContent='Pair before saving Wi-Fi settings. No network changes.';
 wasm?.setWeather(0,-1);
 nodeControls();
}
async function checkNode(){
 if(!channel || !compatible || busy || nodeSupported || !schedules) return;
 $('nodeState').textContent='Checking Paper firmware…';
 try{
   await channel.writeValueWithResponse(Uint8Array.of(0x42));
   const source=channel;
   setTimeout(()=>{if(channel===source && !nodeSupported) $('nodeState').textContent='PaperLink firmware required.'},3000);
 }catch{$('nodeState').textContent='Connection failed. Reconnect to Paper.'}
}
$('node').ontoggle=checkNode;
function nodeMessage(v){
 const v3=v.byteLength===22 && v.getUint8(1)===3;
 const v2=v3 || (v.byteLength===20 && v.getUint8(1)===2);
 const tag=v3?String.fromCharCode(v.getUint8(20),v.getUint8(21)):'';
 const city=/^[A-Z]{2}$/.test(tag)?tag:'';
 if(!(v2 || (v.byteLength===9 && v.getUint8(1)===1)) || v.getUint8(0)!==0x42) return false;
 nodeSupported=true;
 const op=v.getUint8(2),code=v.getUint8(3),flags=v.getUint8(4),sky=v.getUint8(8);
 const err=['','No wake response','Reply timed out','Frame checksum or sequence error','Invalid sensor frame','Controller busy','Incomplete configuration','Sensor timed out','Check firmware, settings or computer time','Unsupported request','Pairing required. Reconnect and save again.'];
 const info=[];
 if(flags&8) info.push('Sample verified');
 if(flags&32) info.push(flags&1?'Wi-Fi connected':'Wi-Fi failed');
 if((op===1 || op===3) && !code && !(flags&32)) info.push('Wi-Fi not configured');
 if(flags&128) info.push(flags&2?'Clock synchronized':'Time unavailable');
 if((op===2 && flags&16) || ((op===1 || op===3 || op===0) && (flags&104))){
   const on=!!(flags&64);
   showHome(on,!on?'Off':flags&16?'Starting…':flags&4?'Online':'Waiting for Wi-Fi');
   if(on && !(flags&16)) info.push(flags&4?'HomeKit online':'HomeKit starting');
 }
 if(v2 && v.getUint8(18)===255 && flags&1) info.push('Weather unavailable. Check the city or try Device IP.');
 if(sky<100) info.push('Outside '+(v.getInt16(6,true)/10).toFixed(1)+' °C · WMO '+sky);
 if(code!==5 && code!==6){
   linkBits=v2?v.getUint8(19):((op?1:0)|(op && !code?2:0)|(flags&32?4:0)|(flags&1?8:0));
   const stamp=op?' · '+new Date().toLocaleTimeString([], {hour:'2-digit',minute:'2-digit',hour12:false}):'';
   const verified=!!(linkBits&2);
   $('uartLink').textContent=!(linkBits&1)?'Not checked':(verified?'Verified':err[code]||'No reply')+stamp;
   $('wifiLink').textContent=!verified?'Unknown':op===2 || (flags&16)?'Check on next wake':!(linkBits&4)?'Not configured':(linkBits&8?'Connected':'Failed')+stamp;
   const age=v2?v.getUint8(18):0;
   daily=weatherNow=age===255?'Unavailable':'';
   ageNote='';
   wasm?.setWeather(v.getInt16(6,true),sky,city?v.getUint16(20,true):0);
   if(sky<100){
     const icon=w=>w===0?'☀':w<=3?'☁':w<=48?'≋':w<=67?'☂':w<=77?'❄':w<=82?'☂':w<=86?'❄':'ϟ';
     const prefix=city?city+' · ':'';
     weatherNow=prefix+icon(sky)+' '+condition(sky)+' · '+(v.getInt16(6,true)/10).toFixed(1)+' °C';
     if(v2 && age && age!==255){
       ageNote='Cache age at last wake · '+(age-1)+' min';
       const rows=[];
       for(let i=0;i<3;i++){
         const j=9+i*3,w=v.getUint8(j),lo=v.getInt8(j+1),hi=v.getInt8(j+2);
         wasm?.setLinks(linkBits|16,i,w,lo,hi);
         rows.push(['Today','Tomorrow','Day 3'][i]+' · '+icon(w)+' '+condition(w)+' · '+lo+'–'+hi+' °C');
       }
       daily=prefix+rows.join('\n');
       if(age>1) info.push(ageNote);
     }
   }
 }
 $('nodeState').textContent=code?(err[code]||'Request failed'):info.join(' · ')||'PaperLink ready';
 if(waiting && (op===waiting.op || (!op&&code))){
   if(code) waiting.reject(Error($('nodeState').textContent));
   else if(op!==2 || flags&16) waiting.resolve();
 }
 nodeControls();
 if(scheduled()) paint();
 return true;
}
async function exchange(op,packets){
 const ch=channel;
 if(!ch || busy || !nodeSupported) return;
 busy=true; controls();
 $('uartLink').textContent='Requesting…'; nodeControls();
 $('nodeState').textContent=op===1?'Waking ESP32…':'Sending encrypted profile…';
 let timer;
 const ack=new Promise((resolve,reject)=>{
   waiting={op,resolve,reject};
   timer=setTimeout(()=>reject(Error('No device confirmation. Retry when idle.')),55000);
 });
 ack.catch(()=>{});
 try {
   for(const bytes of packets) await ch.writeValueWithResponse(bytes);
   await ack;
 } catch(e){
   if(channel && $('uartLink').textContent==='Requesting…') $('uartLink').textContent='No confirmation';
   throw e;
 } finally {clearTimeout(timer); waiting=null;busy=false;controls()}
}
$('sampleNow').onclick=async()=>{
 try{await exchange(1,[Uint8Array.of(0x44)])}
 catch(e){$('nodeState').textContent=e.message}
};
async function pairingKey(source,note){
 reconnectUntil=Date.now()+90000;
 note.textContent='If prompted, enter the code on Paper in the Bluetooth dialog.';
 let pub;
 try{
   const characteristic=await source.service.getCharacteristic('62750004-d828-918d-fb46-b6c11c675aec');
   const der=await characteristic.readValue();
   pub=await crypto.subtle.importKey('spki',der,{name:'RSA-OAEP',hash:'SHA-256'},false,['wrapKey']);
 }catch(e){
   if(channel!==source) throw Error('Bluetooth disconnected during pairing. Check the connection before saving again.');
   throw Error(e.name==='NotFoundError'?'Pairing firmware required. Reconnect to refresh services.':'Pairing not completed. Check the code on Paper and retry.');
 }
 if(source!==channel) throw Error('Reconnect and try again.');
 return pub;
}
$('pairMac').onclick=async()=>{
 if(pairing || busy || !nodeSupported || !channel) return;
 const note=$('pairState');
 pairing=busy=true;controls();
 try{
   await pairingKey(channel,note);
   note.textContent='Paired. You can now save network settings.';
 }catch(e){note.textContent=e.message}
 finally{pairing=busy=false;controls()}
};
const locationHint='Enter a city or choose Device IP. Turn off weather to skip it.';
function updateLocation(){
 const on=$('weatherOn').checked && !$('clearNet').checked;
 const ip=$('locationMode').value==='ip';
 $('weatherLocation').hidden=!on;
 $('cityRow').hidden=ip;
 $('cityName').disabled=!on || ip;
 $('cityTag').disabled=!on || ip;
 $('cityTag').parentElement.hidden=ip;
 $('cityTag').placeholder=$('cityName').value.trim()==='北京'?'BJ':'Auto';
 $('locationNote').textContent=ip?'UAPI estimates your city from the ESP32 network’s public IP when it requests weather. A VPN may change the result.':'Use a Chinese city or district name for best results.';
 if($('profileState').textContent===locationHint) $('profileState').textContent='';
}
$('cityName').addEventListener('input',()=>{$('cityTag').value=''});
for(const id of ['weatherOn','clearNet','locationMode','cityName']) $(id).addEventListener('input',updateLocation);
updateLocation();
async function profilePackets(){
 const source=channel;
 const val=id=>$(id).value, enc=new TextEncoder();
 const p={v:1,rev:Date.now(),ssid:'',tz:Number(val('offset'))};
 if(!$('clearNet').checked){
  Object.assign(p,{ssid:val('wifiName'),pass:val('wifiPass'),ntp:$('ntp').checked,wx:$('weatherOn').checked});
  if(!p.ssid || enc.encode(p.ssid).length>32 || enc.encode(p.pass).length>63)
    throw Error('Enter a Wi-Fi name up to 32 bytes and a password up to 63 bytes.');
  if(p.wx){
    p.byIP=val('locationMode')==='ip';
    if(!p.byIP){
      p.city=val('cityName').trim();
      const tag=val('cityTag').trim().toUpperCase();
      if(tag) p.abbr=tag;
      if(!p.city) throw Error(locationHint);
      if(enc.encode(p.city).length>72) throw Error('Use a shorter city name.');
    }
  }

 }
 return encryptSettings(p,source,$('profileState'));
}
async function encryptSettings(p,source,note){
 const enc=new TextEncoder();
 const pub=await pairingKey(source,note);
 const key=await crypto.subtle.generateKey({name:'AES-GCM',length:256},true,['encrypt']);
 const wrapped=await crypto.subtle.wrapKey('raw',key,pub,'RSA-OAEP');
 const iv=crypto.getRandomValues(new Uint8Array(12));
 const cipher=await crypto.subtle.encrypt({name:'AES-GCM',iv},key,enc.encode(JSON.stringify(p)));
 if(channel!==source || wrapped.byteLength!==256) throw Error('Reconnect and try again.');
 const bytes=Uint8Array.from([...new Uint8Array(wrapped),...iv,...new Uint8Array(cipher)]);
 if(bytes.length>768) throw Error('Settings exceed 768 bytes. Shorten the fields.');
 const packets=[];
 for(let i=0;i<bytes.length;i+=18) packets.push(Uint8Array.from([0x43,i/18|(i+18>=bytes.length?128:0),...bytes.slice(i,i+18)]));
 return packets;
}
$('nodeForm').onsubmit=async e=>{
 e.preventDefault();
 const note=$('profileState');
 if(pairing || busy || !nodeSupported || !channel) return;
 pairing=true;busy=true;controls();
 try{
  const packets=await profilePackets();
  busy=false;
  note.textContent='Saving encrypted settings…';
  if(!nodeSupported||busy) throw Error('Connect to an idle Paper first.');
  await exchange(2,packets);
  $('wifiPass').value='';
  note.textContent=$('clearNet').checked?'Network settings cleared.':'Saved. Choose Request readings to test the connection.';
  $('clearNet').checked=false; updateLocation();
 }catch(e){note.textContent=e.message}
 finally{pairing=false;busy=false;controls()}
};

$('homeToggle').onchange=async()=>{
 const on=$('homeToggle').checked, previous=homeOn, note=$('homeNote');
 $('homeToggle').checked=previous;
 if(pairing || busy || !channel || !nodeSupported) return;
 if(on && !confirm('External power required. HomeKit increases power consumption and keeps Wi-Fi on. Is Paper plugged into continuous external power?')) return;
 pairing=true;busy=true;controls();
 try{
   note.textContent='Saving HomeKit setting…';
   const packets=await encryptSettings({v:1,rev:Date.now(),switchOnly:true,hk:on},channel,note);
   busy=false;
   if(!channel || !nodeSupported) throw Error('Reconnect to Paper.');
   await exchange(2,packets);
   if(homeOn!==on) throw Error('Setting not confirmed. Request readings to check.');
   note.textContent=on?'Enabled. Keep external power connected. Wait 10 seconds, then request readings.':'Disabled. Deep sleep restored between requests.';
 }catch(e){note.textContent=e.message+' Check saved Wi-Fi and request readings.'}
 finally{pairing=false;busy=false;controls()}
};
