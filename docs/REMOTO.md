# Acesso remoto: rádio LoRa e internet

O controlador fica no campo, longe do Wi-Fi da casa. Um rádio LoRa leva os dados até uma
**ponte**, instalada onde há internet. A ponte põe tudo na rede da casa e num servidor MQTT.
Assim o produtor vê e comanda a irrigação de três jeitos:

| Onde a pessoa está | Como entra | O que dá para fazer |
| --- | --- | --- |
| No campo, perto do quadro | Wi-Fi do controlador (`Irriga-XXXX`), `http://192.168.4.1` | Tudo, como sempre (o rádio não muda nada aqui) |
| Em casa | Wi-Fi da casa, página da ponte: `http://siir-ponte.local` (ou o número IP que ela mostra) | O que o controlador liberar para acesso remoto |
| Em qualquer lugar | Celular com internet, página remota (seção 5) | O mesmo de casa |

```mermaid
flowchart LR
  C1[Controlador 1<br>quadro da bomba] -- LoRa 915 MHz --> P[Ponte<br>ESP32 + LoRaMESH]
  C2[Controlador 2] -- LoRa --> C1
  P -- Wi-Fi da casa --> R[Roteador]
  R --> I((internet))
  I --> M[Servidor MQTT<br>EMQX, TLS]
  M --> T[Celular<br>página remota]
  R -. em casa .-> T2[Celular<br>página da ponte]
```

Cada controlador também repete o sinal dos outros (rede em malha): um quadro no meio do caminho
ajuda um quadro mais longe a chegar na ponte.

O controlador **continua irrigando sozinho** sem rádio, sem ponte e sem internet. O acesso
remoto só mostra e manda comandos: nada da irrigação depende dele.

## 1. O que comprar

| Item | Qtd. | Observação |
| --- | --- | --- |
| Módulo **LoRaMESH Radioenge**, versão com regulador e conector SMA | 1 por controlador + 1 para a ponte | Homologado na Anatel (02021-18-07215). A versão **sem regulador** (3,3 V) queima com os 5 V do J13: confira na compra |
| Antena 915 MHz com conector compatível | 1 por módulo | Ponte e quadros longe: antena de fibra de vidro de 5 a 8 dBi no alto de um mastro. Quadros perto: antena pequena de 2 a 3 dBi |
| Cabo coaxial com conectores | 1 por antena externa | Até uns 5 m, RG-58. Mais longe, cabo de baixa perda (LMR-240 ou LMR-400). Cabo longo e fino perde o ganho da antena |
| Protetor de surto coaxial (centelhador a gás), com terminal de terra | 1 por antena externa | Na entrada do cabo na caixa, aterrado no mesmo terra do quadro |
| Cabo de 4 vias com conector JST XH de 2,5 mm (4 pinos) | 1 por controlador | Do J13 da placa CPU até o módulo, no máximo 30 cm |
| Ponte: ESP32 DevKit (ou uma placa CPU do SIIR sem placa de relés) | 1 | Ver a seção 2 |
| Ponte: fonte de 5 V, 2 A, e caixa plástica | 1 | Dentro de casa, perto de uma tomada e com o Wi-Fi da casa chegando bem |

## 2. Montar a ponte

**Opção A: ESP32 DevKit.** Cinco fios do DevKit ao módulo, com um resistor de 1 kΩ em série nos
dois fios de dados:

| ESP32 DevKit | Módulo LoRaMESH (pino) |
| --- | --- |
| 5V (VIN) | VCC (4 e 5) |
| GND | GND (1) |
| GPIO25, com 1 kΩ | RX1 (2) |
| GPIO39 (VN), com 1 kΩ | TX1 (3) |

A serial de dados do módulo é de 3,3 V, a mesma do ESP32 (não use conversor de nível). Na
DevKit, o módulo fica sempre ligado. A ponte desliga e religa o módulo pelo GPIO26 quando ele
para de responder, mas isso só funciona com a chave da placa própria. Na DevKit, se a página
da ponte mostrar "Módulo com problema", tire a ponte da tomada por 10 s.

**Opção B: placa CPU do SIIR.** A mesma placa do controlador, sem placa de relés e sem os
bornes de campo, com o módulo no J13 como no controlador (seção 3). Tem a chave de alimentação
do rádio, as proteções e a USB-C. Alimente pelos 24 V (J1): o rádio usa o 5 V da fonte da placa,
e só com a USB-C ele fica desligado (a USB-C alimenta só a lógica, para gravar).

**Gravar a ponte.** Pelo cabo USB, com o pacote da versão: `atualizar_usb.bat ponte`. No fim, o
script reinicia a ponte e mostra o nome e a senha do Wi-Fi dela (`SIIR-Ponte-XXXX`). **Anote os
dois numa etiqueta na caixa.** A senha é sorteada na primeira vez e não muda nas atualizações.
Ela também aparece no monitor serial do PlatformIO, a 115200 bps, ao ligar.

## 3. Ligar o rádio no controlador

O módulo fica dentro da caixa do quadro, preso com fita dupla-face de espuma ou num suporte
plástico, longe do contator e dos cabos de 220 V. O cabo de 4 vias vai do **J13** da placa CPU
(borda de baixo, ao lado das fontes) até o módulo:

| J13 (serigrafia) | Fio | Módulo LoRaMESH (pino) |
| --- | --- | --- |
| 1 VCC | 5 V chaveado pela placa | VCC (4 e 5) |
| 2 0V | Terra | GND (1) |
| 3 RX1 | Dados da placa para o módulo | RX1 (2) |
| 4 TX1 | Dados do módulo para a placa | TX1 (3) |

A placa liga o módulo por uma chave (MOSFET) e o religa sozinha se ele travar. O J13 tem PTC de
500 mA, TVS no 5 V e proteção ESD nos dois fios de dados. Mesmo assim, **ligue e desligue o
cabo com o quadro desligado**.

A antena **nunca fica dentro da caixa metálica**. Use um cabo coaxial com passa-parede (SMA ou N)
até uma antena em cima da caixa ou no alto da casa de bomba. Numa caixa plástica, perto da ponte,
a antena pequena pode ficar no próprio módulo.

## 4. Antena, alcance e raios

- **Visada vale mais que potência.** Antena alta, sem morro, mato alto ou telhado de metal no
  caminho. Na ponte, um mastro de 6 a 10 m costuma resolver. No quadro, a antena acima do
  telhado da casa de bomba. Antenas na vertical, as duas pontas na mesma polarização.
- **Perfil de rádio** (página da ponte → Rede LoRa). Mais alcance = mais lento:

  | Perfil | Velocidade no ar | Uso |
  | --- | --- | --- |
  | Rápido | ~22 kbps | Quadros perto da ponte (até ~2 km com visada) |
  | Normal (padrão) | ~7 kbps | A maioria das propriedades |
  | Longo | ~2 kbps | Quadros longe, com pouca visada |
  | Máximo | ~1 kbps | Último recurso: a página fica lenta (dezenas de segundos) |

  Mude o perfil só depois de testar com o Normal. Trocar o perfil gera um código de rede novo
  (seção 5), que todos os controladores precisam receber.
- **Raios.** Mastro metálico aterrado no mesmo terra do quadro, protetor de surto coaxial na
  entrada do cabo na caixa (aterrado) e uma volta de gotejamento no cabo antes da entrada. Fita
  autofusão nos conectores que ficam do lado de fora.
- **Teste de alcance.** Com a ponte ligada, a página de cada controlador mostra em Configuração
  → Rádio LoRa o tempo do último contato e os quadros enviados e recebidos. A página da ponte
  mostra, para cada controlador, o último contato e os pedidos que ficaram sem resposta.

## 5. Configurar, passo a passo

### 5.1 Ponte

1. Ligue a ponte. Conecte o celular no Wi-Fi `SIIR-Ponte-XXXX` (senha da etiqueta) e abra
   `http://192.168.4.1`.
2. **Wi-Fi da casa:** nome e senha da rede. Depois de conectar, a página também abre pela rede
   da casa em `http://siir-ponte.local` ou no número IP que a ponte mostra. Se o `.local` não
   abrir no celular, use o número; no roteador, deixe esse número fixo para a ponte.
3. **Rede LoRa:** escolha o perfil e toque em **Criar rede nova**. Depois, **Mostrar o código
   da rede**. O código (`SIIR-XXXXXX-...`) tem a chave do rádio: **trate como senha.**

### 5.2 Cada controlador

No Wi-Fi do controlador, **Configuração → Rádio LoRa**:

1. marque **Usar o rádio LoRaMESH até a ponte**;
2. cole o **código da rede**;
3. dê um **número** a cada controlador da propriedade (1, 2, 3...), sem repetir;
4. escolha **o que se pode fazer pela internet** (seção 6);
5. **Salvar e ligar o rádio**.

Em até 5 minutos o controlador aparece na página da ponte, com nome, estado da fila e versão.

### 5.3 Servidor na internet (MQTT)

A ponte e o celular se encontram num servidor MQTT. O jeito mais simples é o **EMQX Cloud
Serverless**, que tem cota grátis por mês. Ela dá para várias pontes ligadas o mês inteiro.

1. Crie uma conta no EMQX Cloud e uma implantação (*deployment*) **Serverless**, deixando o
   limite de gasto (*spend limit*) em **0**: assim nunca há cobrança. Se a cota do mês acabar,
   o servidor para e **não volta sozinho** no mês seguinte: religue-o no painel do EMQX. O EMQX
   manda um e-mail quando o uso chega a 75% da cota.
2. Na tela da implantação (*Overview*), anote o **endereço** (termina em `emqxsl.com`). As
   portas são **8883** (MQTT com TLS, da ponte) e **8084** (WebSocket com TLS, do celular).
3. Em **Access Control → Authentication**, crie **dois usuários**: um para a ponte e outro para
   as pessoas. Assim dá para trocar a senha do celular sem mexer na ponte.
4. Na página da ponte, **Internet (servidor MQTT)**: endereço, porta 8883, o usuário e a senha
   da ponte e o **nome da propriedade**. Pode digitar normalmente: a ponte grava sem acento e
   sem espaço ("Sítio Boa Vista" vira `sitio-boa-vista`), e a página do celular faz o mesmo.
   Salve. A página mostra "Conectado" e os tópicos.

Outros servidores servem, desde que tenham MQTT com TLS e WebSocket com TLS no caminho `/mqtt`
(HiveMQ Cloud Starter, que é pago, ou um Mosquitto próprio com certificado Let's Encrypt). O
plano grátis do HiveMQ Cloud (Serverless) acaba em 31/12/2026: não use. A ponte confia nos
certificados raiz Let's Encrypt (ISRG X1 e X2), DigiCert Global G2, Amazon Root CA 1 e Google
Trust Services R1.

### 5.4 Celular

1. Abra a página remota: `https://tiagotozi.github.io/siir-renew/remoto.html` (quando a
   publicação no GitHub Pages estiver ligada no repositório). A mesma página vem no pacote de
   cada versão (`remoto.html`) e pode ficar em qualquer endereço com HTTPS.
2. Preencha o endereço do servidor, a porta **8084**, o caminho `/mqtt`, o usuário e a senha das
   pessoas e o nome da propriedade. Marque "Lembrar neste aparelho" só no seu celular.
3. **Entrar** mostra a ponte e cada controlador, com o último sinal. **Abrir** leva à mesma
   página do controlador, pela internet.
4. No navegador do celular, use "Adicionar à tela inicial" para virar um ícone.

A página avisa de quando são os dados ("de 8 s atrás"). Ela para de atualizar com 10 minutos sem
uso ou com a tela apagada, para não ocupar o rádio nem gastar a cota do servidor. Um toque na
tela volta a atualizar.

## 6. O que dá para fazer de longe

Cada controlador decide, em Configuração → Rádio LoRa:

| Nível | Pode | Não pode |
| --- | --- | --- |
| Só ver | Estado, fila do dia, setores, fertirrigação, clima, histórico de eventos | Nenhum comando |
| Ver e comandar (padrão) | Parar, retomar, pular setor, irrigar agora, acertar a hora | Mudar o cadastro |
| Ver, comandar e mudar o cadastro | Tudo acima, mais setores, horários e aplicações de adubo | — |

**Só no local** (Wi-Fi do controlador), em qualquer nível: atualizar o firmware, Wi-Fi do
controlador, configuração do rádio, voltar de versão, reiniciar e baixar o histórico em planilha.
Quem chega ao quadro sempre manda mais do que quem está longe.

## 7. Tempo de resposta

Cada pedido vai e volta pelo rádio. No perfil Normal, a tela "Agora" (cerca de 1 KB) leva uns
2 s. A Configuração inteira (uns 5 KB, comprimida para o rádio) leva uns 3 s. Com repetição por
outro controlador, o tempo dobra. A ponte guarda a última resposta de cada tela por alguns
segundos (estado: 12 s; fila: 30 s; cadastro: até mudar, no máximo 1 h) e responde na hora a
quem pedir de novo.

Um comando (parar, por exemplo) sempre vai até o controlador. A página só mostra "Feito" quando
o controlador responde.

## 8. Segurança

- **No rádio:** cada quadro vai cifrado e autenticado (AES-128-CCM), com a chave de 16 bytes do
  código da rede. Um contador impede que um quadro gravado seja repetido depois. Um rádio sem
  o código não lê nem manda nada.
- **Na internet:** TLS da ponte e do celular até o servidor, usuário e senha no servidor e o
  nível de acesso de cada controlador.
- **Código vazou?** Página da ponte → **Criar rede nova** e cole o código novo em cada
  controlador. O código antigo deixa de valer.
- **Senha do servidor vazou?** Troque a senha do usuário das pessoas no servidor (a ponte segue
  ligada).

## 9. Problemas comuns

| Sintoma | O que ver |
| --- | --- |
| Controlador não aparece na ponte | Mesmo código nos dois? Número repetido? Na página do controlador (Configuração → Rádio LoRa), "Módulo com problema" indica cabo do J13 trocado ou módulo sem 5 V |
| "recusados (chave)" subindo | Algum controlador está com um código antigo: cole o código atual |
| Aparece, mas a página remota dá "sem resposta pelo rádio" | Alcance no limite: antena mais alta, perfil Longo, ou um controlador no meio do caminho |
| Ponte "sem internet" | Wi-Fi da casa (a ponte precisa de rede de 2,4 GHz); endereço, porta 8883, usuário e senha do servidor |
| Página remota não entra | Porta 8084 e caminho `/mqtt`; usuário das pessoas; nome da propriedade igual ao da ponte |
| Ponte "aguardando a hora da internet" | A ponte acerta o relógio pela internet antes de abrir o TLS: confira se o roteador libera NTP |

## 10. Para quem integra (tópicos MQTT)

A base é `siir/<propriedade>`. Tudo em JSON:

| Tópico | Quem publica | Conteúdo |
| --- | --- | --- |
| `siir/<prop>/ponte` (retido) | Ponte | `online`, versão, nome, hora e lista de controladores. `{"online":false}` quando cai |
| `siir/<prop>/c/<n>/sinal` (retido) | Ponte | Resumo do controlador `n`: nome, versão, fila, setor, alarmes, quando chegou |
| `siir/<prop>/c/<n>/evento` | Ponte | Alarme novo do controlador `n` |
| `siir/<prop>/c/<n>/pedido` | Página ou integração | `{"id":"…","m":"GET"/"POST","p":"/api/estado","corpo":…}` |
| `siir/<prop>/c/<n>/resposta` | Ponte | `{"id":"…","s":200,"idade":3,"corpo":…}` (`corpo` nulo e `erro` em caso de falha) |

Os caminhos e os níveis são os da tabela da seção 6. O formato do rádio (quadros, fragmentos,
compressão e cifra) está em `lib/siir_lora`, com testes em `test/test_lora`.
