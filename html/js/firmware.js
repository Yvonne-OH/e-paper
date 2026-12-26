// Paper firmware transports. No network fetches, persistent keys or local storage.
const PaperFirmware=(()=>{
 const dfu=0xfe59, nordic=i=>'8ec9000'+i+'-f315-4f60-9fb8-838830daea50';
 const esp=i=>'5070000'+i+'-3284-4c91-8646-b9c11c673852';
 const hex=a=>Array.from(a,n=>n.toString(16).padStart(2,'0')).join('');
 const digest=async bytes=>new Uint8Array(await crypto.subtle.digest('SHA-256',bytes));
 const le=n=>Uint8Array.of(n,n>>>8,n>>>16,n>>>24);
 const u32=(b,i)=>new DataView(b.buffer,b.byteOffset,b.length).getUint32(i,true);
 function check(ok,msg){if(!ok) throw Error(msg)}
 function crc32(b){
   let c=-1;
   for(const v of b){
     c^=v;
     for(let i=0;i<8;i++) c=(c>>>1)^((c&1)?0xedb88320:0);
   }
   return (~c)>>>0;
 }
 // Limit both compressed input and expanded output. Only application ZIPs.
 async function unzip(b){
   const v=new DataView(b.buffer,b.byteOffset,b.length), f=i=>v.getUint16(i,true);
   const end=b.length-22;
   check(end>=0 && u32(b,end)===0x06054b50 && f(end+10)===3,'Choose an application-only Nordic ZIP with three entries.');
   let p=u32(b,end+16);
   const files=new Map();
   for(let i=0;i<3;i++){
     check(u32(b,p)===0x02014b50 && !(f(p+8)&1),'Invalid or encrypted ZIP.');
     const method=f(p+10), sum=u32(b,p+16), len=u32(b,p+20), size=u32(b,p+24);
     const name=new TextDecoder().decode(b.slice(p+46,p+46+f(p+28)));
     const h=u32(b,p+42), start=h+30+f(h+26)+f(h+28);
     check(!files.has(name) && u32(b,h)===0x04034b50 && start+len<=end && size<=53248 && [0,8].includes(method),'Invalid ZIP entry.');
     let a=b.slice(start,start+len);
     if(method===8){
       const stream=new Blob([a]).stream().pipeThrough(new DecompressionStream('deflate-raw')).getReader();
       a=new Uint8Array(size);
       let n=0;
       try{while(true){
         const {value,done}=await stream.read();
         if(done) break;
         a.set(value,n);n+=value.length;
       }}finally{await stream.cancel()}
       check(n===size,'Incomplete ZIP entry.');
     }
     check(a.length===size && crc32(a)===sum,'ZIP checksum mismatch.');
     files.set(name,a);
     p+=46+f(p+28)+f(p+30)+f(p+32);
   }
   return files;
 }
 function fields(b){
   let i=0;
   function read(){
     let n=0;
     for(let k=0;k<5 && i<b.length;k++){
       const a=b[i++]; n+=(a&127)*2**(7*k);
       if(a<128) return n;
     }
     throw Error('Invalid Nordic init packet.');
   }
   const out={};
   while(i<b.length){
     const t=read(), id=t>>>3;
     check(id>0 && !(id in out) && [0,2].includes(t&7),'Unsupported DFU field.');
     if(t&2){
       const len=read();check(i+len<=b.length,'Truncated DFU packet.');
       out[id]=b.slice(i,i+len); i+=len;
     }else out[id]=read();
   }
   return out;
 }
 async function inspect(kind,b){
   check(b.length && b.length<=0x1f0000,'Empty or oversized file.');
   if(kind==='esp'){
     check(b.length>=1024 && b[0]===233 && b[12]===5 && b[13]===0 && b[23]===1 &&
       u32(b,32)===0xabcd5432,'Select an ESP32-C3 application BIN, not a merged image.');
     const target=new TextDecoder('latin1').decode(b).match(/PaperC3-OTA1-[a-f0-9]{64}/)?.[0];
     check(target,'Select an OTA-enabled PaperNode application.');
     check(hex(await digest(b.subarray(0,-32)))===hex(b.subarray(-32)),'ESP image hash mismatch.');
     return {bin:b,target,sha:hex(await digest(b))};
   }
   check(b.length<131072,'Nordic ZIP is too large.');
   const files=await unzip(b);
   const app=JSON.parse(new TextDecoder().decode(files.get('manifest.json'))).manifest.application;
   const bin=files.get(app?.bin_file), dat=files.get(app?.dat_file);
   check(bin?.length>=512 && dat?.length<=512 && u32(bin,0)===0x20006000 &&
     u32(bin,4)>=0x19001 && u32(bin,4)<0x19000+bin.length,'Incorrect nRF52811 application layout.');
   const signed=fields(fields(dat)[2]), cmd=fields(signed[1]), init=fields(cmd[2]), hash=fields(init[8]);
   check(signed[2]===0 && signed[3]?.length===64 && cmd[1]===1 && init[2]===52 &&
     hex(init[3])==='a602' && !init[4] && !init[5] && !init[6] && !init[9] &&
     init[7]===bin.length && hash[1]===3,'Expected signed S112 7.3.0 application only.');
   const sha=await digest(bin);
   check(hex(hash[2])===hex(sha.slice().reverse()),'Nordic firmware hash mismatch.');
   // Public verification key from the installed bootloader. Never load a private key here.
   const raw=Uint8Array.from(atob('BBhRrgtxuKSN0nweencA5oxlVeWlUXuJ/pjK63OOmT/PVV4hbJb+BvKzezSN+MHA/m8Z97W8492gWA4MGcfjIgg='),c=>c.charCodeAt(0));
   const key=await crypto.subtle.importKey('raw',raw,{name:'ECDSA',namedCurve:'P-256'},false,['verify']);
   const sig=signed[3].slice();sig.subarray(0,32).reverse();sig.subarray(32).reverse();
   check(await crypto.subtle.verify({name:'ECDSA',hash:'SHA-256'},key,sig,cmd[2]),'Signature does not match the Paper bootloader.');
   return {bin,dat,version:init[1],sha:hex(sha)};
 }
 async function control(ch,opcode,args=[],button=false){
   let timer,listener;
   const ack=new Promise((resolve,reject)=>{
     listener=e=>{
       const v=e.target.value,b=new Uint8Array(v.buffer,v.byteOffset,v.byteLength);
       if(b[0]!== (button?0x20:0x60) || b[1]!==opcode) return;
       if(b[2]!==1) reject(Error('DFU rejected command '+opcode+' (status '+hex(b.slice(2))+').'));
       else resolve(b.slice(3));
     };
     ch.addEventListener('characteristicvaluechanged',listener);
     timer=setTimeout(()=>reject(Error('No DFU acknowledgement. Reconnect to the bootloader and retry the same ZIP.')),20000);
   });
   try{
     const [,answer]=await Promise.all([ch.writeValueWithResponse(Uint8Array.of(opcode,...args)),ack]);
     return answer;
   }finally{clearTimeout(timer);ch.removeEventListener('characteristicvaluechanged',listener)}
 }
 async function transferNordic(ctrl,packet,image,progress){
   await ctrl.startNotifications();
   const op=(n,a)=>control(ctrl,n,a);
   await op(2,[0,0]);
   for(const [type,b] of [[1,image.dat],[2,image.bin]]){
     const r=await op(6,[type]),max=u32(r,0);
     check(max>0 && max<=65536 && (type===2 || b.length<=max),'Invalid DFU object size.');
     let pos=u32(r,4);
     const match=pos<=b.length && crc32(b.subarray(0,pos))===u32(r,8);
     if(type===1 && (!match || pos!==b.length)) pos=0;
     if(type===2 && !match){
       check(pos<=b.length && pos%max,'Different interrupted image. Use the original ZIP.');
       pos-=pos%max;
     }
     if(pos && (pos===b.length || pos%max===0)){
       try{await op(4)}catch(e){
         if(type!==2 || pos===b.length || !e.message.includes('status 08)')) throw e;
       }
     }
     while(pos<b.length){
       const base=pos-pos%max,end=Math.min(b.length,base+max);
       if(pos===base) await op(1,[type,...le(end-base)]);
       while(pos<end){
         const next=Math.min(end,pos+20);
         await packet.writeValueWithoutResponse(b.subarray(pos,next));
         // A completed no-response write may still be queued on macOS.
         // Pace packets so the Nordic bootloader can drain the queue before CRC.
         await new Promise(resolve=>setTimeout(resolve,12));
         pos=next;
       }
       const c=await op(3);
       check(u32(c,0)===pos && u32(c,4)===crc32(b.subarray(0,pos)),'DFU CRC mismatch. Retry the same ZIP.');
       await op(4);
       if(type===2) progress(pos);
     }
   }
 }
 async function transferEsp(ch,bin,key,progress){
   for(let i=0;i<bin.length;i+=4096){
     const iv=new Uint8Array(12);iv.set(le(i));
     const end=Math.min(bin.length,i+4096);
     const cipher=new Uint8Array(await crypto.subtle.encrypt({name:'AES-GCM',iv},key,bin.subarray(i,end)));
     for(let p=0;p<cipher.length;p+=128) await ch.writeValueWithResponse(cipher.subarray(p,p+128));
     const ack=await ch.readValue();
     check(ack.byteLength===5 && ack.getUint32(1,true)===end && ack.getUint8(0)===(end===bin.length?1:0),'ESP flash verification failed.');
     progress(end);
   }
   await ch.writeValueWithResponse(Uint8Array.of(0xa5));
   check((await ch.readValue()).getUint8(0)===2,'ESP boot slot not confirmed.');
 }
 return {dfu,nordic,esp,hex,inspect,control,transferNordic,transferEsp,crc32,le};
})();
