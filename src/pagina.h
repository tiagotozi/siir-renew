// Página do celular, servida pelo próprio controlador (sem internet).
// Um único arquivo: HTML, CSS e JavaScript, sem nada de fora.
#pragma once

#include <Arduino.h>

static const char PAGINA_HTML[] PROGMEM = R"PAGINA(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Controlador de Irrigação</title>
<style>
:root{--fundo:#f4f6f3;--card:#fff;--txt:#1d2a1f;--fraco:#5d6b60;--verde:#2e7d32;--azul:#1565c0;--verm:#c62828;--amar:#b26a00;--borda:#d7ddd5}
*{box-sizing:border-box}
body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--fundo);color:var(--txt);font-size:16px;padding-bottom:70px}
header{background:var(--verde);color:#fff;padding:10px 14px;display:flex;justify-content:space-between;align-items:center}
header h1{font-size:17px;margin:0}
header small{opacity:.85}
main{padding:10px;max-width:760px;margin:0 auto}
.card{background:var(--card);border:1px solid var(--borda);border-radius:10px;padding:12px;margin-bottom:10px}
.card h2{font-size:15px;margin:0 0 8px;color:var(--fraco);text-transform:uppercase;letter-spacing:.03em}
.grande{font-size:28px;font-weight:700}
.linha{display:flex;justify-content:space-between;gap:8px;padding:4px 0;border-bottom:1px solid #eef1ec}
.linha:last-child{border-bottom:0}
.fraco{color:var(--fraco);font-size:14px}
.ok{color:var(--verde)}.erro{color:var(--verm)}.aviso{color:var(--amar)}
.barra{height:12px;background:#e3e8e1;border-radius:6px;overflow:hidden;position:relative}
.barra>i{display:block;height:100%;background:var(--azul)}
.barra>b{position:absolute;top:0;bottom:0;width:2px;background:var(--verm)}
button,.botao{font:inherit;border:0;border-radius:8px;padding:11px 14px;background:var(--verde);color:#fff;font-weight:600;cursor:pointer;text-decoration:none;display:inline-block}
button.sec{background:#e3e8e1;color:var(--txt)}
button.perigo{background:var(--verm)}
button.azul{background:var(--azul)}
.botoes{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px}
.botoes>*{flex:1 1 140px}
nav{position:fixed;bottom:0;left:0;right:0;background:#fff;border-top:1px solid var(--borda);display:flex;overflow-x:auto}
nav a{flex:1 0 auto;padding:12px 10px;text-align:center;color:var(--fraco);text-decoration:none;font-size:14px;white-space:nowrap}
nav a.ativo{color:var(--verde);font-weight:700;border-top:3px solid var(--verde)}
.aba{display:none}.aba.ativa{display:block}
.alarme{background:#fdecea;border:1px solid #f5c2c0;color:var(--verm);border-radius:8px;padding:8px 10px;margin-bottom:6px}
.faixa{background:#fff4e5;border:1px solid #ffd8a8;color:var(--amar);border-radius:8px;padding:10px;margin-bottom:10px}
table{width:100%;border-collapse:collapse;font-size:14px}
th,td{padding:6px 4px;border-bottom:1px solid #eef1ec;text-align:left}
th{color:var(--fraco);font-weight:600}
td.n,th.n{text-align:right}
label{display:block;margin:8px 0 3px;font-size:14px;color:var(--fraco)}
input,select{font:inherit;width:100%;padding:9px;border:1px solid var(--borda);border-radius:8px;background:#fff}
input[type=checkbox]{width:auto;transform:scale(1.3);margin-right:8px}
.grade{display:grid;grid-template-columns:1fr 1fr;gap:0 10px}
details{border:1px solid var(--borda);border-radius:8px;padding:8px 10px;margin-bottom:8px;background:#fafbf9}
summary{font-weight:600;cursor:pointer}
.etiqueta{display:inline-block;padding:2px 8px;border-radius:10px;font-size:12px;background:#e3e8e1;margin-left:4px}
.etiqueta.verde{background:#e0f2e1;color:var(--verde)}.etiqueta.azul{background:#e3effd;color:var(--azul)}.etiqueta.verm{background:#fdecea;color:var(--verm)}
#msg{position:fixed;left:10px;right:10px;bottom:80px;background:#263238;color:#fff;padding:12px;border-radius:8px;display:none;z-index:9}
.kc input{padding:5px 2px;text-align:center;font-size:13px}
.remoto .so-local{display:none}
</style>
<script src="/modo.js"></script>
</head>
<body>
<header><div><h1 id="nome">Controlador</h1><small id="hora">--</small></div><small id="ver"></small></header>
<main>
<div id="faixaRemota" class="faixa" style="display:none"></div>
<div id="faixaRelogio" class="faixa" style="display:none">O relógio está sem hora válida e a irrigação automática não começa.
<div class="botoes"><button onclick="acertarHora()">Acertar pela hora do celular</button></div></div>
<div id="alarmes"></div>

<section id="aba-agora" class="aba ativa">
 <div class="card"><h2>Agora</h2>
  <div class="grande" id="estado">--</div>
  <div id="detalhe" class="fraco"></div>
  <div class="barra" style="margin-top:8px"><i id="progresso" style="width:0"></i></div>
  <div class="botoes">
   <button class="perigo" onclick="cmd({acao:'parar'})">Parar tudo</button>
   <button class="azul" onclick="cmd({acao:'retomar'})">Retomar</button>
   <button class="sec" onclick="cmd({acao:'pular'})">Pular setor</button>
  </div>
 </div>
 <div class="card"><h2>Cabeçal</h2>
  <div class="linha"><span>Pressão</span><b id="pressao">--</b></div>
  <div class="linha"><span>Corrente da bomba</span><b id="corrente">--</b></div>
  <div class="linha"><span>Contator</span><b id="contator">--</b></div>
  <div class="linha"><span>Saídas ligadas</span><b id="saidas">--</b></div>
 </div>
 <div class="card"><h2>Clima agora</h2>
  <div class="linha"><span>Temperatura</span><b id="temp">--</b></div>
  <div class="linha"><span>Umidade relativa</span><b id="ur">--</b></div>
  <div class="linha"><span>Chuva hoje / última hora</span><b id="chuva">--</b></div>
  <div class="linha"><span>Hoje (mín / máx)</span><b id="tminmax">--</b></div>
  <div class="linha"><span>ETo do último dia</span><b id="eto">--</b></div>
 </div>
</section>

<section id="aba-hoje" class="aba">
 <div class="card"><h2>Fila do dia <span id="filaData" class="fraco"></span></h2>
  <div id="fila" class="fraco">Carregando...</div>
 </div>
 <div class="card"><h2>Irrigar agora</h2>
  <div class="grade">
   <div><label>Setor</label><select id="agoraSetor"></select></div>
   <div><label>Minutos</label><input id="agoraMin" type="number" min="1" max="1440" value="30"></div>
  </div>
  <div class="botoes"><button onclick="irrigarAgora()">Irrigar</button>
  <button class="sec" onclick="if(confirm('Montar e iniciar a fila agora? A fila programada continua rodando no horário.'))cmd({acao:'iniciar'})">Iniciar fila agora (teste)</button></div>
 </div>
</section>

<section id="aba-setores" class="aba"><div id="setores">Carregando...</div></section>

<section id="aba-fert" class="aba">
 <div class="card"><h2>Aplicações programadas</h2><div id="aplicacoes">Carregando...</div></div>
 <div class="card"><h2 id="tituloAp">Nova aplicação</h2>
  <input type="hidden" id="apSlot" value="-1">
  <div class="grade">
   <div><label>Data</label><input id="apData" type="date"></div>
   <div><label>Tanque</label><select id="apTanque"></select></div>
  </div>
  <label>Tempo de injeção por setor (minutos; vazio = fora)</label>
  <div id="apSetores" class="grade"></div>
  <div class="botoes"><button onclick="salvarAplicacao()">Salvar aplicação</button><button class="sec" onclick="novaAplicacao()">Limpar</button></div>
 </div>
</section>

<section id="aba-clima" class="aba">
 <div class="card"><h2>Últimos dias</h2><div id="dias">Carregando...</div></div>
</section>

<section id="aba-hist" class="aba">
 <div class="card"><h2>Eventos recentes</h2><div id="eventos"></div></div>
 <div class="card so-local"><h2>Baixar histórico (planilha)</h2>
  <div class="botoes">
   <a class="botao" href="/arquivo?nome=eventos">Eventos</a>
   <a class="botao" href="/arquivo?nome=balanco">Balanço</a>
   <a class="botao" href="/arquivo?nome=clima">Clima por hora</a>
   <a class="botao" href="/arquivo?nome=dias">Clima por dia</a>
  </div>
  <p class="fraco">Arquivos anteriores (rodízio):
   <a href="/arquivo?nome=eventos&old=1">eventos</a> ·
   <a href="/arquivo?nome=balanco&old=1">balanço</a> ·
   <a href="/arquivo?nome=clima&old=1">clima</a></p>
 </div>
</section>

<section id="aba-config" class="aba">
 <div id="formConfig">Carregando...</div>
 <div class="card"><h2>Cadastro em arquivo</h2><p class="fraco">Guarde uma cópia depois da instalação ou copie a configuração para outro controlador.</p>
  <div class="botoes"><button onclick="baixarCadastro()">Baixar cadastro</button>
  <button class="sec" onclick="$('arquivoCfg').click()">Carregar cadastro</button></div>
  <input type="file" id="arquivoCfg" accept=".json" style="display:none" onchange="carregarArquivoCfg(this)"></div>
 <div class="card"><h2>Relógio</h2><p class="fraco" id="infoRelogio"></p>
  <div class="botoes"><button onclick="acertarHora()">Acertar pela hora do celular</button></div></div>
 <div class="card so-local" id="cardLora"><h2>Rádio LoRa (acesso pela internet)</h2>
  <p class="fraco" id="loraInfo">--</p>
  <label><input type="checkbox" id="loraAtivo">Usar o rádio LoRaMESH até a ponte</label>
  <label>Código da rede (copie da página da ponte; em branco mantém o atual)</label><input id="loraCodigo" placeholder="SIIR-XXXXXX-XXXXXX-..." autocomplete="off">
  <label>Número deste controlador na rede (1 a 2046, um para cada)</label><input id="loraId" type="number" min="1" max="2046">
  <label>O que se pode fazer pela internet</label><select id="loraNivel"><option value="1">Só ver</option><option value="2">Ver e comandar (parar, retomar, irrigar)</option><option value="3">Ver, comandar e mudar o cadastro</option></select>
  <div class="botoes"><button onclick="salvarLora()">Salvar e ligar o rádio</button></div></div>
 <div class="card so-local"><h2>Rede Wi-Fi do controlador</h2>
  <label>Nome da rede</label><input id="wifiSsid">
  <label>Senha (8 ou mais caracteres)</label><input id="wifiSenha" type="password">
  <div class="botoes"><button onclick="salvarWifi()">Salvar e reiniciar</button></div></div>
 <div class="card so-local"><h2>Programa do controlador (firmware)</h2>
  <p id="fwInfo">--</p><p class="fraco" id="fwOutra"></p>
  <div class="botoes" id="fwVoltarBox" style="display:none"><button class="sec" id="fwVoltar" onclick="voltarVersao()">Usar a outra versão</button></div>
  <label>Atualizar: escolha o arquivo siir-...-vX.Y.Z.bin</label>
  <input type="file" id="arquivoFw" accept=".bin" onchange="conferirArquivoFw(this)">
  <p class="fraco" id="fwArquivo"></p>
  <div class="botoes"><button id="fwEnviar" onclick="enviarFirmware()" disabled>Instalar</button><button class="sec" onclick="if(confirm('Reiniciar o controlador?'))post('/api/reiniciar',{})">Reiniciar</button></div>
  <p class="fraco" id="fwStatus"></p></div>
</section>
</main>

<nav id="nav">
 <a data-aba="agora" class="ativo">Agora</a><a data-aba="hoje">Hoje</a><a data-aba="setores">Setores</a>
 <a data-aba="fert">Fertirrigação</a><a data-aba="clima">Clima</a><a data-aba="hist">Histórico</a><a data-aba="config">Configuração</a>
</nav>
<div id="msg"></div>

<script>
const $=id=>document.getElementById(id);
let estado=null,cfg=null,aba='agora',setoresNomes=[];
const NOME_ESTADO={vazia:'Nada para hoje',executando:'Irrigando',parada:'Parada pelo produtor',suspensa:'Suspensa por falha',emergencia:'Emergência',concluida:'Fila concluída',interrompida_chuva:'Interrompida pela chuva',cancelada:'Fila encerrada'};
const NOME_FASE={pendente:'Aguardando',agua:'Água',injecao:'Injeção',limpeza:'Limpeza',concluido:'Concluído'};
const NOME_SIT={pendente:'Na fila',em_andamento:'Irrigando',concluido:'Concluído',falha:'Falha',cancelado:'Tirado da fila',pulado:'Pulado',interrompido:'Interrompido',nao_atendido:'Não atendido'};
const METODO={rede_neural:'rede neural',hargreaves:'Hargreaves (sem UR)',media_mensal:'média do mês',referencia:'tabela de referência',indisponivel:'sem dados'};
function aviso(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',3500)}
function mmss(s){s=Math.max(0,Math.round(s));const h=Math.floor(s/3600),m=Math.floor(s%3600/60),ss=s%60;return(h?h+'h ':'')+String(m).padStart(h?2:1,'0')+'min '+String(ss).padStart(2,'0')+'s'}
function min(s){return s<=0?'0 min':n(s/60,s<600?1:0)+' min'}
function n(v,d){return (v==null||isNaN(v))?'--':Number(v).toFixed(d).replace('.',',')}
// Transporte: direto no controlador (Wi-Fi dele), pela ponte LoRa (rede da casa) ou pela
// internet (MQTT). /modo.js define SIIR_MODO e, fora do controlador, SIIR_TRANSPORTE.
const MODO=window.SIIR_MODO||'local',LOCAL=MODO==='local';
if(!LOCAL)document.documentElement.classList.add('remoto');
async function transporte(m,u,o){
 if(window.SIIR_TRANSPORTE)return window.SIIR_TRANSPORTE(m,u,o);
 const r=await fetch(u,m==='GET'?{cache:'no-store'}:{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)});return r.json()}
window.SIIR_IDADE=function(s){const f=$('faixaRemota');if(LOCAL||!f)return;f.style.display='block';
 f.textContent=(MODO==='ponte'?'Pela ponte LoRa':'Pela internet')+': os dados levam alguns segundos para chegar'+(s>2?' · de '+s+' s atrás':'')+'.'};
async function get(u){return transporte('GET',u)}
// leitura que não chegou (rádio fora, controlador desligado): avisa em vez de ficar em "Carregando"
window.addEventListener('unhandledrejection',ev=>{ev.preventDefault();aviso(LOCAL?'Sem resposta do controlador':'Sem resposta pelo rádio: tente de novo')});
async function post(u,o){try{const j=await transporte('POST',u,o);aviso(j.ok?(j.mensagem||'Feito'):(j.mensagem||'Não foi possível'));return j}catch(e){aviso(LOCAL?'Sem resposta do controlador':'Sem resposta pelo rádio: tente de novo');return {ok:false}}}
async function baixarCadastro(){try{const c=await get('/api/config');const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify(c,null,1)],{type:'application/json'}));a.download='config.json';a.click()}catch(e){aviso('Não foi possível baixar')}}
async function cmd(o){await post('/api/comando',o);atualizar();if(aba==='hoje')carregarFila()}
function acertarHora(){const d=new Date();const ep=Math.floor(d.getTime()/1000)-d.getTimezoneOffset()*60;post('/api/hora',{epoch:ep}).then(atualizar)}

document.querySelectorAll('#nav a').forEach(a=>a.onclick=()=>{aba=a.dataset.aba;document.querySelectorAll('#nav a').forEach(x=>x.classList.toggle('ativo',x===a));document.querySelectorAll('.aba').forEach(s=>s.classList.toggle('ativa',s.id==='aba-'+aba));abrir()});
function abrir(){if(aba==='hoje')carregarFila();if(aba==='setores')carregarSetores();if(aba==='fert')carregarAplicacoes();if(aba==='clima')carregarDias();if(aba==='config'){carregarConfig();if(LOCAL){carregarFirmware();carregarLora()}}if(aba==='hist')desenharEventos()}

async function atualizar(){
 try{estado=await get('/api/estado')}catch(e){$('hora').textContent='sem conexão';return}
 const e=estado;$('nome').textContent=e.nome;$('hora').textContent=e.hora+(e.modoManual?' · modo manual':'')+' · início '+e.inicio;$('ver').textContent='v'+e.versao;
 $('faixaRelogio').style.display=e.relogioValido?'none':'block';
 $('alarmes').innerHTML=e.alarmes.map(a=>'<div class="alarme">⚠ '+traduzAlarme(a)+'</div>').join('')+(e.alarmes.length?'<div class="botoes" style="margin-bottom:10px"><button class="sec" onclick="cmd({acao:\'reconhecer\'})">Reconhecer alarmes</button></div>':'');
 $('estado').textContent=NOME_ESTADO[e.fila.estado]||e.fila.estado;
 const a=e.atual;
 if(a){let d=a.nome+' · '+NOME_FASE[a.fase]+' · falta '+mmss(a.restanteSeg);
  if(a.fertiliza)d+=' · injeção '+Math.round(a.injetadoSeg)+'/'+a.injecaoAlvoSeg+' s (tanque '+(a.tanque+1)+')';
  const t=[];if(a.estabilizando)t.push('estabilizando');if(a.aguardandoInjecao)t.push('aguardando condições para injetar');if(a.troca)t.push('troca de setor');if(a.retrolavagem)t.push('retrolavagem');
  if(t.length)d+=' · '+t.join(', ');
  d+='<br>Fila: falta '+mmss(e.fila.restanteSeg);
  $('detalhe').innerHTML=d;$('progresso').style.width=Math.min(100,100*a.aplicadoSeg/Math.max(1,a.aplicadoSeg+a.restanteSeg))+'%'}
 else{$('detalhe').textContent=e.fila.n?('Fila com '+e.fila.n+' setores'):'Próxima fila às '+e.inicio;$('progresso').style.width='0'}
 const en=e.entradas;
 $('pressao').innerHTML=en.pressaoOk?n(en.pressaoBar,2)+' bar':'<span class="erro">sem sinal</span>';
 $('corrente').innerHTML=en.correnteOk?n(en.correnteA,1)+' A':'<span class="erro">sem sinal</span>';
 $('contator').textContent=en.contator?'ligado':'desligado';
 $('saidas').textContent=e.saidas.length?e.saidas.join(', '):'nenhuma';
 const c=e.clima;
 $('temp').innerHTML=c.tempOk?n(c.temp,1)+' °C':(c.reservaOk?n(c.reserva,1)+' °C <span class="aviso">(reserva)</span>':'<span class="erro">sem sensor</span>');
 $('ur').innerHTML=c.urOk?n(c.ur,0)+' %':'<span class="erro">sem sensor</span>';
 $('chuva').textContent=n(c.chuvaHojeMm,1)+' mm / '+n(c.chuvaHoraMm,1)+' mm';
 $('tminmax').textContent=n(c.tminHoje,1)+' / '+n(c.tmaxHoje,1)+' °C';
 $('eto').textContent=n(c.ultimaEto,2)+' mm ('+(METODO[c.metodo]||c.metodo)+')';
 $('infoRelogio').textContent='Hora do controlador: '+e.hora+'. '+(e.rtcPresente?'Relógio com bateria encontrado.':'Relógio com bateria NÃO encontrado: a hora se perde ao desligar.');
 if(aba==='hist')desenharEventos();
}
function traduzAlarme(a){const n={1:'Pressão baixa (cano rompido ou vazamento)',2:'Pressão alta (setor não abriu ou entupido)',3:'Bomba a seco',4:'Contator da bomba sem retorno',5:'Pressão fora da faixa para injetar',6:'Sensor de UR sem resposta: ETo por Hargreaves',7:'Sem temperatura válida: ETo pela média do mês',8:'Emergência acionada',9:'Relógio sem hora válida',10:'Setores não atendidos',11:'Fertirrigação pendente',12:'Falha na memória (FRAM)',13:'Transdutor de pressão sem sinal',14:'Sensor de corrente sem sinal'}[a.codigo]||a.nome;
 return n+(a.setor>=0?' — setor '+(a.setor+1):'')}
function desenharEventos(){if(!estado)return;$('eventos').innerHTML=estado.eventos.map(v=>'<div class="linha"><span>'+v.texto+'</span><span class="fraco">'+v.quando.slice(5,16)+'</span></div>').join('')||'Nenhum evento'}

async function carregarFila(){
 const f=await get('/api/fila');$('filaData').textContent=f.data;
 if(!f.itens.length){$('fila').textContent='Nenhum setor na fila de hoje.';}
 else $('fila').innerHTML='<table><tr><th>Setor</th><th>Situação</th><th class="n">Tempo</th><th></th></tr>'+f.itens.map(i=>{
  let mot=[];if(i.motivo&1)mot.push('demanda');if(i.motivo&2)mot.push('fertirrigação');if(i.motivo&4)mot.push('manual');if(i.motivo&8)mot.push('limitado ao máximo');if(i.motivo&32)mot.push('estendido p/ fertirrigar');
  const cor=i.situacao==='concluido'?'verde':(i.situacao==='em_andamento'?'azul':((i.situacao==='falha'||i.situacao==='nao_atendido')?'verm':''));
  return '<tr><td>'+i.nome+'<br><span class="fraco">'+mot.join(', ')+(i.fertiliza?' · tanque '+(i.tanque+1)+' · '+i.injetadoSeg+'/'+i.injecaoAlvoSeg+' s':'')+'</span></td><td><span class="etiqueta '+cor+'">'+(NOME_SIT[i.situacao]||i.situacao)+'</span>'+(i.situacao==='em_andamento'?'<br><span class="fraco">'+NOME_FASE[i.fase]+'</span>':'')+'</td><td class="n">'+min(i.aplicadoSeg)+'<br><span class="fraco">de '+min(i.totalSeg)+'</span></td><td>'+(i.situacao==='pendente'?'<button class="sec" onclick="cmd({acao:\'tirar\',indice:'+i.indice+'})">Tirar</button>':'')+'</td></tr>'}).join('')+'</table>';
}
function irrigarAgora(){cmd({acao:'irrigar',setor:+$('agoraSetor').value,minutos:+$('agoraMin').value})}

async function carregarSetores(){
 const d=await get('/api/setores');
 $('setores').innerHTML=d.setores.map(s=>{const u=s.ultimoDia;const pct=100*s.laa/Math.max(.1,s.cta);const lim=100*(s.cta-s.cra)/Math.max(.1,s.cta);
  return '<div class="card"><h2>'+s.nome+' '+(s.ativo?'<span class="etiqueta verde">ativo</span>':'<span class="etiqueta verm">pausado</span>')+'</h2>'+
  '<div class="linha"><span>Água no solo (LAA)</span><b>'+n(s.laa,1)+' de '+n(s.cta,1)+' mm</b></div>'+
  '<div class="barra"><i style="width:'+pct+'%"></i><b style="left:'+lim+'%"></b></div>'+
  '<div class="fraco" style="margin:4px 0 6px">Linha vermelha: limite da CRA ('+n(s.cta-s.cra,1)+' mm). Manejo: '+(s.modo==='turno'?'turno fixo':'gatilho')+'</div>'+
  '<div class="linha"><span>Último dia: ETc / IRN</span><b>'+n(u.etc,2)+' / '+n(u.irn,1)+' mm</b></div>'+
  '<div class="linha"><span>Tempo pedido</span><b>'+(u.irrigar?n(u.tempoMin,0)+' min'+(u.limitado?' (calculado '+n(u.tempoCalculadoMin,0)+')':''):'não irrigar')+'</b></div>'+
  '<div class="linha"><span>Aplicado hoje</span><b>'+n(s.aplicadoHojeMin,0)+' min</b></div>'+
  '<div class="linha"><span>Intensidade / máximo</span><b>'+n(s.intensidadeMmH,2)+' mm/h · '+n(s.tempoMaximoMin,0)+' min</b></div>'+
  '<div class="botoes">'+(s.ativo?'<button class="sec" onclick="cmd({acao:\'pausar\',setor:'+s.indice+'}).then(carregarSetores)">Pausar setor</button>':'<button onclick="cmd({acao:\'ativar\',setor:'+s.indice+'}).then(carregarSetores)">Ativar setor</button>')+'</div></div>'}).join('');
}

let tanquesNomes=[];
async function carregarAplicacoes(){
 const d=await get('/api/aplicacoes');tanquesNomes=d.tanques;
 $('apTanque').innerHTML=d.tanques.map((t,i)=>'<option value="'+i+'">'+t+'</option>').join('');
 if(!setoresNomes.length)await carregarNomes();
 if(!d.aplicacoes.length)$('aplicacoes').textContent='Nenhuma aplicação cadastrada.';
 else $('aplicacoes').innerHTML=d.aplicacoes.sort((a,b)=>a.data<b.data?-1:1).map(a=>{
  const set=a.injecaoSeg.map((v,i)=>v?setoresNomes[i]+': '+Math.round(a.feitoSeg[i]/60*10)/10+'/'+Math.round(v/60*10)/10+' min':'').filter(x=>x).join('<br>');
  const feito=a.injecaoSeg.every((v,i)=>!v||a.feitoSeg[i]>=v);
  return '<details><summary>'+a.data.split('-').reverse().join('/')+' · '+d.tanques[a.tanque]+' '+(feito?'<span class="etiqueta verde">feita</span>':(a.vencida?'<span class="etiqueta verm">vencida</span>':'<span class="etiqueta azul">pendente</span>'))+'</summary><div class="fraco" style="margin:6px 0">'+set+'</div><div class="botoes"><button class="sec" onclick=\'editarAplicacao('+JSON.stringify(a)+')\'>Editar</button><button class="perigo" onclick="if(confirm(\'Remover esta aplicação?\'))post(\'/api/aplicacao/remover\',{slot:'+a.slot+'}).then(carregarAplicacoes)">Remover</button></div></details>'}).join('');
 desenharCamposAplicacao();
}
async function carregarNomes(){const c=await get('/api/config');cfg=c;setoresNomes=c.setores.slice(0,c.numSetores).map(s=>s.nome);
 $('agoraSetor').innerHTML=setoresNomes.map((s,i)=>'<option value="'+i+'">'+s+'</option>').join('')}
function desenharCamposAplicacao(valores){$('apSetores').innerHTML=setoresNomes.map((s,i)=>'<div><label>'+s+'</label><input type="number" min="0" step="0.5" id="apS'+i+'" value="'+(valores&&valores[i]?Math.round(valores[i]/60*10)/10:'')+'"></div>').join('')}
function novaAplicacao(){$('apSlot').value=-1;$('tituloAp').textContent='Nova aplicação';$('apData').value=new Date(Date.now()-new Date().getTimezoneOffset()*60000).toISOString().slice(0,10);desenharCamposAplicacao()}
function editarAplicacao(a){$('apSlot').value=a.slot;$('tituloAp').textContent='Editar aplicação';$('apData').value=a.data;$('apTanque').value=a.tanque;desenharCamposAplicacao(a.injecaoSeg);window.scrollTo(0,document.body.scrollHeight)}
async function salvarAplicacao(){const inj=[];for(let i=0;i<24;i++){const el=$('apS'+i);inj.push(el&&el.value?Math.round(parseFloat(el.value.replace(',','.'))*60):0)}
 if(!inj.some(v=>v>0))return aviso('Informe o tempo de injeção de pelo menos um setor');
 const r=await post('/api/aplicacao',{slot:+$('apSlot').value,data:$('apData').value,tanque:+$('apTanque').value,injecaoSeg:inj});if(r.ok){novaAplicacao();carregarAplicacoes()}}

async function carregarDias(){
 const d=await get('/api/dias');
 if(!d.dias.length){$('dias').textContent='Ainda não há dias fechados.';return}
 const linhas=d.dias.map(l=>l.split(';')).reverse();
 const mx=Math.max(1,...linhas.map(c=>Math.max(parseFloat((c[5]||'0').replace(',','.'))||0,parseFloat((c[4]||'0').replace(',','.'))||0)));
 $('dias').innerHTML='<table><tr><th>Dia</th><th class="n">Mín</th><th class="n">Máx</th><th class="n">UR</th><th class="n">Chuva</th><th class="n">ETo</th><th></th></tr>'+linhas.map(c=>{const eto=parseFloat((c[5]||'0').replace(',','.'))||0,ch=parseFloat((c[4]||'0').replace(',','.'))||0;
  return '<tr><td>'+c[0].slice(8,10)+'/'+c[0].slice(5,7)+'</td><td class="n">'+(c[1]||'--')+'</td><td class="n">'+(c[2]||'--')+'</td><td class="n">'+(c[3]&&c[3]!=='-1'?c[3]:'--')+'</td><td class="n">'+c[4]+'</td><td class="n">'+c[5]+(c[6]&&c[6]!=='rede_neural'?'*':'')+'</td><td style="width:70px"><div class="barra" style="height:6px;margin-bottom:2px"><i style="width:'+(100*eto/mx)+'%;background:var(--amar)"></i></div><div class="barra" style="height:6px"><i style="width:'+(100*ch/mx)+'%"></i></div></td></tr>'}).join('')+'</table><p class="fraco">Barras: ETo (laranja) e chuva (azul), em mm. * ETo estimada sem todos os sensores.</p>';
}

// ---------------- configuração ----------------
const CAMPOS_GERAL=[['nome','Nome da propriedade','text'],['latitude','Latitude (graus, sul negativo)','num'],['horaInicio','Hora de início da fila','int'],['minutoInicio','Minuto de início','int'],
['modoManual','Modo manual (tempo fixo por setor, sem cálculo)','bool'],['chuvaMinimaMm','Chuva mínima efetiva (mm/dia)','num'],['chuvaInterrompeMmH','Chuva que interrompe a fila (mm em 1 h; 0 = nunca)','num'],['mmPorPulso','Pluviômetro: mm por pulso','num'],
['usaPressao','Usar transdutor de pressão','bool'],['pressaoMinBar','Pressão mínima (bar)','num'],['pressaoMaxBar','Pressão máxima (bar)','num'],['tempoEstabilizacaoSeg','Estabilização após ligar/trocar (s)','int'],['tempoFalhaPressaoSeg','Pressão fora por (s) = falha do setor','int'],['tempoFalhaInjecaoSeg','Fora da faixa por (s) = para a injeção','int'],
['usaCorrente','Usar sensor de corrente (bomba a seco)','bool'],['correnteMinA','Corrente mínima da bomba (A)','num'],['tempoBombaSecoSeg','Corrente baixa por (s) = bomba a seco','int'],
['usaRetornoContator','Usar retorno do contator','bool'],['tempoRetornoContatorSeg','Sem retorno do contator por (s)','int'],['sobreposicaoSeg','Sobreposição na troca de setor (s)','int'],
['retroIntervaloHoras','Retrolavagem a cada (h de bomba; 0 = desligada)','num'],['retroDuracaoSeg','Duração da retrolavagem (s)','int'],['paradaLongaDias','Parada longa: recomeçar solo cheio após (dias)','int'],['diasMaxPendente','Fertirrigação pendente vence após (dias)','int']];
const CAMPOS_SAIDAS=[['saidaBomba','Bomba principal','saida'],['saidaInjetora','Bomba injetora','saida'],['saidaTanque1','Válvula do tanque 1','saida'],['saidaTanque2','Válvula do tanque 2','saida'],['saidaTanque3','Válvula do tanque 3','saida'],
['saidaAgitador1','Agitador 1','saida'],['saidaAgitador2','Agitador 2','saida'],['saidaAgitador3','Agitador 3','saida'],['saidaRetrolavagem','Retrolavagem','saida']];
const CAMPOS_SENSORES=[['pressaoFundoEscalaBar','Transdutor: pressão em 20 mA (bar)','num'],['correnteAmperePorVolt','Sensor de corrente: A por V','num'],['modbusEndereco','Sensor de clima: endereço Modbus','int'],['modbusFuncao','Função Modbus (3 ou 4)','int'],['modbusRegistroTemp','Registro da temperatura','int'],['modbusRegistroUr','Registro da UR','int'],['modbusEscala','Escala (valor bruto × escala)','num'],['modbusBaud','Velocidade (baud)','int']];
const CAMPOS_SETOR=[['nome','Nome','text'],['ativo','Ativo','bool'],['saida','Saída (S1 = 1)','saida'],['modo','Manejo','modo'],['intervaloTurnoDias','Turno fixo: a cada (dias)','int'],['tempoMaximoMin','Tempo máximo (min)','num'],['tempoManualMin','Tempo no modo manual (min)','num'],
['cc','Capacidade de campo (%)','num'],['pmp','Ponto de murcha (%)','num'],['ds','Densidade do solo (g/cm³)','num'],['z','Profundidade da raiz (cm)','num'],['f','Fator f','num'],['ei','Eficiência (0 a 1)','num'],
['vazaoEmissorLh','Vazão do emissor (L/h)','num'],['emissoresPorPlanta','Emissores por planta','num'],['espacamentoLinhasM','Espaçamento entre linhas (m)','num'],['espacamentoPlantasM','Espaçamento entre plantas (m)','num'],['areaMolhadaPct','Área molhada (%)','num'],
['anoPlantio','Ano de plantio','int'],['mesPlantio','Mês de plantio','int'],['avancoMin','Avanço (min)','num'],['limpezaMin','Limpeza (min)','num']];
const CAMPOS_TANQUE=[['nome','Nome da calda','text'],['agitacaoAntesMin','Agitador liga antes da injeção (min)','num'],['agitacaoLigadoMin','Ciclo: ligado (min; 0 = contínuo)','num'],['agitacaoDesligadoMin','Ciclo: desligado (min)','num']];
function campo(id,rot,tipo,val){
 if(tipo==='bool')return '<label><input type="checkbox" id="'+id+'" '+(val?'checked':'')+'>'+rot+'</label>';
 if(tipo==='modo')return '<div><label>'+rot+'</label><select id="'+id+'"><option value="gatilho" '+(val==='gatilho'?'selected':'')+'>Gatilho (CRA)</option><option value="turno" '+(val==='turno'?'selected':'')+'>Turno fixo</option></select></div>';
 if(tipo==='saida')return '<div><label>'+rot+'</label><input type="number" min="1" max="48" id="'+id+'" value="'+(val+1)+'"></div>';
 return '<div><label>'+rot+'</label><input id="'+id+'" '+(tipo==='text'?'':'type="number" step="any"')+' value="'+(val==null?'':String(val).replace(/"/g,'&quot;'))+'"></div>'}
function lerCampo(id,tipo){const el=$(id);if(!el)return undefined;if(tipo==='bool')return el.checked;if(tipo==='text'||tipo==='modo')return el.value;const v=parseFloat(String(el.value).replace(',','.'));if(isNaN(v))return undefined;if(tipo==='saida')return Math.round(v)-1;return tipo==='int'?Math.round(v):v}
async function carregarConfig(){
 cfg=await get('/api/config');const g=cfg.geral;
 let h='<div class="card"><h2>Geral</h2><div class="grade">'+CAMPOS_GERAL.map(c=>campo('g_'+c[0],c[1],c[2],g[c[0]])).join('')+'</div></div>';
 h+='<div class="card"><h2>Saídas das funções auxiliares</h2><p class="fraco">Número da saída (S1 = 1). Padrão: S25 a S33. Com uma placa de relés só, use S9 a S16 e os setores em S1 a S8.</p><div class="grade">'+CAMPOS_SAIDAS.map(c=>campo('a_'+c[0],c[1],c[2],g[c[0]])).join('')+'</div></div>';
 h+='<div class="card"><h2>Sensores</h2><div class="grade">'+CAMPOS_SENSORES.map(c=>campo('s_'+c[0],c[1],c[2],g.sensores[c[0]])).join('')+'</div></div>';
 h+='<div class="card"><h2>Setores</h2>'+campo('numSetores','Número de setores instalados','int',cfg.numSetores);
 h+=cfg.setores.slice(0,cfg.numSetores).map((s,i)=>'<details><summary>'+s.nome+(s.ativo?'':' (pausado)')+'</summary><div class="grade">'+CAMPOS_SETOR.map(c=>campo('st'+i+'_'+c[0],c[1],c[2],s[c[0]])).join('')+'</div></details>').join('')+'</div>';
 h+='<div class="card"><h2>Tanques de calda</h2>'+cfg.tanques.map((t,i)=>'<details><summary>'+t.nome+'</summary><div class="grade">'+CAMPOS_TANQUE.map(c=>campo('tq'+i+'_'+c[0],c[1],c[2],t[c[0]])).join('')+'</div></details>').join('')+'</div>';
 h+='<div class="card"><h2>Tabela de Kc (provisória)</h2><p class="fraco">Linha = faixa de idade da lavoura (até N meses); coluna = mês.</p><div style="overflow-x:auto"><table class="kc"><tr><th>Até (meses)</th>'+['J','F','M','A','M','J','J','A','S','O','N','D'].map(m=>'<th>'+m+'</th>').join('')+'</tr>'+
  cfg.kc.valores.map((l,f)=>'<tr><td><input id="kci'+f+'" value="'+cfg.kc.idadeMaxMeses[f]+'"></td>'+l.map((v,m)=>'<td><input id="kc'+f+'_'+m+'" value="'+v+'"></td>').join('')+'</tr>').join('')+'</table></div></div>';
 const MESES=['J','F','M','A','M','J','J','A','S','O','N','D'];
 h+='<div class="card"><h2>ETo de referência (mm/dia)</h2><p class="fraco">Usada só quando não há sensor de clima nem média aprendida (instalação nova ou sensor quebrado). O padrão é aproximado para o norte do ES: ajuste para a sua região.</p><table class="kc">'+[0,6].map(k=>'<tr>'+MESES.slice(k,k+6).map(m=>'<th>'+m+'</th>').join('')+'</tr><tr>'+
  (g.etoReferencia||[]).slice(k,k+6).map((v,m)=>'<td><input id="er'+(k+m)+'" inputmode="decimal" value="'+(Math.round(v*10)/10)+'"></td>').join('')+'</tr>').join('')+'</table></div>';
 h+='<div class="botoes" style="margin-bottom:10px"><button onclick="salvarConfig()">Salvar configuração</button></div>';
 $('formConfig').innerHTML=h;
 setoresNomes=cfg.setores.slice(0,cfg.numSetores).map(s=>s.nome);
}
async function salvarConfig(){
 const o={geral:{sensores:{}},setores:[],tanques:[],kc:{idadeMaxMeses:[],valores:[]}};
 CAMPOS_GERAL.forEach(c=>{const v=lerCampo('g_'+c[0],c[2]);if(v!==undefined)o.geral[c[0]]=v});
 CAMPOS_SENSORES.forEach(c=>{const v=lerCampo('s_'+c[0],c[2]);if(v!==undefined)o.geral.sensores[c[0]]=v});
 CAMPOS_SAIDAS.forEach(c=>{const v=lerCampo('a_'+c[0],c[2]);if(v!==undefined)o.geral[c[0]]=v});
 const er=[];for(let m=0;m<12;m++){const el=$('er'+m);if(el)er.push(parseFloat(el.value.replace(',','.')))}if(er.length===12&&er.every(v=>!isNaN(v)))o.geral.etoReferencia=er;
 const ns=lerCampo('numSetores','int');if(ns)o.numSetores=ns;
 cfg.setores.forEach((s,i)=>{const x={};if(i<cfg.numSetores)CAMPOS_SETOR.forEach(c=>{const v=lerCampo('st'+i+'_'+c[0],c[2]);if(v!==undefined)x[c[0]]=v});
  if(i>=cfg.numSetores&&ns&&i<ns)x.ativo=true;o.setores.push(x)});
 cfg.tanques.forEach((t,i)=>{const x={};CAMPOS_TANQUE.forEach(c=>{const v=lerCampo('tq'+i+'_'+c[0],c[2]);if(v!==undefined)x[c[0]]=v});o.tanques.push(x)});
 for(let f=0;f<cfg.kc.valores.length;f++){o.kc.idadeMaxMeses.push(parseInt($('kci'+f).value));const l=[];for(let m=0;m<12;m++)l.push(parseFloat($('kc'+f+'_'+m).value.replace(',','.')));o.kc.valores.push(l)}
 const r=await post('/api/config',o);if(r.ok){setoresNomes=[];carregarConfig();carregarNomes()}}
function carregarArquivoCfg(el){const f=el.files[0];if(!f)return;const r=new FileReader();
 r.onload=async()=>{let o;try{o=JSON.parse(r.result)}catch(e){return aviso('Arquivo inválido')}
  if(!confirm('Substituir o cadastro atual pelo do arquivo?'))return;const j=await post('/api/config',o);if(j.ok){carregarConfig();carregarNomes()}el.value=''};
 r.readAsText(f)}
function salvarWifi(){post('/api/wifi',{ssid:$('wifiSsid').value,senha:$('wifiSenha').value})}
// Firmware: o arquivo é conferido aqui antes do envio (placa e versão gravadas nele) e de novo
// no controlador, que só troca de versão se tudo bater.
let fw=null,fwArq=null;
function nomeVer(a){return a.identificada?'v'+a.versao:'versão sem identificação (anterior à 0.5.0)'}
async function carregarFirmware(){try{fw=await(await fetch('/api/firmware')).json()}catch(e){return}
 $('fwInfo').innerHTML='Instalada: <b>v'+fw.versao+'</b> · placa '+fw.placa+(fw.emTeste?'<br><span class="aviso">Em teste: fica definitiva depois de 2 min funcionando. Se reiniciar antes disso, o controlador volta sozinho para a versão anterior.</span>':'');
 const a=fw.anterior;
 $('fwOutra').innerHTML=!a.existe?'Nenhuma outra versão guardada.':a.falhou?'<span class="erro">A '+nomeVer(a)+' não chegou a funcionar e o controlador voltou para esta.</span>':'Outra versão guardada: '+nomeVer(a)+'.';
 $('fwVoltarBox').style.display=a.podeVoltar?'':'none';$('fwVoltar').textContent='Usar a '+(a.identificada?'v'+a.versao:'outra versão')}
function marcaFw(b){const p=[83,73,73,82,45,70,87,124];
 for(let i=0;i+8<b.length;i++){if(b[i]!==83)continue;let k=1;while(k<8&&b[i+k]===p[k])k++;if(k<8)continue;
  let s='';for(let j=i+8;j<b.length&&j<i+48&&b[j]>31&&b[j]<127;j++)s+=String.fromCharCode(b[j]);
  const m=/^([a-z0-9_-]{1,15})\|([0-9A-Za-z.+-]{1,15})\|/.exec(s);if(m)return{placa:m[1],versao:m[2]}}
 return null}
function cmpVer(a,b){const x=a.split(/[.-]/),y=b.split(/[.-]/);for(let i=0;i<3;i++){const d=(parseInt(x[i])||0)-(parseInt(y[i])||0);if(d)return d}return 0}
function conferirArquivoFw(el){fwArq=null;$('fwEnviar').disabled=true;$('fwStatus').textContent='';const f=el.files[0],o=$('fwArquivo');if(!f){o.textContent='';return}
 const r=new FileReader();r.onload=()=>{const b=new Uint8Array(r.result),m=b[0]===0xE9?marcaFw(b):null;
  if(!m){o.innerHTML='<span class="erro">Este arquivo não é um firmware do controlador.</span>';return}
  if(fw&&m.placa!==fw.placa){o.innerHTML='<span class="erro">Arquivo da placa "'+m.placa+'", mas este controlador é "'+fw.placa+'": use o siir-'+fw.placa+'-v'+m.versao+'.bin.</span>';return}
  const c=fw?cmpVer(m.versao,fw.versao):1;
  o.innerHTML='Arquivo: <b>v'+m.versao+'</b>'+(c>0?' (mais nova)':c<0?' <span class="aviso">(mais antiga que a instalada)</span>':' <span class="aviso">(a mesma que está instalada)</span>');
  fwArq={f:f,versao:m.versao};$('fwEnviar').disabled=false};
 r.readAsArrayBuffer(f)}
function enviarFirmware(){if(!fwArq)return aviso('Escolha o arquivo .bin');
 if(!confirm('Instalar a v'+fwArq.versao+'? A irrigação para durante a atualização (cerca de 1 min) e o controlador reinicia.'))return;
 const fd=new FormData();fd.append('firmware',fwArq.f,fwArq.f.name);const x=new XMLHttpRequest();$('fwEnviar').disabled=true;
 x.upload.onprogress=e=>{$('fwStatus').textContent='Enviando: '+Math.round(100*e.loaded/e.total)+'%'};
 x.onload=()=>{$('fwStatus').textContent=x.responseText;if(x.status===200)esperarVolta(fwArq.versao);else{$('fwEnviar').disabled=false;carregarFirmware()}};
 x.onerror=()=>{$('fwStatus').textContent='Falha no envio: confira se o celular continua no Wi-Fi do controlador e tente de novo.';$('fwEnviar').disabled=false};
 x.open('POST','/update');x.send(fd)}
function esperarVolta(v){let n=0;const t=setInterval(async()=>{n++;
 try{const e=await(await fetch('/api/estado')).json();clearInterval(t);
  $('fwStatus').innerHTML=!v||e.versao===v?'<span class="ok">Controlador de volta com a v'+e.versao+'. Ela fica definitiva depois de 2 min funcionando.</span>':'<span class="erro">O controlador voltou com a v'+e.versao+': a versão nova não iniciou.</span>';
  $('arquivoFw').value='';$('fwArquivo').textContent='';carregarFirmware()}
 catch(e){if(n>40){clearInterval(t);$('fwStatus').textContent='O controlador não respondeu. Reconecte o celular ao Wi-Fi dele e recarregue a página.'}}},3000)}
async function voltarVersao(){const a=fw&&fw.anterior;if(!a)return;
 if(!confirm('Trocar para a '+(a.identificada?'v'+a.versao:'outra versão')+'? O controlador reinicia e a irrigação em andamento para.'))return;
 const j=await post('/api/firmware/voltar',{});if(j.ok){$('fwStatus').textContent=j.mensagem;esperarVolta(a.identificada?a.versao:'')}}

async function carregarLora(){let l;try{l=await get('/api/lora')}catch(e){return}
 $('loraAtivo').checked=l.ativo;$('loraId').value=l.id||'';$('loraNivel').value=l.nivel||2;$('loraCodigo').value='';
 const m=l.modulo||{},e=l.enlace;let t=!l.ativo?'Desligado.':!l.temRede?'Falta o código da rede.':m.presente?'Módulo '+m.uid+' na rede '+l.rede+' (perfil '+l.perfil+')':'Módulo com problema: '+(m.erro||'sem resposta');
 if(e)t+=' · '+(e.ultimoContatoSeg<0?'ainda sem contato com a ponte':'último contato há '+e.ultimoContatoSeg+' s')+' · '+e.quadrosEnviados+' enviados, '+e.quadrosRecebidos+' recebidos'+(e.recusadosChave?' · '+e.recusadosChave+' recusados (chave)':'');
 $('loraInfo').textContent=t}
async function salvarLora(){const r=await post('/api/lora',{ativo:$('loraAtivo').checked,id:+$('loraId').value,nivel:+$('loraNivel').value,codigo:$('loraCodigo').value.trim()});carregarLora()}
// Pela ponte ou pela internet cada atualização ocupa o rádio (e gasta dados do servidor):
// com a página escondida ou parada há 10 min, deixa de atualizar até um toque.
let ultimoUso=Date.now(),pausada=false,ocupado=false;
function emUso(){ultimoUso=Date.now();if(pausada){pausada=false;ciclo()}}
async function ciclo(){
 if(!LOCAL){if(document.hidden)return;
  if(Date.now()-ultimoUso>600000){if(!pausada){pausada=true;const f=$('faixaRemota');f.style.display='block';f.textContent='Atualização pausada para poupar o rádio: toque na tela para continuar.'}return}}
 if(ocupado)return;ocupado=true;try{await atualizar()}finally{ocupado=false}}
if(!LOCAL){['pointerdown','keydown','scroll'].forEach(ev=>addEventListener(ev,emUso,{passive:true}));
 document.addEventListener('visibilitychange',()=>{if(!document.hidden){ultimoUso=Date.now();pausada=false;ciclo()}})}
carregarNomes();novaAplicacao();ciclo();setInterval(ciclo,LOCAL?2000:10000);
</script>
</body>
</html>
)PAGINA";
