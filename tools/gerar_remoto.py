#!/usr/bin/env python3
"""Gera docs/remoto.html: a página do controlador para usar pela internet (MQTT).

É a mesma página de src/pagina.h, com o transporte trocado: em vez de falar com o
controlador no Wi-Fi dele, publica os pedidos no servidor MQTT, a ponte leva pelo rádio e a
resposta volta pelo mesmo caminho. Antes, uma tela pede o servidor, o usuário, a senha e a
propriedade, e mostra os controladores que mandaram sinal.

    python tools/gerar_remoto.py          (o GitHub confere que o arquivo está em dia)
    python tools/gerar_remoto.py --conferir
"""
import os
import sys

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SAIDA = os.path.join(RAIZ, "docs", "remoto.html")
MQTT_JS = "https://cdn.jsdelivr.net/npm/mqtt@5/dist/mqtt.min.js"

CASCA = r"""<script src="%MQTT%"></script>
<style>
#rem{position:fixed;inset:0;background:var(--fundo);z-index:20;overflow:auto;display:none}
#rem .caixa{max-width:520px;margin:0 auto;padding:12px}
#rem h1{font-size:20px;margin:6px 0 2px}#rem .ctrl{border:1px solid var(--borda);border-radius:8px;padding:10px;margin-bottom:8px;background:#fff}
#remBarra{position:fixed;top:0;right:0;z-index:15;padding:6px 10px}#remBarra a{color:#fff;font-size:13px}
</style>
<script>
// Acesso pela internet: o pedido vai ao servidor MQTT, a ponte leva pelo rádio LoRa ao
// controlador e a resposta volta pelo mesmo caminho (tópicos <base>/c/<n>/pedido e /resposta).
window.SIIR_MODO='remoto';
(function(){
 const CHAVE='siir_remoto',q=new URLSearchParams(location.search),CTRL=+q.get('c')||0;
 let cfg=null;try{cfg=JSON.parse(localStorage.getItem(CHAVE)||sessionStorage.getItem(CHAVE)||'null')}catch(e){}
 let cliente=null,conectado=null;const pend={},sinais={};
 const base=()=>cfg.prefixo+'/'+cfg.fazenda;
 function conectar(){
  if(conectado)return conectado;
  conectado=new Promise((ok,falha)=>{
   const url='wss://'+cfg.host+':'+cfg.porta+(cfg.caminho||'/mqtt');
   cliente=mqtt.connect(url,{username:cfg.usuario,password:cfg.senha,clientId:'siir-web-'+Math.random().toString(16).slice(2,10),clean:true,reconnectPeriod:4000,connectTimeout:15000});
   cliente.on('connect',()=>{cliente.subscribe([base()+'/ponte',base()+'/c/+/sinal',base()+'/c/+/resposta'],{qos:1});ok()});
   cliente.on('error',e=>{falha(e);mostrarErro('Não conectou ao servidor: '+(e&&e.message||e))});
   cliente.on('message',(t,m)=>{let j;try{j=JSON.parse(m.toString())}catch(e){return}
    if(t.endsWith('/sinal')){sinais[j.id]=j;desenharLista()}
    else if(t.endsWith('/ponte')){window.SIIR_PONTE=j;desenharLista()}
    else if(t.endsWith('/resposta')&&j.id&&pend[j.id]){const p=pend[j.id];delete pend[j.id];clearTimeout(p.t);
     if(window.SIIR_IDADE)window.SIIR_IDADE(j.idade);
     if(j.corpo==null)p.falha(new Error(j.erro||('erro '+j.s)));else p.ok(j.corpo)}});
  });return conectado}
 window.SIIR_TRANSPORTE=async function(m,u,o){
  if(!cfg||!CTRL)return new Promise(()=>{});  // tela de entrada aberta: a página espera
  await conectar();
  const id=Math.random().toString(36).slice(2,12);
  return new Promise((ok,falha)=>{
   pend[id]={ok,falha,t:setTimeout(()=>{delete pend[id];falha(new Error('sem resposta'))},240000)};
   cliente.publish(base()+'/c/'+CTRL+'/pedido',JSON.stringify({id,m,p:u,corpo:o===undefined?null:o}),{qos:1})})};
 // mesmo nome que a ponte grava (lib/siir_lora/src/topico.cpp): minúsculas, sem acento, a-z 0-9 - _
 function nomeTopico(t){return String(t||'').toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[\s.\-]+/g,'-').replace(/[^a-z0-9_-]/g,'').replace(/-+/g,'-').replace(/^-+/,'').slice(0,32).replace(/-+$/,'')}
 window.SIIR_NOME_TOPICO=nomeTopico;
 function esc(t){return String(t==null?'':t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
 const FILA={vazia:'Nada para hoje',executando:'Irrigando',parada:'PARADA',suspensa:'SUSPENSA (falha)',emergencia:'EMERGÊNCIA',concluida:'Fila concluída',interrompida_chuva:'Parada por chuva',cancelada:'Fila encerrada'};
 function mostrarErro(t){const e=document.getElementById('remErro');if(e)e.textContent=t}
 function desenharLista(){const l=document.getElementById('remLista');if(!l)return;
  const ids=Object.keys(sinais);const p=window.SIIR_PONTE;
  let h=p?'<p class="fraco">Ponte '+(p.online?'<span class="ok">no ar</span>':'<span class="erro">fora do ar</span>')+(p.nome?' · '+esc(p.nome):'')+'</p>':'<p class="fraco">Esperando notícias da ponte...</p>';
  h+=ids.length?ids.map(k=>{const s=sinais[k];const ago=s.recebido?Math.round(Date.now()/1000-s.recebido):-1;
   return '<div class="ctrl"><b>'+esc(s.nome||('Controlador '+s.id))+'</b> <span class="fraco">nº '+s.id+' · v'+esc(s.versao)+'</span><br>'+
    esc(FILA[s.fila]||s.fila)+(s.setor!=null?' · setor '+(s.setor+1):'')+(s.alarmes&&s.alarmes.length?' · <span class="erro">alarme</span>':'')+
    '<br><span class="fraco">sinal de '+(ago<0?'?':ago<120?ago+' s':Math.round(ago/60)+' min')+' atrás</span>'+
    '<div class="botoes"><button onclick="location.search=\'?c='+s.id+'\'">Abrir</button></div></div>'}).join(''):'<p class="fraco">Nenhum controlador mandou sinal ainda (o primeiro chega em até 5 min).</p>';
  l.innerHTML=h}
 function telaEntrada(){const r=document.getElementById('rem');r.style.display='block';
  const c=cfg||{host:'',porta:8084,caminho:'/mqtt',usuario:'',senha:'',prefixo:'siir',fazenda:''};
  r.innerHTML='<div class="caixa"><h1>Irrigação pela internet</h1><p class="fraco">O servidor e a propriedade são os da página da ponte (Internet). Use um usuário do servidor criado para as pessoas.</p>'+
   '<div class="card"><label>Servidor</label><input id="remHost" placeholder="xxxx.emqxsl.com" value="'+esc(c.host)+'">'+
   '<div class="grade"><div><label>Porta (WebSocket com TLS)</label><input id="remPorta" type="number" value="'+esc(c.porta)+'"></div><div><label>Caminho</label><input id="remCaminho" value="'+esc(c.caminho||'/mqtt')+'"></div></div>'+
   '<label>Usuário</label><input id="remUsuario" autocomplete="username" value="'+esc(c.usuario)+'"><label>Senha</label><input id="remSenha" type="password" autocomplete="current-password" value="'+esc(c.senha)+'">'+
   '<label>Propriedade (nome nos tópicos, na página da ponte)</label><input id="remFazenda" value="'+esc(c.fazenda)+'">'+
   '<label><input type="checkbox" id="remLembrar" '+(localStorage.getItem(CHAVE)?'checked':'')+'>Lembrar neste aparelho</label>'+
   '<div class="botoes"><button id="remEntrar">Entrar</button></div><p class="erro" id="remErro"></p></div>'+
   '<div class="card"><h2>Controladores</h2><div id="remLista" class="fraco">Entre para ver.</div></div></div>';
  document.getElementById('remEntrar').onclick=()=>{
   cfg={host:document.getElementById('remHost').value.trim(),porta:+document.getElementById('remPorta').value||8084,caminho:document.getElementById('remCaminho').value.trim()||'/mqtt',
    usuario:document.getElementById('remUsuario').value.trim(),senha:document.getElementById('remSenha').value,prefixo:c.prefixo||'siir',fazenda:nomeTopico(document.getElementById('remFazenda').value)};
   document.getElementById('remFazenda').value=cfg.fazenda;
   localStorage.removeItem(CHAVE);sessionStorage.removeItem(CHAVE);
   (document.getElementById('remLembrar').checked?localStorage:sessionStorage).setItem(CHAVE,JSON.stringify(cfg));
   if(cliente){cliente.end(true);cliente=null;conectado=null}
   mostrarErro('');conectar().then(desenharLista).catch(()=>{})};
  if(cfg)conectar().then(desenharLista).catch(()=>{})}
 window.addEventListener('DOMContentLoaded',()=>{
  const d=document.createElement('div');d.id='rem';document.body.appendChild(d);
  if(!cfg||!CTRL){telaEntrada();return}
  const b=document.createElement('div');b.id='remBarra';b.innerHTML='<a href="?">trocar de controlador</a>';document.body.appendChild(b);
  conectar().catch(()=>{telaEntrada()})});
})();
</script>"""


def gerar():
    s = open(os.path.join(RAIZ, "src", "pagina.h"), encoding="utf-8").read()
    html = s[s.index('R"PAGINA(') + len('R"PAGINA('):s.rindex(')PAGINA"')]
    marca = '<script src="/modo.js"></script>'
    if marca not in html:
        sys.exit("src/pagina.h sem o <script src=\"/modo.js\">")
    html = html.replace(marca, CASCA.replace("%MQTT%", MQTT_JS))
    html = html.replace("<title>Controlador de Irrigação</title>", "<title>Irrigação pela internet</title>")
    return "<!-- Gerado por tools/gerar_remoto.py a partir de src/pagina.h: não edite aqui. -->\n" + html


def main():
    novo = gerar()
    if "--conferir" in sys.argv:
        atual = open(SAIDA, encoding="utf-8").read() if os.path.exists(SAIDA) else ""
        if atual != novo:
            sys.exit("docs/remoto.html está desatualizado: rode python tools/gerar_remoto.py")
        print("docs/remoto.html em dia")
        return
    open(SAIDA, "w", encoding="utf-8", newline="\n").write(novo)
    print(f"gravado {os.path.relpath(SAIDA, RAIZ)} ({len(novo)} bytes)")


if __name__ == "__main__":
    main()
