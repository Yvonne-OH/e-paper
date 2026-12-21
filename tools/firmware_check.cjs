// Run after building the DFU zip and ESP application. No device access.
const {chromium}=require('playwright');
const assert=require('node:assert/strict'),fs=require('node:fs'),{pathToFileURL}=require('node:url');
(async()=>{
 const zip=process.argv[2]||'.build/Paper-nRF52811-v27.zip';
 const bin=process.argv[3]||'.build/bleota/PaperNode.ino.bin';
 const browser=await chromium.launch({executablePath:process.env.BROWSER_PATH||'/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge',headless:true});
 try{
 const page=await browser.newPage();
 const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto(pathToFileURL('html/index.html').href);
 await page.click('#firmware summary');
 for(const width of [320,390,1280]){
   await page.setViewportSize({width,height:820});
   await page.locator('#firmware').scrollIntoViewIfNeeded();
   assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
   await page.locator('#firmware').screenshot({path:'.build/firmware-'+width+'.png'});
 }
 await page.setInputFiles('#fwFile',zip);
 await page.waitForFunction(()=>!$('fwPrepare').disabled);
 const result=await page.evaluate(async()=>{
   const F=PaperFirmware, file=await $('fwFile').files[0].arrayBuffer();
   const image=await F.inspect('nrf',new Uint8Array(file));
   const verify=(cond,msg)=>{if(!cond) throw Error(msg)};
   verify(F.crc32(new TextEncoder().encode('123456789'))===0xcbf43926,'crc32');
   const ctrl=new EventTarget();
   ctrl.startNotifications=async()=>{};
   let type,received,limit,completed,fail=false;
   const packet={writeValueWithoutResponse:async bytes=>{
     verify(bytes.length<=20 && received.length+bytes.length<=limit,'packet size');
     received.push(...bytes);
   }};
   ctrl.writeValueWithResponse=async req=>{
     let body=[];
     const op=req[0];
     if(op===6){
       type=req[1];completed=0;
       received=type===2?Array.from(image.bin.slice(0,4200)):[];
       limit=type===2?8192:0;
       body=[...F.le(type===1?512:4096),...F.le(received.length),...F.le(F.crc32(received))];
     }else if(op===1){
       limit=received.length+new DataView(req.buffer).getUint32(2,true);
     }else if(op===3){
       body=[...F.le(received.length),...F.le(F.crc32(received)+(fail?1:0))];
     }else if(op===4){
       verify(limit===received.length,'execute size');
       completed=limit;
     }
     ctrl.value=new DataView(Uint8Array.of(96,op,1,...body).buffer);
     ctrl.dispatchEvent(new Event('characteristicvaluechanged'));
   };
   await F.transferNordic(ctrl,packet,image,()=>{});
   verify(completed===image.bin.length && image.bin.every((v,i)=>received[i]===v),'resume mismatch');
   const resumed=completed;fail=true;
   try{await F.transferNordic(ctrl,packet,image,()=>{});throw Error('bad CRC accepted')}catch(e){verify(e.message.includes('CRC mismatch'),'expected rejection')}
   return resumed;
 });
 assert.equal(result,fs.statSync('.build/ink029.bin').size);
 await page.selectOption('#fwTarget','esp');
 await page.setInputFiles('#fwFile',zip);
 await page.waitForFunction(()=>$('fwStatus').textContent.includes('Cannot use'));
 assert.ok(await page.isDisabled('#fwSend'));
 await page.setInputFiles('#fwFile',bin);
 await page.waitForFunction(()=>!$('fwPrepare').disabled);
 const count=await page.evaluate(async()=>{
   const F=PaperFirmware;
   const bytes=new Uint8Array(await $('fwFile').files[0].arrayBuffer());
   const {bin}=await F.inspect('esp',bytes);
   const key=await crypto.subtle.generateKey({name:'AES-GCM',length:256},false,['encrypt','decrypt']);
   let offset=0,state=0,block=[];
   const ch={writeValueWithResponse:async packet=>{
      if(state===1 && packet.length===1 && packet[0]===165){state=2;return}
      block.push(...packet);
      const n=Math.min(4096,bin.length-offset);
      if(block.length===n+16){
        const iv=new Uint8Array(12);iv.set(F.le(offset));
        const decoded=new Uint8Array(await crypto.subtle.decrypt({name:'AES-GCM',iv},key,Uint8Array.from(block)));
        if(!decoded.every((v,i)=>v===bin[offset+i])) throw Error('flash mismatch');
        offset+=n;block=[];if(offset===bin.length) state=1;
      }
   },readValue:async()=>new DataView(Uint8Array.of(state,...F.le(offset)).buffer)};
   await F.transferEsp(ch,bin,key,()=>{});
   if(state!==2) throw Error('missing commit');
   bin[256]^=1;
   try{await F.inspect('esp',bin);throw Error('invalid bin accepted')}catch(e){if(!e.message.includes('hash mismatch')) throw e}
   return offset;
 });
 assert.equal(count,fs.statSync(bin).size);assert.deepEqual(errors,[]);
 console.log('Browser mock DFU resume, CRC rejection, ESP encrypted roundtrip, corruption rejection, layouts OK:',result,count);
 // Drive the real buttons through the encrypted PaperLink authorization and BLE chooser.
 page.on('dialog',d=>d.accept());
 await page.evaluate(async()=>{
   const F=PaperFirmware;
   const pair=await crypto.subtle.generateKey({name:'RSA-OAEP',hash:'SHA-256',modulusLength:2048,publicExponent:Uint8Array.of(1,0,1)},true,['wrapKey','unwrapKey']);
   const pub=await crypto.subtle.exportKey('spki',pair.publicKey);
   let parts=[],key,offset=0,block=[],state=0,plan;
   const original=new Uint8Array(await $('fwFile').files[0].arrayBuffer());
   const ch={
     service:{getCharacteristic:async()=>({readValue:async()=>new DataView(pub)})},
     writeValueWithResponse:async b=>{
       if(b[0]!==67) throw Error('Unexpected message');
       parts.push(...b.slice(2));
       if(!(b[1]&128)) return;
       const buf=Uint8Array.from(parts);
       const aes=await crypto.subtle.unwrapKey('raw',buf.slice(0,256),pair.privateKey,{name:'RSA-OAEP'},'AES-GCM',false,['decrypt']);
       plan=JSON.parse(new TextDecoder().decode(await crypto.subtle.decrypt({name:'AES-GCM',iv:buf.slice(256,268)},aes,buf.slice(268))));
       if('ssid' in plan || !plan.target.startsWith('PaperC3-OTA1-') || plan.size!==original.length) throw Error('Bad plan');
       key=await crypto.subtle.importKey('raw',Uint8Array.from(plan.ota.match(/../g),v=>parseInt(v,16)),'AES-GCM',false,['decrypt']);
       const ack=new Uint8Array(20);ack.set([66,2,2,0,16,1,0,0,255]);
       nodeMessage(new DataView(ack.buffer));
     }
   };
   channel=ch;device={gatt:{connected:true}};compatible=nodeSupported=true;
   const writer={writeValueWithResponse:async b=>{
     if(state===1 && b.length===1 && b[0]===165){state=2;return}
     block.push(...b);
     const size=Math.min(4096,original.length-offset);
     if(block.length===size+16){
       const iv=new Uint8Array(12);iv.set(F.le(offset));
       const bytes=new Uint8Array(await crypto.subtle.decrypt({name:'AES-GCM',iv},key,Uint8Array.from(block)));
       if(!bytes.every((v,i)=>v===original[offset+i])) throw Error('wrong bytes');
       offset+=size;block=[];if(offset===original.length) state=1;
     }
   },readValue:async()=>new DataView(Uint8Array.of(state,...F.le(offset)).buffer)};
   Object.defineProperty(navigator,'bluetooth',{value:{requestDevice:async options=>{
     if(options.filters[0].services[0]!==F.esp(1)) throw Error('wrong UUID');
     return {name:'Paper-'+plan.sha.slice(0,4).toUpperCase(),gatt:{connect:async()=>({getPrimaryService:async()=>({getCharacteristic:async()=>writer})})}};
   }}});
 });
 await page.click('#fwPrepare');
 await page.waitForFunction(()=>!$('fwSend').disabled,null,{timeout:5000}).catch(async()=>{throw Error(await page.textContent('#fwStatus'))});
 await page.click('#fwSend');
 await page.waitForFunction(()=>$('fwStatus').textContent.startsWith('Transfer acknowledged'),null,{timeout:9000}).catch(async()=>{throw Error(await page.textContent('#fwStatus'))});
 assert.equal(await page.textContent('#fwPercent'),'100%');
 assert.deepEqual(errors,[]);
 console.log('Encrypted PaperLink authorization and two-step browser install verified with a simulated ESP32.');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
