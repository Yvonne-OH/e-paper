(() => {
 const F=PaperFirmware, target=$('fwTarget'), file=$('fwFile'), prep=$('fwPrepare'), send=$('fwSend');
 const status=t=>$('fwStatus').textContent=t;
 let image=null,session=null,running=false,generation=0;
 const isESP=()=>target.value==='esp';
 function ui(){
   const esp=isESP();
   target.disabled=file.disabled=running;
   prep.disabled=running || !image;
   send.disabled=running || !image || (esp && !session);
   prep.textContent=esp?'Authorize via Paper':'Enter DFU mode';
   send.textContent=esp?'Select ESP32 & install':'Select DFU & install';
   $('fwPick').textContent=file.files[0]?.name || (esp?'Choose BIN…':'Choose ZIP…');
   file.accept=esp?'.bin':'.zip';
   $('fwNote').textContent=esp?'Choose a private PaperNode.ino.bin built for this device. The first installation requires USB and the dual-slot layout. HomeKit pauses during transfer.':'Choose a signed application ZIP for S112 7.3.0. If already in DFU mode, skip the first step. After interruption, use the same ZIP.';
 }
 function meter(n){
   const total=image?.bin.length || 1;
   $('fwProgress').value=n/total;
   $('fwPercent').textContent=Math.floor(n*100/total)+'%';
 }
 function reset(){
   generation++; image=session=null;
   $('fwMeta').textContent='';meter(0);ui();
   status('Choose firmware to check it locally.');
 }
 target.onchange=()=>{file.value='';reset()};
 file.onchange=async()=>{
   reset();
   const f=file.files[0],id=generation;
   if(!f) return;
   try{
     if(f.size>0x1f0000) throw Error('File too large.');
     const parsed=await F.inspect(target.value,new Uint8Array(await f.arrayBuffer()));
     if(id!==generation) return;
     image=parsed;
     $('fwMeta').textContent=(isESP()?'ESP32-C3':'nRF52811 · v'+image.version)+' · '+image.bin.length.toLocaleString('en-US')+' bytes · SHA-256 '+image.sha.slice(0,16)+'…';
     status('File checked. Connect to Paper above, then '+(isESP()?'authorize the update.':'enter DFU mode.'));
     ui();
   }catch(e){if(id===generation) status('Cannot use this file. '+e.message)}
 };
 async function task(action){
   if(running || !image) return;
   if(busy || pairing) return status('Wait for the current operation to finish.');
   if(!navigator.bluetooth) return status('Open in desktop Chrome or Edge with Bluetooth enabled.');
   running=busy=true;controls();ui();
   try{await action()}
   catch(e){status(e.message || 'Bluetooth transfer failed.')}
   finally{running=busy=false;controls();ui()}
 }
 prep.onclick=()=>task(async()=>{
   if(!compatible || !channel || !device?.gatt.connected) throw Error('Connect to Paper at the top of this page first.');
   if(!confirm('Keep external power connected. Restart '+(isESP()?'ESP32-C3 in update mode?':'nRF52811 in DFU mode?'))) return;
   reconnectUntil=0;
   if(!isESP()){
     status('Entering Nordic Secure DFU…');
     const service=await device.gatt.getPrimaryService(F.dfu);
     const chars=await service.getCharacteristics();
     const button=chars.find(c=>[F.nordic(3),F.nordic(4)].includes(c.uuid));
     if(!button) throw Error('No buttonless DFU service. Reconnect to Paper or select the bootloader directly.');
     await button.startNotifications();
     await F.control(button,1,[],true);
     status('Select the advertising DFU bootloader now. Keep external power connected.');
     return;
   }
   if(!nodeSupported) throw Error('Open Apple Home and request readings to check PaperLink first.');
   session=null;
   const key=crypto.getRandomValues(new Uint8Array(32));
   const encrypted=await encryptSettings({v:1,rev:Date.now(),ota:F.hex(key),sha:image.sha,size:image.bin.length,target:image.target},channel,$('fwStatus'));
   const handle=await crypto.subtle.importKey('raw',key,'AES-GCM',false,['encrypt']);
   key.fill(0);
   if(!channel || !nodeSupported) throw Error('Reconnect to Paper.');
   status('Waiting for ESP32 authorization…');
   busy=false;
   await exchange(2,encrypted);
   reconnectUntil=0;
   session=handle;
   status('Within 2 minutes, select Paper-'+image.sha.slice(0,4).toUpperCase()+' to install. If it expires, authorize again.');
 });
 send.onclick=()=>task(async()=>{
   const esp=isESP();
   if(!confirm('Install this '+(esp?'ESP32-C3':'nRF52811')+' application? Keep power connected and leave this page open.')) return;
   meter(0);
   const selected=await navigator.bluetooth.requestDevice({filters:[{services:[esp?F.esp(1):F.dfu]}]});
   let started=false;
   try{
     if(esp && selected.name && selected.name!=='Paper-'+image.sha.slice(0,4).toUpperCase()) throw Error('Wrong ESP32 update session.');
     const server=await selected.gatt.connect(), service=await server.getPrimaryService(esp?F.esp(1):F.dfu);
     status('Transferring and checking firmware…');
     if(esp){
       const ch=await service.getCharacteristic(F.esp(2));
       started=true;
       await F.transferEsp(ch,image.bin,session,meter);
     }else{
       const ctrl=await service.getCharacteristic(F.nordic(1)), packet=await service.getCharacteristic(F.nordic(2));
       started=true;
       await F.transferNordic(ctrl,packet,image,meter);
     }
     status('Transfer acknowledged. Wait for restart, then reconnect and request readings to verify.');
   }catch(e){
     throw Error(e.message+' '+(esp?'Check Paper after restart. Authorize again before retrying.':'If interrupted, reconnect to DFU with the same ZIP.'));
   }finally{
     if(started && esp) session=null;
     if(selected.gatt.connected && selected!==device) selected.gatt.disconnect();
   }
 });
 window.addEventListener('beforeunload',e=>{if(running){e.preventDefault();e.returnValue=''}});
 reset();
})();
