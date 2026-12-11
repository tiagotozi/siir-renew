"""Gera os esquemáticos KiCad das placas do controlador, a lista de materiais e o
relatório de ligações.

Uso (na raiz do repositório):
    python hardware/gerar_kicad.py

Saída:
    hardware/placa_cpu/placa_cpu.kicad_sch (+ .kicad_pro)
    hardware/placa_reles/placa_reles.kicad_sch (+ .kicad_pro)
    hardware/*/bom.csv e hardware/*/ligacoes.txt

Os esquemáticos usam símbolos retangulares simples, gerados aqui, com um rótulo
(nome de rede) em cada pino: componentes com o mesmo rótulo estão ligados. Os
footprints são os da biblioteca padrão do KiCad (conferidos no KiCad 10). A
pinagem do ESP32 é a mesma de src/placa.h.
"""
import csv
import os
import uuid as _uuid

AQUI = os.path.dirname(os.path.abspath(__file__))
G = 2.54  # grade

_contador = [0]


def uid():
    _contador[0] += 1
    return str(_uuid.uuid5(_uuid.NAMESPACE_URL, f"siir-renew/{_contador[0]}"))


def q(s):
    return '"' + str(s).replace("\\", "\\\\").replace('"', '\\"') + '"'


def fonte(just=None):
    j = f" (justify {just})" if just else ""
    return f"(effects (font (size 1.27 1.27)){j})"


def prop(nome, valor, x, y, oculto=False):
    h = " (hide yes)" if oculto else ""
    return f"(property {q(nome)} {q(valor)} (at {x:.2f} {y:.2f} 0){h} {fonte()})"


# =============================================================================== símbolos
class Simbolo:
    """Retângulo com pinos à esquerda e à direita, todos 'passive'."""

    def __init__(self, nome, esq, dir_, largura=15.24, prefixo="U", nomes_pinos=True):
        self.nome = nome
        self.esq = esq      # [(numero, nome)]
        self.dir = dir_
        self.l = largura
        self.prefixo = prefixo
        self.nomes = nomes_pinos
        n = max(len(esq), len(dir_), 1)
        self.n = n
        self.topo = ((n - 1) // 2) * G + (G if n % 2 == 0 else 0)

    def pinos(self):
        """[(numero, x, y, angulo, lado)] em coordenadas da biblioteca (Y para cima)."""
        out = []
        for i, (num, _) in enumerate(self.esq):
            out.append((num, -self.l / 2 - G, self.topo - i * G, 0, "E"))
        for i, (num, _) in enumerate(self.dir):
            out.append((num, self.l / 2 + G, self.topo - i * G, 180, "D"))
        return out

    def altura(self):
        return (self.n + 1) * G

    def sexpr(self):
        y1 = self.topo + G
        y2 = self.topo - self.n * G
        partes = [f'(symbol {q("siir:" + self.nome)} (pin_names (offset 0.762){"" if self.nomes else " (hide yes)"}) '
                  f'(exclude_from_sim no) (in_bom yes) (on_board yes)',
                  prop("Reference", self.prefixo, 0, y1 + 1.27),
                  prop("Value", self.nome, 0, y2 - 1.27),
                  prop("Footprint", "", 0, 0, True),
                  prop("Datasheet", "", 0, 0, True),
                  prop("Description", "", 0, 0, True),
                  f'(symbol {q(self.nome + "_0_1")} (rectangle (start {-self.l / 2:.2f} {y1:.2f}) (end {self.l / 2:.2f} {y2:.2f}) '
                  f'(stroke (width 0.254) (type default)) (fill (type background))))',
                  f'(symbol {q(self.nome + "_1_1")}']
        nomes = dict(self.esq + self.dir)
        for num, x, y, ang, _ in self.pinos():
            nm = nomes[num] if self.nomes else "~"
            partes.append(f'(pin passive line (at {x:.2f} {y:.2f} {ang}) (length {G}) '
                          f'(name {q(nm)} {fonte()}) (number {q(num)} {fonte()}))')
        partes.append("))")
        return " ".join(partes)


def dois(nome, prefixo, n1="1", n2="2"):
    return Simbolo(nome, [(n1, "~")], [(n2, "~")], largura=5.08, prefixo=prefixo, nomes_pinos=False)


SIMB = {
    "R": dois("R", "R"), "C": dois("C", "C"), "CP": Simbolo("CP", [("1", "+")], [("2", "-")], 5.08, "C"),
    "D": Simbolo("D", [("2", "A")], [("1", "K")], 5.08, "D"),          # KiCad: 1 = K, 2 = A
    "LED": Simbolo("LED", [("2", "A")], [("1", "K")], 5.08, "D"),
    "L": dois("L", "L"), "R1206": dois("R", "R"), "F": dois("PTC", "F"), "JP": dois("JUMPER", "JP"),
    "SW": dois("BOTAO", "SW"),
    "BAT": Simbolo("CR2032", [("1", "+")], [("2", "-")], 7.62, "BT"),
    "H": Simbolo("FURO", [("1", "~")], [], 5.08, "H", nomes_pinos=False),
    "BAT54S": Simbolo("BAT54S", [("3", "COM")], [("1", "A(GND)"), ("2", "K(3V3)")], 10.16, "D"),
    "SM712": Simbolo("SM712", [("1", "IO1"), ("2", "IO2")], [("3", "GND")], 10.16, "D"),
    "ESP32": Simbolo("ESP32-WROOM-32E",
                     [("2", "3V3"), ("3", "EN"), ("25", "IO0"), ("35", "TXD0"), ("34", "RXD0"), ("33", "IO21"),
                      ("36", "IO22"), ("27", "IO16"), ("28", "IO17"), ("26", "IO4"), ("16", "IO13"), ("12", "IO27"),
                      ("1", "GND"), ("15", "GND"), ("38", "GND"), ("39", "GND")],
                     [("6", "IO34"), ("7", "IO35"), ("8", "IO32"), ("9", "IO33"), ("10", "IO25"), ("11", "IO26"),
                      ("13", "IO14"), ("30", "IO18"), ("31", "IO19"), ("37", "IO23"), ("4", "SENSOR_VP"),
                      ("5", "SENSOR_VN"), ("14", "IO12"), ("23", "IO15"), ("24", "IO2"), ("29", "IO5"),
                      ("17", "NC"), ("18", "NC"), ("19", "NC"), ("20", "NC"), ("21", "NC"), ("22", "NC"),
                      ("32", "NC")], 25.4, "U"),
    "LM2596": Simbolo("LM2596S-5", [("1", "VIN"), ("5", "~ON/OFF"), ("3", "GND")], [("2", "OUT"), ("4", "FB")], 15.24, "U"),
    "AMS1117": Simbolo("AMS1117-3.3", [("3", "VI"), ("1", "GND")], [("2", "VO")], 15.24, "U"),
    "DS3231": Simbolo("DS3231SN", [("2", "VCC"), ("14", "VBAT"), ("15", "SDA"), ("16", "SCL")] +
                      [(str(n), "GND") for n in range(5, 14)],
                      [("1", "32KHZ"), ("3", "INT/SQW"), ("4", "~RST")], 15.24, "U"),
    "FRAM": Simbolo("MB85RC256V", [("8", "VDD"), ("5", "SDA"), ("6", "SCL")],
                    [("1", "A0"), ("2", "A1"), ("3", "A2"), ("7", "WP"), ("4", "VSS")], 15.24, "U"),
    "SP3485": Simbolo("SP3485", [("8", "VCC"), ("1", "RO"), ("2", "~RE"), ("3", "DE"), ("4", "DI")],
                      [("6", "A"), ("7", "B"), ("5", "GND")], 15.24, "U"),
    "PC817": Simbolo("PC817", [("1", "A"), ("2", "K")], [("4", "C"), ("3", "E")], 10.16, "U"),
    "MCP23017": Simbolo("MCP23017-SO", [("9", "VDD"), ("12", "SCK"), ("13", "SDA"), ("15", "A0"), ("16", "A1"),
                                        ("17", "A2"), ("18", "~RESET"), ("19", "INTB"), ("20", "INTA"),
                                        ("11", "NC"), ("14", "NC"), ("10", "VSS")],
                        [(str(21 + i), f"GPA{i}") for i in range(8)] + [(str(1 + i), f"GPB{i}") for i in range(8)],
                        20.32, "U"),
    "ULN2803": Simbolo("ULN2803A", [(str(i), f"I{i}") for i in range(1, 9)] + [("9", "GND")],
                       [(str(19 - i), f"O{i}") for i in range(1, 9)] + [("10", "COM")], 15.24, "U"),
    "RELE": Simbolo("SRD-24VDC-SL-C", [("5", "BOBINA+"), ("2", "BOBINA-")], [("1", "COM"), ("3", "NA"), ("4", "NF")],
                    15.24, "K"),
}


def conector(n, prefixo="J"):
    return Simbolo(f"CONN_{n}", [(str(i), str(i)) for i in range(1, n + 1)], [], 7.62, prefixo)


def conector2x(n):
    return Simbolo(f"CONN_2x{n}", [(str(2 * i - 1), str(2 * i - 1)) for i in range(1, n + 1)],
                   [(str(2 * i), str(2 * i)) for i in range(1, n + 1)], 10.16, "J")


# footprints (conferidos na biblioteca do KiCad 10)
FP = {
    "R": "Resistor_SMD:R_0805_2012Metric", "R1206": "Resistor_SMD:R_1206_3216Metric",
    "C": "Capacitor_SMD:C_0805_2012Metric", "CP8": "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm",
    "CP10": "Capacitor_THT:CP_Radial_D10.0mm_P5.00mm",
    "SMA": "Diode_SMD:D_SMA", "SMB": "Diode_SMD:D_SMB", "SOD123": "Diode_SMD:D_SOD-123",
    "LED": "LED_SMD:LED_0805_2012Metric", "SOT23": "Package_TO_SOT_SMD:SOT-23",
    "L": "Inductor_SMD:L_12x12mm_H8mm", "PTC1812": "Fuse:Fuse_1812_4532Metric",
    "PTC1206": "Fuse:Fuse_1206_3216Metric", "ESP32": "RF_Module:ESP32-WROOM-32E",
    "LM2596": "Package_TO_SOT_SMD:TO-263-5_TabPin3", "AMS1117": "Package_TO_SOT_SMD:SOT-223-3_TabPin2",
    "SOIC8": "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", "SOIC16W": "Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm",
    "SOIC28W": "Package_SO:SOIC-28W_7.5x17.9mm_P1.27mm", "SOIC18W": "Package_SO:SOIC-18W_7.5x11.6mm_P1.27mm",
    "DIP4": "Package_DIP:DIP-4_W7.62mm", "BAT": "Battery:BatteryHolder_Keystone_3034_1x20mm",
    "BORNE2": "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal",
    "BORNE3": "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-3-5.08_1x03_P5.08mm_Horizontal",
    "BORNE4": "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-4-5.08_1x04_P5.08mm_Horizontal",
    "PIN6": "Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical",
    "IDC12": "Connector_IDC:IDC-Header_2x06_P2.54mm_Vertical",
    "XH6": "Connector_JST:JST_XH_B6B-XH-A_1x06_P2.50mm_Vertical",
    "SW": "Button_Switch_THT:SW_PUSH_6mm", "SJ": "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
    "RELE": "Relay_THT:Relay_SPDT_SANYOU_SRD_Series_Form_C", "FURO": "MountingHole:MountingHole_3.2mm_M3_Pad",
}


# =============================================================================== projeto
class Placa:
    def __init__(self, nome, titulo, papel="A1"):
        self.nome = nome
        self.titulo = titulo
        self.papel = papel
        self.partes = []     # (ref, simbolo, valor, footprint, ligacoes{pino: rede}, descricao, bloco)
        self.blocos = []

    def bloco(self, nome):
        self.blocos.append(nome)
        self._bloco = nome

    def add(self, ref, simb, valor, fp, ligacoes, desc=""):
        if isinstance(simb, str):
            simb = SIMB[simb]
        self.partes.append(dict(ref=ref, simb=simb, valor=valor, fp=FP.get(fp, fp), lig=ligacoes, desc=desc,
                                bloco=self._bloco))

    # --------------------------------------------------------------- conferência
    def redes(self):
        r = {}
        for p in self.partes:
            for pino, rede in p["lig"].items():
                if rede is None:
                    continue
                r.setdefault(rede, []).append(f'{p["ref"]}.{pino}')
        return r

    def conferir(self):
        erros = []
        for p in self.partes:
            todos = [num for num, *_ in p["simb"].pinos()]
            faltam = [n for n in todos if n not in p["lig"]]
            sobram = [n for n in p["lig"] if n not in todos]
            if faltam:
                erros.append(f'{p["ref"]}: pinos sem ligação definida {faltam}')
            if sobram:
                erros.append(f'{p["ref"]}: pinos inexistentes {sobram}')
        refs = [p["ref"] for p in self.partes]
        for r in set(refs):
            if refs.count(r) > 1:
                erros.append(f"referência repetida {r}")
        sozinhas = {k: v for k, v in self.redes().items() if len(v) < 2}
        return erros, sozinhas

    # --------------------------------------------------------------- saída
    def gerar(self, pasta):
        os.makedirs(pasta, exist_ok=True)
        raiz = uid()
        itens = []
        # posicionamento: um bloco por coluna, partes empilhadas
        col_larg = 110.0
        x0, y0 = 40.0, 50.0
        colunas = {}
        for b in self.blocos:
            colunas[b] = [x0 + len(colunas) * col_larg, y0]
        for p in self.partes:
            s = p["simb"]
            cx, cy = colunas[p["bloco"]]
            # se a coluna passar do fim da folha, abre uma coluna nova para o bloco
            limite = {"A0": 790.0, "A1": 540.0, "A2": 380.0}.get(self.papel, 380.0)
            if cy + s.altura() + 12 > limite:
                novo = f'{p["bloco"]}#{len(colunas)}'
                colunas[novo] = [x0 + len(colunas) * col_larg, y0]
                p["bloco"] = novo
                self.blocos.append(novo)
                cx, cy = colunas[novo]
            X = round((cx + 30) / G) * G
            Y = round((cy + s.topo + G * 2) / G) * G
            colunas[p["bloco"]][1] = cy + s.altura() + 14
            p["pos"] = (X, Y)

        # títulos dos blocos
        vistos = set()
        for b in self.blocos:
            base = b.split("#")[0]
            if base in vistos:
                continue
            vistos.add(base)
            x, _ = colunas[b]
            itens.append(f'(text {q(base)} (exclude_from_sim no) (at {x:.2f} {y0 - 8:.2f} 0) '
                         f'(effects (font (size 2.54 2.54) (bold yes)) (justify left bottom)) (uuid {q(uid())}))')

        for p in self.partes:
            s = p["simb"]
            X, Y = p["pos"]
            props = [
                prop("Reference", p["ref"], X, Y - s.topo - G * 1.5),
                prop("Value", p["valor"], X, Y - s.topo + (s.n + 1.5) * G),
                prop("Footprint", p["fp"], X, Y, True),
                prop("Datasheet", "", X, Y, True),
                prop("Description", p["desc"], X, Y, True),
            ]
            pinos = " ".join(f'(pin {q(num)} (uuid {q(uid())}))' for num, *_ in s.pinos())
            itens.append(f'(symbol (lib_id {q("siir:" + s.nome)}) (at {X:.2f} {Y:.2f} 0) (unit 1) '
                         f'(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) (uuid {q(uid())}) '
                         + " ".join(props) + " " + pinos +
                         f' (instances (project {q(self.nome)} (path {q("/" + raiz)} (reference {q(p["ref"])}) (unit 1)))))')
            # rótulos nos pinos (Y da biblioteca é invertido no esquemático)
            for num, px, py, _, lado in s.pinos():
                x, y = X + px, Y - py
                rede = p["lig"].get(num)
                if rede is None:
                    itens.append(f'(no_connect (at {x:.2f} {y:.2f}) (uuid {q(uid())}))')
                    continue
                if lado == "E":
                    itens.append(f'(label {q(rede)} (at {x:.2f} {y:.2f} 180) {fonte(just="right bottom")} (uuid {q(uid())}))')
                else:
                    itens.append(f'(label {q(rede)} (at {x:.2f} {y:.2f} 0) {fonte(just="left bottom")} (uuid {q(uid())}))')

        simbolos = {p["simb"].nome: p["simb"] for p in self.partes}
        sch = [f'(kicad_sch (version 20250610) (generator "eeschema") (generator_version "10.0") (uuid {q(raiz)}) '
               f'(paper {q(self.papel)})',
               f'(title_block (title {q(self.titulo)}) (date "2026-12-11") (rev "v1") '
               f'(company "siir-renew") (comment 1 "Gerado por hardware/gerar_kicad.py") '
               f'(comment 2 "Rotulos iguais = mesma rede. Footprints da biblioteca padrao do KiCad."))',
               "(lib_symbols " + " ".join(s.sexpr() for s in simbolos.values()) + ")"]
        sch.extend(itens)
        sch.append('(sheet_instances (path "/" (page "1")))')
        sch.append(")")
        with open(os.path.join(pasta, self.nome + ".kicad_sch"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(sch))
        with open(os.path.join(pasta, self.nome + ".kicad_pro"), "w", encoding="utf-8", newline="\n") as f:
            f.write('{\n  "meta": {\n    "filename": "%s.kicad_pro",\n    "version": 1\n  },\n'
                    '  "sheets": [\n    [\n      "%s",\n      "Root"\n    ]\n  ]\n}\n' % (self.nome, raiz))

        # lista de materiais agrupada
        grupos = {}
        for p in self.partes:
            if p["simb"].nome == "FURO":
                continue
            k = (p["valor"], p["fp"], p["desc"])
            grupos.setdefault(k, []).append(p["ref"])
        with open(os.path.join(pasta, "bom.csv"), "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f, delimiter=";")
            w.writerow(["Qtd", "Referencias", "Valor", "Footprint", "Descricao"])
            for (valor, fp, desc), refs in sorted(grupos.items(), key=lambda kv: kv[1][0]):
                w.writerow([len(refs), " ".join(sorted(refs, key=lambda r: (r.rstrip("0123456789"), int("0" + "".join(c for c in r if c.isdigit()))))), valor, fp, desc])
        # ligações por rede
        with open(os.path.join(pasta, "ligacoes.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.write(f"Ligacoes da {self.titulo} (rede: componente.pino)\n\n")
            for rede, pts in sorted(self.redes().items()):
                f.write(f"{rede:22s} {' '.join(pts)}\n")


# =============================================================================== placa CPU
def placa_cpu():
    P = Placa("placa_cpu", "Controlador de irrigacao - placa CPU (ESP32)")
    GND, V3, V5, V24 = "GND", "+3V3", "+5V", "+24V"

    P.bloco("ALIMENTACAO 24V -> 5V -> 3V3")
    P.add("J1", conector(2), "24 Vcc", "BORNE2", {"1": "+24V_IN", "2": GND}, "Borne 5,08 mm: entrada 24 Vcc")
    P.add("F1", "F", "PTC 1,5A 33V", "PTC1812", {"1": "+24V_IN", "2": "+24V_F"}, "Fusivel rearmavel 1812, 33 V")
    P.add("D1", "D", "SS54", "SMA", {"2": "+24V_F", "1": V24}, "Schottky 5 A 40 V: protecao contra inversao")
    P.add("D2", "D", "SMBJ30A", "SMB", {"1": V24, "2": GND}, "TVS 30 V unidirecional")
    P.add("C1", "CP", "100uF 50V", "CP8", {"1": V24, "2": GND}, "Eletrolitico 105 C")
    P.add("U1", "LM2596", "LM2596S-5.0", "LM2596", {"1": V24, "5": GND, "3": GND, "2": "SW_5V", "4": V5},
          "Regulador chaveado 5 V 3 A")
    P.add("D3", "D", "SS54", "SMA", {"2": GND, "1": "SW_5V"}, "Diodo de roda livre do LM2596")
    P.add("L1", "L", "33uH 3A", "L", {"1": "SW_5V", "2": V5}, "Indutor de potencia 12x12 mm")
    P.add("C2", "CP", "220uF 16V", "CP8", {"1": V5, "2": GND}, "Eletrolitico low-ESR")
    P.add("U2", "AMS1117", "AMS1117-3.3", "AMS1117", {"3": V5, "1": GND, "2": V3}, "Regulador linear 3,3 V 1 A")
    P.add("C3", "C", "10uF", "C", {"1": V5, "2": GND}, "")
    P.add("C4", "C", "22uF", "C", {"1": V3, "2": GND}, "")
    P.add("R1", "R", "2k2", "R", {"1": V3, "2": "LED_PWR_A"}, "")
    P.add("D4", "LED", "verde", "LED", {"2": "LED_PWR_A", "1": GND}, "LED de alimentacao")
    P.add("F2", "F", "PTC 200mA", "PTC1206", {"1": V24, "2": "+24V_SENS"}, "Alimentacao do sensor RS485")
    P.add("F3", "F", "PTC 50mA", "PTC1206", {"1": V24, "2": "+24V_LOOP"}, "Alimentacao do laco 4-20 mA")
    P.add("F4", "F", "PTC 100mA", "PTC1206", {"1": V24, "2": "+24V_DI"}, "Alimentacao das entradas digitais")
    P.add("F5", "F", "PTC 750mA", "PTC1812", {"1": V24, "2": "+24V_REL"}, "Bobinas das placas de reles")

    P.bloco("ESP32")
    P.add("U3", "ESP32", "ESP32-WROOM-32E", "ESP32", {
        "2": V3, "3": "EN", "25": "BOOT", "35": "U0TXD", "34": "U0RXD", "33": "SDA", "36": "SCL",
        "27": "RS485_RO", "28": "RS485_DI", "26": "RS485_DE", "16": "ONEWIRE", "12": "IN_CHUVA",
        "1": GND, "15": GND, "38": GND, "39": GND,
        "6": "PRESSAO_ADC", "7": "CORRENTE_ADC", "8": "IN_CONT", "9": "IN_EMERG", "10": "BTN_PARAR",
        "11": "BTN_PULAR", "13": "BTN_TELA", "30": "LED_VERDE", "31": "LED_AZUL", "37": "LED_VERM",
        "4": None, "5": None, "14": None, "23": None, "24": None, "29": None,
        "17": None, "18": None, "19": None, "20": None, "21": None, "22": None, "32": None},
        "Modulo ESP32 4 MB (pinos iguais a src/placa.h)")
    P.add("C5", "C", "10uF", "C", {"1": V3, "2": GND}, "Junto ao pino 3V3 do modulo")
    P.add("C6", "C", "100nF", "C", {"1": V3, "2": GND}, "Junto ao pino 3V3 do modulo")
    P.add("R2", "R", "10k", "R", {"1": V3, "2": "EN"}, "")
    P.add("C7", "C", "1uF", "C", {"1": "EN", "2": GND}, "Atraso do EN")
    P.add("SW1", "SW", "RESET", "SW", {"1": "EN", "2": GND}, "Tatil 6 mm")
    P.add("R3", "R", "10k", "R", {"1": V3, "2": "BOOT"}, "")
    P.add("SW2", "SW", "BOOT", "SW", {"1": "BOOT", "2": GND}, "Tatil 6 mm (segurar ao gravar pela serial)")
    P.add("J2", conector(6), "PROG", "PIN6", {"1": GND, "2": V3, "3": "U0TXD", "4": "U0RXD", "5": "EN", "6": "BOOT"},
          "Gravacao: adaptador USB-serial 3,3 V (1 GND, 2 3V3, 3 TX do ESP, 4 RX do ESP, 5 EN, 6 IO0)")

    P.bloco("I2C: RELOGIO E FRAM")
    P.add("R4", "R", "4k7", "R", {"1": V3, "2": "SDA"}, "Pull-up I2C")
    P.add("R5", "R", "4k7", "R", {"1": V3, "2": "SCL"}, "Pull-up I2C")
    P.add("U4", "DS3231", "DS3231SN", "SOIC16W", dict({"2": V3, "14": "VBAT", "15": "SDA", "16": "SCL",
                                                      "1": None, "3": None, "4": None},
                                                     **{str(n): GND for n in range(5, 14)}),
          "RTC com cristal interno, endereco 0x68")
    P.add("C8", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("BT1", "BAT", "CR2032", "BAT", {"1": "VBAT", "2": GND}, "Suporte Keystone 3034")
    P.add("U5", "FRAM", "MB85RC256V", "SOIC8", {"8": V3, "5": "SDA", "6": "SCL", "1": GND, "2": GND, "3": GND,
                                                 "7": GND, "4": GND}, "FRAM 32 KB I2C, endereco 0x50")
    P.add("C9", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("J10", conector(6), "PLACAS DE RELES", "XH6",
          {"1": "+24V_REL", "2": GND, "3": V3, "4": "SDA", "5": "SCL", "6": GND},
          "JST-XH 6 vias para as placas de reles (em cascata)")

    P.bloco("RS485 (SENSOR DE CLIMA)")
    P.add("U6", "SP3485", "SP3485EN", "SOIC8", {"8": V3, "1": "RS485_RO", "2": "RS485_DE", "3": "RS485_DE",
                                                 "4": "RS485_DI", "6": "RS485_A", "7": "RS485_B", "5": GND},
          "Transceptor RS485 3,3 V (ou MAX3485)")
    P.add("C10", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("R6", "R", "680", "R", {"1": V3, "2": "RS485_A"}, "Polarizacao do barramento")
    P.add("R7", "R", "680", "R", {"1": "RS485_B", "2": GND}, "Polarizacao do barramento")
    P.add("R8", "R", "120", "R", {"1": "RS485_A", "2": "RS485_TERM"}, "Terminacao")
    P.add("JP1", "JP", "TERMINACAO", "SJ", {"1": "RS485_TERM", "2": "RS485_B"}, "Fechar = terminacao 120 ohm ligada")
    P.add("D5", "SM712", "SM712", "SOT23", {"1": "RS485_A", "2": "RS485_B", "3": GND}, "Protecao RS485")
    P.add("J5", conector(4), "RS485", "BORNE4", {"1": "+24V_SENS", "2": GND, "3": "RS485_A", "4": "RS485_B"},
          "Sensor de temperatura e UR (+24, 0V, A, B)")

    P.bloco("ANALOGICAS: PRESSAO E CORRENTE")
    P.add("J3", conector(2), "PRESSAO 4-20mA", "BORNE2", {"1": "+24V_LOOP", "2": "AI_LOOP"}, "Transdutor 2 fios")
    P.add("R9", "R1206", "150 0,1%", "R1206", {"1": "AI_LOOP", "2": GND}, "Shunt 4-20 mA -> 0,6-3,0 V")
    P.add("D6", "D", "SMAJ30A", "SMA", {"1": "AI_LOOP", "2": GND}, "TVS")
    P.add("R10", "R", "1k", "R", {"1": "AI_LOOP", "2": "PRESSAO_ADC"}, "")
    P.add("C11", "C", "100nF", "C", {"1": "PRESSAO_ADC", "2": GND}, "")
    P.add("D7", "BAT54S", "BAT54S", "SOT23", {"3": "PRESSAO_ADC", "1": GND, "2": V3}, "Grampeamento do ADC")
    P.add("J4", conector(2), "TC SCT-013", "BORNE2", {"1": "TC_A", "2": "TC_BIAS"}, "Transformador de corrente")
    P.add("R11", "R", "10k", "R", {"1": V3, "2": "TC_BIAS"}, "Polarizacao 1,65 V")
    P.add("R12", "R", "10k", "R", {"1": "TC_BIAS", "2": GND}, "Polarizacao 1,65 V")
    P.add("C12", "C", "10uF", "C", {"1": "TC_BIAS", "2": GND}, "")
    P.add("R13", "R1206", "22 (NAO MONTAR)", "R1206", {"1": "TC_A", "2": "TC_BIAS"},
          "Resistor de carga: so para TC de saida em corrente (ex.: SCT-013-100)")
    P.add("R14", "R", "1k", "R", {"1": "TC_A", "2": "CORRENTE_ADC"}, "")
    P.add("C13", "C", "10nF", "C", {"1": "CORRENTE_ADC", "2": GND}, "")
    P.add("D8", "BAT54S", "BAT54S", "SOT23", {"3": "CORRENTE_ADC", "1": GND, "2": V3}, "Grampeamento do ADC")

    P.bloco("1-WIRE E ENTRADAS OPTOACOPLADAS")
    P.add("J6", conector(3), "DS18B20", "BORNE3", {"1": V3, "2": "ONEWIRE", "3": GND}, "Temperatura reserva")
    P.add("R15", "R", "4k7", "R", {"1": V3, "2": "ONEWIRE"}, "Pull-up 1-Wire")
    P.add("D9", "BAT54S", "BAT54S", "SOT23", {"3": "ONEWIRE", "1": GND, "2": V3}, "Protecao 1-Wire")
    P.add("J7", conector(2), "PLUVIOMETRO", "BORNE2", {"1": "+24V_DI", "2": "DI_CHUVA"}, "Contato seco da bascula")
    P.add("J8", conector(3), "ENTRADAS", "BORNE3", {"1": "+24V_DI", "2": "DI_CONT", "3": "DI_EMERG"},
          "Retorno do contator (NA) e emergencia (NF)")
    n = 16
    for i, (di, entrada) in enumerate([("DI_CHUVA", "IN_CHUVA"), ("DI_CONT", "IN_CONT"), ("DI_EMERG", "IN_EMERG")]):
        a = f"OPT{i + 1}_A"
        P.add(f"R{n}", "R1206", "4k7", "R1206", {"1": di, "2": a}, "Limita ~5 mA no LED do opto")
        P.add(f"D{10 + i}", "D", "1N4148W", "SOD123", {"1": a, "2": GND}, "Protecao reversa do LED")
        P.add(f"D{13 + i}", "D", "SMAJ30A", "SMA", {"1": di, "2": GND}, "TVS da entrada")
        P.add(f"U{7 + i}", "PC817", "PC817", "DIP4", {"1": a, "2": GND, "4": entrada, "3": GND}, "Optoacoplador")
        P.add(f"R{n + 1}", "R", "10k", "R", {"1": V3, "2": entrada}, "Pull-up")
        P.add(f"C{14 + i}", "C", "100nF", "C", {"1": entrada, "2": GND}, "Filtro")
        n += 2

    P.bloco("PAINEL FRONTAL")
    P.add("J9", conector2x(6), "PAINEL", "IDC12", {
        "1": V3, "2": GND, "3": "SDA", "4": "SCL", "5": "BTN_PARAR", "6": "BTN_PULAR", "7": "BTN_TELA",
        "8": "LED_VERDE_A", "9": "LED_AZUL_A", "10": "LED_VERM_A", "11": GND, "12": GND},
        "Flat para a porta: OLED I2C (3V3, GND, SDA, SCL), 3 botoes para o GND, 3 LEDs (anodo no J9, catodo no GND)")
    for i, (led, saida) in enumerate([("LED_VERDE", "LED_VERDE_A"), ("LED_AZUL", "LED_AZUL_A"), ("LED_VERM", "LED_VERM_A")]):
        P.add(f"R{22 + i}", "R", "220", "R", {"1": led, "2": saida}, "Resistor do LED do painel (LED do GPIO para GND)")
    for i, b in enumerate(["BTN_PARAR", "BTN_PULAR", "BTN_TELA"]):
        P.add(f"C{17 + i}", "C", "100nF", "C", {"1": b, "2": GND}, "Filtro do botao")
    for i in range(4):
        P.add(f"H{i + 1}", "H", "M3", "FURO", {"1": None}, "Furo de fixacao")
    return P


# =============================================================================== placa de relés
def placa_reles():
    P = Placa("placa_reles", "Controlador de irrigacao - placa de 16 reles (I2C)", papel="A0")
    GND, V3, V24 = "GND", "+3V3", "+24V"
    P.bloco("ENTRADA E EXPANSOR I2C")
    P.add("J1", conector(6), "ENTRADA", "XH6", {"1": V24, "2": GND, "3": V3, "4": "SDA", "5": "SCL", "6": GND},
          "JST-XH 6 vias da placa CPU (ou da placa anterior)")
    P.add("J2", conector(6), "SAIDA", "XH6", {"1": V24, "2": GND, "3": V3, "4": "SDA", "5": "SCL", "6": GND},
          "JST-XH 6 vias para a proxima placa")
    P.add("C1", "CP", "100uF 50V", "CP8", {"1": V24, "2": GND}, "")
    P.add("D1", "D", "SMBJ30A", "SMB", {"1": V24, "2": GND}, "TVS 30 V")
    P.add("C2", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("U1", "MCP23017", "MCP23017-E/SO", "SOIC28W", dict(
        {"9": V3, "10": GND, "12": "SCL", "13": "SDA", "15": "A0", "16": "A1", "17": "A2", "18": "RESET",
         "19": None, "20": None, "11": None, "14": None},
        **{str(21 + i): f"GPA{i}" for i in range(8)}, **{str(1 + i): f"GPB{i}" for i in range(8)}),
        "Expansor I2C 16 bits. Placa 1 = 0x20 (jumpers abertos), placa 2 = 0x21 (JP1), placa 3 = 0x22 (JP2)")
    P.add("R1", "R", "10k", "R", {"1": V3, "2": "RESET"}, "")
    for i, a in enumerate(["A0", "A1", "A2"]):
        P.add(f"R{2 + i}", "R", "10k", "R", {"1": a, "2": GND}, f"{a} em 0 por padrao")
        P.add(f"JP{1 + i}", "JP", f"END {a}", "SJ", {"1": a, "2": V3}, f"Fechar = {a} em 1")

    P.bloco("ACIONAMENTO (ULN2803)")
    P.add("U2", "ULN2803", "ULN2803A", "SOIC18W",
          dict({str(i): f"GPA{i - 1}" for i in range(1, 9)}, **{"9": GND, "10": V24},
               **{str(19 - i): f"BOB{i}" for i in range(1, 9)}), "Driver das bobinas S1..S8 (com diodos internos)")
    P.add("U3", "ULN2803", "ULN2803A", "SOIC18W",
          dict({str(i): f"GPB{i - 1}" for i in range(1, 9)}, **{"9": GND, "10": V24},
               **{str(19 - i): f"BOB{i + 8}" for i in range(1, 9)}), "Driver das bobinas S9..S16")
    for k in range(1, 17):
        P.add(f"R{4 + k}", "R1206", "4k7", "R1206", {"1": V24, "2": f"LEDR{k}"}, "LED indicador do rele")
        P.add(f"D{1 + k}", "LED", "vermelho", "LED", {"2": f"LEDR{k}", "1": f"BOB{k}"}, f"Indica saida {k} ligada")

    for parte, faixa in [("RELES S1..S8", range(1, 9)), ("RELES S9..S16", range(9, 17))]:
        P.bloco(parte)
        for k in faixa:
            P.add(f"K{k}", "RELE", "SRD-24VDC-SL-C", "RELE",
                  {"5": V24, "2": f"BOB{k}", "1": f"COM{k}", "3": f"NA{k}", "4": None},
                  "Rele 24 V, contato 10 A 250 Vca")
            P.add(f"J{2 + k}", conector(2), f"SAIDA {k}", "BORNE2", {"1": f"COM{k}", "2": f"NA{k}"},
                  "Borne 5,08 mm: COM e NA")
    P.bloco("FIXACAO")
    for i in range(4):
        P.add(f"H{i + 1}", "H", "M3", "FURO", {"1": None}, "Furo de fixacao")
    return P


def main():
    for P, pasta in [(placa_cpu(), "placa_cpu"), (placa_reles(), "placa_reles")]:
        erros, sozinhas = P.conferir()
        for e in erros:
            print("ERRO", P.nome, e)
        if sozinhas:
            print("Redes com uma ligacao so em", P.nome, ":", sozinhas)
        P.gerar(os.path.join(AQUI, pasta))
        print(P.nome, ":", len(P.partes), "componentes,", len(P.redes()), "redes")


if __name__ == "__main__":
    main()
