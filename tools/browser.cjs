const {chromium}=require('playwright');
const {pathToFileURL}=require('url'),assert=require('node:assert/strict');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.BROWSER_PATH||'/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge',headless:true,args:['--disable-background-networking']});
 try {
 for(const [width,height,colorScheme] of [[1280,820,'light'],[390,844,'dark'],[320,700,'light'],[960,740,'dark']]){
 const page=await browser.newPage({viewport:{width,height},colorScheme});
 const errors=[];
 page.on('pageerror',e=>errors.push(String(e)));page.on('console',m=>{if(m.type()==='error')errors.push(m.text())});
 await page.addInitScript(()=>{
 const writes=window.writes=[];
 const ch=window.mock=new EventTarget();
 ch.writeValueWithResponse=async bytes=>{if(bytes[0]!==0x42) writes.push([...bytes])};
 ch.stopNotifications=async()=>{window.retries++};
 ch.startNotifications=async ()=>{
  if(window.dropOnce){window.dropOnce=false;return}
  ch.value=new DataView(new ArrayBuffer(window.old ? 13 : window.legacy ? 17 : window.previous ? 18 : 20));ch.value.setUint8(7,window.old?2:18);
  if(!window.old) {ch.value.setUint16(13,2940,true);ch.value.setUint8(15,79);ch.value.setUint8(16,1);if(!window.legacy) ch.value.setUint8(17,1)}
  if(ch.value.byteLength===20) ch.value.setUint8(19,60);
  ch.dispatchEvent(new Event('characteristicvaluechanged'));
  if(!window.old){
   ch.value=new DataView(Uint8Array.from([44,0,4,0,0,1,102,1,15,1,75,13]).buffer);
   ch.dispatchEvent(new Event('characteristicvaluechanged'));
   ch.value.setUint8(2,100);
   ch.dispatchEvent(new Event('characteristicvaluechanged'));
  }
 };
 const device=new EventTarget();device.name='EPD-TEST';
 device.gatt={connect:async()=>{device.gatt.connected=true;return {getPrimaryService:async()=>({getCharacteristic:async()=>ch})}},disconnect:()=>{device.gatt.connected=false;device.dispatchEvent(new Event('gattserverdisconnected'))}};
 Object.defineProperty(navigator,'bluetooth',{value:{requestDevice:async()=>device}});
 });
 await page.goto(pathToFileURL(process.cwd()+'/html/index.html').href);
 await page.waitForFunction(()=>!document.querySelector('#save').disabled,null,{timeout:4000}).catch(()=>{throw Error(errors.join(','))});
 assert.equal(await page.textContent('#modes [aria-pressed=true]'),'Clock');
 assert.equal(await page.textContent('#send'),'Sync Clock');
 assert.ok(await page.isVisible('#time') && await page.isHidden('#week'));
 await page.fill('#day','2026-12-16');
 await page.fill('#time','08:36');
 assert.equal(await page.textContent('#power'),'Battery —');
 if(width===960){
   await page.evaluate(()=>{window.dropOnce=true;window.retries=0});
   await page.click('#connect');
   assert.ok(await page.isDisabled('#send'));
   await page.waitForFunction(()=>!document.querySelector('#send').disabled,null,{timeout:6500});
   assert.equal(await page.evaluate(()=>window.retries),1);
   console.log('Lost configuration recovered by BLE re-subscription');
 }
 if(width===390) await page.click('#connect');
 await page.evaluate(()=>document.activeElement.blur());
 await page.screenshot({path:'.build/page'+width+'.png',fullPage:true});
 const metrics=await page.evaluate(()=>[document.documentElement.scrollWidth,document.documentElement.scrollHeight]);
 console.log(width,metrics,errors);
 assert.ok(metrics[0]<=width);
 assert.equal(await page.locator('.case').evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(0, 0, 0)');
 for (const sel of ['html','body','.stage','#airrow','.control','.air']) {
   assert.equal(await page.locator(sel).evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(0, 0, 0)');
 }
 const frame=()=>page.locator('#view').evaluate(c=>c.toDataURL());
 await page.click('[data-mode="0"]');
 assert.equal(await page.textContent('#send'),'Send test card');
 assert.ok(await page.isHidden('#chart') && await page.isEnabled('#save'));
 const defaultCard=await frame();
 await page.click('[data-mode="2"]');
 const original=await frame();
 await page.click('#theme');
 assert.equal(await frame(),original);
 assert.equal(await page.locator('.case').evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(0, 0, 0)');
 if(width===1280) await page.locator('.case').screenshot({path:'.build/light-bezel.png'});
 for(const sel of ['html','body','.stage','#airrow','.control','.air']) {
   assert.equal(await page.locator(sel).evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(255, 255, 255)');
 }
 await page.evaluate(()=>document.activeElement.blur());
 await page.screenshot({path:'.build/white'+width+'.png',fullPage:true});
 await page.click('[data-mode="1"]');
 assert.equal(await page.textContent('#now'),'Today');
 await page.screenshot({path:'.build/cal'+width+'.png',fullPage:true});
 await page.fill('#day','2028-01-31');
 await page.click('#nextMonth');
 assert.equal(await page.inputValue('#day'),'2028-02-29');
 assert.equal(await page.textContent('#monthName'),'February 2028');
 await page.fill('#day','2025-02-01');assert.ok(await page.isDisabled('#prevMonth'));
 await page.fill('#day','2050-12-31');assert.ok(await page.isDisabled('#nextMonth'));
 await page.fill('#day','2026-12-16');
 await page.click('#theme');
 await page.click('[data-mode="2"]');
 assert.equal(await frame(),original);
 assert.deepEqual(await page.evaluate(()=>writes),[]);
 if(width===1280){
 await page.evaluate(()=>window.old=true);await page.click('#connect');assert.ok(await page.isDisabled('#send'));await page.click('#connect');
 await page.evaluate(()=>{window.old=false;window.legacy=true});await page.click('#connect');
 assert.ok(await page.isDisabled('#ledToggle'));await page.click('#connect');
 await page.evaluate(()=>{window.legacy=false;window.previous=true});await page.click('#connect');
 assert.ok(await page.isDisabled('#interval'));
 await page.click('[data-mode="1"]');
 assert.ok(await page.isDisabled('#airToggle'));
 await page.click('[data-mode="2"]');
 await page.click('#connect');await page.evaluate(()=>window.previous=false);await page.click('#connect');
 assert.ok(await page.isChecked('#ledToggle'));
 await page.click('#ledToggle');await page.click('#send');
 assert.deepEqual(await page.evaluate(()=>writes.pop().slice(6)),[2,1,0,0]);
 await page.click('#ledToggle');
 assert.equal(await page.textContent('#power'),'Battery 2.94 V');
 assert.deepEqual(await page.locator('.air dd').allTextContents(),['358','4','0','27.1','33.1']);
 await page.screenshot({path:'.build/connected.png',fullPage:true});
 assert.equal(await page.textContent('#mood'),'Fair comfort');
 await page.evaluate(()=>{
   const f=Uint8Array.from([44,2,89,0,81,3,233,1,54,1,244,0]);
   f[11]=-f.reduce((a,b)=>a+b);
   window.mock.value=new DataView(f.buffer);
   window.mock.dispatchEvent(new Event('characteristicvaluechanged'));
 });
 assert.equal(await page.locator('.air .high').count(),3);
 assert.ok(await page.isVisible('#alert'));
 assert.ok(await page.locator('.air .high dd').evaluateAll(nodes=>nodes.every(n=>getComputedStyle(n).color!==getComputedStyle(document.querySelector('#alert')).color)));
 assert.equal(await page.textContent('#mood'),'Uncomfortable');
 await page.screenshot({path:'.build/high.png',fullPage:true});
 await page.click('#airToggle');
 assert.ok(await page.isHidden('.air'));
 await page.click('#send');
 await page.screenshot({path:'.build/plain.png',fullPage:true});
 await page.click('#airToggle');await page.click('#send');
 assert.deepEqual(await page.evaluate(()=>writes.map(w=>[w[0],...w.slice(6)])),[[32,2,0,1,0],[32,2,1,1,0]]);
 await page.selectOption('#interval','15');await page.click('#send');
 await page.click('[data-mode="1"]');
 assert.equal(await page.inputValue('#interval'),'60');
 await page.selectOption('#week','1');await page.selectOption('#interval','120');
 await page.click('#send');
 await page.click('#airToggle');await page.click('#send');
 assert.ok(await page.isHidden('#interval'));
 await page.click('[data-mode="2"]');
 assert.equal(await page.inputValue('#interval'),'15');
 assert.ok(await page.isChecked('#airToggle'));
 assert.deepEqual(await page.evaluate(()=>writes.slice(2).map(w=>w.slice(6))),[[2,1,1,15],[1,1,1,120,1],[1,0,1,120,1]]);
 await page.evaluate(()=>{
   const cfg=Uint8Array.from([20,19,6,5,4,3,2,18,255,255,7,1,1,124,11,79,1,1,15,248]);
   window.mock.value=new DataView(cfg.buffer);
   window.mock.dispatchEvent(new Event('characteristicvaluechanged'));
 });
 await page.click('[data-mode="1"]');
 assert.ok(!await page.isChecked('#airToggle'));
 await page.click('#airToggle');
 assert.equal(await page.inputValue('#interval'),'120');
 await page.click('[data-mode="0"]');await page.setInputFiles('#file','docs/ink/clock.png');await page.waitForFunction(()=>document.querySelector('#send').textContent==='Send Photo' && !document.querySelector('#send').disabled);
 await page.click('#send');assert.equal(await page.evaluate(()=>writes.at(-1)[0]),5);
 const stats=await page.evaluate(()=>[0,1].map(p=>writes.filter(w=>w[0]===48&&(w[1]&1)===p).reduce((n,w)=>n+w.length-2,0)));
 assert.deepEqual(stats,[4736,4736]);
 const dl=page.waitForEvent('download');await page.click('#save');console.log((await dl).suggestedFilename(),stats);
 const original=await frame();
 await page.click('#chart');
 assert.equal(await page.textContent('#send'),'Send test card');
 const card=await frame();
 assert.equal(card,defaultCard);
 assert.notEqual(original,card);
 await page.evaluate(()=>writes.length=0);
 await page.click('#send');
 const coverage=await page.evaluate(()=>{
   const raw=pen.getImageData(0,0,W,H).data;
   return [0,1].map(p=>{
     const bytes=writes.filter(w=>w[0]===48&&(w[1]&1)===p).flatMap(w=>w.slice(2));
     if(bytes.length!==4736) throw Error('Missing plane');
     const counts=Array(8).fill(0);
     for(let y=0;y<H;y++) for(let x=0;x<W;x++){
       const k=4*(y*W+x),ink=inks.findIndex(c=>c.every((v,j)=>v===raw[k+j]));
       const bit=x*128+127-y;
       const on=!(bytes[bit>>3]&(128>>(bit&7)));
       if(ink<0 || on!==(ink===p+1)) throw Error('Unexpected ink or orientation');
       const row=y-(p?86:19);
       if(on && row>=0 && row<32 && x>=6 && (x-6)%36<32) counts[Math.floor((x-6)/36)]++;
     }
     return counts;
   });
 });
 for(const row of coverage) assert.deepEqual(row,[0,144,288,432,592,736,880,1024]);
 const download=page.waitForEvent('download');
 await page.click('#save');
 await (await download).saveAs('.build/ink-steps.png');
 console.log('Black / red coverage',coverage);
 await page.click('#chart');
 assert.equal(await frame(),original);
 await page.click('#connect');assert.ok(await page.isDisabled('#send'));
 assert.equal(await page.textContent('#power'),'Battery —');
 assert.equal(await page.textContent('#co2'),'—');
 }
 await page.click('[data-mode="3"]');
 assert.equal(await page.textContent('#send'),'Send Text');
 assert.ok(await page.isHidden('#airrow') && await page.isHidden('#dates'));
 await page.fill('#copyText','');
 assert.ok(await page.isDisabled('#save'));
 await page.fill('#copyText','Paper\n墨水屏');
 await page.fill('#fontPx','36');
 await page.selectOption('#face','serif');
 await page.selectOption('#foreground','2');
 assert.ok(await page.isEnabled('#save'));
 assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 const sample=await page.evaluate(()=>{
   const pix=pen.getImageData(0,0,W,H).data;
   const colors=new Set();
   for(let i=0;i<pix.length;i+=4) colors.add(pix.slice(i,i+4).join(','));
   return [...colors].sort();
 });
 assert.deepEqual(sample,['194,32,24,255','255,255,255,255']);
 await page.locator('#view').scrollIntoViewIfNeeded();
 const rect=await page.locator('#view').boundingBox();
 const left=Number(await page.inputValue('#leftPx'));
 await page.mouse.move(rect.x+rect.width/2,rect.y+rect.height/2);
 await page.mouse.down();await page.mouse.move(rect.x+rect.width/2+rect.width*10/296,rect.y+rect.height/2);await page.mouse.up();
 assert.equal(Number(await page.inputValue('#leftPx')),left+10);
 await page.click('#centerText');
 assert.equal(Number(await page.inputValue('#leftPx')),left);
 await page.fill('#fontPx','128');
 assert.ok(await page.isDisabled('#save'));
 await page.fill('#fontPx','36');
 await page.selectOption('#foreground','0');
 assert.equal(await page.inputValue('#background'),'1');
 await page.selectOption('#background','0');
 await page.selectOption('#foreground','2');
 await page.fill('#copyText','Slow down.\nTake a breath.');
 await page.screenshot({path:'.build/text'+width+'.png',fullPage:true});
 if(width===1280){
   await page.click('#connect');
   await page.evaluate(()=>writes.length=0);
   await page.click('#send');
   assert.ok(await page.evaluate(()=>{
     const expected=planes(pen.getImageData(0,0,W,H).data);
     return writes[0][0]===1 && writes.at(-1)[0]===5 && expected.every((bytes,p)=>{
       const sent=writes.filter(w=>w[0]===48&&(w[1]&1)===p).flatMap(w=>w.slice(2));
       return sent.length===4736 && bytes.every((b,i)=>b===sent[i]);
     });
   }));
   const png=page.waitForEvent('download');await page.click('#save');
   assert.equal((await png).suggestedFilename(),'ink-text.png');
   await page.click('#connect');
 }
 await page.click('[data-mode="2"]');
 await page.click('#node summary');
 assert.ok(await page.isDisabled('#saveNode'));
 assert.ok(!await page.isChecked('#homeToggle'));
 assert.match(await page.textContent('#homePower'),/External power required/);
 assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(width===1280){
   await page.evaluate(()=>{
     mock.writeValueWithResponse=async bytes=>{
       writes.push([...bytes]);
       const notify=(op,flags)=>{
         mock.value=new DataView(Uint8Array.from([0x42,3,op,0,flags,5,0x8a,0,2,2,-3,16,61,6,13,0,7,19,1,op===1?15:0,66,74]).buffer);
         mock.dispatchEvent(new Event('characteristicvaluechanged'));
       };
       if(bytes[0]===0x42) notify(0,0);
       if(bytes[0]===0x43 && bytes[1]&128) notify(2,window.homeReply||16);
       if(bytes[0]===0x44) notify(1,239);
     };
     writes.length=0;
   });
   await page.click('#connect');
   await page.waitForFunction(()=>!document.querySelector('#saveNode').disabled);
   assert.ok(await page.isHidden('#wifiName'));
   assert.ok(await page.isVisible('#bleLink'));
   assert.ok(await page.isHidden('#uartLink'));
   assert.ok(await page.isHidden('#wifiLink'));
   await page.click('#sampleNow');
   assert.match(await page.textContent('#nodeState'),/HomeKit online/);
   assert.match(await page.textContent('#forecast'),/BJ.*☁.*13.8/);
   assert.match(await page.textContent('#wifiLink'),/Connected/);
   assert.match(await page.textContent('#uartLink'),/Verified/);
   await page.click('[data-mode="1"]');
   assert.match(await page.textContent('#forecast'),/Today.*-3.*Tomorrow.*Rain.*Day 3.*Clear/s);
   await page.screenshot({path:'.build/weather-calendar.png',fullPage:true});
   await page.click('[data-mode="2"]');
   await page.screenshot({path:'.build/weather-clock.png',fullPage:true});
   await page.click('#optionalNet summary');
   await page.fill('#wifiName','Lab Test');
   await page.fill('#wifiPass','test-wifi-1234');
   assert.ok(await page.isChecked('#weatherOn'));
   assert.equal(await page.inputValue('#cityName'),'北京');
   await page.fill('#cityName','');
   await page.click('#saveNode');
   assert.match(await page.textContent('#profileState'),/Turn off weather/);
   assert.equal(await page.locator('#latitude,#longitude,#locate').count(),0);
   await page.fill('#cityName','上海');
   await page.selectOption('#locationMode','ip');
   assert.ok(await page.isHidden('#cityName'));
   await page.selectOption('#locationMode','city');
   assert.equal(await page.locator('#paperKey').count(),0);
   const crypto=require('node:crypto');
   await page.evaluate(()=>{mock.service={getCharacteristic:async()=>({readValue:async()=>{throw new Error('Cancelled')}})}});
   await page.click('#saveNode');
   await page.waitForFunction(()=>document.querySelector('#profileState').textContent.startsWith('Pairing not completed'));
   assert.equal(await page.evaluate(()=>writes.filter(a=>a[0]===67).length),0);
   const {publicKey,privateKey}=crypto.generateKeyPairSync('rsa',{modulusLength:2048});
   await page.evaluate(der=>{
     mock.service={getCharacteristic:async uuid=>{
       if(!uuid.startsWith('62750004'))throw Error('Wrong pairing characteristic');
       return {readValue:async()=>new DataView(Uint8Array.from(der).buffer)};
     }};
   },[...publicKey.export({type:'spki',format:'der'})]);
   await page.click('#pairMac');
   await page.waitForFunction(()=>document.querySelector('#pairState').textContent.startsWith('Paired.'));
   assert.equal(await page.evaluate(()=>writes.filter(a=>a[0]===67).length),0);
   await page.click('#saveNode');
   await page.waitForFunction(()=>document.querySelector('#profileState').textContent.startsWith('Saved.'),null,{timeout:3000});
   const parts=await page.evaluate(()=>writes.filter(b=>b[0]===67));
   assert.ok(parts.length>1 && parts.every((b,i)=>b.length<=20 && b[1]===(i|(i===parts.length-1?128:0))));
   const frame=Buffer.from(parts.flatMap(b=>b.slice(2)));
   const key=crypto.privateDecrypt({key:privateKey,oaepHash:'sha256'},frame.subarray(0,256));
   const data=frame.subarray(256);
   const decipher=crypto.createDecipheriv('aes-256-gcm',key,data.subarray(0,12));
   decipher.setAuthTag(data.subarray(-16));
   const profile=JSON.parse(Buffer.concat([decipher.update(data.subarray(12,-16)),decipher.final()]));
   assert.ok(!('host' in profile) && !('ha' in profile));assert.equal(profile.city,'上海');assert.equal(profile.byIP,false);assert.ok(!('lat' in profile || 'lon' in profile));
   assert.equal(profile.pass,'test-wifi-1234');assert.ok(profile.ntp && profile.wx);
   assert.equal(await page.inputValue('#wifiPass'),'');
   await page.selectOption('#locationMode','ip');
   const ipFrame=Buffer.from(await page.evaluate(async()=>(await profilePackets()).flatMap(b=>[...b.slice(2)])));
   const ipKey=crypto.privateDecrypt({key:privateKey,oaepHash:'sha256'},ipFrame.subarray(0,256));
   const ipCipher=crypto.createDecipheriv('aes-256-gcm',ipKey,ipFrame.subarray(256,268));
   ipCipher.setAuthTag(ipFrame.subarray(-16));
   const ipProfile=JSON.parse(Buffer.concat([ipCipher.update(ipFrame.subarray(268,-16)),ipCipher.final()]));
   assert.ok(ipProfile.byIP && !('city' in ipProfile || 'lat' in ipProfile || 'lon' in ipProfile));
   await page.click('#sampleNow');
   assert.match(await page.textContent('#nodeState'),/HomeKit online.*13.8/);
   assert.ok(await page.isChecked('#homeToggle'));
   await page.click('#homeToggle');
   await page.waitForFunction(()=>document.querySelector('#homeNote').textContent.startsWith('Disabled.'));
   assert.ok(!await page.isChecked('#homeToggle'));
   await page.evaluate(()=>{window.homeReply=80;writes.length=0});
   page.once('dialog',d=>d.dismiss());
   await page.click('#homeToggle');
   assert.ok(!await page.isChecked('#homeToggle'));
   assert.equal(await page.evaluate(()=>writes.length),0);
   page.once('dialog',d=>{assert.match(d.message(),/External power required/);return d.accept()});
   await page.click('#homeToggle');
   await page.waitForFunction(()=>document.querySelector('#homeNote').textContent.startsWith('Enabled.'));
   assert.ok(await page.isChecked('#homeToggle'));
   assert.ok(await page.isVisible('#homePower'));
   const toggle=Buffer.from(await page.evaluate(()=>writes.filter(b=>b[0]===67).flatMap(b=>b.slice(2))));
   const tk=crypto.privateDecrypt({key:privateKey,oaepHash:'sha256'},toggle.subarray(0,256));
   const dec=crypto.createDecipheriv('aes-256-gcm',tk,toggle.subarray(256,268));
   dec.setAuthTag(toggle.subarray(-16));
   const change=JSON.parse(Buffer.concat([dec.update(toggle.subarray(268,-16)),dec.final()]));
   assert.deepEqual(change,{v:1,rev:change.rev,hk:true,switchOnly:true});
   const count=await page.evaluate(()=>writes.filter(a=>a[0]===67).length);
   await page.evaluate(()=>device.gatt.disconnect());
   await page.waitForFunction(()=>document.querySelector('#pairState').textContent.startsWith('Reconnected.'),null,{timeout:5000});
   assert.equal(await page.evaluate(()=>writes.filter(a=>a[0]===67).length),count);
   await page.click('#connect');
   assert.ok(await page.isHidden('#connections'));
   console.log('Encrypted profile, ordered chunks, storage confirmation, weather and HomeKit status OK');
 }
 await page.click('#node summary');
 assert.ok(await page.isVisible('#airrow'));
 assert.ok(!/[\u4e00-\u9fff]/.test(await page.innerText('body')));
 await page.click('#theme');
 await page.reload();
 assert.equal(await page.locator('html').getAttribute('data-theme'),'light');
 await page.click('footer a');
 await page.waitForSelector('#connectbutton');
 assert.equal(await page.locator('html').getAttribute('data-theme'),'light');
 await page.click('#theme');
 assert.equal(await page.locator('html').getAttribute('data-theme'),'dark');
 assert.ok(!/[\u4e00-\u9fff]/.test(await page.innerText('body')));
 assert.deepEqual(errors,[]);await page.close();
 }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)});
