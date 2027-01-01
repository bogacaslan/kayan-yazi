#pragma once
#include <Arduino.h>

// Telefon kurulum sırasında internetsizdir: dışarıdan font/script yüklenmez.
static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="tr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Kayan Yazı</title>
<style>
:root{--bg:#f3f1ee;--card:#fff;--ink:#211d1b;--mut:#6b6460;--line:#d9d4cf;--red:#c4281c;color-scheme:light}
@media(prefers-color-scheme:dark){:root{--bg:#171412;--card:#221e1b;--ink:#f1ece8;--mut:#a89f98;--line:#3d3631;--red:#e0483b;color-scheme:dark}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 system-ui,sans-serif}
main{max-width:560px;margin:0 auto;padding:16px}
header{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px}
h1{font-size:20px;margin:0}
canvas{display:block;width:100%;border-radius:8px;background:#120807}
section,details{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:16px;margin-top:12px}
label{display:block;font-weight:600;margin-bottom:6px}
.row{margin-top:18px}
.top{display:flex;justify-content:space-between}
.top output{color:var(--mut);font-variant-numeric:tabular-nums}
textarea,input[type=text],input[type=password],select{width:100%;font:inherit;color:inherit;background:var(--bg);border:1px solid var(--line);border-radius:8px;padding:10px}
textarea{resize:vertical;min-height:76px}
input[type=range]{width:100%;height:28px;margin:0;accent-color:var(--red)}
button{font:inherit;font-weight:600;min-height:44px;padding:0 16px;border-radius:8px;border:1px solid var(--line);background:var(--card);color:inherit;cursor:pointer}
button.main{width:100%;margin-top:10px;background:var(--red);border-color:var(--red);color:#fff}
:focus-visible{outline:2px solid var(--red);outline-offset:2px}
.seg{display:flex;gap:6px}
.seg button{flex:1;padding:0 6px}
.seg button[aria-pressed=true]{background:var(--ink);color:var(--card);border-color:var(--ink)}
summary{font-weight:600;cursor:pointer}
.check{display:flex;gap:8px;align-items:center;font-weight:400;margin:14px 0 0}
.check input{width:20px;height:20px;accent-color:var(--red)}
.hint{color:var(--mut);font-size:14px;margin:8px 0 0}
#msg{min-height:22px;margin:10px 0 0;font-size:14px;color:var(--mut)}
#msg.err{color:var(--red);font-weight:600}
</style>
</head>
<body>
<main>
<header><h1>Kayan Yazı</h1><button id="power" type="button"></button></header>
<canvas id="led" width="640" height="160" role="img" aria-label="Ekran önizlemesi"></canvas>
<p id="msg" role="status">Cihaza bağlanılıyor…</p>

<section>
<form id="textForm">
<label for="text">Yazı</label>
<textarea id="text" maxlength="500"></textarea>
<button class="main">Ekranda göster</button>
</form>
<div class="row"><label id="ml">Hareket</label>
<div class="seg" role="group" aria-labelledby="ml">
<button type="button" data-mode="0">← Sola</button>
<button type="button" data-mode="1">Sağa →</button>
<button type="button" data-mode="2">Sabit</button>
</div></div>
<div class="row"><div class="top"><label for="speed">Hız</label><output id="speedOut"></output></div>
<input type="range" id="speed" min="5" max="100"></div>
<div class="row"><div class="top"><label for="brightness">Parlaklık</label><output id="brightnessOut"></output></div>
<input type="range" id="brightness" min="0" max="15"></div>
</section>

<details id="wifi">
<summary>WiFi <span id="net" class="hint"></span></summary>
<form id="wifiForm">
<div class="row"><label for="ssid">Ağ adı</label>
<input type="text" id="ssid" list="nets" maxlength="32" required autocomplete="off" autocapitalize="none">
<datalist id="nets"></datalist></div>
<div id="found" class="hint"></div>
<button type="button" id="scan" style="margin-top:8px">Ağları tara</button>
<div class="row"><label for="pass">Şifre</label>
<input type="password" id="pass" maxlength="63" autocomplete="off"></div>
<button class="main">Kaydet ve bağlan</button>
<p class="hint">Yalnızca 2,4 GHz ağlar desteklenir. Cihaz yeniden başlar ve yeni adresi ekranda kayar.</p>
</form>
</details>

<details>
<summary>Ekran yerleşimi</summary>
<p class="hint">Yazı yan, ters veya karışık sırada görünüyorsa düzgün olana kadar değiştirin.</p>
<div class="row"><label for="rotation">Modül dönüşü</label>
<select id="rotation"><option value="0">0°</option><option value="1">90°</option><option value="2">180°</option><option value="3">270°</option></select></div>
<label class="check"><input type="checkbox" id="reversed">Modül sırasını ters çevir</label>
<p class="hint">Ekranı baş aşağı asmak için: 180° ve ters sıra.</p>
</details>
</main>
<script>
const $=id=>document.getElementById(id);
let st=null,strip=[],x=32,seq=0;

function say(t,err){$('msg').textContent=t;$('msg').className=err?'err':''}

async function api(path,data){
  const ctl=new AbortController(),timer=setTimeout(()=>ctl.abort(),8000);
  try{
    const r=await fetch(path,{signal:ctl.signal,...(data?{method:'POST',body:new URLSearchParams(data)}:{})});
    const j=await r.json();
    if(!r.ok)throw new Error(j.error||'İstek başarısız');
    return j;
  }catch(e){
    throw e.name==='AbortError'||e instanceof TypeError?new Error('Cihaza ulaşılamıyor. Aynı ağda olduğunuzdan emin olun.'):e;
  }finally{clearTimeout(timer)}
}

function mode(){return st.mode===2&&strip.length>32?0:st.mode}
function restart(){const m=mode();x=m===0?32:m===1?-strip.length:Math.trunc((32-strip.length)/2)}

function apply(s){
  const again=!st||s.strip!==st.strip||s.mode!==st.mode;
  st=s;
  strip=(s.strip.match(/../g)||[]).map(h=>parseInt(h,16));
  if(again)restart();
  $('power').textContent=s.on?'Kapat':'Aç';
  for(const b of document.querySelectorAll('[data-mode]'))b.setAttribute('aria-pressed',+b.dataset.mode===s.mode);
  for(const k of['speed','brightness'])if(document.activeElement!==$(k)||!pending[k]){$(k).value=s[k];label(k)}
  $('rotation').value=s.rotation;
  $('reversed').checked=!!s.reversed;
  $('net').textContent=s.online?'· '+s.ssid:'· bağlı değil';
}
function label(k){$(k+'Out').textContent=k==='speed'?$(k).value+' piksel/sn':+$(k).value+1+' / 16'}

async function save(data,ok){
  const n=++seq;
  try{
    const s=await api('/api/state',data);
    if(n===seq)apply(s); // eski yanıt yenisini ezmesin
    say(ok||'');
  }catch(e){say(e.message,true)}
}

const pending={};
for(const k of['speed','brightness'])$(k).oninput=()=>{
  label(k);
  clearTimeout(pending[k]);
  pending[k]=setTimeout(()=>{pending[k]=0;save({[k]:$(k).value})},150);
};
$('textForm').onsubmit=e=>{e.preventDefault();save({text:$('text').value.replace(/\s+/g,' ').trim()},'Yazı ekranda.')};
$('power').onclick=()=>st&&save({on:st.on?0:1});
for(const b of document.querySelectorAll('[data-mode]'))b.onclick=()=>save({mode:b.dataset.mode});
$('rotation').onchange=e=>save({rotation:e.target.value});
$('reversed').onchange=e=>save({reversed:e.target.checked?1:0});

$('scan').onclick=async()=>{
  $('scan').disabled=true;$('found').textContent='Taranıyor…';
  try{
    let r;
    for(let i=0;i<12;i++){
      r=await api('/api/scan');
      if(r.networks)break;
      await new Promise(f=>setTimeout(f,1000));
    }
    if(!r.networks)throw new Error('Tarama tamamlanamadı, yeniden deneyin.');
    const names=[...new Set(r.networks.sort((a,b)=>b.rssi-a.rssi).map(n=>n.ssid).filter(Boolean))];
    $('nets').replaceChildren(...names.map(n=>new Option(n,n)));
    $('found').textContent=names.length?'':'Ağ bulunamadı.';
    for(const n of names){
      const b=document.createElement('button');
      b.type='button';b.textContent=n;b.style.margin='0 6px 6px 0';
      b.onclick=()=>{$('ssid').value=n;$('pass').focus()};
      $('found').append(b);
    }
  }catch(e){$('found').textContent=e.message}
  $('scan').disabled=false;
};
$('wifiForm').onsubmit=async e=>{
  e.preventDefault();
  try{
    await api('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value});
    say('Kaydedildi. Telefonunuzu "'+$('ssid').value+'" ağına bağlayın ve ekranda kayan adresi açın.');
  }catch(e){say(e.message,true)}
};

// Önizleme: cihazın gönderdiği piksel sütunlarını aynı hızda kaydırır.
const g=$('led').getContext('2d');
let last=0,acc=0;
function draw(t){
  const dt=Math.min(t-last,200);last=t;
  if(st){
    const m=mode();
    acc+=dt*st.speed/1000;
    while(acc>=1){
      acc--;
      if(m===0&&--x<=-strip.length||m===1&&++x>=32)restart();
    }
  }
  g.clearRect(0,0,640,160);
  for(let c=0;c<32;c++)for(let r=0;r<8;r++){
    const lit=st&&st.on&&(strip[c-x]>>r&1);
    g.fillStyle=lit?'#ff3b2a':'#2b1512';
    g.beginPath();g.arc(c*20+10,r*20+10,7.5,0,7);g.fill();
  }
  requestAnimationFrame(draw);
}
requestAnimationFrame(draw);

api('/api/state').then(s=>{
  apply(s);$('text').value=s.text;say('');
  if(!s.online)$('wifi').open=true;
  if(s.ssid)$('ssid').value=s.ssid;
}).catch(e=>say(e.message,true));
</script>
</body>
</html>
)HTML";
