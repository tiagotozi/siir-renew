#!/usr/bin/env python3
"""Confere as duas placas com o kicad-cli e, se pedido, gera os arquivos de fabricação.

    python tools/conferir_placas.py                       ERC e DRC das duas placas
    python tools/conferir_placas.py --fabricacao pasta    e também Gerbers, furação, posição e BOM

O DRC roda com paridade com o esquemático e com as zonas preenchidas na hora (o .kicad_pcb não
muda). Termina com erro se houver violação de severidade "error", item desconectado ou diferença
entre placa e esquemático. Os avisos (serigrafia) aparecem só no resumo.

Roda no GitHub, na imagem oficial do KiCad 10 (.github/workflows/versao.yml), e no PC com o
KiCad 10 instalado. O kicad-cli é procurado em KICAD_CLI, no PATH e na pasta padrão do Windows.
"""
import argparse
import collections
import json
import os
import shutil
import subprocess
import sys

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
PLACAS = ["placa_cpu", "placa_reles"]
CAMADAS = "F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"


def kicad_cli():
    for c in (os.environ.get("KICAD_CLI"), shutil.which("kicad-cli"),
              r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"):
        if c and os.path.exists(c):
            return c
    sys.exit("kicad-cli não encontrado: instale o KiCad 10 ou defina KICAD_CLI")


def rodar(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode not in (0, 5):     # 5: o ERC/DRC achou violações (o relatório sai assim mesmo)
        print(r.stdout + r.stderr)
    return r.returncode


def listar(titulo, itens, maximo=15):
    """Imprime as violações de erro com a posição do primeiro item."""
    for v in itens[:maximo]:
        pos = ""
        if v.get("items"):
            p = v["items"][0].get("pos", {})
            pos = f" em ({p.get('x', 0):.2f}, {p.get('y', 0):.2f})"
            pos += " | " + "; ".join(i.get("description", "") for i in v["items"][:2])
        print(f"      {titulo}: {v.get('type')} - {v.get('description')}{pos}")
    if len(itens) > maximo:
        print(f"      ... e mais {len(itens) - maximo}")


# Avisos de ligação com as bibliotecas do KiCad: aparecem onde elas não estão instaladas (a imagem
# do KiCad no GitHub). Não pesam: os footprints e símbolos vão inteiros dentro da placa e do esquemático.
BIBLIOTECA = {"footprint_link_issues", "lib_footprint_issues", "lib_footprint_mismatch", "lib_symbol_issues"}


def contar(violacoes):
    erros = [v for v in violacoes if v.get("severity") == "error"]
    avisos = collections.Counter(v.get("type") for v in violacoes
                                 if v.get("severity") != "error" and v.get("type") not in BIBLIOTECA)
    n_bib = sum(1 for v in violacoes if v.get("severity") != "error" and v.get("type") in BIBLIOTECA)
    if n_bib:
        avisos["biblioteca"] = n_bib
    return erros, avisos


def conferir(kc, placa, saida):
    pasta = os.path.join(RAIZ, "hardware", placa)
    ok = True
    erc_json = os.path.join(saida, f"erc_{placa}.json")
    rodar([kc, "sch", "erc", "--format", "json", "--severity-all", "--units", "mm", "-o", erc_json,
           os.path.join(pasta, placa + ".kicad_sch")])
    if not os.path.exists(erc_json):
        print(f"  {placa}: o ERC não gerou relatório")
        return False
    erc = json.load(open(erc_json, encoding="utf-8"))
    viol = [v for s in erc.get("sheets", []) for v in s.get("violations", [])]
    erros, avisos = contar(viol)
    print(f"  {placa}  ERC: {len(erros)} erros, {sum(avisos.values())} avisos {dict(avisos) or ''}")
    listar("ERC", erros)
    ok &= not erros

    drc_json = os.path.join(saida, f"drc_{placa}.json")
    rodar([kc, "pcb", "drc", "--format", "json", "--severity-all", "--units", "mm", "--schematic-parity",
           "--refill-zones", "-o", drc_json, os.path.join(pasta, placa + ".kicad_pcb")])
    if not os.path.exists(drc_json):
        print(f"  {placa}: o DRC não gerou relatório")
        return False
    drc = json.load(open(drc_json, encoding="utf-8"))
    erros, avisos = contar(drc.get("violations", []))
    soltos = drc.get("unconnected_items", [])
    paridade = drc.get("schematic_parity", [])
    print(f"  {placa}  DRC: {len(erros)} erros, {len(soltos)} desconectados, {len(paridade)} diferenças com o "
          f"esquemático, {sum(avisos.values())} avisos {dict(avisos) or ''}")
    listar("DRC", erros)
    listar("desconectado", soltos)
    listar("paridade", paridade)
    ok &= not erros and not soltos and not paridade
    return ok


def fabricacao(kc, placa, destino):
    pcb = os.path.join(RAIZ, "hardware", placa, placa + ".kicad_pcb")
    base = os.path.join(destino, placa)
    gerber = os.path.join(base, "gerber")
    os.makedirs(gerber, exist_ok=True)
    codigos = [
        rodar([kc, "pcb", "export", "gerbers", "--check-zones", "--subtract-soldermask", "-l", CAMADAS,
               "-o", gerber, pcb]),
        rodar([kc, "pcb", "export", "drill", "--format", "excellon", "--excellon-units", "mm",
               "--excellon-separate-th", "--generate-map", "--map-format", "gerberx2", "-o", gerber + os.sep, pcb]),
        rodar([kc, "pcb", "export", "pos", "--side", "both", "--format", "csv", "--units", "mm", "--exclude-dnp",
               "-o", os.path.join(base, "posicao.csv"), pcb]),
    ]
    shutil.copy(os.path.join(RAIZ, "hardware", placa, "bom.csv"), base)
    shutil.make_archive(os.path.join(destino, placa + "-gerber"), "zip", gerber)
    arquivos = sorted(os.listdir(gerber))
    print(f"  {placa}: {len(arquivos)} arquivos de fabricação, códigos {codigos}")
    return all(c == 0 for c in codigos) and any(a.endswith(".gbr") for a in arquivos)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--saida", default=os.path.join(RAIZ, "tools", "saida_placas"),
                    help="pasta dos relatórios JSON")
    ap.add_argument("--fabricacao", help="gera também os arquivos de fabricação nesta pasta")
    a = ap.parse_args()
    kc = kicad_cli()
    os.makedirs(a.saida, exist_ok=True)
    print(subprocess.run([kc, "version"], capture_output=True, text=True).stdout.strip() or "kicad-cli")
    ok = True
    for placa in PLACAS:
        ok &= conferir(kc, placa, a.saida)
    if a.fabricacao:
        if os.path.isdir(a.fabricacao):
            shutil.rmtree(a.fabricacao)
        for placa in PLACAS:
            ok &= fabricacao(kc, placa, a.fabricacao)
    print("RESULTADO:", "tudo certo" if ok else "há problemas (veja acima)")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
