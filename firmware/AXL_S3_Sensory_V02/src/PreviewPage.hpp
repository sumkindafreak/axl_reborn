#pragma once
static const char AXL_PREVIEW_PAGE[] PROGMEM=R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>AXL | Vision Bench</title><style>
body{background:#161a1d;color:#e7f1ef;font:16px system-ui,sans-serif;text-align:center;margin:2rem 1rem}h1{color:#93f4bd;letter-spacing:.08em}main{max-width:700px;margin:auto}img{display:block;width:min(100%,640px);min-height:120px;object-fit:contain;background:#0a0d0e;margin:1rem auto;border:1px solid #34524a;border-radius:12px}button{font:inherit;padding:.8rem 1.1rem;border:0;border-radius:8px;margin:.3rem;background:#93f4bd;color:#14261d}button:disabled{opacity:.45}p{color:#a7bdb6}</style></head>
<body><main><h1>AXL / VISION</h1><p>Private direct Wi-Fi bench • no SD recording</p>
<button id="start">Start preview</button><button id="stop" disabled>Stop preview</button>
<img id="image" alt="AXL camera preview off"><p id="status">Preview is stopped. Press Start when ready.</p><p>Serial PREVIEWOFF or reset switches the radio off. Session expires after five minutes.</p>
</main><script>
const start=document.querySelector('#start'),stop=document.querySelector('#stop'),img=document.querySelector('#image'),status=document.querySelector('#status');
let running=false,generation=0,previous=null,controller=null;
function halt(){running=false;generation++;if(controller)controller.abort();controller=null;if(previous)URL.revokeObjectURL(previous);previous=null;img.removeAttribute('src');start.disabled=false;stop.disabled=true;status.textContent='Preview stopped.'}
async function frame(g){if(!running||g!==generation)return;
 try{controller=new AbortController();const response=await fetch('/frame',{cache:'no-store',signal:controller.signal});if(!running||g!==generation)return;
 if(!response.ok){status.textContent='Camera response: '+response.status;}else{const blob=await response.blob();if(!running||g!==generation)return;const next=URL.createObjectURL(blob);img.src=next;if(previous)URL.revokeObjectURL(previous);previous=next;status.textContent='Live • '+blob.size+' bytes';}
 }catch(e){if(running&&g===generation)status.textContent='Waiting for AXL connection…';}
 finally{if(running&&g===generation)setTimeout(()=>frame(g),1200);}}
start.onclick=()=>{if(running)return;running=true;start.disabled=true;stop.disabled=false;frame(++generation)};
stop.onclick=halt;addEventListener('pagehide',halt);document.addEventListener('visibilitychange',()=>{if(document.hidden&&running)halt()});
</script></body></html>)HTML";
