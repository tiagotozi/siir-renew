"""Gera os diagramas elétricos e de instalação em docs/img/*.svg.

Uso (na raiz do repositório):
    python tools/desenhos/gerar_diagramas.py
"""
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
from svgel import Desenho  # noqa: E402

SAIDA = os.path.join(AQUI, "..", "..", "docs", "img")
AZUL = "#1a4d8f"
VERM = "#b3261e"
VERDE = "#2e7d32"
CINZA = "#666"


# =====================================================================================
def alimentacao():
    d = Desenho(1500, 960, "01 · Alimentação e proteção do quadro de automação",
                "220 V do quadro da bomba (circuito exclusivo) · 24 Vcc da placa e das solenoides · injetora e agitadores")
    L, N = 210, 760          # trilhos L e N
    # Entrada
    d.texto(40, 84, "Do quadro de força da bomba (220 V)", 12, peso="bold")
    d.borne(60, 100, "X1:L")
    d.borne(100, 100, "X1:N")
    d.borne(140, 100, "X1:PE")
    # Q1 bipolar, antes de tudo
    d.linha(60, 105, 60, 130)
    d.linha(100, 105, 100, 130)
    d.disjuntor(60, 130, "")
    d.disjuntor(100, 130, "")
    d.linha(52, 150, 108, 150, w=1, tracejado=True)
    d.texto(160, 154, "Q1 · disjuntor bipolar 10 A curva C (geral)", 11)
    d.linha(60, 170, 60, 300)
    d.linha(100, 170, 100, N)
    # trilho L
    d.linha(60, L, 1440, L, w=2.2, cor=VERM)
    d.texto(1440, L - 6, "L 220 V", 11, anc="end", cor=VERM, peso="bold")
    d.ponto(60, L)
    # trilho N
    d.linha(100, N, 1440, N, w=2.2, cor=AZUL)
    d.texto(1440, N + 16, "N", 11, anc="end", cor=AZUL, peso="bold")
    # PE
    d.linha(140, 105, 140, 880, w=1.6, cor=VERDE)
    d.texto(150, 892, "PE · barra de terra do quadro → haste", 11, cor=VERDE)
    d.terra(140, 880)
    # DPS logo depois de Q1
    d.bloco(190, 270, 170, 70, "F1 · DPS classe II", ["275 V · 20 kA", "L–PE e N–PE"], preench="#fff4e5")
    d.linha(60, 300, 190, 300)
    d.ponto(60, 300)
    d.linha(100, 320, 190, 320)
    d.ponto(100, 320)
    d.ponto(100, L + 0) if False else None
    d.linha(275, 340, 275, 380, cor=VERDE)
    d.linha(140, 380, 275, 380, cor=VERDE)
    d.ponto(140, 380)

    # ---------- ramal A: fonte 24 Vcc
    xa = 420
    d.ponto(xa, L)
    d.disjuntor(xa, L, "Q2 · 2 A")
    d.linha(xa, L + 40, xa, 300)
    d.bloco(xa - 60, 300, 210, 110, "G1 · fonte 24 Vcc", ["100 W (4 A), trilho DIN", "ex.: Mean Well HDR-100-24", "entrada 100–240 Vca"], preench="#eef4fb")
    d.linha(xa, 410, xa, N)
    d.ponto(xa, N)
    # saídas 24 V
    y24, y0 = 330, 390
    d.linha(xa + 150, y24, 640, y24, cor=VERM)
    d.texto(xa + 156, y24 - 5, "+24 V", 10, cor=VERM)
    d.linha(xa + 150, y0, 640, y0, cor=AZUL)
    d.texto(xa + 156, y0 - 5, "0 V", 10, cor=AZUL)
    # distribuição 24 V
    for i, (rot, dest) in enumerate([("F2 · 2 A", "Placa CPU · J1 (+24 V, 0 V)"),
                                     ("F3 · 4 A", "Comum das solenoides 24 Vcc · X10:+"),
                                     ("F4 · 1 A", "Placas de relés · alimentação das bobinas")]):
        x = 520 + i * 0
        y = 440 + i * 95
        d.linha(640, y24, 640, 440 + 2 * 95 + 10, cor=VERM)
        d.ponto(640, y)
        d.linha(640, y, 680, y, cor=VERM)
        d.fusivel(680, y - 20, "")
        # fusível horizontal desenhado vertical: rotaciona com texto ao lado
        d.texto(700, y - 22, rot, 11)
        d.linha(680, y + 20, 680, y + 30, cor=VERM)
        d.linha(680, y + 30, 760, y + 30, cor=VERM)
        d.borne(764, y + 30, dest)
    d.linha(640, y0, 610, y0, cor=AZUL)
    d.linha(610, y0, 610, 700, cor=AZUL)
    d.linha(610, 700, 760, 700, cor=AZUL)
    d.borne(764, 700, "0 V comum (placa, sensores, retorno das solenoides Vcc)")
    d.linha(610, 700, 610, 720, cor=AZUL)
    d.linha(610, 720, 140, 720, cor=VERDE, tracejado=True)
    d.ponto(140, 720)
    d.texto(300, 714, "0 V aterrado em um único ponto", 10, cor=VERDE)

    # ---------- ramal B: transformador 24 Vca (opcional)
    xb = 1040
    d.ponto(xb, L)
    d.disjuntor(xb, L, "Q3 · 2 A")
    d.linha(xb, L + 40, xb, 270)
    d.bloco(xb - 70, 270, 180, 90, "T1 · trafo 220/24 Vca", ["100 VA", "só p/ solenoides 24 Vca"], preench="#f3eefb")
    d.linha(xb, 360, xb, N)
    d.ponto(xb, N)
    d.linha(xb + 110, 300, 1240, 300, cor=VERM)
    d.fusivel(1240, 300, "")
    d.texto(1252, 316, "F5 · 4 A", 11)
    d.linha(1240, 340, 1240, 380, cor=VERM)
    d.borne(1240, 384, "Comum solenoides 24 Vca · X10:+", lado="d")
    d.linha(xb + 110, 345, 1200, 345, cor=AZUL)
    d.linha(1200, 345, 1200, 430, cor=AZUL)
    d.borne(1200, 434, "X10:− (retorno Vca)", lado="d")
    d.nota(1040, 480, ["Use F3 (Vcc) OU T1/F5 (Vca),", "conforme a tensão das solenoides:", "12/24 Vcc → F3 · 24 Vca → T1/F5.",
                       "Solenoides de 12 Vcc: troque G1", "por fonte de 12 V ou use um", "conversor 24→12 V só para elas."], tam=11)

    # ---------- motores: injetora e agitadores
    for i, (rot, mot) in enumerate([("Q4 · disj.-motor", "Injetora"), ("Q5 · disj.-motor", "Agitador 1"),
                                    ("Q6", "Agitador 2"), ("Q7", "Agitador 3")]):
        x = 1290 + i * 0
    xs = [1290, 1350, 1410]
    # injetora
    x = 1290
    d.ponto(x, L)
    d.disjuntor(x, L, "")
    d.texto(x - 8, L + 64, "Q4", 10, anc="end")
    d.linha(x, L + 40, x, 560)
    d.contato_na(x, 560, "")
    d.texto(x - 70, 590, "K2", 11, peso="bold")
    d.linha(x, 600, x, 640)
    d.motor(x, 658, "M")
    d.linha(x, 676, x, N)
    d.ponto(x, N)
    d.texto(x, 705, "Injetora", 10, anc="middle")
    # agitadores (um desenhado, ×3)
    x = 1390
    d.ponto(x, L)
    d.disjuntor(x, L, "")
    d.texto(x + 8, L + 64, "Q5..Q7", 10)
    d.linha(x, L + 40, x, 560)
    d.contato_na(x, 560, "")
    d.texto(x + 12, 590, "K3..K5", 11, peso="bold")
    d.linha(x, 600, x, 640)
    d.motor(x, 658, "M")
    d.linha(x, 676, x, N)
    d.ponto(x, N)
    d.texto(x, 705, "Agitadores 1–3", 10, anc="middle")
    d.nota(1180, 800, ["Bobinas de K2..K5: ver diagrama 03.", "Motores trifásicos: alimentar Q4..Q7 do",
                       "quadro de força, com contator tripolar."], tam=11)

    d.nota(170, 820, ["Cabos: 220 V em 2,5 mm² (Q1) e 1,5 mm² (ramais); 24 V em 1,0 mm².",
                     "DPS com cabo curto (≤ 50 cm no total) até a barra de terra.",
                     "Quadro de automação em circuito exclusivo, protegido no quadro da bomba."], tam=11)
    d.salvar(os.path.join(SAIDA, "01_alimentacao.svg"))


# =====================================================================================
def comando_bomba():
    d = Desenho(1500, 960, "02 · Comando da bomba, injetora e agitadores",
                "O controlador entra no comando que já existe · Manual/0/Automático · emergência e intertravamentos em hardware")
    L, N = 120, 820
    d.linha(120, L, 900, L, w=2.2, cor=VERM)
    d.texto(126, L - 8, "L comando (220 Vca, do quadro da bomba)", 11, cor=VERM, peso="bold")
    d.linha(120, N, 900, N, w=2.2, cor=AZUL)
    d.texto(126, N + 18, "N comando", 11, cor=AZUL, peso="bold")

    x = 200
    d.ponto(x, L)
    d.fusivel(x, L, "")
    d.texto(x + 12, L + 25, "F0 · fusível de comando (existente)", 10)
    d.linha(x, L + 40, x, 170)
    d.botao(x, 170, nf=True, cogumelo=True)
    d.texto(x + 32, 190, "S0 · EMERGÊNCIA 11-12 (NF)", 10, peso="bold", cor=VERM)
    d.linha(x, 210, x, 250)
    A = 240
    d.ponto(x, A)
    d.linha(x, A, 860, A)
    d.texto(560, A - 6, "comando liberado pela emergência", 10, cor=CINZA)
    d.termico(x, 250)
    d.texto(x + 32, 275, "F1 · relé térmico 95-96 (existente)", 10)
    d.linha(x, 290, x, 320)
    d.ponto(x, 320)
    d.linha(x, 320, 400, 320)
    # MAN
    d.contato_na(x, 330, "")
    d.linha(x, 320, x, 330)
    d.texto(x - 70, 356, "S1 MAN", 11, peso="bold")
    d.botao(x, 380, nf=True)
    d.texto(x - 104, 406, "S2 desliga (exist.)", 10)
    d.linha(x, 420, x, 440)
    d.ponto(x, 440)
    d.botao(x, 440)
    d.texto(x - 92, 466, "S3 liga (exist.)", 10)
    d.linha(x, 440, 270, 440)
    d.contato_na(270, 440, "")
    d.texto(282, 466, "K1 13-14 (selo)", 10)
    d.linha(270, 480, 270, 500)
    d.linha(x, 480, x, 500)
    d.linha(x, 500, 270, 500)
    d.ponto(x, 500)
    # AUT
    d.linha(400, 320, 400, 330)
    d.contato_na(400, 330, "")
    d.texto(412, 356, "S1 AUT", 11, peso="bold")
    d.linha(400, 370, 400, 400)
    d.contato_na(400, 400, "")
    d.texto(412, 418, "Relé S25 da placa", 10, peso="bold", cor=AZUL)
    d.texto(412, 432, "X3:1–2 (contato seco)", 10, cor=AZUL)
    d.linha(400, 440, 400, 540)
    d.linha(x, 500, x, 540)
    d.linha(x, 540, 400, 540)
    d.ponto(x, 540)
    d.linha(x, 540, x, 600)
    d.bobina(x, 600, "K1 · contator da bomba (existente)")
    d.linha(x, 640, x, N)
    d.ponto(x, N)
    # Injetora
    x = 600
    d.ponto(x, A)
    d.linha(x, A, x, 290)
    d.contato_na(x, 290, "")
    d.texto(x + 12, 308, "Relé S26 da placa", 10, peso="bold", cor=AZUL)
    d.texto(x + 12, 322, "X3:3–4", 10, cor=AZUL)
    d.linha(x, 330, x, 380)
    d.contato_na(x, 380, "")
    d.texto(x + 12, 398, "K1 23-24 (bloco aux.)", 10, peso="bold")
    d.texto(x + 12, 412, "injetora SÓ com bomba", 10, cor=VERM)
    d.linha(x, 420, x, 600)
    d.bobina(x, 600, "K2 · injetora")
    d.linha(x, 640, x, N)
    d.ponto(x, N)
    # Agitadores
    x = 800
    d.ponto(x, A)
    d.linha(x, A, x, 290)
    d.contato_na(x, 290, "")
    d.texto(x + 12, 308, "Relés S30..S32", 10, peso="bold", cor=AZUL)
    d.texto(x + 12, 322, "X3:5–10", 10, cor=AZUL)
    d.linha(x, 330, x, 600)
    d.bobina(x, 600, "K3..K5 · agitadores")
    d.linha(x, 640, x, N)
    d.ponto(x, N)

    # Sinais 24 V para a placa
    d.ret(960, 100, 500, 400, rx=6, preench="#f5f8fc", cor=AZUL)
    d.texto(980, 124, "Sinais para a placa CPU (24 Vcc, entradas com optoacoplador)", 11, peso="bold", cor=AZUL)
    d.linha(1000, 160, 1400, 160, cor=VERM)
    d.texto(1000, 152, "+24 V (borne X5:+)", 10, cor=VERM)
    x = 1060
    d.ponto(x, 160)
    d.contato_na(x, 180, "")
    d.linha(x, 160, x, 180)
    d.texto(x + 12, 198, "K1 33-34 (bloco aux.)", 10, peso="bold")
    d.linha(x, 220, x, 260)
    d.borne(x, 264, "X5:1 · IN_CONTATOR", lado="d")
    d.texto(980, 300, "fechado = bomba ligada (retorno)", 10, cor=CINZA)
    x = 1300
    d.ponto(x, 160)
    d.botao(x, 180, nf=True, cogumelo=True)
    d.linha(x, 160, x, 180)
    d.texto(x - 36, 248, "S0 21-22 (NF)", 10, peso="bold", cor=VERM, anc="end")
    d.linha(x, 220, x, 260)
    d.borne(x, 264, "X5:2 · IN_EMERG", lado="d")
    d.texto(1180, 300, "aberto ou fio rompido = emergência", 10, cor=CINZA)
    d.nota(980, 340, ["As entradas fecham para o 0 V dentro da placa (opto).",
                      "S0 é UM botão com DOIS contatos NF: 11-12 corta o comando",
                      "em 220 V; 21-22 avisa a placa. A emergência funciona",
                      "mesmo com o controlador desligado ou travado.",
                      "",
                      "Contatos necessários em K1: 13-14 (selo, já existe),",
                      "23-24 e 33-34 → instale um bloco auxiliar 2NA frontal."], tam=11)

    d.ret(960, 530, 500, 270, rx=6, preench="#fffaf0", cor="#b26a00")
    d.texto(980, 554, "Outras partidas da bomba", 11, peso="bold", cor="#b26a00")
    d.nota(980, 578, ["Partida direta ou estrela-triângulo: como neste desenho.",
                      "O contato S25 só substitui o botão 'liga' em AUT.",
                      "",
                      "Soft-starter ou inversor: ligue o contato S25 (via S1 AUT)",
                      "na entrada digital de partida (contato seco) e o relé de",
                      "saída 'em operação' do soft/inversor no lugar de K1 33-34.",
                      "",
                      "Em MAN (ou com o controlador desligado), a bomba funciona",
                      "como hoje, pelos botões do quadro existente.",
                      "Proteções do motor (térmico, falta de fase) continuam lá."], tam=11)
    d.salvar(os.path.join(SAIDA, "02_comando_bomba.svg"))


# =====================================================================================
def ligacoes_campo():
    d = Desenho(1500, 960, "03 · Ligações de campo: solenoides e sensores",
                "Saídas das placas de relés para as solenoides do cabeçal · bornes de sensores da placa CPU")
    # ---------------- solenoides
    B, R = 150, 640
    d.linha(90, B, 860, B, w=2.2, cor=VERM)
    d.texto(90, B - 8, "+ solenoides (X10:+, de F3 24 Vcc ou F5 24 Vca)", 11, cor=VERM, peso="bold")
    d.linha(90, R, 860, R, w=2.2, cor=AZUL)
    d.texto(90, R + 18, "retorno comum (X10:−)", 11, cor=AZUL, peso="bold")
    saidas = [("S1", "Setor 1"), ("S2", "Setor 2"), ("S3", "Setor 3"), ("…", ""), ("S24", "Setor 24"),
              ("S27", "Válv. tanque 1"), ("S28", "Válv. tanque 2"), ("S29", "Válv. tanque 3"), ("S33", "Retrolavagem")]
    d.ret(110, 175, 750, 90, rx=6, tracejado=True, cor=CINZA)
    d.texto(120, 192, "Placas de relés (contato NA, 10 A / 250 V)", 10, cor=CINZA)
    for i, (sd, nome) in enumerate(saidas):
        x = 150 + i * 85
        if sd == "…":
            d.texto(x, 400, "…", 22, anc="middle")
            continue
        d.ponto(x, B)
        d.linha(x, B, x, 200)
        d.contato_na(x, 200, "")
        d.texto(x + 8, 222, sd, 11, peso="bold", cor=AZUL)
        d.linha(x, 240, x, 300)
        d.borne(x, 304, "")
        d.texto(x - 8, 290, "X10:" + sd[1:], 9, anc="end", cor=AZUL)
        d.linha(x, 309, x, 480, tracejado=True)
        d.solenoide(x, 480, "")
        d.texto(x, 545, nome, 9, anc="middle")
        d.linha(x, 520, x, R)
        d.ponto(x, R)
    d.ret(110, 460, 750, 100, rx=6, tracejado=True, cor=VERDE)
    d.texto(120, 575, "Painel de solenoides do cabeçal (comando hidráulico por microtubo até as válvulas dos setores)", 10, cor=VERDE)
    d.nota(90, 690, ["Cabo: multipolar 1,0 mm² (até 30 m) ou 1,5 mm² (até 60 m), um condutor por solenoide e",
                     "retorno comum dimensionado para 2 solenoides ao mesmo tempo (troca de setor).",
                     "Um setor que abre várias válvulas usa UMA saída: ligue as solenoides em paralelo.",
                     "Solenoides em Vcc: diodo 1N4007 em antiparalelo em cada bobina (na própria solenoide).",
                     "Solenoides latch (pulso) não são compatíveis com esta versão."], tam=11)

    # ---------------- sensores (tabela)
    x0, y0 = 900, 90
    d.texto(x0, y0, "Bornes de sensores da placa CPU", 13, peso="bold")
    linhas = [
        ("J3 PRESSÃO", "+24 · AI", "Transdutor 4–20 mA, 2 fios,", "após o filtro", "par trançado blindado 2×0,5"),
        ("J4 CORRENTE", "TC1 · TC2", "SCT-013 numa fase do motor", "(no quadro da bomba)", "cabo do TC, até 5 m"),
        ("J5 RS485", "+24 · 0V · A · B", "Sensor de temperatura e UR", "no abrigo (até 10 m)", "2 pares tranç. blind. 0,5 mm²"),
        ("J6 1-WIRE", "3V3 · DQ · 0V", "DS18B20 (temp. reserva)", "no mesmo abrigo", "3 vias blindado 0,5 mm²"),
        ("J7 CHUVA", "+24 · IN", "Pluviômetro de báscula", "(contato seco)", "2 vias 0,5 mm²"),
        ("J8 ENTRADAS", "+24 · CONT · EMERG", "Retorno K1 33-34 e", "emergência S0 21-22", "ver diagrama 02"),
        ("J9 PAINEL", "flat 12 vias", "OLED, 3 botões e 3 LEDs", "na porta do quadro", "flat até 50 cm"),
        ("J10 I2C OUT", "JST 6 vias", "Placas de relés 1..3", "(em cascata)", "até 30 cm entre placas"),
    ]
    yy = y0 + 16
    d.ret(x0, yy, 560, 26, preench="#eef4fb")
    for cx, t in [(x0 + 8, "Borne"), (x0 + 118, "Vias"), (x0 + 250, "Liga em"), (x0 + 420, "Cabo")]:
        d.texto(cx, yy + 18, t, 11, peso="bold")
    for i, (b, v, l1, l2, cabo) in enumerate(linhas):
        y = yy + 26 + i * 46
        d.ret(x0, y, 560, 46, preench="#fff" if i % 2 else "#fafbf9", w=0.8)
        d.texto(x0 + 8, y + 19, b, 11, peso="bold", cor=AZUL)
        d.texto(x0 + 118, y + 19, v, 10)
        d.texto(x0 + 250, y + 19, l1, 10)
        d.texto(x0 + 250, y + 34, l2, 10, cor=CINZA)
        d.texto(x0 + 420, y + 19, cabo, 9.5)
    d.nota(x0, yy + 26 + len(linhas) * 46 + 26, [
        "Blindagens: ligadas ao PE só do lado do quadro.",
        "Cabos de sinal separados dos de 220 V (outro eletroduto",
        "ou, no mínimo, 20 cm de distância).",
        "RS485: resistor de terminação de 120 Ω ligado (jumper JP1)",
        "na placa; o sensor no abrigo é o outro extremo.",
        "Entradas de campo com DPS de sinal quando o cabo",
        "sai do quadro (abrigo, pluviômetro, transdutor).",
    ], tam=11)
    d.salvar(os.path.join(SAIDA, "03_ligacoes_campo.svg"))


# =====================================================================================
def layout_quadro():
    d = Desenho(1500, 960, "04 · Quadro de automação: porta e placa de montagem",
                "Caixa metálica ou de policarbonato IP65, 600 × 400 × 200 mm (até 48 saídas) · proporções aproximadas")
    # ---------------- porta
    x0, y0 = 60, 110
    d.ret(x0, y0, 400, 600, w=2.2, rx=8, preench="#f4f6f3")
    d.texto(x0 + 200, y0 - 12, "PORTA (vista de frente)", 12, anc="middle", peso="bold")
    d.ret(x0 + 130, y0 + 40, 140, 80, rx=4, preench="#1d2a1f")
    d.texto(x0 + 200, y0 + 75, "OLED 128×64", 11, anc="middle", cor="#9fe39f")
    d.texto(x0 + 200, y0 + 92, "(janela de acrílico)", 9, anc="middle", cor="#9fe39f")
    for i, (cor, rot) in enumerate([("#2e7d32", "Ligado/OK"), ("#1565c0", "Irrigando"), ("#c62828", "Alarme")]):
        cx = x0 + 110 + i * 90
        d.circ(cx, y0 + 175, 14, preench=cor)
        d.texto(cx, y0 + 207, rot, 10, anc="middle")
    for i, (cor, rot) in enumerate([("#c62828", "PARAR / RETOMAR"), ("#333", "PULAR SETOR"), ("#1565c0", "TELA")]):
        cx = x0 + 110 + i * 90
        d.circ(cx, y0 + 260, 16, preench=cor)
        d.circ(cx, y0 + 260, 9, preench="#fff", w=0)
        d.texto(cx, y0 + 294, rot, 9, anc="middle")
    d.circ(x0 + 110, y0 + 390, 34, preench="#f5d000")
    d.circ(x0 + 110, y0 + 390, 22, preench="#c62828")
    d.texto(x0 + 110, y0 + 444, "EMERGÊNCIA S0", 10, anc="middle", peso="bold")
    d.texto(x0 + 110, y0 + 458, "(2 NF, com trava)", 9, anc="middle")
    d.circ(x0 + 290, y0 + 390, 22, preench="#333")
    d.linha(x0 + 290, y0 + 372, x0 + 290, y0 + 408, w=5, cor="#fff")
    d.texto(x0 + 250, y0 + 360, "MAN", 10, anc="middle")
    d.texto(x0 + 290, y0 + 356, "0", 10, anc="middle")
    d.texto(x0 + 330, y0 + 360, "AUT", 10, anc="middle")
    d.texto(x0 + 290, y0 + 444, "SELETORA S1", 10, anc="middle", peso="bold")
    d.ret(x0 + 40, y0 + 500, 150, 70, rx=4, preench="#fff")
    d.texto(x0 + 115, y0 + 530, "Etiqueta Wi-Fi", 10, anc="middle", peso="bold")
    d.texto(x0 + 115, y0 + 546, "QR code + senha", 9, anc="middle")
    d.ret(x0 + 220, y0 + 500, 140, 70, rx=4, preench="#fff")
    d.texto(x0 + 290, y0 + 530, "Identificação", 10, anc="middle", peso="bold")
    d.texto(x0 + 290, y0 + 546, "nº série · telefone", 9, anc="middle")

    # ---------------- placa de montagem
    x0, y0 = 540, 110
    W, H = 900, 600
    d.ret(x0, y0, W, H, w=2.2, rx=8, preench="#fbfbf8")
    d.texto(x0 + W / 2, y0 - 12, "PLACA DE MONTAGEM (interior)", 12, anc="middle", peso="bold")

    def trilho(y):
        d.ret(x0 + 20, y + 30, W - 40, 8, preench="#bbb", w=0.5)

    def canaleta(y, rot="canaleta 40×40"):
        d.ret(x0 + 20, y, W - 40, 28, preench="#e6e6e6", w=0.8)
        d.texto(x0 + W - 30, y + 18, rot, 9, anc="end", cor=CINZA)

    canaleta(y0 + 14)
    # fileira 1: proteção e fontes
    y = y0 + 52
    trilho(y)
    itens = [("Q1", 36, "#fff"), ("F1 DPS", 36, "#fff4e5"), ("Q2", 18, "#fff"), ("Q3", 18, "#fff"),
             ("Q4", 45, "#fff"), ("Q5", 45, "#fff"), ("Q6", 45, "#fff"), ("Q7", 45, "#fff"),
             ("G1 fonte 24 V", 100, "#eef4fb"), ("T1 trafo", 90, "#f3eefb"),
             ("F2", 18, "#fff"), ("F3", 18, "#fff"), ("F4", 18, "#fff"), ("F5", 18, "#fff")]
    cx = x0 + 34
    for rot, l, cor in itens:
        d.ret(cx, y, l, 70, preench=cor, w=1, rx=2)
        d.texto(cx + l / 2, y + 40, rot, 9 if l < 40 else 10, anc="middle", rot=-90 if l < 40 else 0)
        cx += l + 8
    canaleta(y0 + 140)
    # fileira 2: placas
    y = y0 + 180
    d.ret(x0 + 34, y, 100, 100, preench="#e8f5e9", rx=3)
    d.texto(x0 + 84, y + 46, "Placa CPU", 11, anc="middle", peso="bold")
    d.texto(x0 + 84, y + 62, "100×100", 9, anc="middle")
    for i in range(3):
        bx = x0 + 160 + i * 240
        d.ret(bx, y, 220, 100, preench="#e8f5e9" if i == 0 else "#f1f8f1", rx=3, tracejado=i > 0)
        d.texto(bx + 110, y + 46, f"Placa de relés {i + 1} (S{i * 16 + 1}..S{i * 16 + 16})", 11, anc="middle", peso="bold")
        d.texto(bx + 110, y + 62, "220×100 · " + ("sempre" if i == 0 else "se > 16 saídas"), 9, anc="middle")
    d.texto(x0 + 34, y + 118, "Placas em suportes de trilho DIN (perfil para PCB) ou espaçadores M3 de 10 mm", 9, cor=CINZA)
    canaleta(y0 + 310)
    # fileira 3: contatores
    y = y0 + 352
    trilho(y)
    cx = x0 + 34
    for rot in ["K2 injetora", "K3 agit. 1", "K4 agit. 2", "K5 agit. 3"]:
        d.ret(cx, y, 60, 70, preench="#fff", w=1, rx=2)
        d.texto(cx + 30, y + 38, rot.split()[0], 11, anc="middle", peso="bold")
        d.texto(cx + 30, y + 54, " ".join(rot.split()[1:]), 8, anc="middle")
        cx += 70
    d.texto(cx + 10, y + 40, "minicontatores 9 A, bobina 220 Vca (ou relés de interface 16 A para motores ≤ 0,5 cv)", 9, cor=CINZA)
    canaleta(y0 + 440)
    # fileira 4: bornes
    y = y0 + 480
    trilho(y)
    cx = x0 + 34
    grupos = [("X1", 3, "220 V entrada"), ("X3", 10, "comando K1..K5"), ("X5", 3, "retorno/emerg."),
              ("X10", 30, "solenoides S1..S33 + comuns")]
    for rot, n, desc in grupos:
        for k in range(n):
            d.ret(cx + k * 9, y, 8, 60, preench="#d9e6f5" if rot != "X1" else "#f5e0d9", w=0.6)
        d.texto(cx + n * 9 / 2, y + 76, rot, 10, anc="middle", peso="bold")
        d.texto(cx + n * 9 / 2, y + 90, desc, 8, anc="middle", cor=CINZA)
        cx += n * 9 + 22
    d.ret(cx + 10, y + 20, 120, 18, preench="#cfe8cf", w=1)
    d.texto(cx + 70, y + 33, "barra PE", 10, anc="middle", cor=VERDE, peso="bold")
    # prensa-cabos
    for k in range(9):
        d.circ(x0 + 80 + k * 95, y0 + H + 22, 10, preench="#ddd")
    d.texto(x0 + W / 2, y0 + H + 54, "Prensa-cabos na face de baixo (M20/M25), nenhum furo em cima · sinais de um lado, 220 V do outro", 10, anc="middle")
    d.nota(60, 760, ["Dissipação total ≈ 20 W: caixa IP65 sem ventilação, longe do sol direto (ou com cobertura).",
                     "Separe fisicamente 220 V (fileiras 1 e 3) dos sinais (fileira 2) e use canaletas separadas para os sinais.",
                     "Identifique todos os fios com anilhas iguais aos nomes dos bornes (X10:3, J5:A...).",
                     "Até 16 saídas (ex.: 7 setores + bomba, injetora, tanques, agitador, retrolavagem): UMA placa de relés,",
                     "caixa 500 × 400 × 200 mm; as saídas auxiliares são escolhidas na Configuração (padrão S25..S33)."], tam=11)
    d.salvar(os.path.join(SAIDA, "04_layout_quadro.svg"))


# =====================================================================================
def instalacao_cabecal():
    d = Desenho(1500, 960, "05 · Instalação no cabeçal (planta, sem escala)",
                "Onde fica cada parte: casa de bomba, cabeçal hidráulico, tanques, sensores de clima e aterramento")
    # casa de bomba
    d.ret(60, 100, 820, 500, w=2.4, rx=4, preench="#fafaf7")
    d.texto(72, 122, "CASA DE BOMBA / CABEÇAL (coberta)", 12, peso="bold")
    # quadros na parede
    d.ret(80, 140, 150, 80, preench="#f5e0d9", rx=3)
    d.texto(155, 175, "Quadro de força", 11, anc="middle", peso="bold")
    d.texto(155, 191, "da bomba (existente)", 10, anc="middle")
    d.ret(250, 140, 150, 80, preench="#e8f5e9", rx=3)
    d.texto(325, 175, "Quadro de", 11, anc="middle", peso="bold")
    d.texto(325, 191, "automação (novo)", 11, anc="middle", peso="bold")
    d.linha(230, 180, 250, 180, w=3, cor="#b26a00")
    d.texto(240, 236, "comando + 220 V + TC", 9, anc="middle", cor="#b26a00")
    # bomba
    d.circ(160, 330, 34, preench="#fff")
    d.texto(160, 335, "BOMBA", 10, anc="middle", peso="bold")
    d.linha(160, 220, 160, 296, w=3, cor="#b26a00")
    # tubulação principal
    yt = 330
    d.linha(194, yt, 840, yt, w=8, cor="#5b8fc9")
    d.texto(840, yt - 14, "→ linha principal", 10, anc="end", cor=AZUL)
    # ponto de injeção
    xi = 280
    d.circ(xi, yt, 8, preench="#b26a00", w=0)
    d.texto(xi - 14, yt + 26, "ponto de injeção", 10, anc="end", peso="bold")
    d.texto(xi - 14, yt + 40, "(antes do filtro)", 9, anc="end")
    # filtro
    d.ret(360, yt - 40, 90, 80, preench="#fff", rx=6)
    d.texto(405, yt - 4, "FILTRO", 10, anc="middle", peso="bold")
    d.texto(405, yt + 12, "disco/areia", 9, anc="middle")
    d.texto(405, yt + 56, "retrolavagem S33", 9, anc="middle", cor=AZUL)
    # transdutor
    xp = 500
    d.linha(xp, yt, xp, yt - 60, w=2)
    d.circ(xp, yt - 72, 12, preench="#fff")
    d.texto(xp, yt - 68, "P", 11, anc="middle", peso="bold")
    d.texto(xp + 18, yt - 84, "transdutor 4–20 mA", 10, peso="bold")
    d.texto(xp + 18, yt - 70, "+ manômetro, após o filtro", 9)
    d.texto(xp + 18, yt - 56, "(registro de 1/4\" para trocar)", 9)
    # painel de solenoides
    d.ret(600, yt + 50, 240, 90, preench="#eef7ee", rx=4)
    d.texto(720, yt + 78, "Painel de solenoides", 11, anc="middle", peso="bold")
    d.texto(720, yt + 94, "S1..S24 (comando hidráulico)", 9, anc="middle")
    d.texto(720, yt + 110, "microtubos → válvulas dos setores", 9, anc="middle")
    d.linha(720, yt + 50, 720, yt, w=1.5, tracejado=True)
    # tanques
    for i in range(3):
        tx = 110 + i * 110
        d.ret(tx, 450, 80, 90, rx=10, preench="#fff")
        d.texto(tx + 40, 480, f"Tanque {i + 1}", 10, anc="middle", peso="bold")
        d.texto(tx + 40, 496, f"agitador K{i + 3}", 9, anc="middle")
        d.texto(tx + 40, 510, f"válvula S{27 + i}", 9, anc="middle", cor=AZUL)
        d.linha(tx + 40, 450, tx + 40, 430, w=2)
    d.linha(150, 430, 370, 430, w=2)
    d.ret(390, 410, 90, 40, preench="#fff", rx=4)
    d.texto(435, 434, "injetora K2", 10, anc="middle")
    d.linha(370, 430, 390, 430, w=2)
    d.linha(480, 430, 520, 430, w=2, cor="#b26a00")
    d.linha(520, 430, 520, 400, w=2, cor="#b26a00")
    d.linha(520, 400, xi, 400, w=2, cor="#b26a00")
    d.linha(xi, 400, xi, yt + 8, w=2, cor="#b26a00")
    d.texto(430, 490, "linha de injeção com válvula de", 9, cor="#b26a00")
    d.texto(430, 503, "retenção + registro até o ponto", 9, cor="#b26a00")
    d.texto(260, 566, "Calda preparada pelo produtor; cada tanque com sua válvula de saída.", 9, anc="middle", cor=CINZA)

    # área externa
    d.ret(940, 100, 500, 500, w=1.2, rx=4, tracejado=True, cor=CINZA)
    d.texto(952, 122, "ÁREA EXTERNA (gramado, sem sombra)", 12, peso="bold")
    d.ret(1060, 200, 90, 90, rx=6, preench="#fff")
    for k in range(5):
        d.linha(1065, 210 + k * 16, 1145, 210 + k * 16, w=1)
    d.texto(1105, 310, "Abrigo de sensores", 11, anc="middle", peso="bold")
    d.texto(1105, 326, "temp./UR RS485 + DS18B20", 9, anc="middle")
    d.texto(1105, 340, "a 1,5–2 m do solo", 9, anc="middle")
    d.circ(1320, 240, 26, preench="#fff")
    d.texto(1320, 245, "☂", 16, anc="middle")
    d.texto(1320, 290, "Pluviômetro", 11, anc="middle", peso="bold")
    d.texto(1320, 306, "boca a 1,5 m, nivelado", 9, anc="middle")
    d.texto(1320, 320, "longe de obstáculos", 9, anc="middle")
    # eletroduto
    d.linha(400, 180, 940, 180, w=2, tracejado=True, cor="#b26a00")
    d.linha(940, 180, 1105, 180, w=2, tracejado=True, cor="#b26a00")
    d.linha(1105, 180, 1105, 200, w=2, tracejado=True, cor="#b26a00")
    d.linha(1105, 180, 1320, 180, w=2, tracejado=True, cor="#b26a00")
    d.linha(1320, 180, 1320, 214, w=2, tracejado=True, cor="#b26a00")
    d.texto(670, 172, "eletroduto enterrado (sinais) · 5 a 10 m", 10, anc="middle", cor="#b26a00")
    # aterramento
    d.terra(500, 140)
    d.linha(400, 140, 500, 140, w=1.6, cor=VERDE)
    d.texto(512, 150, "haste de terra ≤ 10 Ω", 10, cor=VERDE)
    d.terra(1210, 360)
    d.linha(1105, 350, 1210, 350, cor=VERDE)
    d.linha(1210, 350, 1210, 360, cor=VERDE)
    d.texto(1222, 372, "mastro do abrigo aterrado", 10, cor=VERDE)

    # regras de posicionamento
    d.ret(940, 420, 500, 180, rx=6, preench="#fffaf0", cor="#b26a00")
    d.texto(956, 444, "Regras de posicionamento", 11, peso="bold", cor="#b26a00")
    d.nota(956, 466, ["Abrigo: sobre grama, a ≥ 3 m de paredes, longe de telhado,",
                      "  asfalto, bomba e saídas de ar quente; porta virada ao sul.",
                      "Pluviômetro: distância de qualquer obstáculo ≥ 2× a altura",
                      "  dele; boca nivelada, limpar a cada mês.",
                      "Transdutor: depois do filtro e antes do painel de solenoides,",
                      "  na parte de cima do tubo, protegido de golpe de aríete.",
                      "Injeção: antes do filtro, com válvula de retenção na linha."], tam=10.5)
    d.nota(60, 640, ["Altura dos quadros: borda inferior a 1,0 m do piso, porta abrindo sem obstáculo, longe de respingo do cabeçal.",
                     "Quadro de automação ao lado do quadro da bomba: cabo de comando curto (até 3 m) e o TC dentro do quadro da bomba.",
                     "Todos os cabos que saem da casa de bomba passam por DPS de sinal no quadro de automação.",
                     "Fotografe a instalação pronta e anote, no cadastro, a saída de cada setor e o tempo de avanço medido."], tam=11)
    d.salvar(os.path.join(SAIDA, "05_instalacao_cabecal.svg"))


if __name__ == "__main__":
    os.makedirs(SAIDA, exist_ok=True)
    alimentacao()
    comando_bomba()
    ligacoes_campo()
    layout_quadro()
    instalacao_cabecal()
    print("ok")
