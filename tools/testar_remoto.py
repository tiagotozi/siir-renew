#!/usr/bin/env python3
"""Testa a página de acesso pela internet (docs/remoto.html) num navegador de verdade, com um
servidor MQTT de mentira no lugar do mqtt.js: entrada, lista de controladores, pedidos e
respostas pelos tópicos, comando, cartões escondidos e a pausa por falta de uso.

    pip install playwright        (usa o Chrome instalado; ou: playwright install chromium)
    python tools/testar_remoto.py
"""
import json, os, shutil, sys
from playwright.sync_api import sync_playwright

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
HTML = open(os.path.join(RAIZ, "docs", "remoto.html"), encoding="utf-8").read()
CHROME = os.environ.get("CHROME") or shutil.which("google-chrome") or shutil.which("chromium")
ESTADO = {"nome": "Sítio Teste", "hora": "15/12 10:00", "inicio": "05:00", "versao": "0.6.0", "modoManual": False,
          "relogioValido": True, "alarmes": [], "fila": {"estado": "executando", "n": 3, "restanteSeg": 3000},
          "atual": {"nome": "Setor 2", "fase": "agua", "restanteSeg": 900, "fertiliza": False, "aplicadoSeg": 300},
          "entradas": {"pressaoOk": True, "pressaoBar": 2.1, "correnteOk": True, "correnteA": 8.2, "contator": True},
          "saidas": ["S2", "S25"], "clima": {"tempOk": True, "temp": 27.5, "urOk": True, "ur": 61, "chuvaHojeMm": 0,
          "chuvaHoraMm": 0, "tminHoje": 19, "tmaxHoje": 31, "ultimaEto": 4.2, "metodo": "pm"}, "rtcPresente": True}

FAKE = r"""
window.__pub=[];
window.mqtt={connect:function(url,opts){
 window.__url=url;window.__opts=opts;
 const h={};const c={on:(ev,f)=>{(h[ev]=h[ev]||[]).push(f);return c},
  subscribe:(t,o)=>{window.__subs=t;setTimeout(()=>{
    entregar('siir/sitio/ponte',{online:true,nome:'Casa',versao:'0.6.0',controladores:[3]});
    entregar('siir/sitio/c/3/sinal',{id:3,nome:'Quadro da represa',versao:'0.6.0',fila:'executando',setor:1,alarmes:[],recebido:Math.floor(Date.now()/1000)-40});
  },50)},
  publish:(t,m,o)=>{window.__pub.push([t,m]);const p=JSON.parse(m);
    setTimeout(()=>{let corpo=null,s=200,erro=undefined;
      if(p.p==='/api/estado')corpo=window.__ESTADO;
      else if(p.p==='/api/comando'){corpo={ok:true,mensagem:'Feito'}}
      else{s=504;erro='sem resposta do controlador'}
      const env={pronto:true,id:p.id,s:s,idade:3,corpo:corpo};if(erro)env.erro=erro;
      entregar(t.replace('/pedido','/resposta'),env)},120)},
  end:()=>{}};
 function entregar(t,o){(h.message||[]).forEach(f=>f(t,{toString:()=>JSON.stringify(o)}))}
 setTimeout(()=>(h.connect||[]).forEach(f=>f()),30);
 return c}};
"""

falhas = []
def conferir(cond, msg):
    print(('ok   ' if cond else 'FALHA ') + msg)
    if not cond: falhas.append(msg)

with sync_playwright() as p:
    b = p.chromium.launch(executable_path=CHROME, args=['--no-sandbox']) if CHROME else p.chromium.launch()
    ctx = b.new_context(viewport={'width': 390, 'height': 800})
    ctx.add_init_script("window.__ESTADO=" + json.dumps(ESTADO) + ";")
    ctx.route('https://cdn.jsdelivr.net/**', lambda r: r.fulfill(status=200, content_type='application/javascript', body=FAKE))
    ctx.route('https://siir.teste/**', lambda r: r.fulfill(status=200, content_type='text/html; charset=utf-8', body=HTML))
    pg = ctx.new_page()
    erros = []
    pg.on('pageerror', lambda e: erros.append(str(e)))
    pg.goto('https://siir.teste/remoto.html')
    pg.wait_for_timeout(500)
    conferir(pg.is_visible('#remHost'), 'tela de entrada aparece sem configuração')
    pg.fill('#remHost', 'abc123.emqxsl.com'); pg.fill('#remUsuario', 'pessoa'); pg.fill('#remSenha', 's3nha'); pg.fill('#remFazenda', ' Sítio ')
    pg.click('#remEntrar'); pg.wait_for_timeout(600)
    conferir(pg.evaluate('window.__url') == 'wss://abc123.emqxsl.com:8084/mqtt', 'conecta em wss://host:8084/mqtt (%s)' % pg.evaluate('window.__url'))
    conferir('siir/sitio/c/+/resposta' in pg.evaluate('window.__subs'), 'assina as respostas da propriedade (nome normalizado)')
    # mesmos casos de test/test_lora (normalizarNomeTopico, na ponte)
    casos = {"Sítio Boa Vista": "sitio-boa-vista", "  FAZENDA São João / lote #2+ ": "fazenda-sao-joao-lote-2",
             "Açaí_Ñandú.ÆØ": "acai_nandu", "já-normal_1": "ja-normal_1", "€ ✓": "",
             "a" * 31 + " bc": "a" * 31, "x" * 40: "x" * 32}
    for e, esperado in casos.items():
        obtido = pg.evaluate('t => window.SIIR_NOME_TOPICO(t)', e)
        conferir(obtido == esperado, 'nome no tópico %r -> %r (veio %r)' % (e, esperado, obtido))
    lista = pg.inner_text('#remLista')
    conferir('Quadro da represa' in lista and 'no ar' in lista, 'lista mostra a ponte no ar e o controlador')
    pg.click('#remLista button'); pg.wait_for_timeout(1500)
    conferir('c=3' in pg.url, 'abre o controlador 3')
    conferir(pg.inner_text('#nome') == 'Sítio Teste', 'página do controlador carregou o estado pelo MQTT')
    pub = pg.evaluate('window.__pub')
    conferir(any(t == 'siir/sitio/c/3/pedido' and json.loads(m)['p'] == '/api/estado' for t, m in pub), 'pedido publicado no tópico do controlador')
    conferir(pg.evaluate("getComputedStyle(document.getElementById('cardLora')).display") == 'none', 'cartões só-local escondidos')
    conferir('Pela internet' in pg.inner_text('#faixaRemota'), 'faixa avisa que é pela internet')
    # comando
    n0 = len(pub)
    pg.evaluate("cmd({acao:'parar'})"); pg.wait_for_timeout(600)
    pub = pg.evaluate('window.__pub')
    conferir(any(json.loads(m).get('p') == '/api/comando' and json.loads(m).get('m') == 'POST' for t, m in pub[n0:]), 'comando vai como POST')
    # pausa por falta de uso: adianta o relógio do último uso
    pg.evaluate('ultimoUso=Date.now()-11*60000')
    n1 = len(pg.evaluate('window.__pub'))
    pg.evaluate('ciclo()'); pg.wait_for_timeout(300)
    conferir('pausada' in pg.inner_text('#faixaRemota'), 'pausa depois de 10 min sem uso')
    conferir(len(pg.evaluate('window.__pub')) == n1, 'pausada não publica pedidos')
    pg.mouse.click(200, 300); pg.wait_for_timeout(600)
    conferir(len(pg.evaluate('window.__pub')) > n1, 'um toque volta a atualizar')
    # erro do servidor vira falha (não trava a página)
    r = pg.evaluate("get('/api/nada').then(()=> 'ok', e => 'erro: '+e.message)")
    conferir(r.startswith('erro: sem resposta do controlador'), 'resposta sem corpo vira erro (%s)' % r)
    conferir(not erros, 'sem erros de script %s' % erros)
    b.close()
print('FALHAS:', falhas if falhas else 'nenhuma')
sys.exit(1 if falhas else 0)
