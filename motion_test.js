// Offline 120 Hz viewer test. Model decoded frames, animation callbacks and
// lossless replacement without touching USB or reading any Mac display.
const fs=require('node:fs'), assert=require('node:assert/strict'),vm=require('node:vm')
const js=fs.readFileSync('Source/viewer.html','utf8').split('<script>')[1].split('</script>')[0]
let ticks=[],decoderConfig,decoder,drawn=[],closed=0
const context={drawImage(f,x,y,w,h){drawn.push([f.timestamp,w,h])}}
const canvas={style:{},getContext:()=>context}
const document={querySelector:x=>x==='canvas'?canvas:{style:{}},body:{getBoundingClientRect:()=>({width:1400,height:876})},addEventListener(){}}
const test=vm.createContext({console,devicePixelRatio:2,document,performance,AbortController,
 navigator:{userAgent:'(abc; wv)'},location:{hash:'#fixture'},history:{replaceState(){}},sessionStorage:{setItem(){}},
 setInterval:()=>1,window:{addEventListener(){}},ResizeObserver:class{observe(){}},
 requestAnimationFrame:f=>ticks.push(f),fetch:async()=>({ok:true}),EncodedVideoChunk:class {constructor(o){Object.assign(this,o)}},
 VideoDecoder:class{constructor({output}){this.output=output;decoder=this}
 configure(c){decoderConfig=c}
 decode(c){assert.equal(c.duration,8333);this.output({timestamp:c.timestamp,displayWidth:1920,displayHeight:1202,close(){closed++}})}}})
const run=s=>vm.runInContext(s,test)
run(js.slice(0,js.indexOf('retry.onclick=async')>=0?js.indexOf('retry.onclick=async'):js.indexOf('retry.onclick=start')))
run('frameUS=8333;running=true;stop=new AbortController();panel.hidden=true')
function submit(i){
 let b=Buffer.alloc(32)
 b.write('AVC1');b.writeUInt32BE(i,4);b.writeUInt32BE(2800,8);b.writeUInt32BE(1752,12)
 b.writeUInt32BE((1920<<16)|(1202<<1)|(i===1?1:0),16)
 b.set([0,0,0,1,0x67,100,0,52],20)
 test.payload=b;run('avc(payload)')
}
function tick(){const a=ticks;ticks=[];for(const f of a)f()}
submit(1)
assert.equal(decoderConfig.codedWidth,1920);assert.equal(decoderConfig.codedHeight,1202)
tick()
assert.deepEqual(drawn,[[8333,2800,1752]])
submit(2);submit(3);submit(4);tick()
assert.equal(run('seq'),3)
tick();tick()
assert.equal(run('seq'),4);assert.equal(run('paints'),3);assert.equal(run('vidCount'),4)
submit(5);run('discardVideo();presented(6,true)');tick()
assert.equal(run('seq'),6);assert.equal(drawn.length,3);assert.equal(closed,5)
assert.equal(run('settled'),true)
console.log('120 Hz timestamps, native canvas, pacing, frame disposal and lossless replacement passed')
// An update with disjoint changes must not touch surrounding text and icons.
let clipRects=[],ops=[]
Object.assign(context,{save(){},restore(){},clip(){},beginPath(){clipRects=[]},rect(...r){clipRects.push(r)},drawImage(f,...xy){ops.push(xy)}})
const region=Buffer.alloc(172)
region.writeUInt32BE((128<<16)+64,0)
for(let j=2;j<5;j++)region[4+j*6]=0x38
region[4+5*6]=0x80
test.mask=region
run('paintRegion({displayWidth:2304,displayHeight:1440},2800,1752,mask)')
assert.deepEqual(clipRects,[[192,128,192,192],[448,320,64,64]])
assert.deepEqual(ops,[[128,64,2304,1440]])
region.writeUInt32BE(0xffffffff,0)
run('paintRegion({displayWidth:2304,displayHeight:1440},2800,1752,mask)')
assert.deepEqual(ops.at(-1),[0,0,2800,1752])
console.log('Native crop and full-screen motion use the same precise clip boundaries')
// A delayed video output must never flash while an overlapping click
// repair is being decoded. Simulate a slow PNG decode and an AVC burst.
;(async()=>{
 let deliver
 test.createImageBitmap=()=>new Promise(resolve=>{deliver=resolve})
 test.Blob=Blob
 const p=Buffer.alloc(24)
 p.write('RGB2');p.writeUInt32BE(9,4);p.writeUInt32BE(2800,8);p.writeUInt32BE(1752,12);p.writeUInt32BE(1,16)
 p.writeUInt16BE(640,20);p.writeUInt16BE(320,22)
 test.repair=p
 let n=ops.length
 submit(7)
 const pending=run('lossless(repair)')
 submit(8);tick()
 assert.equal(ops.length,n);assert.equal(run('readyFrames.length'),0)
 deliver({close(){}})
 await pending
 assert.equal(run('seq'),9)
 assert.deepEqual(ops.at(-1),[0,0,64,64,640,320,64,64])
 submit(8);tick()
 assert.equal(ops.length,n+1)
 submit(10);tick()
 assert.equal(run('seq'),10)
 submit(11)
 const drag=Buffer.alloc(204);drag.write('AVC1');drag.writeUInt32BE(12,4);
 drag.writeUInt32BE(2800,8);drag.writeUInt32BE(1752,12)
 drag.writeUInt32BE((1920<<16)|0xc000|(1202<<1)|1,16)
 region.copy(drag,20);drag.set([0,0,0,1,0x67,100,0,52],192)
 test.drag=drag;run('decoder=null;avc(drag)')
 assert.equal(decoderConfig.codedHeight,1202)
 assert.equal(run('seq'),12);assert.equal(run('readyFrames.length'),0)
 tick();assert.equal(run('seq'),12)
 const warm=Buffer.alloc(32)
 warm.write('AWM1');warm.writeUInt32BE(13,4);warm.writeUInt32BE(2800,8);warm.writeUInt32BE(1752,12)
 warm.writeUInt32BE((1920<<16)|(1202<<1)|1,16)
 warm.set([0,0,0,1,0x67,100,0,52],20)
 test.warm=warm
 const beforeWarm=ops.length,oldCount=run('vidCount')
 run('avc(warm)');tick();assert.equal(run('seq'),13);assert.equal(ops.length,beforeWarm);assert.equal(run('vidCount'),oldCount)
 drag.writeUInt32BE(14,4);run('avc(drag)');assert.equal(run('seq'),14);assert.equal(ops.length,beforeWarm+1)
 console.log('Warm-up invisible, first drag still immediate')
 console.log('First drag drawn on decoder callback, older frames discarded')
 console.log('Late video discarded before, during and after a click repair. Motion resumed.')
})().catch(e=>{console.error(e);process.exitCode=1})
