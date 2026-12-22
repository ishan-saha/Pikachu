#pragma once
// Built into the firmware so setup works even before the dashboard files are uploaded.
static const char SETUP_PAGE[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Pikachu setup</title>
<style>body{font:16px/1.5 system-ui,sans-serif;max-width:24rem;margin:2rem auto;padding:0 1rem;background:#0b1220;color:#e6edf7}
label{display:block;margin:1rem 0 .25rem}input,button{font:inherit;width:100%;box-sizing:border-box;padding:.7rem;border-radius:6px;border:1px solid #33435f;background:#121c2f;color:inherit}
button{margin-top:1.5rem;background:#5cb8ff;color:#06111f;border:0;font-weight:600}small{color:#9fb0c9}</style>
<h1>Connect Pikachu</h1><form id="f"><label for="s">Wi-Fi network name</label><input id="s" maxlength="32" required autocapitalize="none">
<label for="p">Wi-Fi password</label><input id="p" type="password" maxlength="63">
<div id="d" hidden><label for="w">Choose a dashboard password</label><input id="w" type="password" minlength="8" maxlength="64" autocomplete="new-password"><small>8 characters or more. You will use it to sign in.</small></div>
<button>Connect</button></form><p id="m" role="status"></p>
<script>const $=i=>document.getElementById(i),say=t=>$('m').textContent=t;let sent=false;
async function poll(){try{const r=await(await fetch('/api/setup')).json();$('d').hidden=!r.needsPassword;$('w').required=r.needsPassword;
if(sent){if(r.state=='connected'&&r.ip){say('Connected. Rejoin your own Wi-Fi, then open http://'+r.ip+' or http://pikachu.local');return}
if(r.state=='failed'){say('Could not connect. Check the name and password, then try again.');sent=false;return}}}catch(e){if(sent)say('Still connecting. If this page stops responding, the address is on the display.')}
if(sent)setTimeout(poll,2000)}
$('f').onsubmit=async e=>{e.preventDefault();say('Connecting...');const b={ssid:$('s').value,password:$('p').value};if(!$('d').hidden)b.dashboardPassword=$('w').value;
try{const r=await fetch('/api/setup',{method:'POST',headers:{'Content-Type':'application/json','X-CSRF-Token':'setup'},body:JSON.stringify(b)});
if(!r.ok){say((await r.json()).error);return}}catch(e){}sent=true;setTimeout(poll,2000)};poll()</script></html>)HTML";
