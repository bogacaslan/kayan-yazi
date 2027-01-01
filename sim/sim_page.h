#pragma once
static const char SIM_HTML[] = R"HTML(<!doctype html>
<html lang="tr"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Kayan Yazı Simülatörü</title>
<style>
body{margin:0;background:#dcd8d3;color:#211d1b;font:15px system-ui,sans-serif}
#top{position:sticky;top:0;background:#dcd8d3;padding:16px;text-align:center}
canvas{width:100%;max-width:960px;border-radius:6px;background:#0b0b0b}
button{font:inherit;min-height:36px;padding:0 12px}
iframe{display:block;border:0;width:100%;max-width:600px;height:1100px;margin:auto}
</style>
<div id="top"><canvas id="c" width="1280" height="320"></canvas>
<p>Sanal MAX7219 ekranı · parlaklık <span id="i"></span> <button id="b">BOOT düğmesine 5 sn bas</button></p></div>
<iframe src="/" title="Cihazın web arayüzü"></iframe>
<script>
const g=c.getContext('2d');let down=false;
async function tick(){
  try{
    const f=await(await fetch('/sim/frame')).json();
    if(down){down=false;document.querySelector('iframe').src='/'}
    i.textContent=f.on?f.intensity+1+' / 16':'kapalı';
    g.clearRect(0,0,1280,320);
    f.rows.forEach((r,y)=>{for(let x=0;x<32;x++){
      const lit=f.on&&parseInt(r.substr((x>>3)*2,2),16)&(128>>(x&7));
      g.globalAlpha=lit?.5+f.intensity/30:1;
      g.fillStyle=lit?'#ff2a1a':'#2a1a18';
      g.beginPath();g.arc(x*40+20,y*40+20,15,0,7);g.fill();
    }});
    g.globalAlpha=1;g.strokeStyle='#333';
    for(let m=1;m<4;m++){g.beginPath();g.moveTo(m*320,0);g.lineTo(m*320,320);g.stroke()}
  }catch{down=true}
  setTimeout(tick,down?300:16);
}
b.onclick=()=>fetch('/sim/button');
tick();
</script></html>)HTML";
