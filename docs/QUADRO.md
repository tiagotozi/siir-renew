# Quadro de automação: diagramas e montagem

O quadro de automação é uma caixa nova, ao lado do quadro de força da bomba que já existe. Ele
**não substitui** a partida da bomba: entra no comando dela por um contato seco e por uma chave
Manual/0/Automático. Com a chave em Manual, ou com o controlador desligado, a bomba funciona como
hoje.

> A ligação no quadro de força da bomba (comando, contator, bloco auxiliar, TC) e a
> alimentação de 220 V devem ser feitas por eletricista habilitado (NR-10). Os desenhos
> são de referência e precisam ser conferidos com o quadro existente de cada propriedade.

## Diagramas

| Desenho | O que mostra |
| --- | --- |
| [01 · Alimentação e proteção](img/01_alimentacao.svg) | Disjuntor geral, DPS, fonte 24 Vcc, trafo 24 Vca (opcional), fusíveis por circuito, injetora e agitadores |
| [02 · Comando da bomba](img/02_comando_bomba.svg) | Integração com o contator existente: emergência em hardware, seletora MAN/0/AUT, intertravamento da injetora, sinais para a placa |
| [03 · Ligações de campo](img/03_ligacoes_campo.svg) | Saídas dos relés para as solenoides; tabela dos bornes de sensores |
| [04 · Layout do quadro](img/04_layout_quadro.svg) | Porta (display, LEDs, botões, emergência, seletora) e placa de montagem por fileiras |

![Comando da bomba](img/02_comando_bomba.svg)

## Segurança que não depende do software

- **Emergência S0 com dois contatos NF.** Um corta o comando de 220 V da bomba, da injetora e
  dos agitadores; o outro avisa a placa. Funciona mesmo com o ESP32 desligado ou travado.
- **Injetora intertravada com a bomba.** A bobina de K2 passa pelo contato K1 23-24, então a
  injetora não liga com a bomba parada, nem que o relé S26 cole.
- **Relé térmico e proteções da bomba.** Continuam no circuito, antes do contato do controlador.
- **Seletora em MAN.** Tira o controlador do comando da bomba por completo.

## Material do quadro (uma unidade)

| Item | Especificação |
| --- | --- |
| Caixa | IP65, 600 × 400 × 200 mm, com placa de montagem (500 × 400 mm para até 16 saídas) |
| Q1 | Disjuntor bipolar 10 A, curva C |
| F1 | DPS classe II, 275 V, 20 kA, fase e neutro |
| Q2, Q3 | Disjuntor unipolar 2 A, curva C |
| G1 | Fonte 24 Vcc, 100 W, trilho DIN (ex.: Mean Well HDR-100-24) |
| T1 (opcional) | Transformador 220/24 Vca, 100 VA, só para solenoides de 24 Vca |
| F2..F5 | Porta-fusível DIN 10×38 ou 5×20 com fusíveis de 2 A, 4 A, 1 A e 4 A |
| Q4..Q7 | Disjuntor-motor com faixa ajustada à corrente da injetora e dos agitadores |
| K2..K5 | Minicontator 9 A, bobina 220 Vca (ou relé de interface 16 A para motores até 0,5 cv) |
| S0 | Botão de emergência cogumelo 40 mm, com trava, 2 contatos NF |
| S1 | Chave seletora 3 posições (MAN-0-AUT) 22 mm, com os contatos do diagrama 02 |
| Bloco auxiliar de K1 | 2NA frontal, compatível com o contator existente da bomba |
| Placas | Placa CPU + 1 a 3 placas de relés (ver `hardware/`) |
| Painel | OLED 0,96" I2C (SSD1306), 3 botões 22 mm (vermelho, preto, azul), 3 sinaleiros LED 22 mm (verde, azul, vermelho), cabo flat 12 vias |
| Bornes | Trilho DIN, 2,5 mm²: X1 (3), X3 (10), X5 (3), X10 (até 30), barra PE |
| Canaletas e prensa-cabos | Canaleta 40 × 40 mm; prensa-cabos M20/M25 na face de baixo |
| DPS de sinal | Um por cabo que sai da casa de bomba (RS485, 4–20 mA, pluviômetro) |
| Anilhas | Identificação de todos os fios com o nome do borne |

## Montagem: ordem sugerida

1. Fure a caixa (prensa-cabos só embaixo, porta com display, botões, sinaleiros, emergência e
   seletora). Monte os trilhos e as canaletas na placa de montagem, nas 4 fileiras do diagrama 04.
2. Monte a fileira 1 (proteção e fontes) e ligue o 220 V até a fonte. **Teste:** 24 Vcc na
   saída de G1, sem nada ligado depois dos fusíveis.
3. Monte as placas (fileira 2) e ligue F2 → J1 da CPU e F4 → placas de relés. **Teste:** LED de
   alimentação aceso, 5 V e 3,3 V na CPU, e o controlador cria a rede Wi-Fi.
4. Ligue o painel da porta (flat J9) e confira na página: os botões e os LEDs respondem.
5. Fileira 3 (contatores) e bornes. Ligue os contatos dos relés às bobinas de K2..K5 conforme o
   diagrama 02.
6. Na propriedade: emergência e seletora no comando do contator K1 da bomba, bloco auxiliar,
   TC numa das fases do motor, e então os cabos de campo (diagrama 03).

## Testes elétricos antes de energizar o campo

- **Continuidade:** de todos os bornes contra o diagrama, com o multímetro.
- **Isolação:** entre o 220 V e o 24 V. Se tiver megômetro: mais de 1 MΩ em 500 V, com as
  placas desconectadas.
- **Emergência:** acionada, K1, K2 e K3..K5 não ligam de jeito nenhum, nem em MAN.
- **Seletora em 0:** nada liga. Em MAN: os botões do quadro existente comandam a bomba. Em AUT:
  só o relé S25 comanda a bomba.
- **Injetora:** com a seletora em 0 (bomba desligada), faça um jumper no contato do relé S26
  (bornes X3:3–4). K2 **não** pode ligar, porque o contato K1 23-24 está aberto. Retire o jumper.
