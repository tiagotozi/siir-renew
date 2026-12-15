# Quadro de automação: diagramas e montagem

O quadro de automação é uma caixa nova, ao lado do quadro de força da bomba que já existe. Ele
**não substitui** a partida da bomba: entra no comando dela por um contato seco e por uma chave
Manual/0/Automático. Com a chave em Manual, ou com o controlador desligado, a bomba funciona como
hoje.

Os desenhos são para **rede trifásica de 220 V com comando de 220 V entre duas fases** (L1–L2),
o caso mais comum nas propriedades do ES. Nada depende de neutro. Em rede 380/220 V, use fase e
neutro (220 V) no lugar de L1 e L2. Nunca ligue 380 V neste quadro: fontes, trafo e contatos dos
relés são para até 250 V.

> A ligação no quadro de força da bomba (comando, contator, bloco auxiliar, relé de falta de
> fase, TC) e a alimentação de 220 V devem ser feitas por eletricista habilitado (NR-10). Os
> desenhos são de referência e precisam ser conferidos com o quadro existente de cada propriedade.

## Diagramas

Todos juntos em [Diagramas_quadro.pdf](Diagramas_quadro.pdf). A instalação completa (linha de
água, estação de fertirrigação, sequência das saídas e fluxo de montagem) está em
[MONTAGEM.md](MONTAGEM.md), desenhos 06 a 08.

| Desenho | O que mostra |
| --- | --- |
| [01 · Alimentação e proteção](img/01_alimentacao.svg) | Disjuntor geral bipolar, DPS nas duas fases, fonte de controle e fonte das solenoides separadas, injetora e agitadores |
| [02 · Comando da bomba](img/02_comando_bomba.svg) | Comando 220 V entre fases: emergência em hardware, relé de falta de fase, seletora MAN/0/AUT, intertravamento da injetora, supressores nas bobinas, sinais para a placa |
| [03 · Ligações de campo](img/03_ligacoes_campo.svg) | Saídas dos relés para as solenoides; tabela dos bornes da placa CPU |
| [04 · Layout do quadro](img/04_layout_quadro.svg) | Porta (display, sinaleiros, botões, emergência, seletora) e placa de montagem por fileiras |

![Comando da bomba](img/02_comando_bomba.svg)

## O que protege o sistema

**No quadro, sem depender do software:**

- **Emergência S0 com dois contatos NF.** Um corta o comando de 220 V da bomba, da injetora e
  dos agitadores; o outro avisa a placa. Funciona mesmo com o ESP32 desligado ou travado.
- **Relé de falta e sequência de fase (RF).** Sem uma fase, com fase invertida ou com tensão fora
  da faixa, o comando de K1 abre: o motor não queima por falta de fase. A placa vê o contator
  cair, suspende a fila e alarma. Se o quadro da bomba já tem RF, use o dele.
- **Injetora intertravada com a bomba.** A bobina de K2 passa pelo contato K1 23-24, então a
  injetora não liga com a bomba parada, nem que o relé S26 cole.
- **Relé térmico e proteções da bomba.** Continuam no circuito, antes do contato do controlador.
- **Seletora em MAN.** Tira o controlador do comando da bomba por completo.
- **Supressores RC nas bobinas de K1..K5.** Sem eles, o arco ao desligar a bobina gasta os
  contatos dos relés e gera ruído no quadro inteiro.
- **Fontes separadas.** Um curto nos fios das solenoides queima o F3 e derruba a G2, mas a placa
  CPU continua viva (G1), registra e alarma.

**Nas placas:**

- **Watchdog de hardware nas saídas.** Se o firmware travar ou as placas de relés pararem de
  responder, todos os relés desligam em cerca de 1 s.
- **Entradas isoladas.** Pluviômetro, retorno do contator e emergência são isolados por
  optoacoplador, com conversor isolado próprio.
- **Proteção contra surto e curto.** Todo borne que vai para o campo tem TVS, e cada alimentação
  de campo tem fusível rearmável. O laço 4–20 mA tem limitador de corrente.

**No firmware:**

- **Placas de relés reconfiguradas a cada segundo.** Uma placa que reiniciou por ruído volta
  sozinha.
- **Falha de comunicação com os relés.** Se durar 10 s, o firmware suspende a fila e alarma.
- **Botões com filtro.** Ruído de contator não aperta botão. "Retomar" e "Pular setor" só
  funcionam com o botão seguro por 2 s.

## Material do quadro (uma unidade)

| Item | Especificação |
| --- | --- |
| Caixa | **Policarbonato** IP65, 600 × 400 × 200 mm, com placa de montagem (500 × 400 mm para até 16 saídas). Caixa metálica bloqueia o Wi-Fi |
| Antena Wi-Fi | Antena 2,4 GHz RP-SMA de 3 a 5 dBi, prensa na lateral da caixa, cabo pigtail U.FL → RP-SMA de 15 a 20 cm (o módulo é o ESP32-WROOM-32UE) |
| Rádio LoRa (opcional) | Módulo Radioenge LoRaMESH **com regulador**, conector SMA; cabo JST XH de 4 vias (até 30 cm) no J13; antena 915 MHz por passa-parede no alto da caixa ou cabo coaxial até uma antena externa, com protetor de surto coaxial aterrado. Detalhes em [REMOTO.md](REMOTO.md) |
| Q1 | Disjuntor bipolar 10 A, curva C |
| F1 | DPS classe II, 2 polos, 275 V, 20 kA (L1–PE e L2–PE) |
| Q2 | Disjuntor bipolar 2 A, curva C (fonte de controle) |
| Q3 | Disjuntor bipolar 4 A, curva C (fonte das solenoides) |
| G1 | Fonte de controle 24 Vcc 30 W, trilho DIN (ex.: Mean Well HDR-30-24) |
| G2 | Fonte das solenoides 24 Vcc 100 W (ex.: HDR-100-24). Para solenoides 24 Vca, use o trafo T1 220/24 Vca 100 VA; para 12 Vcc, a HDR-100-12 |
| F2, F3 | Porta-fusível DIN 10×38 com fusível de 2 A (CPU) e 4 A (solenoides) |
| Q4..Q7 | Disjuntor-motor bipolar (ou tripolar com 2 polos em série) com faixa ajustada à corrente da injetora e dos agitadores |
| K2..K5 | Minicontator 9 A, bobina 220 Vca, **com supressor RC** (ou relé de interface 16 A para motores até 0,5 cv) |
| RC em K1 | Módulo supressor RC do contator existente (ou RC 0,22 µF + 100 Ω, 400 V) |
| RF | Relé de falta e sequência de fase para 220 V trifásico, com contato NA (se o quadro da bomba não tiver) |
| S0 | Botão de emergência cogumelo 40 mm, com trava, 2 contatos NF |
| S1 | Chave seletora 3 posições (MAN-0-AUT) 22 mm, com os contatos do diagrama 02 |
| Bloco auxiliar de K1 | 2NA frontal, compatível com o contator existente da bomba |
| Placas | Placa CPU + 1 a 3 placas de relés (ver `hardware/`), com **verniz de proteção** (acrílico) depois de testadas |
| Painel | OLED 0,96" I2C (SSD1306, alimentado com **3,3 V** pela placa), 3 botões 22 mm (vermelho, preto, azul), 3 sinaleiros LED 22 mm **24 Vcc** (verde, azul, vermelho) |
| Cabo da porta | Dois cabos multivias 0,5 mm² com folga na dobradiça (não usar cabo flat): 8 vias para o display e os botões (J9) e 4 vias para os sinaleiros (J11) |
| Bornes | Trilho DIN, 2,5 mm²: X1 (3: L1, L2, PE), X3 (10), X5 (3), X10 (até 30), barra PE |
| Canaletas e prensa-cabos | Canaleta 40 × 40 mm; prensa-cabos M20/M25 na face de baixo |
| DPS de sinal | Um por cabo que sai da casa de bomba (RS485, 4–20 mA, pluviômetro) |
| Anilhas | Identificação de todos os fios com o nome do borne |

## Montagem: ordem sugerida

1. **Caixa.** Fure a caixa: prensa-cabos só embaixo; porta com display, botões, sinaleiros,
   emergência e seletora; antena na lateral, longe dos fios de 220 V. Com rádio LoRa, o
   passa-parede da antena dele vai no alto da outra lateral, longe da antena Wi-Fi. Monte trilhos
   e canaletas na placa de montagem, nas 4 fileiras do diagrama 04.
2. **Fileira 1 (proteção e fontes).** Ligue L1 e L2 até as fontes.
   **Teste:** 24 Vcc na saída de G1 e de G2, sem nada ligado depois dos fusíveis.
3. **Fileira 2 (placas).** Ligue F2 → J1 da CPU e o cabo JST-XH 8 vias até as placas de relés.
   Deixe uns 4 cm livres acima da USB-C da CPU (borda de cima, ao lado de RESET e BOOT), para
   encaixar o cabo de gravação com a placa no lugar.
   Com rádio LoRa: prenda o módulo na placa de montagem perto da CPU (fita dupla-face de espuma ou
   suporte plástico), longe dos contatores, e ligue o cabo no J13 com o quadro desligado.
   **Teste:** LED de alimentação aceso, 5 V e 3,3 V na CPU, e o controlador cria a rede Wi-Fi.
   Com rádio, Configuração → Rádio LoRa mostra o número do módulo.
4. **Porta.** Ligue o display e os botões no J9 (8 vias, só 3,3 V) e os sinaleiros no J11
   (4 vias, 24 V). Os bornes têm tamanhos diferentes e não trocam de lugar. Confira: o display
   acende, os botões respondem e os sinaleiros acendem.
5. **Fileira 3 (contatores) e bornes.** Ligue os contatos dos relés às bobinas de K2..K5
   conforme o diagrama 02, com o RC em cada bobina.
6. **Na propriedade.** Emergência, RF e seletora no comando do contator K1 da bomba, bloco
   auxiliar, TC numa das fases do motor, e então os cabos de campo (diagrama 03).

## Testes elétricos antes de energizar o campo

- **Continuidade:** de todos os bornes contra o diagrama, com o multímetro.
- **Isolação:** entre o 220 V e o 24 V. Se tiver megômetro: mais de 1 MΩ em 500 V, com as
  placas desconectadas.
- **Emergência:** acionada, K1, K2 e K3..K5 não ligam de jeito nenhum, nem em MAN.
- **Falta de fase:** com a bomba ligada em MAN, desligue uma fase no disjuntor do motor (ou use
  o botão de teste do RF). K1 tem que cair.
- **Seletora:**
  - em 0, nada liga;
  - em MAN, os botões do quadro existente comandam a bomba;
  - em AUT, só o relé S25 comanda a bomba.
- **Injetora:** com a seletora em 0 (bomba desligada), faça um jumper no contato do relé S26
  (bornes X3:3–4). K2 **não** pode ligar, porque o contato K1 23-24 está aberto. Retire o jumper.
- **Watchdog das saídas:**
  1. Com um setor ligado por "Irrigar agora" e a seletora em 0, desconecte o cabo JST das placas
     de relés por 15 s e reconecte.
  2. O relé do setor tem que apagar na hora.
  3. A página mostra "Placa de relés sem resposta" e a fila fica suspensa até tocar em
     **Retomar**.
