const fs=require('fs'),zlib=require('zlib'),assert=require('assert')
const out=Buffer.alloc(2800*1752*3),expect=Buffer.alloc(out.length)
for(let j=0;j<3;j++){
 const p=fs.readFileSync('test'+j+'.bin')
 assert.equal(p.toString('ascii',0,4),'RGB1')
 const n=p.readUInt32BE(16),png=p.subarray(20+n*4),w=png.readUInt32BE(16),h=png.readUInt32BE(20)
 const off=png.indexOf('IDAT'),rgb=zlib.inflateSync(png.subarray(off+4,off+4+png.readUInt32BE(off-4)))
 const stride=w*3+1
 for(let y=0;y<h;y++){
  assert.equal(rgb[y*stride],1)
  for(let i=4;i<stride;i++)rgb[y*stride+i]+=rgb[y*stride+i-3]
  if(!n)rgb.copy(out,y*w*3,y*stride+1,(y+1)*stride)
 }
 for(let k=0;k<n;k++){
  const x=p.readUInt16BE(20+4*k),y=p.readUInt16BE(22+4*k)
  for(let dy=0;dy<Math.min(1752-y,64);dy++){
   const pos=(Math.floor(k/32)*64+dy)*stride+1+(k%32)*64*3
   rgb.copy(out,((y+dy)*2800+x)*3,pos,pos+Math.min(64,2800-x)*3)
  }
 }
 for(let y=0;y<1752;y++)for(let x=0;x<2800;x++){
  if(j==1&&x>1200&&x<2750)continue
  if(j==2&&x<2795&&y<1750)continue
  const o=(y*2800+x)*3
  expect[o]=(x+y+j)*137;expect[o+1]=Math.floor(x/2)+j;expect[o+2]=(x^y)+j
 }
 assert(out.equals(expect));console.log('Pass',n,'tiles',out.length,'bytes')
}
