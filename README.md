# siir-renew

Controlador de irrigação e fertirrigação **sem internet**, para café conilon no ES.
ESP32 + PlatformIO. Calcula a demanda de água de até 24 setores (ETo pela rede neural do
siir/UFV), monta a fila do dia, aplica a fertirrigação com avanço, injeção e limpeza,
detecta falhas e retoma depois de uma queda de energia. É configurado pelo celular, pela rede
Wi-Fi do próprio controlador. Com um rádio LoRa opcional, uma **ponte** na casa leva o acesso
para a rede da casa e para a internet; a irrigação continua sem depender dela.

- Especificação funcional v0: https://claude.ai/artifact/8QuyLTyeySSmuWo7CbPnDF
- **Montagem completa (visão geral, linha de água, fertirrigação, fluxo de montagem):
  [docs/MONTAGEM.md](docs/MONTAGEM.md)**
- Montagem e testes de bancada: [docs/BANCADA.md](docs/BANCADA.md)
- Quadro de automação (diagramas elétricos e material): [docs/QUADRO.md](docs/QUADRO.md)
- Instalação na propriedade e comissionamento: [docs/INSTALACAO.md](docs/INSTALACAO.md)
- Placas próprias (esquemáticos KiCad, regras de layout): [hardware/README.md](hardware/README.md)
- **Atualizar o firmware (celular, cabo USB-C, recuperação, publicar versão):
  [docs/ATUALIZACAO.md](docs/ATUALIZACAO.md)**
- **Acesso remoto (rádio LoRa, ponte, servidor MQTT e página no celular):
  [docs/REMOTO.md](docs/REMOTO.md)**

| Fase | Hardware | Guia |
| --- | --- | --- |
| Bancada | DevKit ESP32 + módulos prontos (relés, RTC, FRAM, MCP23017) | BANCADA |
| Campo | Placa CPU + placas de 16 relés, firmware `pio run -e campo` | hardware, QUADRO, INSTALACAO |
| Acesso remoto (opcional) | Módulo LoRaMESH em cada quadro; ponte = DevKit (ou placa CPU) + módulo, firmware `pio run -e ponte` | REMOTO |

## Comandos

| O que | Comando |
| --- | --- |
| Compilar o firmware (bancada, módulos prontos) | `pio run -e esp32dev` |
| Compilar para a placa própria (campo) | `pio run -e campo` |
| Compilar a ponte LoRa | `pio run -e ponte` |
| Gravar no ESP32 (USB) | `pio run -e esp32dev -t upload` (ou `-e campo`) |
| Ver as mensagens do ESP32 | `pio device monitor` |
| Todos os testes no PC | `pio test -e native` |
| Simulador de 60 dias com clima real | `pio run -e sim -t exec` |
| Conferir as placas no KiCad 10 (ERC, DRC) e gerar os Gerbers | `python tools/conferir_placas.py --fabricacao pasta` |
| Pacote de uma versão (`.bin` do Wi-Fi e arquivos do cabo) | `tools\windows\gerar_versao.bat`, ou `python tools/empacotar_versao.py` depois de compilar |
| Página de acesso pela internet (gerar e testar no Chrome) | `python tools/gerar_remoto.py` e `python tools/testar_remoto.py` |

No Windows, os ambientes `native` e `sim` precisam do gcc no PATH (WinLibs em `C:\mingw64\bin`).

## Estrutura

```
lib/siir_core/     cálculo: Ra, ETo (rede neural e Hargreaves), Kc, balanço hídrico
lib/siir_ctrl/     controle, sem hardware: fila do dia, sequência dos setores,
                   fertirrigação, intertravamentos, falhas, persistência com CRC
lib/siir_fw/       marca de identificação do firmware (placa e versão), lida na atualização
lib/siir_lora/     rádio, sem hardware: quadros do LoRaMESH, cifra AES-128-CCM, fragmentos
                   com confirmação, compressão, mensagens e código da rede
src/               firmware do ESP32: hardware, relógio, FRAM, registro, Wi-Fi, página, rádio
src/ponte/         firmware da ponte LoRa (Wi-Fi da casa, página, MQTT com TLS)
src/sim/           simulador no PC (não entra no firmware)
test/test_core/    17 testes: cálculo em C++ igual ao siir em Python
test/test_ctrl/    32 testes: controle com hardware simulado, segundo a segundo
test/test_fw/      6 testes: leitura da marca do firmware, em pedaços como chega pelo Wi-Fi
test/test_lora/    15 testes: cifra (vetores oficiais), quadros, enlace com perdas e repetição
tools/             scripts que geram os pesos da rede e os dados de referência
docs/              montagem completa, bancada, quadro elétrico, instalação, acesso remoto;
                   docs/img = diagramas; docs/remoto.html = página pela internet (gerada)
hardware/          placas KiCad: esquemáticos (gerar_kicad.py) e placas roteadas (gerar_pcb.py)
tools/desenhos/    gerador dos diagramas (python tools/desenhos/gerar_diagramas.py)
tools/pacote/      o que vai junto no pacote de cada versão (atualizar_usb.bat)
tools/gerar_remoto.py  gera docs/remoto.html a partir de src/pagina.h (testar_remoto.py testa)
.github/workflows/ compila, testa e publica as versões (tag vX.Y.Z)
```

As saídas da bomba, injetora, tanques, agitadores e retrolavagem são configuráveis
(Configuração → Saídas das funções auxiliares). O padrão é S25..S33; com uma placa de relés
só, use S9..S16 e os setores em S1..S8.

A lógica fica toda em `lib/`, sem nenhuma chamada ao Arduino. Por isso os mesmos arquivos
rodam no ESP32, nos testes e no simulador. A página do celular é uma só (`src/pagina.h`): no
controlador ela fala direto com ele; na ponte e na internet, o mesmo código troca só o
transporte (pelo rádio ou pelo servidor MQTT).

## Como o controlador funciona

**Todo dia à meia-noite**, ele fecha o clima do dia (temperatura e UR a cada minuto, chuva do
pluviômetro) e calcula a ETo:
- pela rede neural, com temperatura e UR;
- por Hargreaves, se o sensor de UR falhar;
- pela média do mês, se não houver temperatura.

Em seguida, atualiza o balanço hídrico de cada setor (Kc da tabela, coeficiente de
localização pela área molhada, chuva efetiva) e guarda o tempo que cada setor pede.

**No horário de início** (padrão 18:00), monta a fila:
- entram os setores ativos com demanda e os que têm fertirrigação no dia;
- com fertirrigação, o tempo é estendido até caber avanço + injeção + limpeza;
- a ordem é fertirrigação agrupada por tanque, depois os demais;
- a água já aplicada no dia ("irrigar agora") é descontada.

Se a energia voltar até 2 h depois do horário, a fila ainda roda.

**Cada setor:**
1. abre a válvula e liga a bomba;
2. espera a pressão estabilizar;
3. faz a água (avanço e o tempo extra);
4. liga o agitador alguns minutos antes da injeção;
5. injeta (bomba injetora e válvula do tanque) só com pressão e corrente na faixa;
6. faz a limpeza.

Na troca, o próximo setor abre antes de o atual fechar. No fim da fila, a bomba desliga antes
de a última válvula fechar.

**Falhas:**

| Situação | O que o controlador faz |
| --- | --- |
| Pressão baixa ou alta | Fecha o setor e segue para o próximo |
| Bomba a seco ou contator sem retorno | Suspende a fila |
| Emergência | Desliga tudo; a fila só volta por comando |
| Chuva forte | Interrompe a fila |
| Pressão ruim na hora de injetar | Pula a injeção, faz só água e deixa a aplicação pendente para o dia seguinte |

Tudo fica no histórico e acende o LED vermelho.

**Queda de energia:** o estado vai para a FRAM (a cada 5 s durante a injeção), em dois espaços
com CRC. Na volta, o controlador:
- refaz o avanço se ele não terminou;
- injeta só o que faltava;
- refaz a limpeza inteira.

Se a queda passou do horário da fila seguinte, os setores pendentes ficam como não atendidos.

## Primeira vez com o ESP32

1. Monte a bancada como em [docs/BANCADA.md](docs/BANCADA.md). Dá para começar só com o
   ESP32: sem os outros módulos ele funciona e mostra alarmes.
2. Grave o firmware com `pio run -e esp32dev -t upload` e abra o monitor
   (`pio device monitor`). Ele mostra o nome e a senha da rede Wi-Fi.
3. No celular, conecte na rede **Irriga-XXXX** e abra **http://192.168.4.1**. A senha é
   sorteada na primeira vez que o controlador liga, e cada um tem a sua. Ela aparece no
   monitor serial e no display (botão TELA). Segurar TELA por 10 s volta para ela.
4. Toque em **Acertar pela hora do celular**.
5. Em **Configuração**, ajuste setores, sensores e horário. Sem transdutor ou sensor de
   corrente ligados, desmarque "Usar transdutor de pressão" e "Usar sensor de corrente";
   senão a injeção não é liberada.

As atualizações seguintes podem ir pelo Wi-Fi: **Configuração → Programa do controlador**,
com o `siir-bancada-vX.Y.Z.bin` (ou `siir-campo-...` na placa própria) do pacote da versão.
O controlador recusa arquivo de outra placa e volta sozinho para a versão anterior se a nova
não funcionar. Na placa própria também dá para gravar e recuperar pela USB-C. Tudo em
[docs/ATUALIZACAO.md](docs/ATUALIZACAO.md).

## Histórico

O controlador grava no próprio ESP32, em planilhas CSV (separadas por `;`, com vírgula
decimal), que você baixa pela aba **Histórico**:

| Arquivo | Conteúdo |
| --- | --- |
| eventos | Tudo o que aconteceu: setores, injeções, falhas, comandos |
| balanço | Uma linha por setor por dia: ETo, Kc, Ks, ETc, LAA, tempo calculado e aplicado |
| clima por hora | Temperatura, UR e chuva |
| clima por dia | Mínima, máxima, UR, chuva e ETo (com o método usado) |

Cada arquivo guarda o atual e um anterior. O clima por hora cobre uns 9 meses e o clima por
dia, mais de um ano. O balanço cobre uns 5 meses com 24 setores (mais de um ano com 8).
Baixe as planilhas de vez em quando se quiser o histórico inteiro.

## Pendências que afetam o cálculo

- **Tabela de Kc do conilon (D5):** está com 1,0 em tudo. Já pode ser editada pela página.
- **Coeficiente de localização (D6):** Keller e Karmeli, a validar com a UFV.
- **Rede neural (D2):** no clima de Januária, Hargreaves dá em média 0,59 mm/dia a mais.
  Falta comparar com Penman-Monteith em estações do ES.

## Regenerar pesos e referência dos testes

Precisa de Python 3 com numpy.

```
python tools/export_weights.py    # lib/siir_core/src/eto_nn_weights.h
python tools/gen_reference.py     # test/test_core/reference_data.h
```
