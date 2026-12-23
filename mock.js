const fs=require('fs'),vm=require('vm')
const code=fs.readFileSync('Source/viewer.html','utf-8').split('<script>')[1].split('</script>')[0]
const frames=[0,1,2].map(n=>{let packet=fs.readFileSync('test'+n+'.bin'),size=Buffer.alloc(4);size.writeUInt32BE(packet.length);return Buffer.concat([size,packet])})
const document={querySelector:()=>({style:{},getContext:()=>({drawImage(){}})}),body:{getBoundingClientRect:()=>({width:1400,height:876})},addEventListener(){},fullscreenElement:true}
const urls=[]; const ctx={performance,setInterval,clearInterval,navigator:{wakeLock:{request:async()=>null}},AbortController,Uint8Array,TextDecoder,Blob,console,document,devicePixelRatio:2,location:{hash:'#test'},history:{replaceState(){}},sessionStorage:{setItem(){}},ResizeObserver:class{observe(){}},requestAnimationFrame:fn=>setImmediate(fn),window:{addEventListener(){}},createImageBitmap:async()=>({close(){}}),setTimeout,clearTimeout,fetch:async (url)=>{
 urls.push(url)
 if(url.includes('/drawn/'))return {}
 let data=url.includes('pointer')?[Buffer.from('P 35 50 1400 876\n')]:frames
 return {ok:true,headers:{get:k=>'1'},body:{getReader:()=>({read:async()=>data.length?{value:data.shift(),done:false}:new Promise(()=>{})})}}
}}
vm.runInNewContext(code,ctx)
setTimeout(()=>{
 const assert=require('assert')
 assert(urls.includes('/pointer/test'))
 assert(urls.includes('/drawn/test/2800/1752/2800/1752/1/1/3/1/1/1/0/0/0/1/0/0/0'))
 console.log('Initial display, 2 incremental frames and pointer acknowledged')
 process.exit()
},350)
