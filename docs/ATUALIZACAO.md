# Atualização do firmware

O controlador recebe versões novas do programa de três jeitos. Nenhum deles apaga o cadastro.

| Caminho | Quando usar | O que precisa |
| --- | --- | --- |
| **Wi-Fi, pelo celular** | Versão nova, no dia a dia | Celular e o arquivo `siir-campo-vX.Y.Z.bin` |
| **Cabo USB-C** | A página não abre, o programa travou, placa nova, sem celular | Notebook, cabo USB-C de dados e o pacote `siir-vX.Y.Z.zip` |
| **Conector J2 (PROG)** | Fábrica, ou se a USB-C da placa estiver danificada | Adaptador USB-serial de 3,3 V |

## O que fica guardado

Toda atualização, por qualquer caminho, grava só o programa. Continuam como estavam:

- o cadastro (setores, aplicações e configurações) e os registros (área de arquivos, 0x310000);
- o nome e a senha do Wi-Fi, inclusive a senha de fábrica de cada controlador (área 0x9000);
- a fila do dia e a fertirrigação em andamento (FRAM);
- a hora (relógio com bateria).

Só um "apagar a memória inteira" (`erase-flash`) apaga cadastro e senha. Não use, a não ser
para zerar um controlador de propósito.

## Onde pegar a versão

- No GitHub do projeto, em **Releases**: `siir-vX.Y.Z.zip` (pacote completo),
  `siir-campo-vX.Y.Z.bin` (só o arquivo para o Wi-Fi) e `siir-ponte-vX.Y.Z.bin` (ponte LoRa).
- Ou gerada no PC de desenvolvimento por `tools\windows\gerar_versao.bat`, na pasta `versoes\`.

O pacote tem:

```
siir-campo-vX.Y.Z.bin      atualização pelo Wi-Fi, placa de campo
siir-bancada-vX.Y.Z.bin    idem, montagem de bancada (módulos prontos)
siir-ponte-vX.Y.Z.bin      idem, ponte LoRa (página da ponte → Programa da ponte)
usb\campo\                 os 4 arquivos da gravação pelo cabo
usb\bancada\
usb\ponte\
atualizar_usb.bat          grava pelo cabo no Windows (campo, bancada ou ponte)
remoto.html                página do acesso pela internet (docs/REMOTO.md)
LEIA-ME.txt                resumo deste guia
SHA256SUMS.txt             conferência dos arquivos
```

## 1. Pelo celular (Wi-Fi)

1. Copie o `siir-campo-vX.Y.Z.bin` para o celular. Pode ser por WhatsApp, e-mail ou cabo.
2. Conecte o celular no Wi-Fi do controlador (**Irriga-XXXX**) e abra **http://192.168.4.1**.
3. Vá em **Configuração → Programa do controlador**. A página mostra a versão instalada e a
   outra versão guardada.
4. Escolha o arquivo. Antes de enviar, a página lê o arquivo e mostra:
   - a versão dele, e se é mais nova ou mais antiga que a instalada;
   - um erro se o arquivo for de outra placa (bancada × campo) ou não for do controlador.
5. Toque em **Instalar** e espere, perto do quadro, de 30 a 60 s. A irrigação para durante a
   gravação.
6. O controlador reinicia e a página avisa quando ele voltar. Se o celular saiu da rede do
   controlador, conecte de novo.

O que o controlador confere sozinho:

- **Placa certa.** Cada firmware tem gravado dentro dele para qual placa foi compilado. O
  controlador lê isso enquanto o arquivo chega e recusa o de outra placa, que tem outros pinos
  e poderia ligar a saída errada.
- **Arquivo inteiro.** O ESP32 confere cabeçalho, soma e SHA-256 antes de trocar de versão.
  Um arquivo cortado ou corrompido é recusado.
- **Versão nova em teste.** Depois de reiniciar, a versão nova fica "em teste" por 2 minutos.
  Se ela travar ou reiniciar nesse tempo, o controlador volta sozinho para a versão anterior. A
  página mostra que a nova "não chegou a funcionar".

Se a atualização for recusada, nada muda: o controlador continua na versão que estava, e a
irrigação que estava rodando segue de onde parou. Se der certo, a irrigação que estava
rodando continua uns 10 s depois que o controlador volta, já com a versão nova. Ela não
continua se a emergência estiver acionada ou se as placas de relés não responderem. Nesses
casos fica parada, com o alarme na tela inicial.

### Voltar para a versão anterior

A versão anterior fica guardada na outra área de programa. Se a nova funciona mas tem algum
problema no campo, use **Configuração → Programa do controlador → Usar a vX.Y.Z**. O
controlador confere a versão guardada inteira antes de trocar, e reinicia. O mesmo botão leva
de volta para a mais nova.

Enviar um arquivo apaga o que estava na outra área, porque é lá que ele é gravado. Depois de
uma atualização, a "outra versão" passa a ser a que estava rodando antes.

## 2. Pelo cabo USB-C

A USB-C fica na borda de cima da placa CPU, ao lado dos botões RESET e BOOT, e serve para
duas coisas:

- **Gravar:** o conversor USB-serial da placa (CH340C) põe o ESP32 em modo de gravação e
  reinicia sozinho. Não precisa apertar botão.
- **Alimentar:** o cabo liga a parte lógica (ESP32, memória e relógio) mesmo sem os 24 V. Com
  os 24 V ligados também funciona: os diodos da placa não deixam o 24 V voltar para o computador.

Com o controlador instalado e os 24 V ligados, use o notebook **fora da tomada**, só na bateria.
Assim nenhuma diferença de terra entre a rede elétrica e o quadro passa pelo cabo.

### No Windows, com o pacote

1. Descompacte o `siir-vX.Y.Z.zip`.
2. Ligue o cabo na placa. Use um cabo de dados: alguns cabos de celular só carregam.
3. Dê dois cliques em **`atualizar_usb.bat`**. Na placa de bancada (DevKit), rode
   `atualizar_usb.bat bancada`.
4. Espere a mensagem "Hard resetting". O controlador reinicia com a versão nova.

Se o `.bat` não achar a porta, confira no Gerenciador de Dispositivos se apareceu
**USB-SERIAL CH340 (COMx)**. O Windows 10 e 11 costumam instalar esse driver sozinhos; se não
instalar, use o driver CH341SER do fabricante (WCH). Para escolher a porta, rode
`atualizar_usb.bat campo COM5`.

O `.bat` usa o **esptool**. Ele procura nesta ordem: um `esptool.exe` na mesma pasta, o do
PATH e o que vem com o PlatformIO. Num notebook sem nada instalado, baixe o esptool para
Windows (GitHub da Espressif, `esptool-...-windows-amd64.zip`) e copie o `esptool.exe` para a
pasta do pacote. Outra opção é gravar pelo navegador, sem instalar nada.

### Pelo navegador, sem instalar nada

1. Abra **https://espressif.github.io/esptool-js/** no Chrome ou no Edge.
2. **Connect** e escolha a porta do CH340.
3. Acrescente os 4 arquivos de `usb\campo\`, cada um no seu endereço:

   | Endereço | Arquivo |
   | --- | --- |
   | 0x1000 | `bootloader.bin` |
   | 0x8000 | `partitions.bin` |
   | 0xE000 | `boot_app0.bin` |
   | 0x10000 | `firmware.bin` |

4. **Program**. Não use **Erase Flash**: ele apaga o cadastro e a senha do Wi-Fi.

### No Linux ou no Mac

```
pip install esptool
esptool --chip esp32 write-flash -z 0x1000 usb/campo/bootloader.bin 0x8000 usb/campo/partitions.bin \
        0xe000 usb/campo/boot_app0.bin 0x10000 usb/campo/firmware.bin
```

### Se a gravação não começar

Segure **BOOT**, aperte e solte **RESET**, solte **BOOT** e grave de novo. Isso põe o ESP32 em
modo de gravação à mão.

### A ponte LoRa

A ponte se atualiza do mesmo jeito: pela página dela (**Programa da ponte (firmware)** → arquivo
`siir-ponte-vX.Y.Z.bin` → **Instalar**), pela rede da casa ou pelo Wi-Fi próprio dela; ou pelo
cabo, com `atualizar_usb.bat ponte`. A versão nova também fica "em teste" por 2 minutos e volta
sozinha para a anterior se travar. Mantenha a ponte e os controladores na mesma versão: os
dois lados do rádio mudam juntos.

## 3. Quando algo dá errado

| O que acontece | O que fazer |
| --- | --- |
| A versão nova reinicia sozinha ou trava | Nada: em até 2 min o controlador volta sozinho para a anterior. A página avisa |
| A versão nova funciona, mas com problema no campo | **Usar a vX.Y.Z** (versão anterior) na página |
| A página não abre, o Wi-Fi sumiu ou o display não liga | Grave pelo cabo USB-C (seção 2) |
| O cabo USB-C não grava | Confira cabo, driver e porta. Depois grave pelo J2 com adaptador 3,3 V: 1 GND, 2 3V3, 3 TX do ESP32, 4 RX do ESP32, 5 EN, 6 IO0. Segure BOOT e aperte RESET para entrar em gravação |

Durante qualquer gravação as saídas ficam desligadas: com o ESP32 parado, o watchdog da placa
segura as placas de relés em reset.

## 4. Como a proteção funciona

Esta seção é para quem mantém o projeto.

- **Duas áreas de programa** (`app0` e `app1`, 1,5 MB cada, `particoes.csv`). A versão nova
  é gravada na área que não está rodando, e a troca da área de partida só acontece no fim, se
  tudo conferir.
- **Marca de identificação.** Todo firmware leva o texto `SIIR-FW|<placa>|<versão>|`, montado a
  partir de `src/versao.h`. O ambiente `campo` grava a placa `campo` e o `esp32dev` grava
  `bancada`. A marca é lida em três lugares: na página, antes do envio; no controlador, enquanto
  o arquivo chega (`lib/siir_fw`); e no empacotador, que recusa compilação velha.
- **Integridade.** `Update.end()` → `esp_ota_set_boot_partition()` verifica a imagem inteira
  (cabeçalho, soma e SHA-256).
- **Volta automática.** O núcleo Arduino do ESP32 vem com a volta de versão habilitada. O
  firmware só se declara bom (`esp_ota_mark_app_valid_cancel_rollback`) depois de 2 min
  rodando com as saídas respondendo. Se reiniciar antes, o bootloader volta para a anterior.
- **Saídas seguras.** Ao começar o envio, a fila para e as saídas vão para repouso. Com o ESP32
  em gravação ou em reset, o TPS3823 segura o reset das placas de relés.
- **Gravação pelo cabo.** A USB-C tem proteção ESD (USBLC6-2SC6), PTC de 500 mA e Schottky
  para a lógica. O CH340C e dois transistores fazem o reset automático, como num DevKit.
  `atualizar_usb.bat` grava só os endereços 0x1000, 0x8000, 0xE000 e 0x10000 e não toca na
  área do Wi-Fi (0x9000) nem na de arquivos (0x310000). O `boot_app0.bin` são 8 kB de 0xFF:
  apaga a escolha de área, e o ESP32 parte pela `app0`, onde o programa acabou de ser gravado.

## 5. Publicar uma versão nova

1. Mude `SIIR_VERSAO` em `src/versao.h`. Use X.Y.Z, aumentando Y quando mudar o
   funcionamento e Z quando for só correção.
2. Rode `tools\windows\compilar_esp32.bat`: compila as duas placas e roda os testes.
3. Teste na bancada, nesta ordem:
   1. grave a versão **anterior** pelo cabo;
   2. atualize pelo Wi-Fi para a nova;
   3. espere os 2 min e confira que a página deixa de mostrar "em teste";
   4. teste **Usar a outra versão** indo e voltando.
4. Rode `tools\windows\gerar_versao.bat`. Ele monta `versoes\siir-vX.Y.Z\` e o `.zip`, depois
   de conferir a marca, o tamanho e a tabela de partições.
5. Faça o commit, crie a tag `vX.Y.Z` e envie a tag para o GitHub. A Action **Firmware**
   (`.github/workflows/versao.yml`) compila, roda os testes, confere que a tag bate com
   `src/versao.h` e publica a versão com o `.zip` e os `.bin`. Em todo envio para a `main` ela
   também compila e testa, e deixa o pacote nos "artifacts" da execução.

Regras para não quebrar a atualização em campo:

- **Não mude `particoes.csv`.** A atualização pelo Wi-Fi não troca a tabela de partições. Se
  ela precisar mudar, a versão só pode ser instalada pelo cabo. O empacotador recusa a tabela
  diferente até você ajustar os endereços nele e avisar aqui.
- **O cadastro tem que continuar sendo lido.** A versão nova lê o `config.json` da anterior.
  Campo novo precisa de um valor padrão. Voltar de versão também mantém o cadastro, e a
  versão antiga ignora os campos que não conhece.
- **O programa precisa caber na área de 1,5 MB.** O empacotador mostra quanto ocupa.
- A partir da 0.5.0 toda versão precisa da marca, porque o controlador recusa arquivo sem ela.
  A marca já é montada a partir de `src/versao.h`; não a remova.

## 6. Primeira gravação de uma placa nova

Numa placa recém-montada, o ESP32 vem vazio:

1. Ligue só o cabo USB-C, sem os 24 V. Confira 3,3 V no TP3.
2. Rode `atualizar_usb.bat`.
3. Abra o monitor serial (`pio device monitor`, 115200) ou olhe o display. Na primeira vez, o
   controlador sorteia a senha do Wi-Fi. Anote e cole uma etiqueta com ela dentro da porta do
   quadro.
4. Siga com o teste de bancada da placa ([MONTAGEM.md](MONTAGEM.md) e
   [hardware/README.md](../hardware/README.md#pontos-de-teste)).
