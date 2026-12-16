// Renders screens of web/closer.js without a browser, for checking the layout: node tests/render.js <outdir>
const fs=require('fs'),vm=require('vm');
const out=process.argv[2]||'.';
let last=null;const handlers={};const btns=[];
const canvas={getContext:()=>({createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),putImageData:(im)=>{last=im}})};
const devEl={getBoundingClientRect:()=>({top:0,bottom:100,height:100}),addEventListener(){},dataset:{}};
const root={querySelector:(s)=>s==='canvas.lcd'?canvas:devEl,querySelectorAll:()=>btns};
const ctx={document:{querySelector:()=>root,querySelectorAll:()=>[root.querySelector('.fz-dev')],documentElement:{lang:process.env.LANGX||'en'}},
 addEventListener:(n,f)=>{handlers[n]=f},innerHeight:100,localStorage:{getItem:()=>null,setItem:()=>{}},Math,JSON,Set,Array,String,parseInt,Object,Uint8Array,Uint8ClampedArray};
vm.runInNewContext(fs.readFileSync(__dirname+'/../web/closer.js','utf8'),ctx);
const key=k=>{handlers.keydown({key:k,target:{closest:()=>null},preventDefault(){}});handlers.keyup({key:k})};
const dump=n=>{const d=last.data;let s='';for(let i=0;i<128*64;i++)s+=d[i*4]===28?'1':'0';fs.writeFileSync(out+'/'+n+'.txt',s)};
dump('title');key('Enter');dump('card1');for(let i=0;i<45;i++)key('Enter');dump('card46');for(let i=0;i<50;i++)key('Enter');dump('card96');
for(let i=0;i<24;i++)key('Enter');dump('card120');key('Enter');dump('end');key('Escape');dump('title2');key('ArrowDown');key('ArrowDown');key('Enter');key('ArrowUp');key('ArrowUp');key('Enter');dump('card_nl');
