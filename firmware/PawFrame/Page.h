#pragma once
const char PAGE[] PROGMEM = R"paw(<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>爪印小相馆</title>
<style>
body{max-width:620px;margin:auto;padding:32px 18px;background:#faf6ed;color:#332f28;font:16px/1.6 system-ui}small{letter-spacing:3px;color:#89694e}h1{margin:6px 0}button,select,input{font:inherit;max-width:100%;margin:6px 0}button,select{border:0;border-radius:12px;padding:9px 14px;background:#e8decb;color:inherit}#send{background:#963655;color:white}section{background:white;padding:18px;border-radius:18px}canvas{border-radius:12px;display:block;max-width:100%}#grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(112px,1fr));gap:12px}#grid button{padding:5px 0;background:none;color:#87503e}output{display:block;padding:12px 0;color:#963655}button:disabled{opacity:.45}
*{box-sizing:border-box}body{background:#f5eff3;color:#39293d;padding:20px 15px}small{color:#933950}h1{font-family:serif}p{font-size:14px;color:#725969}button{cursor:pointer}textarea,input[type=datetime-local]{width:100%;font:inherit;background:#fbf6f8;border:1px solid #dec9d1;padding:8px;border-radius:10px}#grid{grid-template-columns:repeat(auto-fill,minmax(145px,1fr))}#grid>div{background:white;border-radius:16px;padding:10px;font-size:13px;text-align:center}canvas{margin:auto;image-rendering:pixelated}#grid button{display:block;width:100%;background:#f4e8ee;border-radius:15px}dialog{padding:18px;width:min(90vw,380px);border:0;border-radius:20px;color:inherit}dialog::backdrop{background:#26152a99}#ok,#send{color:white;background:#963655}#ok{float:right}#err{font-size:14px;color:#963655}#remove{background:none;color:#905665;font-size:13px}#faces{display:flex;justify-content:center;gap:6px}#faces canvas{width:48%;height:auto}#story2{display:block;margin:6px 0}#import{background:white;padding:14px;border-radius:16px}summary{cursor:pointer;color:#963655;font-weight:bold}
</style>
<small>PAWFRAME / 1.3</small><h1>爪印小相馆</h1>
<p>按拍摄时间从早到晚排列，时间未知的照片排在最后。编辑时请保持热点连接。</p><details id="import"><summary>＋ 导入新照片</summary>
<section><input id="pick" type="file" accept="image/*" multiple><br>
<select id="fit"><option>完整显示 · 暖白边</option><option>居中填满相框</option></select>
<p>单张导入可以补填日期和故事。批量导入按各自拍摄时间生成相纸。</p>
<div id="edits" hidden>拍摄时间 <input type="datetime-local" id="when"><br>
<textarea id="story" style="width:100%;font:inherit" rows="2" maxlength="60" placeholder="在相纸背面写一句话（选填）"></textarea></div>
<canvas id="preview" width="128" height="128" hidden style="display:none"></canvas>
<button id="send">导入所选照片</button><output id="status" role="status"></output></section>
</details><h3 id="count">正在读取照片…</h3>
<dialog id="editor"><div id="faces"><canvas width="128" height="128" id="front"></canvas><canvas width="128" height="128" id="back"></canvas></div>
<p id="tips"></p><label>拍摄时间<input id="dt" type="datetime-local" min="0001-01-01T00:00" max="9999-12-31T23:59"></label>
<label>背面故事<textarea id="story2" rows="3" maxlength="60" placeholder="写下那一天的故事，最多 60 字"></textarea></label>
<p id="err" role="status"></p><button id="cancel">取消</button><button id="ok">保存并排序</button><div><button id="remove">移除照片</button></div></dialog><div id="grid"></div>
<p>完成后按 K5 回到相册。</p>
<script>
const el=id=>document.getElementById(id), msg=t=>el('status').textContent=t;
async function request(url,opt){
 const r=await fetch(url,{cache:'no-store',...opt});
 if(!r.ok)throw Error(await r.text());return r
}
function pack(data){
 const out=new Uint8Array(32768);
 for(let i=0,j=0;i<data.length;i+=4){
  const v=((data[i]&248)<<8)|((data[i+1]&252)<<3)|(data[i+2]>>3);
  out[j++]=v>>8;out[j++]=v&255
 }
 return out
}
function exif(buf){
 try{
 const v=new DataView(buf);if(v.getUint16(0)!==0xffd8)return '';
 for(let p=2;p+10<v.byteLength;){
 const tag=v.getUint16(p),len=v.getUint16(p+2);if(tag===0xffda||len<2)break;
 if(tag===0xffe1&&v.getUint32(p+4)===0x45786966){
 const start=p+10,le=v.getUint16(start)===0x4949,u16=i=>v.getUint16(start+i,le),u32=i=>v.getUint32(start+i,le);
 function field(i,id){for(let j=0;j<Math.min(u16(i),2048);j++){let a=i+2+j*12;if(u16(a)===id)return u32(a+8)}return 0}
 let sub=field(u32(4),0x8769),a=sub&&field(sub,0x9003);if(!a)return '';
 const raw=String.fromCharCode(...new Uint8Array(buf,start+a,19));
 if(/^\d{4}:\d\d:\d\d \d\d:\d\d:\d\d$/.test(raw)){let date=raw.slice(0,10).replaceAll(':','-')+'T'+raw.slice(11,16);let t=document.createElement('input');t.type='datetime-local';t.value=date;return t.value}
 }p+=2+len
 }
 }catch{}return ''
}

async function convert(file){
 const img=new Image(),url=URL.createObjectURL(file);
 try{
 img.src=url;await img.decode();
 const single=el('pick').files.length===1;
 const dt=single?el('when').value:exif(await file.slice(0,524288).arrayBuffer());
 const c=el('preview'),x=c.getContext('2d');
 c.style.display='block';c.style.width='min(100%,256px)';c.hidden=false;
 x.fillStyle='#fffaf5';x.fillRect(0,0,128,128);
 const s=(el('fit').selectedIndex?Math.max:Math.min)(120/img.width,104/img.height);
 const w=img.width*s,h=img.height*s;
 x.save();x.beginPath();x.rect(4,4,120,104);x.clip();x.imageSmoothingQuality='high';x.drawImage(img,(128-w)/2,56-h/2,w,h);x.restore();
 const bytes=compose(pack(x.getImageData(0,0,128,128).data),dt,single?el('story').value:'',false,false);
 paint(bytes,c);return bytes
 }finally{URL.revokeObjectURL(url)}
}
const CARD=34816, SIZE=CARD+256;
let version='',editing=null;
function paint(bytes,c,back=false){
 const g=c.getContext('2d'),d=g.createImageData(128,128);
 for(let i=0;i<16384;i++){
 const v=back?(bytes[32768+(i>>3)]&(128>>(i&7))?0x49cb:0xffde):bytes[2*i]*256+bytes[2*i+1];
 d.data.set([v>>8&248,v>>3&252,(v&31)<<3,255],4*i)
 }
 g.putImageData(d,0,0)
}
function compose(raw,dt,story,keepDate,keepStory){
 const out=new Uint8Array(SIZE);out.set(raw.subarray(0,CARD));
 const t=dt?dt.slice(0,16).replace('T',' ').replaceAll('-','.'):'时间未知';
 const c=document.createElement('canvas');c.width=c.height=128;const g=c.getContext('2d');
 if(!keepDate){
 g.fillStyle='#fffaf5';g.fillRect(0,0,128,128);g.fillStyle='#36283e';g.font='9px monospace';g.fillText(t,4,121,86);
 out.set(pack(g.getImageData(0,0,128,128).data).subarray(110*256,124*256),110*256)
 }
 g.fillStyle='white';g.fillRect(0,0,128,128);g.fillStyle='black';g.font='bold 9px monospace';g.fillText(t,6,14,116);g.fillRect(6,19,116,1);
 const clean=Array.from(story.replace(/[\r\n]/g,' ')).slice(0,60).join('');
 const words=Array.from(clean||'日常');g.font='11px sans-serif';
 for(let j=0;j<6;j++)g.fillText(words.slice(j*10,j*10+10).join(''),8,35+j*14,112);
 g.fillText('PawFrame',7,122);
 const bits=g.getImageData(0,0,128,128).data;
 for(let i=0;i<16384;i++){
 if(i<20*128?keepDate:keepStory)continue;
 let j=32768+(i>>3),mask=128>>(i&7);
 if(bits[i*4]<165)out[j]|=mask;else out[j]&=~mask
 }
 out.set(new TextEncoder().encode(dt.slice(0,16)),CARD);
 out.set(new TextEncoder().encode(clean),CARD+16);
 out[SIZE-1]=(keepDate&&dt===''?1:0)|(keepStory&&story===''?2:0);
 return out
}
function normalise(id,raw){
 let dt='',story='',flags=0;
 if(raw.length===SIZE){
 const read=(a,b)=>new TextDecoder().decode(raw.slice(a,b)).replace(/\0+$/,'');
 dt=read(CARD,CARD+16);story=read(CARD+16,SIZE-1);flags=raw[SIZE-1]
 }else if(+id>=30){
 dt=+id===30?'2018-04-08T09:21':'2021-08-13T16:32';
 story=+id===30?'春日草地。那天的风很轻，你追着球跑了好久。':'乖乖坐好。一听见饼干袋响，你就坐得特别端正。';raw=compose(raw,dt,story,true,false);flags=0
 }else if(raw.length===32768){
 const out=new Uint8Array(32768);for(let i=0;i<32768;i+=2){out[i]=255;out[i+1]=222}
 for(let y=0;y<104;y++)for(let x=0;x<104;x++){
 const j=2*(Math.floor(y*128/104)*128+Math.floor(x*128/104)),k=2*((4+y)*128+12+x);
 out[k]=raw[j];out[k+1]=raw[j+1]
 }
 raw=compose(out,'','',false,false)
 }else if(raw.length===CARD){flags=3}else throw Error('照片未完整读取');
 return {id,raw,dt,story,flags}
}
function edited(){
 const {raw,dt,story,flags}=editing,when=el('dt').value,words=el('story2').value;
 const keepDate=when===dt && (dt!==''||!!(flags&1));
 const keepStory=words===story && (story!==''||!!(flags&2));
 const data=compose(raw,when,words,keepDate,keepStory);
 paint(data,el('front'));paint(data,el('back'),true);return data
}
function edit(item){
 if(busy)return;editing=item;
 el('dt').value=item.dt;el('story2').value=item.story;el('remove').hidden=+item.id>=30;
 el('tips').textContent=item.flags?'旧版未保存的文字可重新填写。留空会保留相应原画面。':'保存后自动更新相册顺序。清空时间会将照片排到末尾。';
 el('err').textContent='';edited();el('editor').showModal()
}
el('dt').oninput=el('story2').oninput=edited;
el('cancel').onclick=()=>el('editor').close();
async function postCard(id,bytes){
 const body=new FormData();body.append('file',new Blob([bytes]),id+'_'+version);
 version=await (await request('/photo',{method:'POST',body})).text()
}
async function commit(remove){
 if(busy||!editing)return;
 const id=editing.id;
 if(remove&&!confirm('从设备移除这张照片和故事？'))return;
 if(!remove&&!el('dt').reportValidity())return;
 busy=true;el('err').textContent='正在保存…';
 try{
 if(remove)await request('/remove?id='+id+'&v='+version,{method:'POST',body:'ok'});
 else await postCard(id,edited());
 el('editor').close();el('count').textContent='正在更新…';await refresh();
 const card=el('card'+id);
 if(card){card.scrollIntoView({block:'center'});card.querySelector('button').textContent='已保存 · 继续编辑'}
 }catch(e){if(el('editor').open)el('err').textContent=e.message;else el('count').textContent='请刷新页面重新读取'}
 finally{busy=false}
}
el('ok').onclick=()=>commit(false);el('remove').onclick=()=>commit(true);
async function refresh(){
 const ids=(await (await request('/list')).text()).trim().split(',');version=ids.shift();
 el('count').textContent='回忆胶片 · '+ids.length+' 张';el('grid').replaceChildren();
 for(const id of ids){
 const response=await request('/get?id='+id);
 const item=normalise(id,new Uint8Array(await response.arrayBuffer()));
 const box=document.createElement('div'),c=document.createElement('canvas'),b=document.createElement('button');
 c.width=c.height=128;paint(item.raw,c);box.id='card'+id;
 b.textContent='编辑时间和故事';c.onclick=b.onclick=()=>edit(item);
 box.append(c,item.dt.replace('T',' ')||(item.flags&1?'待补时间':'时间未知'),b);el('grid').append(box)
 }
}
let busy=false;
async function run(fn){
 if(busy)return;busy=true;el('send').disabled=true;
 try{await fn()}catch(e){el('count').textContent='操作未完成 · '+e.message;msg(e.message)}
 finally{busy=false;el('send').disabled=false}
}
async function preview(){if(el('pick').files.length)try{await convert(el('pick').files[0]);msg('预览第一张')}catch{msg('请换用 JPG / PNG')}}
el('pick').onchange=async()=>{
 const files=el('pick').files;el('edits').hidden=files.length!==1;el('story').value='';el('when').value='';
 if(files.length===1)el('when').value=exif(await files[0].slice(0,524288).arrayBuffer());
 await preview()
};
el('fit').onchange=el('when').onchange=preview;
el('send').onclick=()=>run(async()=>{
 const files=Array.from(el('pick').files);if(!files.length)return msg('请先选择照片');
 let n=0;
 try{for(const file of files){
 msg('正在导入 '+(n+1)+' / '+files.length);
 await postCard('new',await convert(file));n++
 }}catch(e){throw Error('已导入 '+n+' 张，'+e.message)}
 finally{await refresh()}
 msg('已导入 '+n+' 张');el('edits').hidden=true;el('pick').value='';el('preview').style.display='none'
});
run(refresh)
</script></html>)paw";
