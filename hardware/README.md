# Placas do controlador (KiCad)

São duas placas: uma CPU e uma de 16 relés. A de relés se repete em cascata, até 3 por
controlador (48 saídas). Os esquemáticos são **gerados** por `hardware/gerar_kicad.py` a partir
de uma lista de componentes e ligações.

| Pasta | Placa | Componentes |
| --- | --- | --- |
| `placa_cpu/` | ESP32, fontes 24 → 5 → 3,3 V, relógio, FRAM, RS485, 4–20 mA, TC, 1-Wire, 3 entradas com optoacoplador, conector do painel | 91 |
| `placa_reles/` | MCP23017 (I2C), 2 × ULN2803, 16 relés 24 V com LED, bornes COM/NA | 83 |

Cada pasta tem:

| Arquivo | Conteúdo |
| --- | --- |
| `.kicad_sch` e `.kicad_pro` | Projeto para abrir no KiCad 10 |
| `bom.csv` | Lista de materiais agrupada (Excel, separado por `;`) |
| `ligacoes.txt` | Todas as redes com seus pinos, para conferência |

## Como o esquemático está desenhado

Cada componente é um retângulo com os pinos numerados como no footprint. Em cada pino há um
**rótulo com o nome da rede**: pinos com o mesmo rótulo estão ligados. Não há fios desenhados.
É um formato fácil de gerar e de conferir. Os blocos estão em colunas: alimentação, ESP32, I2C,
RS485, analógicas, entradas e painel.

Os footprints são todos da biblioteca padrão do KiCad. Foram conferidos um a um na instalação
do KiCad 10, assim como a numeração de pinos do relé SRD (1 COM, 3 NA, 4 NF, 2 e 5 bobina), do
ESP32-WROOM-32E, do LM2596, do AMS1117 e do suporte da bateria.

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

**Placa CPU** (alvo 100 × 100 mm, 2 camadas, 1,6 mm):

- **ESP32:** a antena na borda da placa, com área livre de cobre (as duas camadas) em volta,
  como no desenho do footprint.
- **Plano de GND:** inteiro na camada de baixo. Os sinais analógicos (pressão, TC) vão longe do
  LM2596 e do indutor L1.
- **LM2596:** o laço VIN → C1 → U1 → D3 → L1 → C2 o mais curto possível. D3 e C2 colados no U1.
- **Bornes de campo:** todos (J3 a J8) numa borda só, com os TVS (D6, D13 a D15) e o SM712
  logo atrás de cada borne, antes de qualquer outra peça.
- **Trilhas:** 24 V em pelo menos 0,8 mm; sinais em 0,25 mm.

**Placa de relés** (alvo 220 × 100 mm, 2 camadas):

- **Contatos (COM/NA):** levam 220 V. Mantenha **pelo menos 6 mm** entre essas trilhas e
  qualquer parte de 24 V ou 3,3 V, e abra fresas (rasgos) entre o lado da bobina e o lado do
  contato de cada relé.
- **Trilhas de contato:** pelo menos 2,5 mm (até 8 A com cobre de 1 oz). Para mais corrente,
  reforce com estanho na trilha exposta (sem máscara).
- **Bornes:** os 16 bornes COM/NA numa borda só; os conectores JST (J1 e J2) na borda oposta.

## Fabricação e montagem

- **Gerbers:** qualquer fábrica de PCB, como JLCPCB ou PCBWay. Para 5 controladores, encomende
  5 placas CPU e 5 a 15 placas de relés.
- **Componentes:** quase todos SMD 0805/1206 e SOIC, que dá para soldar à mão. Relés, bornes,
  eletrolíticos, optoacopladores DIP e botões são PTH (furo passante).
- **Montagem pela fábrica:** se for pedir, exporte a posição dos componentes e a BOM pelo KiCad.

**Antes de ligar o ESP32 (CPU):**
1. Alimente a 24 V **sem o módulo** e meça 5,0 V e 3,3 V.
2. Confira a corrente sem carga: menos de 30 mA.
3. Só então solde o ESP32-WROOM-32E.

**Primeira gravação:** pelo J2, com um adaptador USB-serial de 3,3 V (TX no RX, RX no TX):
1. Segure BOOT.
2. Aperte e solte RESET.
3. Solte BOOT.
4. Rode `pio run -e esp32dev -t upload`.

Depois disso, as atualizações vão pelo Wi-Fi.

**Endereço de cada placa de relés:**

| Placa | Saídas | Jumpers | Endereço |
| --- | --- | --- | --- |
| 1 | S1..S16 | todos abertos | 0x20 |
| 2 | S17..S32 | feche JP1 | 0x21 |
| 3 | S33..S48 | feche JP2 | 0x22 |

**No firmware**, mude em `src/placa.h` para `#define PLACA_PROPRIA 1`. Na placa própria, nível 1
liga o relé; nos módulos chineses da bancada, é o contrário.

## Mudar o projeto

Edite a lista de componentes em `gerar_kicad.py` (funções `placa_cpu()` e `placa_reles()`) e
rode de novo:

```
python hardware/gerar_kicad.py
```

O script confere se todo pino tem ligação e se não sobrou rede com uma ponta só.

**Atenção:** regerar sobrescreve o `.kicad_sch`. Depois que você começar o layout da placa,
passe a editar o esquemático pelo KiCad mesmo, e não pelo script.
