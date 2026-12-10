import fs from 'node:fs'; import jpeg from './node_modules/jpeg-js/index.js';
import {GifReader} from './node_modules/omggif/omggif.js';
const [f,kind]=process.argv.slice(2); const b=fs.readFileSync(f); const fr=[];
if(kind==='pjv'){const n=b.readUInt32LE(12);for(let i=0;i<n;i++)fr.push(b.subarray(16+i*24576,16+(i+1)*24576));}
else if(kind==='pjm'){for(let p=4;p+8<=b.length;){const l=b.readUInt32LE(p);const d=jpeg.decode(b.subarray(p+8,p+8+l),{useTArray:true}).data;const o=Buffer.alloc(24576);for(let i=0;i<8192;i++){o[i*3]=d[i*4];o[i*3+1]=d[i*4+1];o[i*3+2]=d[i*4+2];}fr.push(o);p+=8+l;}}
else{const r=new GifReader(b);const px=new Uint8Array(128*64*4);for(let i=0;i<r.numFrames();i++){r.decodeAndBlitFrameRGBA(i,px);const o=Buffer.alloc(24576);for(let j=0;j<8192;j++){o[j*3]=px[j*4];o[j*3+1]=px[j*4+1];o[j*3+2]=px[j*4+2];}fr.push(o);}}
let s=0,c=0,ch=0;for(let i=1;i<fr.length;i++)for(let j=0;j<24576;j++){const d=Math.abs(fr[i][j]-fr[i-1][j]);s+=d;c++;if(d>2)ch++;}
console.log(kind,'mean |frame-to-frame diff| =',(s/c).toFixed(3),' pixels-channels changing >2:',(100*ch/c).toFixed(1)+'%');
