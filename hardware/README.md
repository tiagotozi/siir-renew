# Placas do controlador (KiCad)

São duas placas: uma CPU e uma de 16 relés. A de relés se repete em cascata, até 3 por
controlador (48 saídas). Os esquemáticos são **gerados** por `hardware/gerar_kicad.py` a partir
de uma lista de componentes e ligações. O script também confere regras de robustez e para com
erro se alguma for violada.

| Pasta | Placa | Componentes |
| --- | --- | --- |
| `placa_cpu/` | ESP32 com antena externa, fontes 24 → 5 → 3,3 V, watchdog das saídas, relógio, FRAM, RS485, 4–20 mA com limitador, TC, 1-Wire, 3 entradas isoladas, painel com I2C próprio, USB-C para gravar e recuperar o firmware, conector do rádio LoRaMESH com chave de alimentação | 182 |
| `placa_reles/` | MCP23017 (I2C) com reset pelo watchdog, 2 × ULN2803, 16 relés 24 V com LED, bornes plugáveis COM/NA, varistor opcional | 109 |

(Contagem do gerador, com pontos de teste e fiduciais.)

Cada pasta tem:

| Arquivo | Conteúdo |
| --- | --- |
| `.kicad_sch` e `.kicad_pro` | Projeto para abrir no KiCad 10 (folha A0) |
| `.kicad_pcb` e `.kicad_dru` | Placa posicionada e roteada, com as regras de isolação |
| `siir.kicad_sym` e `sym-lib-table` | Biblioteca dos símbolos usados no esquemático |
| `previa_pcb.png` | Imagem das trilhas das duas faces |
| `bom.csv` | Lista de materiais agrupada (Excel, separado por `;`). Itens "NAO MONTAR" vêm marcados como DNP |
| `ligacoes.txt` | Todas as redes com seus pinos, para conferência |

## Revisão para campo (v2)

Falhas da primeira versão e o que mudou:

| # | Falha na v1 | Consequência em campo | Correção na v2 |
| --- | --- | --- | --- |
| 1 | Os MCP23017 guardavam o último estado se o ESP32 travasse ou o I2C caísse | Bomba ou injetora ligada sem controle | Watchdog TPS3823: sem pulsos do firmware por ~1 s, segura o reset das placas de relés e todas as saídas desligam. O WDI tem pull-down de 1 k para o watchdog continuar ativo com o ESP32 em reset |
| 2 | Display da porta no mesmo I2C dos relés, por cabo flat na dobradiça | Cabo esmagado derrubava relés, relógio e memória | Display em I2C próprio (IO5/IO15); cabo multivias com borne plugável; display a 3,3 V por PTC, com os 24 V dos sinaleiros em outro borne (J11) |
| 3 | LEDs da porta ligados direto no GPIO | Sinaleiro industrial de 22 mm (24 V) não acende com 3,3 V | MOSFET AO3400A por sinaleiro, com 24 V por PTC |
| 4 | Entradas com optoacoplador, mas o lado do campo no mesmo GND da lógica | Nenhuma isolação real no pluviômetro, que é o fio mais exposto a raio | Conversor isolado B2424S-1W alimenta o lado do campo (0V_ISO); TVS também no lado isolado |
| 5 | Curto no cabo do transdutor punha 24 V direto no shunt de 150 Ω | 3,8 W num resistor 1206: queima | Limitador de corrente de ~27 mA (BCP53 + BC857); TVS no +24 V do laço |
| 6 | 3,3 V da placa ia direto ao borne do DS18B20 | Curto no cabo do abrigo reiniciava o ESP32 | 100 Ω na alimentação, 100 Ω em série no dado e TVS nos dois |
| 7 | LM2596 comum (40 V) depois de um TVS que grampeia em ~48 V | Surto na entrada podia queimar o regulador | LM2596HVS (60 V) |
| 8 | Antena do ESP32 na placa, dentro da caixa | Caixa metálica ou fiação em volta matavam o Wi-Fi | ESP32-WROOM-32UE com antena externa na lateral da caixa |
| 9 | I2C a 400 kHz com pull-up de 4k7 e cabo até 3 placas | Fora da especificação de tempo de subida, sensível a ruído | 100 kHz, pull-up 2k2, recuperação automática do barramento no firmware |
| 10 | Bornes de parafuso soldados | Trocar a placa exigia soltar todos os fios | Bornes plugáveis Phoenix MSTB 5,08 mm em todas as ligações de campo |
| 11 | TC de saída em corrente sem resistor de carga gerava tensão alta | Risco para o ADC | TVS bidirecional 5 V no borne do TC |
| 12 | Fusíveis rearmáveis no limite a 60 °C (casa de bomba fechada) | Desarme falso no verão | F1 2 A e F5 1,1 A |
| 13 | RS485 e sensor sem TVS na alimentação | Surto pelo cabo do abrigo | TVS no +24 V do sensor |
| 14 | Saídas de relé comandando bobina de 220 V sem supressor | Arco gasta o contato e gera ruído | Supressor RC nos contatores (quadro) e varistor opcional em cada saída (RV1..RV16) |

### Rádio LoRa (v2.1)

Para o acesso remoto ([docs/REMOTO.md](../docs/REMOTO.md)), a placa CPU ganhou o **J13**: um
JST XH de 4 vias para o cabo do módulo Radioenge LoRaMESH, que fica solto na caixa.

- **Pinos:** os três botões da porta passaram a usar uma entrada analógica só (IO36), por uma
  escada de resistores no borne: PARAR 1 kΩ, PULAR 3,3 kΩ e TELA 8,2 kΩ até o IO36, com
  pull-up de 10 kΩ e 100 nF. Solto lê ~3,3 V, TELA ~1,5 V, PULAR ~0,8 V e PARAR ~0,3 V; dois
  apertados juntos leem como o de menor tensão (PARAR ganha). Isso liberou o IO25 (TX do rádio),
  o IO26 (liga o rádio) e o IO14. O RX do rádio usa o IO39, que só é entrada. O IO12 continua
  sem uso (pino de partida).
- **Alimentação chaveada:** o módulo não tem pino de reset. O IO26 liga um 2N7002 (Q9), que liga
  um AO3401A (Q8) entre o +5V da fonte e o módulo (com a placa só na USB-C, o rádio fica
  desligado). Com o ESP32 em reset, o R64 mantém o módulo desligado.
  O C36 faz a partida suave, para o módulo não derrubar o 3,3 V ao ligar. O firmware desliga e
  religa o módulo se ele parar de responder.
- **Proteções:** PTC de 500 mA (F9), TVS de 5 V (D39) e 10 µF no 5 V do cabo; SRV05-4 (U19) e
  1 kΩ em série nos dois fios de dados. Com o módulo desligado, o firmware deixa o TX em 0 V e
  o R61 limita o que passaria pela serial.
- **Lugar na placa:** o J13 e a chave ficam onde era a bateria do relógio, à esquerda do relógio
  e da FRAM. A bateria (BT1) foi para o canto de baixo, à esquerda. Embaixo do ESP32 ficou tudo
  como na v2, para as entradas isoladas continuarem descendo pela direita do relógio.

## Regras conferidas pelo gerador

O script para com erro se alguma destas regras for quebrada:

1. Todo fio que sai da placa (bornes de campo, porta, cabo dos relés, gravação, USB-C e rádio:
   J1 a J13) tem TVS ou proteção ESD em cada fio que não é terra.
2. Nenhum borne recebe 3V3, 5V ou 24V direto: sempre passa por PTC ou resistor.
3. IO12 do ESP32 não é usado: com pull-up, o módulo não dá boot. IO2 não tem pull-up, para não
   atrapalhar a gravação pela serial.
4. Nada do lado do campo das entradas isoladas encosta no GND da lógica. As exceções são o
   optoacoplador e o conversor isolado, que atravessam a barreira de isolação.
5. O reset do watchdog chega ao cabo das placas de relés, e o MCP23017 usa esse reset.
6. O 5 V da USB-C só entra por Schottky (anodo do lado da USB), e o +5V da placa chega ao
   regulador por outro diodo: nada da placa volta para a porta do computador.

Também confere se todo pino tem ligação definida e se não sobrou rede com uma ponta só.

## Como o esquemático está desenhado

Cada componente é um retângulo com os pinos numerados como no footprint. Em cada pino há um
**rótulo com o nome da rede**: pinos com o mesmo rótulo estão ligados. Não há fios desenhados.
É um formato fácil de gerar e de conferir. Os blocos estão em colunas: alimentação, ESP32,
watchdog, I2C, RS485, analógicas, 1-Wire, entradas isoladas e painel.

Os footprints são todos da biblioteca padrão do KiCad 10 e os nomes foram conferidos na
instalação. As pinagens foram conferidas no datasheet: relé SRD (1 COM, 3 NA, 4 NF, 2 e 5
bobina), TPS3823 (1 RESET, 2 GND, 3 MR, 4 WDI, 5 VDD), BCP53 e BC857.

**Atenção à pinagem do conversor isolado.** O footprint é SIP-4: 1 −VIN, 2 +VIN, 3 0V, 4 +VO,
como no B2424S-1WR3 da Mornsun. Confira no datasheet do modelo comprado.

## Placas desenhadas (v2)

As duas placas já estão posicionadas e roteadas (`.kicad_pcb`), com planos de GND, furos de
fixação, fresas de isolação e textos dos bornes. `previa_pcb.png` mostra cada uma (vermelho:
face de cima; azul: face de baixo).

| | Placa CPU | Placa de relés |
| --- | --- | --- |
| Tamanho | 140 × 110 mm | 160 × 128 mm |
| Camadas | 2, FR-4 1,6 mm, cobre 1 oz | 2, FR-4 1,6 mm, cobre 1 oz |
| Fixação | 4 furos M3 com cobre (GND), a 4,5 mm dos cantos | 4 furos M3 sem cobre, longe do 220 V |
| Trilhas | sinais 0,25 mm; 24 V 1,5 mm; 5 V 1,2 mm; 3,3 V 0,4 mm; USB 0,2 mm (só na saída do conector) | contatos 2,0 mm nas duas faces; +24 V 0,8 mm; bobinas 0,5 mm; sinais 0,25 mm |
| Folga mínima | 0,2 mm; 0,15 mm só entre os pinos da USB-C (passo de 0,5 mm); 1,5 mm entre a ilha isolada e a lógica | 0,2 mm na baixa tensão; 5 mm entre 220 V e baixa tensão; 2,5 mm entre saídas |
| GND | plano nas duas faces (menos na ilha isolada), vias de costura e cerca de vias na borda | trilha ligando todos os pinos de GND e plano nas duas faces na faixa de baixa tensão, com vias de costura |
| Fresas | sob os 3 optoacopladores, na barreira de isolação | entre o COM e os pinos da bobina de cada relé |

**Placa CPU.** Os bornes de campo (J1, J5, J6, J3, J4, J7, J8) ficam todos na borda de baixo,
com os TVS logo atrás. Na borda de cima ficam:

- o display e os botões da porta (J9, só 3,3 V);
- os sinaleiros (J11, 24 V), em outro borne;
- o ESP32, com o U.FL para fora (o conector do rádio, J13, fica abaixo e à esquerda dele, com a
  chave de alimentação e as proteções em volta);
- a USB-C de gravação (J12), rente à borda, com os botões RESET e BOOT ao lado. O conversor
  CH340C e o reset automático ficam logo abaixo, entre a USB e o ESP32. Como gravar e
  recuperar: [docs/ATUALIZACAO.md](../docs/ATUALIZACAO.md).

As entradas isoladas (PC817 e B2424S) ficam no canto de baixo à direita, numa ilha sem plano de
GND. A zona proibida vai até 1 mm da barreira, e nenhum cobre da lógica chega a menos de 1,5 mm.
A exceção são os pinos do próprio conversor isolado, que ficam a 0,5 mm, a distância do
componente.

**Placa de relés.** São duas fileiras de 8 relés, com os bornes de saída nas bordas de cima e de
baixo. A faixa do meio (y de 44 a 84 mm) tem toda a baixa tensão: MCP23017, ULN2803, LEDs e os
conectores J1/J2. O 220 V fica só fora da faixa. Entre o 220 V e a baixa tensão há pelo menos
5 mm pelo ar e pela superfície da placa (o KiCad confere as duas). Nos pinos do próprio relé, a
distância pelo ar é a do componente (3,5 mm), e as fresas levam o caminho pela superfície entre
o COM e a bobina de ~3,6 mm para mais de 6 mm.

**Borne de cada saída:** pino 1 = NA, pino 2 = COM.

### Proteções (para a placa não queimar em campo)

| Onde | O que protege | Como |
| --- | --- | --- |
| Entrada 24 V (J1) | Surto, fonte invertida, fonte errada | F1 (PTC 2 A) → D30 (TVS bidirecional 33 V, grampeia surto positivo e negativo; com 36 V ou mais conduz e o F1 desarma) → D1 (Schottky 100 V, bloqueia inversão) → D2 (TVS 30 V) + C1 + C33. LM2596HVS (60 V) e diodo de roda livre de 100 V |
| 3,3 V | Oscilação do regulador | LDL1117S33R, estável com capacitor cerâmico |
| Bornes de campo (J3..J8) | Surto no cabo, curto, fio trocado | TVS em cada fio, PTC em cada alimentação, limitador de 27 mA no 4–20 mA, entradas isoladas |
| Porta: display e botões (J9) | Descarga na mão do operador | Só 3,3 V no borne (24 V nunca chega ao ESP32 por fio trocado); SRV05-4 no borne, 100 Ω em série no I2C; os botões chegam ao ESP32 pela escada de resistores (1 kΩ ou mais em série) com 100 nF |
| Rádio LoRaMESH (J13) | Curto no cabo, descarga, módulo travado | Chave P-MOSFET comandada pelo ESP32 (religa o módulo), PTC de 500 mA, TVS de 5 V, SRV05-4 e 1 kΩ em série nos dados |
| Porta: sinaleiros (J11) | Surto no fio do sinaleiro | Borne separado de 4 vias, TVS em cada fio, MOSFET de 60 V |
| Cabo das placas de relés (J10) | Descarga e ruído do quadro | 47 Ω em série no I2C, SRV05-4, TVS no +24 V; na placa de relés, SRV05-4 no J1 |
| Gravação (J2) | Descarga ao encostar o adaptador | SRV05-4 |
| USB-C (J12) | Descarga no conector, curto no cabo, computador alimentado pela placa | USBLC6-2SC6 no D+, D− e VBUS junto do conector; PTC de 500 mA; Schottky SS34 da USB para o regulador e outro do +5V para o regulador (nenhum volta para o computador); 5,1 kΩ em CC1 e CC2; 1 kΩ em série no RX do ESP32, para um adaptador no J2 ainda funcionar |
| RS485 | Transmissor ligado no boot | Pull-down de 10 kΩ no DE |
| Isolação | Surto que "anda" pela superfície | Fresas sob os optoacopladores (CPU) e entre COM e bobina (relés) |
| Trilhas e vias | Trinca por vibração e dilatação | Gotas (teardrops) na entrada de pads e vias, trilhas mais largas, folga de 0,2 mm |
| Plano de GND | Descarga eletrostática pela borda | Vias de costura nas duas faces e cerca de vias na borda |

O gerador (`gerar_kicad.py`) recusa o esquemático se algum fio que sai da placa ficar sem TVS ou
proteção de ESD, se o borne do display receber 5 V ou 24 V, ou se o I2C da porta ou do cabo dos
relés ficar sem resistor em série.

### Pontos de teste

Meça com o multímetro, com a placa alimentada pelo J1 (24 V):

| Placa | Ponto | Rede | Esperado |
| --- | --- | --- | --- |
| CPU | TP1 | +24V | 23,3 a 23,7 V (24 V menos a queda do D1) |
| CPU | TP2 | +5V | 4,9 a 5,1 V |
| CPU | TP3 | +3V3 | 3,25 a 3,35 V |
| CPU | TP4 | GND | referência do multímetro |
| CPU | TP5, TP6 | SDA, SCL | ~3,3 V parado |
| CPU | TP7 | ~RST_SAIDAS | 3,3 V com o firmware rodando; 0 V com o ESP32 em reset (saídas presas desligadas) |
| CPU | TP8 | WDI | pulsos (o multímetro mostra ~1,5 V médio); parado em 0 V aciona o watchdog |
| Relés | TP1 | +24V | igual ao TP1 da CPU |
| Relés | TP2 | +3V3 | 3,25 a 3,35 V (vem da CPU pelo cabo) |
| Relés | TP3 | GND | referência |
| Relés | TP4 | ~RST | 3,3 V = saídas liberadas; 0 V = todas desligadas pelo watchdog |

Cada placa tem também 3 fiduciais para a montagem automática.

### Conferência

O gerador confere as folgas exatas e a continuidade de cada rede antes de gravar, e simula o
preenchimento dos planos de GND. Um pad que ficaria ilhado ganha uma trilha até o plano. Depois,
no Windows, `tools/windows/verificar_kicad.bat` roda o ERC e o DRC do próprio KiCad 10 (com
paridade com o esquemático e preenchimento das zonas). Os resultados ficam em
`tools/windows/saida/`.

A mesma conferência roda no GitHub a cada envio (job "Placas (KiCad 10)", com
`tools/conferir_placas.py` na imagem oficial do KiCad), que também gera os Gerbers. Relatórios
e arquivos de fabricação ficam nos "artifacts" da execução.

Última conferência, no KiCad 10.0.9 (GitHub), com a placa CPU v2.1 (rádio no J13 e botões no IO36):

- ERC sem nenhuma violação nas duas placas;
- DRC sem erro, sem item desconectado e sem diferença com o esquemático, incluindo a regra de 5 mm
  de escoamento do 220 V;
- sobram só avisos de serigrafia: texto sobre texto, texto sobre pad, texto perto da borda e o
  desenho do relé cortado pelas fresas. A fábrica apara a serigrafia nesses pontos.

### Gerar de novo

```
python hardware/gerar_kicad.py        # esquemáticos, biblioteca de símbolos, lista de materiais
python hardware/gerar_pcb.py          # posiciona e roteia as duas placas (10 a 20 min cada)
python hardware/gerar_pcb.py cpu      # só a CPU (ou: reles)
```

`gerar_pcb.py` precisa de Python 3 com numpy, scipy e matplotlib, e de gcc para compilar o
roteador (`hardware/pcb/roteador.c`, compilado sozinho na primeira vez). Ele lê os footprints do
KiCad 10 em `C:\Program Files\KiCad\10.0\share\kicad\footprints` ou na pasta indicada em
`KICAD10_FOOTPRINT_DIR`. As posições ficam em `hardware/pcb/pcb_cpu.py` e
`hardware/pcb/pcb_reles.py`.

**Atenção:** gerar de novo sobrescreve o `.kicad_pcb`. Se você mexer na placa pelo KiCad, passe
a editar só por lá.

### Abrir no KiCad

1. Abra `placa_cpu/placa_cpu.kicad_pro` no KiCad 10.
2. No editor de placa, aperte **B** para preencher as zonas (os planos de GND vêm sem
   preenchimento no arquivo).
3. Rode o **DRC** (Inspecionar → Verificador de regras de projeto), com "Testar paridade com o
   esquemático" marcado.

Faça o mesmo com `placa_reles`. As regras de fabricação e de isolação já vêm no projeto
(classes de rede `Isolado`, `Potencia`, `Rede220`, `Bobinas` e o arquivo `.kicad_dru`).

## Fabricação e montagem

- **Gerbers:** dê dois cliques em `tools/windows/fabricacao.bat`. Ele gera, em
  `tools/windows/saida/fabricacao/`, um `placa_cpu-gerber.zip` e um `placa_reles-gerber.zip`
  (Gerbers e furação, com as zonas preenchidas na hora), mais `posicao.csv` e `bom.csv` de
  cada placa para montagem pela fábrica. O zip vai para qualquer fábrica de PCB, como JLCPCB ou
  PCBWay: 2 camadas, 1,6 mm, cobre 1 oz, acabamento HASL sem chumbo ou ENIG. Para 5
  controladores, encomende 5 placas CPU e 5 a 15 placas de relés.
- **Componentes:** quase todos SMD 0805/1206, SOT e SOIC, que dá para soldar à mão. Relés,
  bornes, eletrolíticos, optoacopladores DIP, conversor isolado e botões são PTH.
- **Montagem pela fábrica:** se for pedir, exporte a posição dos componentes e a BOM pelo KiCad.
- **Verniz de proteção:** depois de testar, aplique verniz acrílico (conformal coating) nas
  duas faces, menos nos conectores, bornes, relés e no U.FL. Em casa de bomba, a umidade e o
  pó de adubo são o que mais destrói placa.

**Antes de ligar o ESP32 (CPU):**
1. Alimente a 24 V **sem o módulo** e meça 5,0 V e 3,3 V.
2. Confira a corrente sem carga: menos de 30 mA.
3. Só então solde o ESP32-WROOM-32UE.

**Primeira gravação:** pelo J2, com um adaptador USB-serial de 3,3 V (TX no RX, RX no TX):
1. Segure BOOT.
2. Aperte e solte RESET.
3. Solte BOOT.
4. Rode `pio run -e campo -t upload`.

Depois disso, as atualizações vão pelo Wi-Fi.

**Endereço de cada placa de relés:**

| Placa | Saídas | Jumpers | Endereço |
| --- | --- | --- | --- |
| 1 | S1..S16 | todos abertos | 0x20 |
| 2 | S17..S32 | feche JP1 | 0x21 |
| 3 | S33..S48 | feche JP2 | 0x22 |

**No firmware**, use o ambiente `campo` do PlatformIO, que compila com `PLACA_PROPRIA=1`. Nesse
modo:
- nível 1 liga o relé (nos módulos chineses da bancada é o contrário);
- o display usa o I2C próprio.

**Teste do watchdog na bancada:**
1. Com um relé ligado, segure o ESP32 em reset (botão RESET apertado).
2. Em cerca de 1,8 s o relé tem que desligar e ficar desligado enquanto o RESET estiver apertado.

## Mudar o projeto

Edite a lista de componentes em `gerar_kicad.py` (funções `placa_cpu()` e `placa_reles()`) e
rode de novo:

```
python hardware/gerar_kicad.py
```

Depois rode `python hardware/gerar_pcb.py` para posicionar e rotear de novo.

**Atenção:** regerar sobrescreve o `.kicad_sch` e o `.kicad_pcb`. Se você passar a editar pelo
KiCad, não rode mais os scripts.
