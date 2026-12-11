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

## Primeiro uso no KiCad

1. Abra `placa_cpu/placa_cpu.kicad_pro` no KiCad 10. Ele pode avisar que o arquivo veio de outra
   versão; aceite e salve.
2. **Inspecionar → Verificador de regras elétricas (ERC).** O esperado é não ter erros de ligação.
   Podem aparecer avisos de "símbolo não está na biblioteca": os símbolos estão embutidos no
   próprio arquivo, e isso é normal.
3. **Ferramentas → Atualizar PCB a partir do esquemático (F8)**: os footprints vão para o
   editor de placa, com as ligações (ratsnest).
4. Posicione e roteie seguindo as regras abaixo. Rode o **DRC** e gere os Gerbers
   (Arquivo → Fabricação).

Faça o mesmo com `placa_reles`.

> O roteamento (posição das peças e trilhas) não está pronto: ele depende do tamanho
> e da caixa escolhidos e precisa ser feito no editor de placa. As regras abaixo são as
> que importam para esta aplicação.

## Regras de layout

**Placa CPU** (alvo 100 × 120 mm, 2 camadas, 1,6 mm, cobre de 1 oz):

- **Plano de GND:** inteiro na camada de baixo. Os sinais analógicos (pressão, TC) vão longe do
  LM2596 e do indutor L1.
- **LM2596:** o laço VIN → C1 → U1 → D3 → L1 → C2 o mais curto possível. D3 e C2 colados no U1.
- **Bornes de campo:** todos (J3 a J8) numa borda só, com os TVS e o SM712 logo atrás de cada
  borne, antes de qualquer outra peça. O caminho do surto (borne → TVS → GND) tem que ser curto
  e largo, e o GND do TVS vai direto ao plano com várias vias.
- **Barreira de isolação:** o lado do campo das entradas (+24V_ISO, 0V_ISO, DI_*, LEDs dos
  PC817) fica numa ilha sem plano de GND por baixo. Mantenha pelo menos 2 mm até qualquer cobre
  da lógica, com uma fresa sob os PC817 e sob o conversor isolado.
- **ESP32-WROOM-32UE:** na borda da placa, com o conector U.FL acessível. O pigtail vai até a
  antena na lateral da caixa.
- **Watchdog:** U12 perto do J10. A trilha ~RST_SAIDAS vai direto ao conector.
- **Limitador do 4–20 mA:** Q1 (SOT-223) com pelo menos 1 cm² de cobre na aba (pino 2), para
  dissipar 0,7 W com o cabo em curto.
- **Trilhas:** 24 V em pelo menos 0,8 mm; sinais em 0,25 mm.

**Placa de relés** (alvo 220 × 100 mm, 2 camadas):

- **Isolação do 220 V:** os contatos (COM/NA) levam 220 V. Mantenha **pelo menos 6 mm** entre
  essas trilhas e qualquer parte de 24 V ou 3,3 V. Abra fresas (rasgos) entre o lado da bobina e
  o lado do contato de cada relé.
- **Entre saídas vizinhas:** pelo menos 3 mm, porque podem estar em fases diferentes.
- **Trilhas de contato:** pelo menos 2,5 mm (até 8 A com cobre de 1 oz). Para mais corrente,
  reforce com estanho na trilha exposta (sem máscara).
- **Bornes:** os 16 bornes COM/NA numa borda só; os conectores JST (J1 e J2) na borda oposta.
- **MCP23017:** C2 e C3 colados no pino VDD; C4 (filtro do reset) colado no pino 18.

## Fabricação e montagem

- **Gerbers:** qualquer fábrica de PCB, como JLCPCB ou PCBWay. Para 5 controladores, encomende
  5 placas CPU e 5 a 15 placas de relés.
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

**Atenção:** regerar sobrescreve o `.kicad_sch`. Depois que você começar o layout da placa,
passe a editar o esquemático pelo KiCad mesmo, e não pelo script.
