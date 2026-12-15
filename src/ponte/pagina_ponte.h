// Página da ponte (rede da casa ou o Wi-Fi da própria ponte): controladores, internet, Wi-Fi,
// rede LoRa e firmware. A tela de cada controlador é a mesma página do controlador (/c/<id>).
#pragma once

#include <Arduino.h>

static const char PAGINA_PONTE[] PROGMEM = R"PONTE(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Ponte LoRa</title>
<style>
:root{--fundo:#f4f6f3;--card:#fff;--txt:#1d2a1f;--fraco:#5d6b60;--verde:#2e7d32;--azul:#1565c0;--verm:#c62828;--amar:#b26a00;--borda:#d7ddd5}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--fundo);color:var(--txt);font-size:16px}
header{background:var(--azul);color:#fff;padding:10px 14px;display:flex;justify-content:space-between;align-items:center}header h1{font-size:17px;margin:0}
main{padding:10px;max-width:760px;margin:0 auto}.card{background:var(--card);border:1px solid var(--borda);border-radius:10px;padding:12px;margin-bottom:10px}
.card h2{font-size:15px;margin:0 0 8px;color:var(--fraco);text-transform:uppercase;letter-spacing:.03em}
.fraco{color:var(--fraco);font-size:14px}.ok{color:var(--verde)}.erro{color:var(--verm)}.aviso{color:var(--amar)}
button,.botao{font:inherit;border:0;border-radius:8px;padding:11px 14px;background:var(--verde);color:#fff;font-weight:600;cursor:pointer;text-decoration:none;display:inline-block}
button.sec{background:#e3e8e1;color:var(--txt)}button.perigo{background:var(--verm)}
.botoes{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px}.botoes>*{flex:1 1 140px;text-align:center}
label{display:block;margin:8px 0 3px;font-size:14px;color:var(--fraco)}
input,select{font:inherit;width:100%;padding:9px;border:1px solid var(--borda);border-radius:8px;background:#fff}
.ctrl{border:1px solid var(--borda);border-radius:8px;padding:10px;margin-bottom:8px}
.ctrl b{font-size:17px}code{word-break:break-all;background:#eef1ec;padding:6px;border-radius:6px;display:block;font-size:15px}
#msg{position:fixed;left:10px;right:10px;bottom:20px;background:#263238;color:#fff;padding:12px;border-radius:8px;display:none}
</style>
</head>
<body>
<header><div><h1>Ponte LoRa <span id="nome"></span></h1><small id="sub">--</small></div><small id="ver"></small></header>
<main>
<div class="card"><h2>Controladores</h2><div id="ctrls">Carregando...</div>
 <p class="fraco">Cada controlador aparece aqui quando manda o primeiro sinal (até 5 min depois de parear).</p></div>
<div class="card"><h2>Alarmes recebidos</h2><div id="eventos" class="fraco">Nenhum.</div></div>
<div class="card"><h2>Internet (servidor MQTT)</h2><p id="mqttInfo" class="fraco">--</p>
 <label>Servidor (ex.: xxxx.emqxsl.com)</label><input id="mqttHost">
 <label>Porta (8883, com TLS)</label><input id="mqttPorta" type="number">
 <label>Usuário</label><input id="mqttUsuario" autocomplete="off">
 <label>Senha (em branco mantém a atual)</label><input id="mqttSenha" type="password" autocomplete="new-password">
 <label>Nome da propriedade nos tópicos</label><input id="fazenda">
 <div class="botoes"><button onclick="salvarMqtt()">Salvar</button></div>
 <p class="fraco">Página para acessar de qualquer lugar: <a href="https://tiagotozi.github.io/siir-renew/remoto.html">tiagotozi.github.io/siir-renew/remoto.html</a>, com o mesmo servidor (porta 8084 no EMQX) e um usuário do servidor. Passo a passo em docs/REMOTO.md.</p></div>
<div class="card"><h2>Wi-Fi da casa</h2><p id="wifiInfo" class="fraco">--</p>
 <label>Nome da rede</label><input id="wifiSsid">
 <label>Senha (em branco mantém a atual)</label><input id="wifiSenha" type="password" autocomplete="new-password">
 <label>Nome desta ponte (aparece no título)</label><input id="nomePonte">
 <div class="botoes"><button onclick="salvarWifi()">Salvar e conectar</button></div></div>
<div class="card"><h2>Rede LoRa</h2><p id="radioInfo" class="fraco">--</p>
 <div class="botoes"><button class="sec" onclick="mostrarCodigo()">Mostrar o código da rede</button></div>
 <div id="codigoBox" style="display:none"><p class="fraco">Copie e cole na página de cada controlador (Configuração → Rádio LoRa). Quem tem o código entra na rede: trate como senha.</p><code id="codigo"></code></div>
 <label>Perfil de rádio (alcance × velocidade)</label><select id="perfil"><option value="0">Rápido (até ~2 km com visada)</option><option value="1">Normal</option><option value="2">Longo</option><option value="3">Máximo (lento)</option></select>
 <div class="botoes"><button class="perigo" onclick="novaRede()">Criar rede nova</button></div>
 <p class="fraco">Rede nova (ou outro perfil) troca o código: todos os controladores precisam receber o código novo.</p></div>
<div class="card"><h2>Programa da ponte (firmware)</h2><p class="fraco" id="fwInfo">--</p>
 <label>Arquivo siir-ponte-vX.Y.Z.bin</label><input type="file" id="arquivoFw" accept=".bin">
 <div class="botoes"><button onclick="enviarFirmware()">Instalar</button><button class="sec" onclick="if(confirm('Reiniciar a ponte?'))post('/ponte/reiniciar',{})">Reiniciar</button></div>
 <p class="fraco" id="fwStatus"></p></div>
</main>
<div id="msg"></div>
<script>
const $=id=>document.getElementById(id);
const FILA={vazia:'Nada para hoje',executando:'Irrigando',parada:'PARADA',suspensa:'SUSPENSA (falha)',emergencia:'EMERGÊNCIA',concluida:'Fila concluída',interrompida_chuva:'Parada por chuva',cancelada:'Fila encerrada'};
function aviso(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',4000)}
function esc(t){return String(t==null?'':t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
async function get(u){return (await fetch(u,{cache:'no-store'})).json()}
async function post(u,o){try{const j=await(await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)})).json();aviso(j.mensagem||(j.ok?'Feito':'Não foi possível'));return j}catch(e){aviso('Sem resposta da ponte');return{ok:false}}}
function tempo(s){return s<0?'nunca':s<120?s+' s':s<7200?Math.round(s/60)+' min':Math.round(s/3600)+' h'}
let cfg=null;
async function atualizar(){let e;try{e=await get('/ponte/estado')}catch(x){$('sub').textContent='sem conexão';return}
 $('nome').textContent=e.nome?('· '+e.nome):'';$('ver').textContent='v'+e.versao;
 $('sub').textContent=(e.wifi.conectado?'Wi-Fi '+e.wifi.ip:'sem Wi-Fi da casa')+' · '+(e.mqtt.conectado?'internet ok':'sem internet');
 const r=e.radio;$('radioInfo').textContent=(r.presente?'Módulo '+r.uid+' na rede '+r.rede+', perfil '+r.perfil:'Módulo com problema: '+r.erro)+(r.quadrosRecebidos!=null?' · '+r.quadrosRecebidos+' recebidos, '+r.quadrosEnviados+' enviados'+(r.recusadosChave?' · '+r.recusadosChave+' recusados (chave)':''):'');
 $('wifiInfo').textContent=e.wifi.conectado?'Conectada em '+e.wifi.ssid+' ('+e.wifi.ip+', sinal '+e.wifi.rssi+' dBm). Acesse também por http://siir-ponte.local':'Não conectada. Wi-Fi próprio da ponte: '+e.wifi.ap;
 $('mqttInfo').innerHTML=e.mqtt.conectado?'<span class="ok">Conectado</span> · tópicos '+esc(e.mqtt.base)+'/…':(e.mqtt.host?'<span class="erro">Desconectado</span> '+esc(e.mqtt.erro||''):'Não configurado.');
 $('fwInfo').textContent='Instalada: v'+e.versao;
 $('ctrls').innerHTML=e.controladores.length?e.controladores.map(c=>'<div class="ctrl"><b>'+esc(c.nome||('Controlador '+c.id))+'</b> <span class="fraco">nº '+c.id+(c.versao?' · v'+c.versao:'')+'</span><br>'+
  (c.fila?esc(FILA[c.fila]||c.fila)+(c.setor!=null?' · setor '+(c.setor+1)+' ('+c.fase+')':''):'')+(c.alarmes?' · <span class="erro">alarme</span>':'')+
  '<br><span class="fraco">último contato há '+tempo(c.contatoSeg)+(c.pedidosFalhos?' · '+c.pedidosFalhos+' pedidos sem resposta':'')+'</span>'+
  '<div class="botoes"><a class="botao" href="/c/'+c.id+'">Abrir</a></div></div>').join(''):'Nenhum ainda.';
 $('eventos').innerHTML=e.eventos.length?e.eventos.map(v=>{let t=v.json;try{const o=JSON.parse(v.json);t=(o.nome||'')+': '+o.alarmes.map(a=>a.nome+(a.setor>=0?' (setor '+(a.setor+1)+')':'')).join(', ')}catch(x){}
  return '<div>'+(v.epoch?new Date(v.epoch*1000).toLocaleString('pt-BR')+' · ':'')+'nº '+v.controlador+' · '+esc(t)+'</div>'}).join(''):'Nenhum.'}
async function carregarCfg(){cfg=await get('/ponte/config');
 for(const k of ['mqttHost','mqttPorta','mqttUsuario','fazenda','wifiSsid'])$(k).value=cfg[k]==null?'':cfg[k];
 $('nomePonte').value=cfg.nome||'';$('perfil').value=cfg.perfil}
async function salvarMqtt(){await post('/ponte/config',{mqttHost:$('mqttHost').value.trim(),mqttPorta:+$('mqttPorta').value,mqttUsuario:$('mqttUsuario').value.trim(),mqttSenha:$('mqttSenha').value,fazenda:$('fazenda').value.trim()});$('mqttSenha').value=''}
async function salvarWifi(){await post('/ponte/config',{wifiSsid:$('wifiSsid').value.trim(),wifiSenha:$('wifiSenha').value,nome:$('nomePonte').value.trim()});$('wifiSenha').value=''}
async function mostrarCodigo(){const r=await get('/ponte/rede');$('codigo').textContent=r.codigo;$('codigoBox').style.display='block'}
async function novaRede(){if(!confirm('Criar uma rede LoRa nova? Todos os controladores vão precisar do código novo.'))return;
 const r=await post('/ponte/rede/nova',{perfil:+$('perfil').value});if(r.ok){$('codigoBox').style.display='none';mostrarCodigo()}}
function marcaFw(b){const p=[83,73,73,82,45,70,87,124];
 for(let i=0;i+8<b.length;i++){if(b[i]!==83)continue;let k=1;while(k<8&&b[i+k]===p[k])k++;if(k<8)continue;
  let s='';for(let j=i+8;j<b.length&&j<i+48&&b[j]>31&&b[j]<127;j++)s+=String.fromCharCode(b[j]);
  const m=/^([a-z0-9_-]{1,15})\|([0-9A-Za-z.+-]{1,15})\|/.exec(s);if(m)return{placa:m[1],versao:m[2]}}
 return null}
function enviarFirmware(){const f=$('arquivoFw').files[0];if(!f)return aviso('Escolha o arquivo');
 const r=new FileReader();r.onload=()=>{const m=marcaFw(new Uint8Array(r.result));
  if(!m||m.placa!=='ponte')return aviso('Este arquivo não é firmware da ponte (use siir-ponte-…bin)');
  if(!confirm('Instalar a v'+m.versao+'?'))return;
  const fd=new FormData();fd.append('firmware',f,f.name);const x=new XMLHttpRequest();
  x.upload.onprogress=e=>{$('fwStatus').textContent='Enviando: '+Math.round(100*e.loaded/e.total)+'%'};
  x.onload=()=>{$('fwStatus').textContent=x.responseText};x.onerror=()=>{$('fwStatus').textContent='Falha no envio'};
  x.open('POST','/update');x.send(fd)};r.readAsArrayBuffer(f)}
carregarCfg();atualizar();setInterval(atualizar,5000);
</script>
</body>
</html>
)PONTE";
