# Montagem completa do sistema

Este é o roteiro de ponta a ponta: o que comprar, em que ordem montar e testar, onde fica cada
peça na linha de água e qual saída ou entrada do controlador comanda cada uma. Os detalhes de
cada parte estão nos outros guias:

- placas: [hardware/README.md](../hardware/README.md);
- quadro de automação: [QUADRO.md](QUADRO.md);
- instalação na propriedade e comissionamento: [INSTALACAO.md](INSTALACAO.md);
- testes de bancada: [BANCADA.md](BANCADA.md).

Os três desenhos deste guia estão juntos em [Diagramas_montagem.pdf](Diagramas_montagem.pdf), para
imprimir e levar ao campo.

![Instalação completa](img/06_instalacao_completa.svg)

## 1. O que vai onde

| Parte | Onde fica | Quem comanda ou lê |
| --- | --- | --- |
| Bomba principal B1 | Entre a captação e o cabeçal | **S25** liga K1 (passa pela seletora MAN/0/AUT, pela emergência S0 e pelo relé de falta de fase). **J4** lê a corrente (TC) e **J8** o retorno de K1 |
| Filtro de areia | Logo depois da bomba (só com água de represa ou rio) | **S33** faz a retrolavagem, se for automática |
| Ponto de injeção | Entre o filtro de areia e o filtro de disco | — |
| Filtro de disco ou tela, 120 mesh | Depois da injeção | Segura o que a calda trouxer sem dissolver |
| Transdutor de pressão 4–20 mA | Depois do filtro de disco, antes dos setores | **J3** |
| Tanques 1, 2 e 3 | Estação de fertirrigação | **S27..S29** abrem a válvula de saída; **S30..S32** ligam os agitadores (K3..K5) |
| Injetora | Estação de fertirrigação | **S26** liga K2, que só fecha com K1 ligado |
| Válvulas dos setores | Cabeçal dos setores | **S1..S24**, um setor por vez |
| Abrigo de sensores | Área externa, a 5–10 m da casa de bomba | **J5** (temperatura e UR, RS485) e **J6** (DS18B20) |
| Pluviômetro | Área externa, poste próprio | **J7** |
| Quadro de automação | Casa de bomba, ao lado do quadro de força | Porta: display e botões no **J9**, sinaleiros no **J11** |
| Rádio LoRaMESH (opcional) | Dentro do quadro; antena em cima da caixa ou no alto da casa de bomba | **J13** ([REMOTO.md](REMOTO.md)) |
| Ponte LoRa (opcional) | Na casa ou no escritório, onde chega o Wi-Fi, com a antena no alto | Fala com todos os quadros pelo rádio |

As saídas S25..S33 são as do cadastro de fábrica. Com uma placa de relés só, use S9..S16
(Configuração → Saídas das funções auxiliares).

## 2. A linha de água, na ordem

Da captação para o campo:

1. **Captação** com crivo e válvula de pé (sucção) ou bomba submersa.
2. **Bomba B1.**
3. **Válvula de retenção.** Segura a coluna de água quando a bomba para: sem ela, o golpe de
   aríete castiga a bomba e a linha esvazia a cada parada.
4. **Registro** para manutenção.
5. **Manômetro e ventosa.** A ventosa tira o ar na partida. Ar na linha dá leitura falsa de
   pressão e golpe nas válvulas.
6. **Filtro de areia**, só com água de represa ou rio, com a válvula de retrolavagem (S33) no dreno.
7. **Ponto de injeção.** Fica antes do filtro de disco, para que o filtro segure qualquer grão de
   adubo sem dissolver ou sujeira do tanque antes dos gotejadores.
8. **Filtro de disco ou tela de 120 mesh.**
9. **Derivação com registro** para a água limpa do preparo da calda.
10. **Transdutor de pressão e manômetro**, na parte de cima do tubo, com registro de 1/4" para
    trocar sem parar a irrigação.
11. **Cabeçal dos setores:** uma válvula por setor (hidráulica com solenoide de 3 vias ou
    solenoide direta) e, se precisar, regulador de pressão.
12. **Linhas de gotejadores**, com registro de final de linha para a limpeza.

A retenção do item 3 também impede que a calda volte para a captação: a injeção fica sempre
depois dela.

## 3. Estação de fertirrigação

- **Local:** coberto, com piso de concreto e mureta (bacia de contenção para 110% do maior
  tanque), longe do quadro elétrico e da captação.
- **Tanques** com tampa. O agitador fica numa travessa sobre o tanque, com o motor (K3..K5) fora
  do alcance de respingo.
- **Saída de cada tanque:** registro de esfera (manual) e válvula solenoide **normalmente
  fechada** (S27..S29). Sem energia, a válvula fecha e o tanque não escoa para a linha.
- **Sucção da injetora:** coletor dos tanques → tela de 120 mesh → injetora (K2).
- **Linha de injeção:** injetora → válvula de retenção → registro → ponto de injeção. A calda
  nunca volta para os tanques.
- **Injetora:** a pressão dela tem que vencer a da linha com folga (meça a pressão da linha no
  manômetro do cabeçal). A vazão define o tempo de injeção: tempo = volume da calda ÷ vazão da
  injetora. Use pelo menos 10 a 15 min de injeção por setor, para a calda se distribuir.
- **Limpeza:** o tempo de limpeza (só água, depois da injeção) tem que ser pelo menos igual ao
  avanço, para não sobrar adubo na linha.
- **Elétrica:** K2..K5 no quadro de automação, cada um com disjuntor-motor e supressor RC na
  bobina (diagrama 01 do [QUADRO.md](QUADRO.md)).
- **Preparo da calda:** use EPI. Não misture no mesmo tanque adubos que precipitam juntos (por
  exemplo, nitrato de cálcio com sulfatos ou fosfatos); use tanques separados.

### Como uma fertirrigação acontece

![Sequência das saídas](img/07_sequencia_fertirrigacao.svg)

1. **Água (avanço):** abre a válvula do setor e liga a bomba. O agitador liga alguns minutos antes
   do fim do avanço (padrão: 5 min).
2. **Injeção:** liga a injetora e abre a válvula do tanque, só com a pressão dentro da faixa.
   Fora da faixa por 2 s, a injeção para e o setor vai para a limpeza.
3. **Limpeza:** só água, pelo tempo cadastrado.
4. **Próximo setor:** a válvula seguinte abre antes de a anterior fechar, sem golpe de aríete.
5. **Fim da fila:** a bomba desliga primeiro e a última válvula fecha alguns segundos depois.

Intertravamentos:

- No software, a bomba só liga com algum setor aberto. A injetora, as válvulas dos tanques e a
  retrolavagem só ligam com a bomba ligada.
- No quadro, K2 (injetora) só liga com K1 (bomba) ligado, mesmo que o relé S26 cole.
- A emergência S0 desliga tudo na hora, sem depender do ESP32.

## 4. Fluxo de montagem

![Fluxo de montagem](img/08_fluxo_montagem.svg)

Cada etapa só começa quando o teste da anterior passou.

### Na oficina (antes de ir à propriedade)

1. **Levantamento.** Siga o item 1 do [INSTALACAO.md](INSTALACAO.md) e feche a lista de material.
2. **Compra.**
   - Placas: dois cliques em `tools/windows/fabricacao.bat`. Ele gera os zips de Gerber, a
     posição dos componentes e a lista de materiais (ver [hardware/README.md](../hardware/README.md)).
   - Quadro: a tabela de material do [QUADRO.md](QUADRO.md).
   - Hidráulica: a lista do item 2 deste guia.
   - Sensores e cabos: item 3 do [INSTALACAO.md](INSTALACAO.md).
3. **Placas.** Monte e teste antes do verniz, com a tabela de pontos de teste do
   [hardware/README.md](../hardware/README.md):
   - sem o ESP32: TP1 = 24 V, TP2 = 5,0 V, TP3 = 3,3 V;
   - com o ESP32 e o firmware: TP8 pulsando e o teste do watchdog (o relé desliga com o ESP32 em
     reset).

   Só depois de tudo certo aplique o verniz, com fita na USB-C, no J2, nos botões e nos bornes:
   verniz dentro de um conector impede o contato.
4. **Firmware.** Pela USB-C da placa (J12), sem adaptador: `atualizar_usb.bat` do pacote da
   versão, ou `pio run -e campo -t upload` com o cabo ligado. A primeira gravação é sempre
   pelo cabo, porque a tabela de partições mudou. As seguintes podem ir pelo Wi-Fi
   ([ATUALIZACAO.md](ATUALIZACAO.md)). O J2 fica de reserva, para adaptador USB-serial de
   3,3 V. **Teste:** a rede `Irriga-XXXX` aparece no celular.
5. **Quadro na oficina.** Monte e teste como no [QUADRO.md](QUADRO.md): isolação,
   emergência, seletora, intertravamento da injetora e watchdog.

   **Com acesso remoto:** grave a ponte (`atualizar_usb.bat ponte`) e anote o Wi-Fi e a senha
   dela na etiqueta. Ligue o módulo no J13 de cada quadro, crie a rede na ponte e cole o código
   em cada controlador ([REMOTO.md](REMOTO.md), seção 5). **Teste:** na oficina, cada quadro
   aparece na página da ponte e obedece a um **Parar tudo** por ela.

### Obra hidráulica

6. **Cabeçal.** Monte na ordem do item 2. **Teste:** com a bomba ligada em MAN, nenhum vazamento
   e pressão estável no manômetro.
7. **Fertirrigação.** Monte a estação do item 3. **Teste:** com água limpa no tanque, a injetora
   vence a pressão da linha e a calda chega ao ponto de injeção.
8. **Campo.** Válvulas dos setores, solenoides, linhas de gotejadores e finais de linha.
   **Teste:** cada setor abre e fecha com a solenoide energizada à mão (24 V direto, por um
   instante).

### No local, com o sistema completo

9. **Elétrica.**
   - Haste de terra de até 10 Ω.
   - Eletrodutos de sinal separados dos de 220 V.
   - Quadro de automação ao lado do quadro da bomba: comando de K1 pela seletora, pela
     emergência e pelo relé de falta de fase.
   - TC numa fase do motor e DPS.

   **Teste:** com a bomba em MAN, o botão de teste do relé de falta de fase derruba K1.
10. **Sensores.** Abrigo, pluviômetro, DS18B20 e transdutor, com as regras do item 2 do
    [INSTALACAO.md](INSTALACAO.md). **Teste:** leituras coerentes na aba Agora.
11. **Comissionamento.** Os 13 passos do item 6 do [INSTALACAO.md](INSTALACAO.md). O último é uma
    fertirrigação com água limpa.
12. **Entrega.** A lista do item 7 do [INSTALACAO.md](INSTALACAO.md). Marque uma visita depois de
    2 semanas para conferir o histórico.

## 5. O que as placas protegem e o que depende de quem monta

As placas aguentam:

- descarga eletrostática em qualquer fio que sai delas;
- surto nos cabos de campo;
- fonte ligada invertida;
- fonte de tensão errada (acima de ~36 V), que desarma o fusível rearmável;
- curto nos cabos dos sensores;
- 220 V nos relés com isolação reforçada e fresas na placa.

Ainda depende de quem monta:

- **J9 é só 3,3 V** (display e botões) e **J11 é o dos 24 V** (sinaleiros). Os bornes têm
  tamanhos diferentes, mas confira a cor de cada fio antes de encaixar.
- **Verniz** nas duas faces depois dos testes. Sem ele, a umidade e o pó de adubo da casa de
  bomba corroem a placa.
- **Antena Wi-Fi** na lateral da caixa, nunca num mastro alto. Para o caso de raio, use antena
  com o corpo aterrado (DC-ground).
- **Blindagens** ao PE só do lado do quadro, e o 0 V da fonte ao PE em um único ponto.
- **Placas fixadas** com espaçador de nylon. O cabo JST das placas de relés não pode ficar
  esticado.

## Ferramentas

- Multímetro (tensões, continuidade, corrente do TC com alicate amperímetro).
- Megômetro de 500 V, se tiver (isolação entre 220 V e 24 V).
- Alicate de crimpar JST-XH e terminais tubulares (ponteiras) para os bornes.
- Ferro de solda com ponta fina e estação de ar quente, se for montar as placas.
- Verniz acrílico para placas eletrônicas (conformal coating).
- Manômetro de referência e chaves para o cabeçal.
