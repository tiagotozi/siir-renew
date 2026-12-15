#!/usr/bin/env python3
"""Monta o pacote de uma versão do firmware a partir do que o PlatformIO compilou.

    pio run -e campo -e esp32dev -e ponte
    python tools/empacotar_versao.py [--tag v0.5.0]

Gera versoes/siir-vX.Y.Z/ e versoes/siir-vX.Y.Z.zip com:
    siir-campo-vX.Y.Z.bin       atualização pelo Wi-Fi (página do controlador), placa de campo
    siir-bancada-vX.Y.Z.bin     idem, montagem de bancada (módulos prontos)
    siir-ponte-vX.Y.Z.bin       idem, ponte LoRa -> internet (página da ponte)
    usb/campo/, usb/bancada/, usb/ponte/   bootloader, partições, boot_app0 e programa (cabo USB)
    atualizar_usb.bat           grava pelo cabo no Windows sem apagar cadastro nem registros
    LEIA-ME.txt, SHA256SUMS.txt

Antes de empacotar confere: a versão de src/versao.h (e a tag, se dada), a marca gravada em
cada firmware (placa e versão certas: pega compilação velha), o tamanho cabendo na área de
programa e os endereços da tabela de partições usados na gravação pelo cabo.
"""
import argparse
import hashlib
import os
import re
import shutil
import struct
import sys

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
# (placa gravada na marca, ambiente do PlatformIO)
PLACAS = [("campo", "campo"), ("bancada", "esp32dev"), ("ponte", "ponte")]
# Endereços da gravação pelo cabo (ESP32): o cadastro (nvs 0x9000) e o LittleFS ficam de fora.
ENDERECOS = [(0x1000, "bootloader.bin"), (0x8000, "partitions.bin"), (0xE000, "boot_app0.bin"),
             (0x10000, "firmware.bin")]
PREFIXO = b"SIIR-FW|"


def falhar(msg):
    print("ERRO: " + msg)
    sys.exit(1)


def versao_do_codigo():
    texto = open(os.path.join(RAIZ, "src", "versao.h"), encoding="utf-8").read()
    m = re.search(r'#define\s+SIIR_VERSAO\s+"([0-9A-Za-z.+-]+)"', texto)
    if not m:
        falhar("SIIR_VERSAO não encontrado em src/versao.h")
    return m.group(1)


def marca(dados):
    """Primeira marca válida do binário (a mesma regra do firmware e da página)."""
    i = dados.find(PREFIXO)
    while i >= 0:
        m = re.match(rb"([a-z0-9_-]{1,15})\|([0-9A-Za-z.+-]{1,15})\|", dados[i + len(PREFIXO):i + 48])
        if m:
            return m.group(1).decode(), m.group(2).decode()
        i = dados.find(PREFIXO, i + 1)
    return None


def particoes(dados):
    """Lê partitions.bin (entradas de 32 bytes: AA 50 tipo subtipo endereço tamanho nome flags)."""
    tab = {}
    for k in range(0, len(dados) - 31, 32):
        e = dados[k:k + 32]
        if e[:2] != b"\xaa\x50":
            break
        tipo, sub, ender, tam = struct.unpack_from("<BBII", e, 2)
        nome = e[12:28].split(b"\0")[0].decode()
        tab[nome] = (tipo, sub, ender, tam)
    return tab


def conferir_particoes(tab, placa):
    esperado = {"nvs": 0x9000, "otadata": 0xE000, "app0": 0x10000, "app1": 0x190000, "spiffs": 0x310000}
    for nome, ender in esperado.items():
        if nome not in tab or tab[nome][2] != ender:
            falhar(f"{placa}: tabela de partições diferente da esperada ({nome}). Se mudou de propósito, "
                   "ajuste ENDERECOS/esperado aqui e avise em docs/ATUALIZACAO.md: a atualização pelo Wi-Fi "
                   "não troca a tabela.")
    if tab["otadata"][3] != 0x2000:
        falhar(f"{placa}: otadata deveria ter 0x2000 bytes")
    return tab["app0"][3]


def sha256(caminho):
    return hashlib.sha256(open(caminho, "rb").read()).hexdigest()


LEIA_ME = """Controlador de irrigação SIIR - firmware v{v}

PELO CELULAR (Wi-Fi), o jeito normal:
  1. Conecte o celular no Wi-Fi do controlador (Irriga-XXXX) e abra http://192.168.4.1
  2. Configurações > Programa do controlador > escolha siir-campo-v{v}.bin > Instalar
  3. Espere reiniciar (cerca de 1 min). A versão nova fica "em teste" por 2 minutos:
     se travar ou reiniciar antes disso, o controlador volta sozinho para a anterior.

PELO CABO USB-C (notebook com Windows), para recuperar ou se o Wi-Fi não abrir:
  1. Ligue o cabo USB-C na placa (não precisa do 24 V; o cabo alimenta a lógica).
  2. Dê dois cliques em atualizar_usb.bat (placa de bancada: atualizar_usb.bat bancada).
  3. Precisa do esptool: vem com o PlatformIO, ou baixe o esptool para Windows e deixe o
     esptool.exe nesta pasta. Sem instalar nada: veja docs/ATUALIZACAO.md (gravar pelo navegador).

Endereços para gravar pelo cabo com outra ferramenta (ESP32, pasta usb/campo):
{enderecos}
Não grave nada em 0x9000 (senha e rede Wi-Fi) nem em 0x310000 (cadastro e registros).

PONTE LoRa (a placa que fica onde há internet):
  - pela página dela: Atualizar a ponte > siir-ponte-v{v}.bin;
  - pelo cabo: atualizar_usb.bat ponte (no fim, mostra o Wi-Fi e a senha da ponte).

ACESSO PELA INTERNET: remoto.html é a página para o celular (a mesma do GitHub Pages).
Passo a passo em docs/REMOTO.md.

Conferência dos arquivos: SHA256SUMS.txt
"""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tag", help="tag do Git (vX.Y.Z): precisa bater com src/versao.h")
    ap.add_argument("--saida", default=os.path.join(RAIZ, "versoes"))
    a = ap.parse_args()

    v = versao_do_codigo()
    if a.tag and a.tag.lstrip("v") != v:
        falhar(f"a tag {a.tag} não bate com src/versao.h ({v}): mude SIIR_VERSAO antes de marcar a versão")
    if a.tag and not os.path.exists(os.path.join(RAIZ, "docs", "versoes", f"v{v}.md")):
        falhar(f"falta docs/versoes/v{v}.md com o texto da versão (o que mudou, o que testar)")
    nome = f"siir-v{v}"
    pasta = os.path.join(a.saida, nome)
    if os.path.isdir(pasta):
        shutil.rmtree(pasta)
    os.makedirs(pasta)

    for placa, env in PLACAS:
        build = os.path.join(RAIZ, ".pio", "build", env)
        fw = os.path.join(build, "firmware.bin")
        if not os.path.exists(fw):
            falhar(f"falta {fw}: rode  pio run -e {env}")
        dados = open(fw, "rb").read()
        if dados[:1] != b"\xe9":
            falhar(f"{fw} não é um programa do ESP32")
        mk = marca(dados)
        if mk != (placa, v):
            falhar(f"{fw} tem a marca {mk}, esperado {(placa, v)}: compile de novo (pio run -e {env})")
        tab = conferir_particoes(particoes(open(os.path.join(build, "partitions.bin"), "rb").read()), placa)
        if len(dados) > tab:
            falhar(f"{placa}: programa com {len(dados)} bytes não cabe na área de {tab} bytes")
        usb = os.path.join(pasta, "usb", placa)
        os.makedirs(usb)
        shutil.copy(fw, os.path.join(usb, "firmware.bin"))
        shutil.copy(os.path.join(build, "bootloader.bin"), usb)
        shutil.copy(os.path.join(build, "partitions.bin"), usb)
        # otadata apagada (tudo 0xFF): o ESP32 parte pela app0, onde o programa acabou de ser gravado
        open(os.path.join(usb, "boot_app0.bin"), "wb").write(b"\xff" * 0x2000)
        shutil.copy(fw, os.path.join(pasta, f"siir-{placa}-v{v}.bin"))
        print(f"  {placa:8s} v{v}: {len(dados)} bytes ({100 * len(dados) / tab:.1f}% da área de programa)")

    shutil.copy(os.path.join(RAIZ, "tools", "pacote", "atualizar_usb.bat"), pasta)
    shutil.copy(os.path.join(RAIZ, "docs", "remoto.html"), pasta)
    enderecos = "".join(f"  0x{e:05X}  {arq}\n" for e, arq in ENDERECOS)
    open(os.path.join(pasta, "LEIA-ME.txt"), "w", encoding="utf-8", newline="\r\n").write(
        LEIA_ME.format(v=v, enderecos=enderecos))
    linhas = []
    for base, _, arqs in sorted(os.walk(pasta)):
        for arq in sorted(arqs):
            c = os.path.join(base, arq)
            linhas.append(f"{sha256(c)}  {os.path.relpath(c, pasta).replace(os.sep, '/')}")
    open(os.path.join(pasta, "SHA256SUMS.txt"), "w", encoding="utf-8", newline="\n").write("\n".join(linhas) + "\n")
    zipado = shutil.make_archive(pasta, "zip", a.saida, nome)
    print(f"Pacote: {os.path.relpath(pasta, RAIZ)}  e  {os.path.relpath(zipado, RAIZ)}")


if __name__ == "__main__":
    main()
