# Bancada de testes

Como montar o protótipo de bancada (etapa 5) e o roteiro de testes de falha (J5).
As ligações estão em `src/placa.h`. Para usar outra placa, mude só esse arquivo.

## Material

| Item | Qtd. | Observação |
| --- | --- | --- |
| ESP32 DevKit (ESP32-WROOM-32) | 1 | Qualquer placa `esp32dev` |
| MCP23017 (módulo I2C) | 3 | Endereços 0x20, 0x21 e 0x22 (jumpers A0..A2) |
| Módulo de relés de 16 canais, 5 V | 2 a 3 | Ativo em nível baixo (padrão). Para ativo em nível alto, mude `SAIDAS_ATIVO_BAIXO` |
| DS3231 (módulo com bateria CR2032) | 1 | Relógio |
| FRAM MB85RC256V (módulo I2C, 32 KB) | 1 | Estado de operação |
| Display OLED SSD1306 128x64 I2C | 1 | Endereço 0x3C |
| Conversor TTL-RS485 (MAX485) | 1 | Com DE e /RE juntos |
| Sensor de temperatura e UR RS485 Modbus | 1 | Ex.: XY-MD02 / SHT20: endereço 1, função 4, registros 1 e 2, escala 0,1 |
| DS18B20 (à prova d'água) | 1 | Temperatura reserva, com resistor de 4,7 kΩ para 3,3 V |
| Pluviômetro de báscula | 1 | Contato seco; 0,25 mm por pulso (ajustável) |
| Transdutor de pressão 4–20 mA | 1 | Na bancada, um potenciômetro de 10 kΩ simula |
| Resistor de 150 Ω, 1/4 W, 1% | 1 | Converte 4–20 mA em 0,6–3,0 V |
| Sensor de corrente SCT-013-030 | 1 | Com divisor de 2 × 10 kΩ e capacitor de 10 µF para polarizar em 1,65 V |
| Botões NA | 3 | Parar, pular, tela |
| Resistores 1 kΩ, 3,3 kΩ, 8,2 kΩ e 10 kΩ, capacitor de 100 nF | 1 de cada | Escada dos botões (todos num pino só) |
| Botão de emergência NF | 1 | Na bancada, um jumper para o GND |
| LEDs verde, azul e vermelho, com resistores de 330 Ω | 3 | |
| Fonte de 24 V e lâmpadas ou LEDs de 24 V | — | Simulam as solenoides |
| Módulo LoRaMESH Radioenge (com regulador) e antena 915 MHz, 2 resistores de 1 kΩ | 1 (opcional) | Acesso remoto ([REMOTO.md](REMOTO.md)) |
| Segunda ESP32 DevKit com outro módulo LoRaMESH | 1 (opcional) | A ponte, para testar o rádio de ponta a ponta |

## Ligações

| Função | Pino do ESP32 | Observação |
| --- | --- | --- |
| I2C SDA / SCL | 21 / 22 | MCP23017, DS3231, FRAM e OLED no mesmo barramento, 100 kHz (na placa própria o OLED vai para os pinos 5/15) |
| RS485 RX / TX / DE+RE | 16 / 17 / 4 | Serial2 |
| DS18B20 | 13 | 1-Wire |
| Pluviômetro | 27 | Contato para o GND (pull-up interno, filtro de 80 ms) |
| Pressão (4–20 mA) | 34 | Sobre o resistor de 150 Ω para o GND |
| Corrente (TC) | 35 | Polarizado em 1,65 V |
| Retorno do contator | 32 | Contato auxiliar para o GND = bomba ligada |
| Emergência | 33 | NF para o GND; aberto ou fio rompido = emergência |
| Botões (escada) | 36 (VP) | 10 kΩ do pino 36 para 3,3 V e 100 nF para o GND. Cada botão liga o pino 36 ao GND por um resistor: PARAR 1 kΩ, PULAR 3,3 kΩ, TELA 8,2 kΩ |
| Rádio LoRaMESH TX / RX | 25 / 39 (VN) | 1 kΩ em série até RX1 (pino 2) e TX1 (pino 3) do módulo; VCC (4 e 5) no 5V da DevKit, GND (1) no GND |
| Liga do rádio | 26 | Na placa própria liga a chave do 5 V do módulo. Na bancada fica sem ligação (módulo sempre ligado) |
| LEDs verde / azul / vermelho | 18 / 19 / 23 | Com resistor de 330 Ω |
| Watchdog das saídas | 2 | Na DevKit é o LED azul da placa: piscando = firmware vivo e placas de relé respondendo |

**Saídas** (MCP23017 0x20 = S1..S16, 0x21 = S17..S32, 0x22 = S33..S48):

| Saída | Função |
| --- | --- |
| S1..S24 | Setores (cada setor escolhe a saída no cadastro) |
| S25 | Bomba principal (bobina do contator, por relé) |
| S26 | Bomba injetora |
| S27, S28, S29 | Válvulas dos tanques 1, 2 e 3 |
| S30, S31, S32 | Agitadores dos tanques 1, 2 e 3 |
| S33 | Retrolavagem |
| S34..S48 | Livres (expansão) |

**Na bancada, sem esses sensores**, desmarque na Configuração:
- "Usar transdutor de pressão", se não houver transdutor nem potenciômetro;
- "Usar sensor de corrente", se não houver o TC.

Sem a confirmação de pressão, o controlador **não injeta adubo**, por segurança (H1).

**Potenciômetro no lugar do transdutor:** ligue as pontas em 3,3 V e GND e o cursor no pino 34
(sem o resistor de 150 Ω).

| Tensão no pino 34 | Leitura |
| --- | --- |
| 0,6 V | 0 bar |
| 3,0 V | Fundo de escala (padrão 10 bar) |
| Abaixo de 0,52 V | "Sem sinal" |

Com a faixa padrão de 1 a 4 bar, mantenha o cursor entre cerca de 0,84 V e 1,56 V.

## Intertravamentos de hardware (no quadro, não no software)

O software já garante:
- bomba só com algum setor aberto;
- injeção e retrolavagem só com a bomba ligada.

No quadro real, ligue também em série (detalhes no diagrama
[02 · Comando da bomba](img/02_comando_bomba.svg) e em [QUADRO.md](QUADRO.md)):
- a **bobina da injetora** depois de um contato auxiliar do contator da bomba (injetora só com bomba);
- o **botão de emergência NF** no comando da bomba e da injetora, além da entrada do ESP32;
- **varistores e TVS** nas entradas de campo; o pluviômetro e o TC têm cabos longos (H6).

## Roteiro de testes (Portão 3)

Cada teste tem o resultado esperado. O controlador registra tudo em **Histórico → Eventos**.

| # | Teste | Como provocar | Esperado |
| --- | --- | --- | --- |
| 1 | Sequência normal | Modo manual, 3 setores × 2 min; **Hoje → Iniciar fila agora** | S1, S2, S3 em ordem; na troca, os dois abertos por 8 s; no fim, a bomba desliga antes da última válvula |
| 2 | Fertirrigação | Aplicação de hoje no setor 1, 1 min, tanque 1; avanço 2 min, limpeza 2 min | Agitador antes da injeção; injetora + válvula do tanque por 60 s; depois limpeza; aplicação "feita" |
| 3 | Pressão baixa | Durante um setor, potenciômetro abaixo do mínimo por mais de 15 s (após 60 s de estabilização) | Setor com falha, alarme, segue para o próximo |
| 4 | Pressão ruim na injeção | Pressão fora da faixa no fim do avanço | Injeção pulada, só água, aplicação pendente |
| 5 | Bomba a seco | Corrente abaixo do mínimo por 30 s (TC sem fio passando) | Fila suspensa, tudo desligado, LED vermelho piscando; **Retomar** continua |
| 6 | Emergência | Abrir o jumper da emergência | Todas as saídas desligam na hora; fechar o jumper não religa; **Retomar** religa |
| 6a | Placa de relés sem resposta | Com um setor ligado, soltar o fio SDA do MCP23017 por 15 s e religar | Alarme "Placa de reles sem resposta", fila suspensa; ao religar o fio, o alarme some e **Retomar** continua |
| 6b | Botões | Tocar PARAR com a fila rodando; depois segurar PARAR 2 s | Para na hora; segurando 2 s retoma (um toque curto não retoma) |
| 7 | Queda de energia na água | Tirar o USB/fonte no meio de um setor, religar após 1 min | Retoma o setor e completa o tempo restante |
| 8 | Queda de energia na injeção | Tirar a energia no meio da injeção, religar | Refaz o avanço e injeta só o que faltava (confira em Fertirrigação) |
| 9 | Sensor de UR desligado | Desconectar o RS485 por mais de 10 min | Alarme de UR; a ETo do dia sai por Hargreaves (ou pela reserva DS18B20) |
| 10 | Chuva | Acionar a báscula 20 vezes (5 mm) durante a fila | Fila interrompida pela chuva, setores restantes "não atendidos" |
| 11 | Relógio | Tirar a bateria do DS3231 com tudo desligado e religar | Faixa "relógio sem hora", a fila automática não começa até acertar |
| 12 | Parar e pular pelos botões | Botões físicos durante a fila | Parar desliga tudo; apertar de novo retoma; pular vai ao próximo setor |
| 13 | Atualização pelo Wi-Fi | Configuração → Programa do controlador, durante uma fila | Para a irrigação, grava, reinicia com a versão nova e retoma a fila |
| 14 | Arquivo errado | Enviar o `.bin` da outra placa (campo × bancada) | A página avisa antes de enviar; forçando, o controlador recusa e a fila continua |
| 15 | Voltar de versão | **Usar a vX.Y.Z** e depois de novo para a mais nova | Reinicia com a outra versão; o cadastro e a senha do Wi-Fi continuam |
| 16 | Pareamento LoRa | Ponte (segunda DevKit, `atualizar_usb.bat ponte`): criar rede e copiar o código para o controlador, número 1 | O controlador aparece na página da ponte em até 5 min |
| 17 | Comando pela ponte | Pela página da ponte, abrir o controlador e tocar **Parar tudo** com a fila rodando | Para; a página mostra "Feito" só depois da resposta do controlador |
| 18 | Ponte desligada | Tirar a ponte da tomada no meio da fila | A irrigação segue; a página do controlador mostra o último contato aumentando; ao religar, volta sozinho |
| 19 | Nível "só ver" | Nível 1 no controlador e **Parar tudo** pela ponte | Recusado; nada muda no controlador |
| 20 | Código antigo | **Criar rede nova** na ponte sem atualizar o controlador | "recusados (chave)" sobe na ponte e o controlador some da lista até receber o código novo |
| 21 | Módulo sem energia | Soltar o fio VCC do módulo por 45 min e religar | A irrigação segue; Configuração → Rádio LoRa mostra "Módulo com problema"; depois de religar, volta sozinho nas novas tentativas (em até 1 h) |

No PC, `pio test -e native` roda os mesmos cenários em simulação (32 testes do controle), o
enlace do rádio com perdas, cifra e repetição (`test_lora`) e a leitura do firmware (`test_fw`).
`python tools/testar_remoto.py` testa a página de acesso pela internet num navegador.
`pio run -e sim -t exec` roda 60 dias de clima real com cano rompido e queda de energia.
