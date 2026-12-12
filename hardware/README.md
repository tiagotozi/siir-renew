# Placas do controlador (KiCad)

São duas placas: uma CPU e uma de 16 relés. A de relés se repete em cascata, até 3 por
controlador (48 saídas). Os esquemáticos são **gerados** por `hardware/gerar_kicad.py` a partir
de uma lista de componentes e ligações. O script também confere regras de robustez e para com
erro se alguma for violada.

| Pasta | Placa | Componentes |
| --- | --- | --- |
| `placa_cpu/` | ESP32 com antena externa, fontes 24 → 5 → 3,3 V, watchdog das saídas, relógio, FRAM, RS485, 4–20 mA com limitador, TC, 1-Wire, 3 entradas isoladas, painel com I2C próprio | 130 |
| `placa_reles/` | MCP23017 (I2C) com reset pelo watchdog, 2 × ULN2803, 16 relés 24 V com LED, bornes plugáveis COM/NA, varistor opcional | 101 |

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
| 2 | Display da porta no mesmo I2C dos relés, por cabo flat na dobradiça | Cabo esmagado derrubava relés, relógio e memória | Display em I2C próprio (IO5/IO15); cabo multivias com borne plugável; 5 V do display por PTC |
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

## Regras conferidas pelo gerador

O script para com erro se alguma destas regras for quebrada:

1. Todo borne que sai da caixa (J3 a J8) tem TVS ou grampeamento em cada fio que não é terra.
2. Nenhum borne recebe 3V3, 5V ou 24V direto: sempre passa por PTC ou resistor.
3. IO12 do ESP32 não é usado: com pull-up, o módulo não dá boot. IO2 não tem pull-up, para não
   atrapalhar a gravação pela serial.
4. Nada do lado do campo das entradas isoladas encosta no GND da lógica. As exceções são o
   optoacoplador e o conversor isolado, que atravessam a barreira de isolação.
5. O reset do watchdog chega ao cabo das placas de relés, e o MCP23017 usa esse reset.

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
fixação e textos dos bornes. `previa_pcb.png` mostra cada uma (vermelho: face de cima; azul:
face de baixo).

| | Placa CPU | Placa de relés |
| --- | --- | --- |
| Tamanho | 140 × 110 mm | 160 × 120 mm |
| Camadas | 2, FR-4 1,6 mm, cobre 1 oz | 2, FR-4 1,6 mm, cobre 1 oz |
| Fixação | 4 furos M3 com cobre (GND), a 4,5 mm dos cantos | 4 furos M3 sem cobre, longe do 220 V |
| Trilhas | sinais 0,2 mm; 24 V 1,0 mm; 5 V 1,0–1,2 mm; 3,3 V 0,5 mm | contatos 1,5 mm nas duas faces; +24 V 0,8 mm; bobinas 0,5 mm |
| GND | plano nas duas faces, menos na ilha isolada | plano nas duas faces, só na faixa de baixa tensão |
| Folga mínima | 0,15 mm; 1,5 mm entre a ilha isolada e a lógica | 5 mm entre 220 V e baixa tensão; 2,5 mm entre saídas vizinhas |

**Placa CPU.** Os bornes de campo (J1, J5, J6, J3, J4, J7, J8) ficam todos na borda de baixo,
com os TVS logo atrás. O ESP32 fica na borda de cima, com o U.FL para fora. As entradas
isoladas (PC817 e B2424S) ficam no canto de baixo à direita, numa ilha sem plano de GND: a
zona proibida vai até 1 mm da barreira, e nenhum cobre da lógica chega a menos de 1,5 mm. A
exceção são os pinos do próprio conversor isolado, que ficam a 0,5 mm, a distância do componente.

**Placa de relés.** São duas fileiras de 8 relés, com os bornes de saída nas bordas de cima e de
baixo. A faixa do meio (y de 44 a 76 mm) tem toda a baixa tensão: MCP23017, ULN2803, LEDs e os
conectores J1/J2. O 220 V fica só fora da faixa. Entre o 220 V e a baixa tensão há 5 mm, menos
nos pinos do próprio relé, onde vale a distância do componente (3,5 mm).

**Borne de cada saída:** pino 1 = NA, pino 2 = COM.

### Conferência

O gerador confere as folgas exatas e a continuidade de cada rede antes de gravar, e simula o
preenchimento dos planos de GND. Um pad que ficaria ilhado ganha uma trilha até o plano. Depois,
no Windows, `tools/windows/verificar_kicad.bat` roda o ERC e o DRC do próprio KiCad 10 (com
paridade com o esquemático e preenchimento das zonas). Os resultados ficam em
`tools/windows/saida/`.

### Gerar de novo

```
python hardware/gerar_kicad.py        # esquemáticos, biblioteca de símbolos, lista de materiais
python hardware/gerar_pcb.py          # posiciona e roteia as duas placas (uns 5 min cada)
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
