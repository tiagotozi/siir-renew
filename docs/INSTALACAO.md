# Instalação na propriedade e comissionamento

Roteiro para a equipe de instalação: onde fica cada parte, como ligar os sensores, como
ajustar o cadastro e o que conferir antes de entregar ao produtor. A visão completa da
instalação (linha de água, estação de fertirrigação e a ordem de montagem) está em
[MONTAGEM.md](MONTAGEM.md).

![Instalação no cabeçal](img/05_instalacao_cabecal.svg)

## 1. Antes de ir ao campo

Levante na propriedade e anote:

- **Rede e quadro da bomba:**
  - rede: trifásica 220 V, 380/220 V ou monofásica;
  - tensão da bobina do contator (220 V entre fases é o caso dos desenhos);
  - se já existe relé de falta de fase.
- **Bomba:**
  - potência (cv), tensão e corrente de placa;
  - tipo de partida (direta, estrela-triângulo, soft-starter ou inversor);
  - se o contator aceita bloco auxiliar.
- **Solenoides:** tensão e tipo (12 ou 24 V, Vca ou Vcc), quantidade por setor e onde fica o
  painel de comando hidráulico.
- **Filtro:** tipo e se a retrolavagem é por solenoide.
- **Tanques:** quantos, se têm agitador (e a potência do motor) e a bomba injetora.
- **Setores:** vazão do emissor, emissores por planta, espaçamentos, data de plantio e o tempo
  que a linha leva para encher (avanço).
- **Acesso remoto (se o produtor quiser):** onde há Wi-Fi de 2,4 GHz com internet (casa,
  escritório), a distância e o que há no caminho até cada casa de bomba (morro, mata, galpão) e
  onde dá para pôr um mastro. Ver [REMOTO.md](REMOTO.md).

## 2. Posicionamento

| Parte | Onde | Cuidados |
| --- | --- | --- |
| Quadro de automação | Na casa de bomba, ao lado do quadro de força | Borda de baixo a 1,0 m do piso; longe de respingos e do sol direto; porta abrindo livre |
| Transdutor de pressão | Depois do filtro, antes do painel de solenoides, em cima do tubo | Registro de 1/4" para trocar sem parar a irrigação; manômetro ao lado para conferir |
| Ponto de injeção | Antes do filtro | Válvula de retenção e registro na linha de injeção; a calda nunca volta para o tanque |
| TC (sensor de corrente) | Dentro do quadro da bomba, numa das fases do motor | Abraça um condutor só (não o cabo inteiro) |
| Abrigo de sensores | Sobre grama, 5 a 10 m da casa de bomba, a 1,5–2 m do solo | A pelo menos 3 m de paredes; longe de telhado, asfalto e saída de ar quente; porta virada para o sul; mastro aterrado |
| Pluviômetro | Poste próprio, boca a 1,5 m, nivelado | Distância de qualquer obstáculo de pelo menos 2× a altura dele; limpar o funil todo mês |
| Antena do rádio LoRa (opcional) | Em cima da caixa do quadro ou no alto da casa de bomba, na vertical | Nunca dentro da caixa metálica; com visada para a ponte; protetor de surto coaxial aterrado na entrada do cabo |
| Ponte LoRa (opcional) | Dentro de casa, perto da tomada e com bom sinal do Wi-Fi; antena no alto (mastro de 6 a 10 m se a distância for grande) | Mastro aterrado; cabo coaxial de baixa perda se passar de 5 m |

## 3. Cabos

| Ligação | Cabo | Observação |
| --- | --- | --- |
| Quadro da bomba → quadro de automação (220 V) | PP 3 × 2,5 mm² | Circuito exclusivo, com disjuntor no quadro da bomba |
| Comando de K1 (L1, L2, emergência, RF, seletora, relé S25, retorno) | PP 7 × 1,0 mm² | Até 3 m; ver diagrama 02 |
| Solenoides | Multipolar 1,0 mm² (até 30 m) ou 1,5 mm² (até 60 m) | Um condutor por solenoide e um retorno comum |
| RS485 (abrigo) | 2 pares trançados com blindagem, 0,5 mm² | Um par para A/B, o outro para +24 V/0 V |
| 4–20 mA (transdutor) | 1 par trançado com blindagem, 0,5 mm² | |
| DS18B20 | 3 vias com blindagem, 0,5 mm² | Pode ir no mesmo eletroduto do RS485 |
| Pluviômetro | 2 vias, 0,5 mm² | |
| TC | Cabo do próprio TC, até 5 m | Se precisar emendar, use cabo blindado |
| Antena do rádio (opcional) | Coaxial 50 Ω: RG-58 até 5 m; LMR-240 ou LMR-400 acima disso | Passa-parede SMA ou N na caixa; volta de gotejamento antes da entrada |

Cabos de sinal vão em eletroduto separado do 220 V (ou, no mínimo, a 20 cm de distância).
Blindagens vão ao PE **só no lado do quadro**. Todo cabo que sai da casa de bomba passa por um
DPS de sinal no quadro.

## 4. Aterramento e raios

- **Haste:** uma haste de cobre com resistência de até 10 Ω, perto dos quadros, ligada à
  barra PE do quadro de automação e à terra do quadro da bomba (equipotencialização).
- **Abrigo:** mastro aterrado na mesma malha, com cabo de pelo menos 16 mm².
- **0 V:** o 0 V da fonte de 24 V vai ao PE em **um único ponto** (diagrama 01).
- **Região com muito raio:** DPS também no quadro da bomba, se ainda não houver.
- **Antena do rádio:** o mastro vai à mesma malha de terra; o protetor de surto coaxial, na
  entrada do cabo na caixa, vai à barra PE com cabo curto.

## 5. Dimensionamento do sensor de corrente (TC)

A corrente da bomba serve para detectar bomba a seco. O TC precisa estar na faixa certa: se
saturar, a queda de corrente da bomba a seco não aparece.

| Corrente de placa do motor | TC | Resistor de carga R13 | "Sensor de corrente: A por V" |
| --- | --- | --- | --- |
| até 25 A | SCT-013-030 (30 A / 1 V) | não montar | 30 |
| até 45 A | SCT-013-050 (50 A / 1 V) | não montar | 50 |
| até 90 A | SCT-013-100 (100 A / 50 mA) | 22 Ω | 91 |
| acima de 90 A | TC de painel X/5 A na fase + SCT-013-005 (5 A / 1 V) no secundário | não montar | X (ex.: 200 para TC 200/5) |

Corrente aproximada de motores trifásicos de 4 polos (use sempre a da placa do motor):

| cv | 5 | 7,5 | 10 | 15 | 20 | 25 | 30 | 40 | 50 | 60 | 75 | 80 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 380 V (A) | 7,6 | 11 | 15 | 23 | 30 | 38 | 45 | 61 | 76 | 91 | 113 | 121 |
| 220 V (A) | 13 | 20 | 26 | 39 | 52 | 65 | 78 | 105 | 131 | 157 | 196 | 209 |

## 6. Comissionamento (passo a passo)

Faça com a seletora em **0** até o passo 6.

1. **Energize o quadro.** O sinaleiro verde acende, o display mostra a hora e a rede
   `Irriga-XXXX` aparece no celular.
   - Cada controlador tem a **sua** senha, sorteada na primeira vez que liga. Ela aparece no
     display: aperte TELA até a tela WI-FI.
   - Anote a senha na etiqueta da porta.
   - Se alguém trocar a senha e esquecer, segure TELA por 10 s: nome e senha voltam aos de
     fábrica (os da etiqueta).
2. **Relógio.** Na página: acertar pela hora do celular. Confira a hora no display.
3. **Cadastro geral** (Configuração):
   - nome, latitude da propriedade e horário de início;
   - saídas auxiliares (padrão S25..S33; com uma placa de relés, S9..S16);
   - sensores: fundo de escala do transdutor, "A por V" do TC (tabela acima), dados do sensor
     RS485;
   - fora do norte do ES, ajuste a **ETo de referência** por mês: ela só é usada se a estação
     de clima nunca funcionou (ou queimou antes de o controlador aprender a média do mês).
4. **Setores.** Para cada setor:
   - nome, saída, solo (CC, PMP, densidade, raiz), eficiência;
   - emissor (vazão, emissores por planta, espaçamentos), área molhada, data de plantio;
   - tempo máximo.
   - Avanço = tempo medido para a linha encher. Limpeza: pelo menos igual ao avanço, costuma
     ser de 10 a 15 min.
5. **Sensores.** Confira na aba Agora: temperatura e UR coerentes com um termômetro; chuva
   (vire a báscula 4 vezes = 1 mm); pressão 0 bar com a bomba parada.
6. **Saídas, uma por uma**, **ainda com a seletora em 0** (a bomba não liga):
   - desmarque por enquanto "Usar sensor de corrente", "Usar retorno do contator" e
     "Usar transdutor de pressão", senão a falta de bomba vira alarme;
   - em Hoje → Irrigar agora, 1 minuto em cada setor. Confira se a solenoide certa abre (o
     relé e a solenoide fazem barulho) e se a bomba **não** liga;
   - marque de novo os três itens.
7. **Seletora em AUT.** Irrigar agora 5 min no setor de maior vazão:
   - anote a **pressão** e a **corrente** estabilizadas;
   - repita no setor de menor vazão.
8. **Limites** (Configuração):
   - Pressão mínima ≈ 70% da menor pressão normal; máxima ≈ 130% da maior.
   - Corrente mínima ≈ 75% da corrente normal. A bomba a seco costuma cair para 30–60%.
9. **Teste de falha da pressão.** Com um setor irrigando, feche devagar o registro depois do
   transdutor até passar da pressão máxima. Depois de 15 s, o setor deve ir para "falha".
   Volte o registro.
10. **Teste da bomba a seco**, sem secar a bomba de verdade: suba a "corrente mínima" para
    acima da corrente normal. Em 30 s, a fila deve ser suspensa. Volte o valor e toque em
    **Retomar**.
11. **Emergência.** Com a bomba ligada, aperte S0: tudo desliga na hora. Destrave e toque em
    **Retomar**.
12. **Fertirrigação com água limpa.** Cadastre uma aplicação de hoje, de 2 min, num setor, e
    use Iniciar fila agora. Confira a ordem: agitador → injetora e válvula do tanque → limpeza.
13. **Queda de energia.** Durante a injeção, desligue Q1 por 1 minuto e religue. O setor deve
    refazer o avanço e injetar só o que faltava (aba Fertirrigação).

## 7. Entrega ao produtor

- [ ] Etiqueta do Wi-Fi (nome, senha e QR code) colada na porta
- [ ] Produtor conectou o próprio celular e abriu a página
- [ ] Explicados:
  - seletora MAN/0/AUT e botão de emergência;
  - PARAR: um toque para parar; segurar 2 s para retomar;
  - PULAR: segurar 2 s;
  - TELA: segurar 10 s volta o Wi-Fi de fábrica.
- [ ] Explicado o que fazer nos alarmes mais comuns (pressão, bomba a seco, chuva)
- [ ] Fotografias do quadro aberto, do cabeçal e do abrigo
- [ ] Cadastro guardado: Configuração → **Baixar cadastro** (arquivo `config.json`). O mesmo
      arquivo carregado em outro controlador (**Carregar cadastro**) copia a configuração
- [ ] Com acesso remoto: produtor entrou pela página remota no próprio celular (ícone na tela
      inicial), viu cada controlador e sabe o nível liberado em cada um
      ([REMOTO.md](REMOTO.md)); etiqueta da ponte com o Wi-Fi e a senha dela
- [ ] Data da próxima visita, depois das 2 primeiras semanas, para conferir o histórico
