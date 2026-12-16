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

# Identificadores estáveis: contados por placa, para uma peça nova na CPU não trocar todos os
# identificadores do esquemático da placa de relés.
_contador = {"placa": "", "n": 0}


def uid():
    _contador["n"] += 1
    return str(_uuid.uuid5(_uuid.NAMESPACE_URL, f"siir-renew/{_contador['placa']}/{_contador['n']}"))


def q(s):
    return '"' + str(s).replace("\\", "\\\\").replace('"', '\\"') + '"'


def fonte(just=None):
    j = f" (justify {just})" if just else ""
    return f"(effects (font (size 1.27 1.27)){j})"


def prop(nome, valor, x, y, oculto=False):
    h = " (hide yes)" if oculto else ""
    return f"(property {q(nome)} {q(valor)} (at {x:.2f} {y:.2f} 0){h} {fonte()})"


# =============================================================================== símbolos
# footprints que a biblioteca do KiCad já marca "fora da lista de materiais"
SEM_BOM = ("MountingHole:", "Jumper:SolderJumper", "TestPoint:", "Fiducial:")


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
    "HNP": Simbolo("FURO_NP", [], [], 5.08, "H", nomes_pinos=False),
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
    "ESP32UE": None,  # preenchido abaixo (mesma pinagem do 32E)
    "TPS3823": Simbolo("TPS3823-33", [("5", "VDD"), ("3", "~MR"), ("4", "WDI")], [("1", "~RESET"), ("2", "GND")],
                       15.24, "U"),
    "PNP_SOT223": Simbolo("BCP53", [("1", "B")], [("3", "E"), ("2", "C")], 10.16, "Q"),
    "PNP_SOT23": Simbolo("BC857", [("1", "B")], [("2", "E"), ("3", "C")], 10.16, "Q"),
    "NMOS": Simbolo("NMOS", [("1", "G")], [("3", "D"), ("2", "S")], 10.16, "Q"),
    "PMOS": Simbolo("PMOS", [("1", "G")], [("3", "D"), ("2", "S")], 10.16, "Q"),
    "SRV05": Simbolo("SRV05-4", [("1", "IO1"), ("3", "IO2"), ("4", "IO3"), ("6", "IO4")],
                     [("5", "VCC"), ("2", "GND")], 12.7, "U"),
    "TP": Simbolo("PONTO_TESTE", [("1", "~")], [], 5.08, "TP", nomes_pinos=False),
    "USBC": Simbolo("USB_C_USB2", [("A4", "VBUS"), ("A9", "VBUS"), ("B4", "VBUS"), ("B9", "VBUS"),
                                   ("A6", "D+"), ("B6", "D+"), ("A7", "D-"), ("B7", "D-"),
                                   ("A5", "CC1"), ("B5", "CC2"), ("A8", "SBU1"), ("B8", "SBU2")],
                    [("A1", "GND"), ("A12", "GND"), ("B1", "GND"), ("B12", "GND"), ("SH", "BLINDAGEM")],
                    15.24, "J"),
    "CH340C": Simbolo("CH340C", [("16", "VCC"), ("4", "V3"), ("5", "UD+"), ("6", "UD-"), ("1", "GND")],
                      [("2", "TXD"), ("3", "RXD"), ("13", "~DTR"), ("14", "~RTS"), ("9", "~CTS"), ("10", "~DSR"),
                       ("11", "~RI"), ("12", "~DCD"), ("15", "R232"), ("7", "NC"), ("8", "NC")], 15.24, "U"),
    "USBLC6": Simbolo("USBLC6-2SC6", [("1", "IO1"), ("6", "IO1"), ("3", "IO2"), ("4", "IO2")],
                      [("5", "VBUS"), ("2", "GND")], 12.7, "U"),
    "NPN": Simbolo("NPN", [("1", "B")], [("3", "C"), ("2", "E")], 10.16, "Q"),
    "FID": Simbolo("FIDUCIAL", [], [], 5.08, "FID", nomes_pinos=False),
    "DCDC": Simbolo("B2424S-1WR3", [("2", "+VIN"), ("1", "-VIN")], [("4", "+VO"), ("3", "0V")], 15.24, "PS"),
    "MOV": dois("MOV", "RV"),
    "RELE": Simbolo("SRD-24VDC-SL-C", [("5", "BOBINA+"), ("2", "BOBINA-")], [("1", "COM"), ("3", "NA"), ("4", "NF")],
                    15.24, "K"),
}


SIMB["ESP32UE"] = Simbolo("ESP32-WROOM-32UE", SIMB["ESP32"].esq, SIMB["ESP32"].dir, 25.4, "U")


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
    "FURO_NP": "MountingHole:MountingHole_3.2mm_M3",
    "ESP32UE": "RF_Module:ESP32-WROOM-32UE", "SOT23_5": "Package_TO_SOT_SMD:SOT-23-5",
    "SOT223": "Package_TO_SOT_SMD:SOT-223-3_TabPin2", "C1206": "Capacitor_SMD:C_1206_3216Metric",
    "DCDC": "Converter_DCDC:Converter_DCDC_Murata_MEE1SxxxxSC_THT",
    "XH8": "Connector_JST:JST_XH_B8B-XH-A_1x08_P2.50mm_Vertical",
    "XH4": "Connector_JST:JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical", "MOV": "Varistor:RV_Disc_D7mm_W4.2mm_P5mm",
    "SMC": "Diode_SMD:D_SMC", "SOT23_6": "Package_TO_SOT_SMD:SOT-23-6",
    "USBC": "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12", "SOIC16N": "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm",
    "TP": "TestPoint:TestPoint_Pad_D1.5mm", "FID": "Fiducial:Fiducial_1mm_Mask2mm",
}
# Bornes plugáveis Phoenix MSTBA 5,08 mm (plugue MSTB 2,5/N-ST-5,08): a placa sai sem soltar fios.
for _n in range(2, 13):
    FP[f"PLUG{_n}"] = f"Connector_Phoenix_MSTB:PhoenixContact_MSTBA_2,5_{_n}-G-5,08_1x{_n:02d}_P5.08mm_Horizontal"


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
                                bloco=self._bloco, dnp="NAO MONTAR" in valor))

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
        _contador["placa"], _contador["n"] = os.path.basename(os.path.normpath(pasta)), 0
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
            no_bom = "no" if p["fp"].startswith(SEM_BOM) else "yes"
            itens.append(f'(symbol (lib_id {q("siir:" + s.nome)}) (at {X:.2f} {Y:.2f} 0) (unit 1) '
                         f'(exclude_from_sim no) (in_bom {no_bom}) (on_board yes) (dnp {"yes" if p["dnp"] else "no"}) (uuid {q(uid())}) '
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
        # biblioteca "siir" do projeto: os mesmos símbolos embutidos no esquemático (o ERC confere)
        with open(os.path.join(pasta, "siir.kicad_sym"), "w", encoding="utf-8", newline="\n") as f:
            f.write('(kicad_symbol_lib (version 20241209) (generator "siir_gerar_kicad") (generator_version "10.0")\n')
            for s in simbolos.values():
                f.write("  " + s.sexpr().replace(q("siir:" + s.nome), q(s.nome), 1) + "\n")
            f.write(")\n")
        with open(os.path.join(pasta, "sym-lib-table"), "w", encoding="utf-8", newline="\n") as f:
            f.write('(sym_lib_table\n  (version 7)\n  (lib (name "siir")(type "KiCad")(uri "${KIPRJMOD}/siir.kicad_sym")'
                    '(options "")(descr "Simbolos gerados por hardware/gerar_kicad.py"))\n)\n')
        # projeto: mantém o que o gerar_pcb.py gravou (classes de rede, regras) e atualiza a folha
        caminho_pro = os.path.join(pasta, self.nome + ".kicad_pro")
        pro = {}
        if os.path.exists(caminho_pro):
            import json
            try:
                pro = json.load(open(caminho_pro, encoding="utf-8"))
            except ValueError:
                pro = {}
        pro["meta"] = {"filename": self.nome + ".kicad_pro", "version": 1}
        pro["sheets"] = [[raiz, "Root"]]
        with open(caminho_pro, "w", encoding="utf-8", newline="\n") as f:
            import json
            json.dump(pro, f, indent=2, ensure_ascii=False)
            f.write("\n")

        # lista de materiais para compra: uma linha por peça (valor + footprint), com todas as
        # referências; a descrição é a da primeira referência e as demais funções vão juntas
        def chave_ref(r):
            return (r.rstrip("0123456789"), int("0" + "".join(c for c in r if c.isdigit())))
        grupos = {}
        for p in sorted(self.partes, key=lambda p: chave_ref(p["ref"])):
            if p["fp"].startswith(SEM_BOM):
                continue
            g = grupos.setdefault((p["valor"], p["fp"]), {"refs": [], "desc": []})
            g["refs"].append(p["ref"])
            if p["desc"] and p["desc"] not in g["desc"]:
                g["desc"].append(p["desc"])
        with open(os.path.join(pasta, "bom.csv"), "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f, delimiter=";")
            w.writerow(["Qtd", "Referencias", "Valor", "Footprint", "Descricao"])
            for (valor, fp), g in sorted(grupos.items(), key=lambda kv: chave_ref(kv[1]["refs"][0])):
                w.writerow([len(g["refs"]), " ".join(g["refs"]), valor, fp, " | ".join(g["desc"])])
        # ligações por rede
        with open(os.path.join(pasta, "ligacoes.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.write(f"Ligacoes da {self.titulo} (rede: componente.pino)\n\n")
            for rede, pts in sorted(self.redes().items()):
                f.write(f"{rede:22s} {' '.join(pts)}\n")


# =============================================================================== placa CPU
def placa_cpu():
    P = Placa("placa_cpu", "Controlador de irrigacao - placa CPU (ESP32)", papel="A0")
    GND, V3, V5, V24 = "GND", "+3V3", "+5V", "+24V"

    P.bloco("ALIMENTACAO 24V -> 5V -> 3V3")
    P.add("J1", conector(2), "24 Vcc", "PLUG2", {"1": "+24V_IN", "2": GND},
          "Borne plugavel 5,08 mm: entrada 24 Vcc (fonte de CONTROLE, separada das solenoides)")
    P.add("F1", "F", "PTC 2A 33V", "PTC1812", {"1": "+24V_IN", "2": "+24V_F"}, "Fusivel rearmavel 1812 (2 A a 23 C)")
    P.add("D30", "D", "SMBJ33CA", "SMB", {"1": "+24V_F", "2": GND},
          "TVS bidirecional 33 V antes do diodo: grampeia surto positivo e negativo; com fonte "
          "errada (36 V ou mais) conduz e o F1 desarma")
    P.add("D1", "D", "SS510", "SMC", {"2": "+24V_F", "1": V24},
          "Schottky 5 A 100 V (SMC): protecao contra inversao; 100 V aguenta o surto negativo grampeado pelo D30")
    P.add("D2", "D", "SMBJ30A", "SMB", {"1": V24, "2": GND}, "TVS 30 V unidirecional (segundo estagio)")
    P.add("C1", "CP", "100uF 50V", "CP8", {"1": V24, "2": GND}, "Eletrolitico 105 C, 5000 h")
    P.add("C33", "C", "1uF 50V", "C1206", {"1": V24, "2": GND}, "Ceramico X7R junto ao pino VIN do LM2596")
    P.add("U1", "LM2596", "LM2596HVS-5.0", "LM2596", {"1": V24, "5": GND, "3": GND, "2": "SW_5V", "4": V5},
          "Regulador chaveado 5 V 3 A, versao HV (entrada ate 60 V: aguenta o surto que passa pelo TVS)")
    P.add("D3", "D", "SS310", "SMA", {"2": GND, "1": "SW_5V"},
          "Diodo de roda livre do LM2596: Schottky 3 A 100 V (aguenta a entrada grampeada em ~48 V)")
    P.add("L1", "L", "33uH 3A", "L", {"1": "SW_5V", "2": V5}, "Indutor de potencia 12x12 mm")
    P.add("C2", "CP", "220uF 16V", "CP8", {"1": V5, "2": GND}, "Eletrolitico low-ESR 105 C")
    P.add("D37", "D", "SS34", "SMA", {"2": V5, "1": "+5V_LDO"},
          "Schottky 3 A 40 V: 5 V do LM2596 para o regulador (a USB nao volta para o LM2596)")
    P.add("U2", "AMS1117", "LDL1117S33R", "AMS1117", {"3": "+5V_LDO", "1": GND, "2": V3},
          "LDO 3,3 V 1,2 A estavel com capacitor ceramico (mesma pinagem do AMS1117: 1 GND, 2 OUT, 3 IN)")
    P.add("C3", "C", "10uF", "C", {"1": "+5V_LDO", "2": GND}, "")
    P.add("C4", "C", "22uF", "C", {"1": V3, "2": GND}, "")
    P.add("R1", "R", "2k2", "R", {"1": V3, "2": "LED_PWR_A"}, "")
    P.add("D4", "LED", "verde", "LED", {"2": "LED_PWR_A", "1": GND}, "LED de alimentacao")
    P.add("F2", "F", "PTC 200mA", "PTC1206", {"1": V24, "2": "+24V_SENS"}, "Alimentacao do sensor RS485")
    P.add("F3", "F", "PTC 50mA", "PTC1206", {"1": V24, "2": "+24V_LOOP_F"}, "Alimentacao do laco 4-20 mA")
    P.add("F4", "F", "PTC 100mA", "PTC1206", {"1": V24, "2": "+24V_DCDC"}, "Conversor isolado das entradas")
    P.add("F5", "F", "PTC 1,1A", "PTC1812", {"1": V24, "2": "+24V_REL"}, "Bobinas das placas de reles")
    P.add("F6", "F", "PTC 200mA", "PTC1206", {"1": V24, "2": "+24V_PAINEL"}, "Sinaleiros 24 V da porta")
    P.add("F7", "F", "PTC 100mA", "PTC1206", {"1": V3, "2": "+3V3_PAINEL"},
          "Display da porta (OLED a 3,3 V: nenhum fio do painel passa de 3,3 V)")

    P.bloco("ESP32")
    P.add("U3", "ESP32UE", "ESP32-WROOM-32UE", "ESP32UE", {
        "2": V3, "3": "EN", "25": "BOOT", "35": "U0TXD", "34": "U0RXD", "33": "SDA", "36": "SCL",
        "27": "RS485_RO", "28": "RS485_DI", "26": "RS485_DE", "16": "ONEWIRE", "12": "IN_CHUVA",
        "1": GND, "15": GND, "38": GND, "39": GND,
        "6": "PRESSAO_ADC", "7": "CORRENTE_ADC", "8": "IN_CONT", "9": "IN_EMERG", "10": "RADIO_TX",
        "11": "RADIO_LIGA", "13": None, "30": "LED_VERDE", "31": "LED_AZUL", "37": "LED_VERM",
        "24": "WDI", "29": "SDA_P", "23": "SCL_P",
        "4": "BTN_ADC", "5": "RADIO_RX", "14": None,
        "17": None, "18": None, "19": None, "20": None, "21": None, "22": None, "32": None},
        "Modulo ESP32 4 MB com conector U.FL: antena externa por cabo pigtail U.FL-RP-SMA, "
        "parafusada FORA da caixa (pinos iguais a src/placa.h)")
    P.add("C5", "C", "10uF", "C", {"1": V3, "2": GND}, "Junto ao pino 3V3 do modulo")
    P.add("C6", "C", "100nF", "C", {"1": V3, "2": GND}, "Junto ao pino 3V3 do modulo")
    P.add("R2", "R", "10k", "R", {"1": V3, "2": "EN"}, "")
    P.add("C7", "C", "1uF", "C", {"1": "EN", "2": GND}, "Atraso do EN")
    P.add("SW1", "SW", "RESET", "SW", {"1": "EN", "2": GND}, "Tatil 6 mm")
    P.add("R3", "R", "10k", "R", {"1": V3, "2": "BOOT"}, "")
    P.add("SW2", "SW", "BOOT", "SW", {"1": "BOOT", "2": GND}, "Tatil 6 mm (segurar ao gravar pela serial)")
    P.add("J2", conector(6), "PROG", "PIN6", {"1": GND, "2": V3, "3": "U0TXD", "4": "U0RXD", "5": "EN", "6": "BOOT"},
          "Gravacao: adaptador USB-serial 3,3 V (1 GND, 2 3V3, 3 TX do ESP, 4 RX do ESP, 5 EN, 6 IO0)")
    P.add("U13", "SRV05", "SRV05-4", "SOT23_6", {"1": "U0TXD", "3": "U0RXD", "4": "EN", "6": "BOOT", "5": V3, "2": GND},
          "Protecao ESD dos pinos de gravacao (mao e cabo do adaptador)")

    P.bloco("USB-C: ATUALIZACAO E RECUPERACAO PELO CABO")
    P.add("J12", "USBC", "USB-C", "USBC", {
        "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS", "A6": "USB_DP", "B6": "USB_DP",
        "A7": "USB_DM", "B7": "USB_DM", "A5": "USB_CC1", "B5": "USB_CC2", "A8": None, "B8": None,
        "A1": GND, "A12": GND, "B1": GND, "B12": GND, "SH": GND},
        "USB-C so USB 2.0 (HRO TYPE-C-31-M-12, carcaca com 4 pernas passantes): grava o firmware sem "
        "adaptador e sem apertar botao; alimenta a logica pelo cabo quando nao ha 24 V")
    P.add("R53", "R", "5k1", "R", {"1": "USB_CC1", "2": GND}, "CC1: pede 5 V ao computador (dispositivo)")
    P.add("R54", "R", "5k1", "R", {"1": "USB_CC2", "2": GND}, "CC2: idem, com o cabo virado")
    P.add("U17", "USBLC6", "USBLC6-2SC6", "SOT23_6",
          {"1": "USB_DP", "6": "USB_DP", "3": "USB_DM", "4": "USB_DM", "5": "VBUS", "2": GND},
          "Protecao ESD do D+, D- e VBUS, junto do conector")
    P.add("F8", "F", "PTC 500mA", "PTC1206", {"1": "VBUS", "2": "VBUS_F"}, "Protege a porta USB do computador")
    P.add("C34", "C", "4.7uF", "C", {"1": "VBUS_F", "2": GND}, "")
    P.add("D38", "D", "SS34", "SMA", {"2": "VBUS_F", "1": "+5V_LDO"},
          "Schottky: 5 V da USB para o regulador (o 24 V nunca volta para o computador)")
    P.add("U18", "CH340C", "CH340C", "SOIC16N", {
        "16": V3, "4": V3, "5": "USB_DP", "6": "USB_DM", "1": GND, "2": "CH_TXD", "3": "U0TXD",
        "13": "CH_DTR", "14": "CH_RTS", "9": None, "10": None, "11": None, "12": None, "15": None,
        "7": None, "8": None},
        "Conversor USB-serial com cristal interno, alimentado com 3,3 V (V3 no VCC)")
    P.add("C35", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("R55", "R", "1k", "R", {"1": "CH_TXD", "2": "U0RXD"},
          "Serie: um adaptador no J2 ainda consegue falar com o ESP32")
    P.add("Q6", "NPN", "MMBT3904", "SOT23", {"1": "Q6_B", "2": "CH_RTS", "3": "EN"},
          "Reset automatico (DTR=1, RTS=0 -> EN baixo)")
    P.add("R56", "R", "10k", "R", {"1": "CH_DTR", "2": "Q6_B"}, "")
    P.add("Q7", "NPN", "MMBT3904", "SOT23", {"1": "Q7_B", "2": "CH_DTR", "3": "BOOT"},
          "Modo de gravacao automatico (DTR=0, RTS=1 -> IO0 baixo)")
    P.add("R57", "R", "10k", "R", {"1": "CH_RTS", "2": "Q7_B"}, "")

    P.bloco("RADIO LoRaMESH (J13): INTERNET PELA PONTE")
    P.add("J13", conector(4), "RADIO", "XH4", {"1": "+5V_RADIO", "2": GND, "3": "RADIO_TX_C", "4": "RADIO_RX_C"},
          "Cabo ate o modulo Radioenge LoRaMESH (homologado Anatel): 1 VCC (pinos 4 e 5 do modulo), 2 GND, "
          "3 RX1 do modulo (pino 2), 4 TX1 do modulo (pino 3). Serial de comandos a 9600 bps")
    P.add("R61", "R", "1k", "R", {"1": "RADIO_TX", "2": "RADIO_TX_C"}, "Serie: com o modulo desligado nao o alimenta pela serial")
    P.add("R62", "R", "1k", "R", {"1": "RADIO_RX_C", "2": "RADIO_RX"}, "Serie da entrada (IO39, so entrada)")
    P.add("R63", "R", "100k", "R", {"1": "RADIO_RX", "2": GND}, "Linha definida com o modulo desligado")
    P.add("U19", "SRV05", "SRV05-4", "SOT23_6",
          {"1": "RADIO_TX_C", "3": "RADIO_RX_C", "4": None, "6": None, "5": V3, "2": GND}, "ESD do cabo do radio")
    P.add("Q8", "PMOS", "AO3401A", "SOT23", {"1": "RADIO_G", "2": V5, "3": "RADIO_5V_SW"},
          "Liga a alimentacao do modulo: ele nao tem pino de reset, o firmware corta e religa se travar. "
          "Vem do 5 V da fonte (com a placa so na USB-C o radio fica desligado)")
    P.add("R64", "R", "100k", "R", {"1": V5, "2": "RADIO_G"}, "Modulo desligado com o ESP32 em reset")
    P.add("C36", "C", "1uF", "C", {"1": V5, "2": "RADIO_G"},
          "Partida suave: o modulo liga devagar e nao derruba o 3,3 V")
    P.add("R65", "R", "10k", "R", {"1": "RADIO_G", "2": "RADIO_Q"}, "")
    P.add("Q9", "NMOS", "2N7002", "SOT23", {"1": "RADIO_LIGA_G", "2": GND, "3": "RADIO_Q"}, "")
    P.add("R66", "R", "1k", "R", {"1": "RADIO_LIGA", "2": "RADIO_LIGA_G"}, "")
    P.add("R67", "R", "100k", "R", {"1": "RADIO_LIGA_G", "2": GND}, "")
    P.add("F9", "F", "PTC 500mA", "PTC1206", {"1": "RADIO_5V_SW", "2": "+5V_RADIO"}, "Curto no cabo do radio")
    P.add("C37", "C", "10uF", "C", {"1": "+5V_RADIO", "2": GND}, "")
    P.add("D39", "D", "SMAJ5.0A", "SMA", {"1": "+5V_RADIO", "2": GND}, "TVS da alimentacao do radio")

    P.bloco("WATCHDOG DAS SAIDAS")
    P.add("U12", "TPS3823", "TPS3823-33DBV", "SOT23_5", {"5": V3, "3": V3, "4": "WDI", "1": "RST_WD", "2": GND},
          "Supervisor com watchdog de 1,6 s: sem pulsos do firmware (ou com 3V3 baixo) segura as placas de "
          "reles em reset = todas as saidas desligadas")
    P.add("C30", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("R40", "R", "1k", "R", {"1": "WDI", "2": GND},
          "Puxa WDI para baixo: com o ESP32 em reset ou travado o watchdog continua ativo (WDI solto o desativaria)")
    P.add("R41", "R", "100", "R", {"1": "RST_WD", "2": "~RST_SAIDAS"}, "Protecao da saida no cabo")

    P.bloco("I2C: RELOGIO, FRAM E RELES (100 kHz)")
    P.add("R4", "R", "2k2", "R", {"1": V3, "2": "SDA"}, "Pull-up I2C (cabo ate 3 placas de reles)")
    P.add("R5", "R", "2k2", "R", {"1": V3, "2": "SCL"}, "Pull-up I2C")
    P.add("U4", "DS3231", "DS3231SN", "SOIC16W", dict({"2": V3, "14": "VBAT", "15": "SDA", "16": "SCL",
                                                      "1": None, "3": None, "4": None},
                                                     **{str(n): GND for n in range(5, 14)}),
          "RTC com cristal interno, endereco 0x68")
    P.add("C8", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("BT1", "BAT", "CR2032", "BAT", {"1": "VBAT", "2": GND}, "Suporte Keystone 3034")
    P.add("U5", "FRAM", "MB85RC256V", "SOIC8", {"8": V3, "5": "SDA", "6": "SCL", "1": GND, "2": GND, "3": GND,
                                                 "7": GND, "4": GND}, "FRAM 32 KB I2C, endereco 0x50")
    P.add("C9", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("J10", conector(8), "PLACAS DE RELES", "XH8",
          {"1": "+24V_REL", "2": GND, "3": V3, "4": GND, "5": "SDA_X", "6": "SCL_X", "7": GND, "8": "~RST_SAIDAS"},
          "JST-XH 8 vias para as placas de reles (cabo curto, ate 50 cm no total)")
    P.add("R47", "R", "47", "R", {"1": "SDA", "2": "SDA_X"}, "Serie do I2C no cabo: surto no cabo nao chega cheio ao RTC/FRAM")
    P.add("R48", "R", "47", "R", {"1": "SCL", "2": "SCL_X"}, "Serie do I2C no cabo")
    P.add("U14", "SRV05", "SRV05-4", "SOT23_6", {"1": "SDA_X", "3": "SCL_X", "4": "~RST_SAIDAS", "6": None, "5": V3, "2": GND},
          "Protecao ESD do cabo das placas de reles")
    P.add("D31", "D", "SMAJ30A", "SMA", {"1": "+24V_REL", "2": GND}, "TVS do +24 V que vai as placas de reles")

    P.bloco("RS485 (SENSOR DE CLIMA)")
    P.add("U6", "SP3485", "SP3485EN", "SOIC8", {"8": V3, "1": "RS485_RO", "2": "RS485_DE", "3": "RS485_DE",
                                                 "4": "RS485_DI", "6": "RS485_A", "7": "RS485_B", "5": GND},
          "Transceptor RS485 3,3 V (ou MAX3485)")
    P.add("C10", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("R52", "R", "10k", "R", {"1": "RS485_DE", "2": GND},
          "Transmissor desligado no boot e com o ESP32 em reset (IO4 solto)")
    P.add("R6", "R", "680", "R", {"1": V3, "2": "RS485_A"}, "Polarizacao do barramento")
    P.add("R7", "R", "680", "R", {"1": "RS485_B", "2": GND}, "Polarizacao do barramento")
    P.add("R8", "R", "120", "R", {"1": "RS485_A", "2": "RS485_TERM"}, "Terminacao")
    P.add("JP1", "JP", "TERMINACAO", "SJ", {"1": "RS485_TERM", "2": "RS485_B"}, "Fechar = terminacao 120 ohm ligada")
    P.add("D5", "SM712", "SM712", "SOT23", {"1": "RS485_A", "2": "RS485_B", "3": GND}, "Protecao RS485")
    P.add("D20", "D", "SMAJ30A", "SMA", {"1": "+24V_SENS", "2": GND}, "TVS da alimentacao do sensor")
    P.add("J5", conector(4), "RS485", "PLUG4", {"1": "+24V_SENS", "2": GND, "3": "RS485_A", "4": "RS485_B"},
          "Sensor de temperatura e UR (+24, 0V, A, B)")

    P.bloco("ANALOGICAS: PRESSAO E CORRENTE")
    P.add("R42", "R1206", "22", "R1206", {"1": "+24V_LOOP_F", "2": "LIM_E"}, "Sensor do limitador (~27 mA)")
    P.add("Q1", "PNP_SOT223", "BCP53-16", "SOT223", {"1": "LIM_B", "3": "LIM_E", "2": "+24V_LOOP"},
          "Limitador de corrente do laco: cabo em curto nao queima o shunt")
    P.add("Q2", "PNP_SOT23", "BC857B", "SOT23", {"1": "LIM_E", "2": "+24V_LOOP_F", "3": "LIM_B"}, "")
    P.add("R43", "R", "47k", "R", {"1": "LIM_B", "2": GND}, "Polarizacao de Q1")
    P.add("D21", "D", "SMAJ30A", "SMA", {"1": "+24V_LOOP", "2": GND}, "TVS do laco")
    P.add("J3", conector(2), "PRESSAO 4-20mA", "PLUG2", {"1": "+24V_LOOP", "2": "AI_LOOP"}, "Transdutor 2 fios")
    P.add("R9", "R1206", "150 0,1%", "R1206", {"1": "AI_LOOP", "2": GND}, "Shunt 4-20 mA -> 0,6-3,0 V")
    P.add("D6", "D", "SMAJ30A", "SMA", {"1": "AI_LOOP", "2": GND}, "TVS")
    P.add("R10", "R", "1k", "R", {"1": "AI_LOOP", "2": "PRESSAO_ADC"}, "")
    P.add("C11", "C", "100nF", "C", {"1": "PRESSAO_ADC", "2": GND}, "")
    P.add("D7", "BAT54S", "BAT54S", "SOT23", {"3": "PRESSAO_ADC", "1": GND, "2": V3}, "Grampeamento do ADC")
    P.add("J4", conector(2), "TC SCT-013", "PLUG2", {"1": "TC_A", "2": "TC_BIAS"}, "Transformador de corrente")
    P.add("D22", "D", "SMAJ5.0CA", "SMA", {"1": "TC_A", "2": "TC_BIAS"},
          "TVS bidirecional: TC de saida em corrente ligado sem resistor de carga")
    P.add("R11", "R", "10k", "R", {"1": V3, "2": "TC_BIAS"}, "Polarizacao 1,65 V")
    P.add("R12", "R", "10k", "R", {"1": "TC_BIAS", "2": GND}, "Polarizacao 1,65 V")
    P.add("C12", "C", "10uF", "C", {"1": "TC_BIAS", "2": GND}, "")
    P.add("R13", "R1206", "22 (NAO MONTAR)", "R1206", {"1": "TC_A", "2": "TC_BIAS"},
          "Resistor de carga: so para TC de saida em corrente (ex.: SCT-013-100)")
    P.add("R14", "R", "1k", "R", {"1": "TC_A", "2": "CORRENTE_ADC"}, "")
    P.add("C13", "C", "10nF", "C", {"1": "CORRENTE_ADC", "2": GND}, "")
    P.add("D8", "BAT54S", "BAT54S", "SOT23", {"3": "CORRENTE_ADC", "1": GND, "2": V3}, "Grampeamento do ADC")

    P.bloco("1-WIRE")
    P.add("R44", "R1206", "100", "R1206", {"1": V3, "2": "+3V3_1W"}, "Curto no cabo nao derruba o 3V3")
    P.add("R45", "R", "100", "R", {"1": "ONEWIRE", "2": "ONEWIRE_CAMPO"}, "Serie do dado")
    P.add("R15", "R", "4k7", "R", {"1": V3, "2": "ONEWIRE"}, "Pull-up 1-Wire")
    P.add("D9", "BAT54S", "BAT54S", "SOT23", {"3": "ONEWIRE", "1": GND, "2": V3}, "Protecao 1-Wire")
    P.add("D23", "D", "SMAJ5.0A", "SMA", {"1": "ONEWIRE_CAMPO", "2": GND}, "TVS do dado")
    P.add("D24", "D", "SMAJ5.0A", "SMA", {"1": "+3V3_1W", "2": GND}, "TVS da alimentacao do sensor")
    P.add("J6", conector(3), "DS18B20", "PLUG3", {"1": "+3V3_1W", "2": "ONEWIRE_CAMPO", "3": GND},
          "Temperatura reserva")

    P.bloco("ENTRADAS ISOLADAS (24 V)")
    P.add("PS1", "DCDC", "B2424S-1WR3", "DCDC", {"2": "+24V_DCDC", "1": GND, "4": "+24V_ISO", "3": "0V_ISO"},
          "Conversor isolado 24/24 V 1 W, 1500 V (SIP-4: 1 -VIN, 2 +VIN, 3 0V, 4 +VO; conferir no escolhido)")
    P.add("C31", "C", "4u7 50V", "C1206", {"1": "+24V_DCDC", "2": GND}, "")
    P.add("C32", "C", "4u7 50V", "C1206", {"1": "+24V_ISO", "2": "0V_ISO"}, "")
    P.add("R46", "R1206", "4k7", "R1206", {"1": "+24V_ISO", "2": "0V_ISO"}, "Carga minima do conversor")
    P.add("D25", "D", "SMAJ30A", "SMA", {"1": "+24V_ISO", "2": "0V_ISO"}, "TVS do lado isolado")
    P.add("J7", conector(2), "PLUVIOMETRO", "PLUG2", {"1": "+24V_ISO", "2": "DI_CHUVA"}, "Contato seco da bascula")
    P.add("J8", conector(3), "ENTRADAS", "PLUG3", {"1": "+24V_ISO", "2": "DI_CONT", "3": "DI_EMERG"},
          "Retorno do contator (NA) e emergencia (NF), alimentados pelo +24 V isolado do J8:1")
    n = 16
    for i, (di, entrada) in enumerate([("DI_CHUVA", "IN_CHUVA"), ("DI_CONT", "IN_CONT"), ("DI_EMERG", "IN_EMERG")]):
        a = f"OPT{i + 1}_A"
        P.add(f"R{n}", "R1206", "4k7", "R1206", {"1": di, "2": a}, "Limita ~5 mA no LED do opto")
        P.add(f"D{10 + i}", "D", "1N4148W", "SOD123", {"1": a, "2": "0V_ISO"}, "Protecao reversa do LED")
        P.add(f"D{13 + i}", "D", "SMAJ30A", "SMA", {"1": di, "2": "0V_ISO"}, "TVS da entrada")
        P.add(f"U{7 + i}", "PC817", "PC817", "DIP4", {"1": a, "2": "0V_ISO", "4": entrada, "3": GND},
              "Optoacoplador (isolacao real: o lado do campo e o 0V_ISO)")
        P.add(f"R{n + 1}", "R", "10k", "R", {"1": V3, "2": entrada}, "Pull-up")
        P.add(f"C{14 + i}", "C", "100nF", "C", {"1": entrada, "2": GND}, "Filtro")
        n += 2

    P.bloco("PAINEL FRONTAL (I2C PROPRIO)")
    P.add("J9", conector(8), "PAINEL", "PLUG8", {
        "1": "+3V3_PAINEL", "2": GND, "3": "SDA_P_C", "4": "SCL_P_C", "5": "BTN_PARAR_C", "6": "BTN_PULAR_C",
        "7": "BTN_TELA_C", "8": GND},
        "Porta, display e botoes (so 3,3 V neste borne): 1 3V3, 2 0V, 3 SDA, 4 SCL, 5-7 botoes para o 8 (0V). "
        "Cabo multivias com folga na dobradica (nao usar cabo flat)")
    P.add("J11", conector(4), "SINALEIROS", "PLUG4",
          {"1": "+24V_PAINEL", "2": "SIN_VERDE_K", "3": "SIN_AZUL_K", "4": "SIN_VERM_K"},
          "Porta, sinaleiros 24 V em borne separado (nao encaixa no do display): 1 +24 V, 2-4 retorno "
          "verde, azul, vermelho")
    P.add("D32", "D", "SMAJ5.0A", "SMA", {"1": "+3V3_PAINEL", "2": GND}, "TVS da alimentacao do display")
    P.add("R22", "R", "2k2", "R", {"1": V3, "2": "SDA_P"}, "Pull-up do I2C do painel")
    P.add("R23", "R", "2k2", "R", {"1": V3, "2": "SCL_P"}, "Pull-up do I2C do painel")
    P.add("R50", "R", "100", "R", {"1": "SDA_P", "2": "SDA_P_C"}, "Serie do I2C do painel (limita a corrente de surto)")
    P.add("R51", "R", "100", "R", {"1": "SCL_P", "2": "SCL_P_C"}, "Serie do I2C do painel")
    P.add("U15", "SRV05", "SRV05-4", "SOT23_6",
          {"1": "SDA_P_C", "3": "SCL_P_C", "4": "BTN_PARAR_C", "6": "BTN_PULAR_C", "5": V3, "2": GND},
          "Protecao ESD do painel (descarga na mao do operador)")
    P.add("U16", "SRV05", "SRV05-4", "SOT23_6",
          {"1": "BTN_TELA_C", "3": None, "4": None, "6": None, "5": V3, "2": GND}, "Protecao ESD do botao TELA")
    # Os três botões numa escada de resistores, lidos num pino analógico só (IO36): solto 3,3 V,
    # TELA ~1,5 V, PULAR ~0,8 V, PARAR ~0,3 V. Libera IO25, IO26 e IO14 (rádio LoRa).
    for i, (b, r) in enumerate([("BTN_PARAR", "1k"), ("BTN_PULAR", "3k3"), ("BTN_TELA", "8k2")]):
        P.add(f"R{24 + i}", "R", r, "R", {"1": b + "_C", "2": "BTN_ADC"},
              "Escada dos botoes, 1% (a tensao de cada botao vem da divisao com o R27)")
    P.add("R27", "R", "10k", "R", {"1": V3, "2": "BTN_ADC"}, "Pull-up da escada dos botoes, 1%")
    P.add("C17", "C", "100nF", "C", {"1": "BTN_ADC", "2": GND}, "Filtro da escada dos botoes")
    for i, (led, sin) in enumerate([("LED_VERDE", "SIN_VERDE_K"), ("LED_AZUL", "SIN_AZUL_K"), ("LED_VERM", "SIN_VERM_K")]):
        P.add(f"R{30 + i}", "R", "100", "R", {"1": led, "2": f"G_{led}"}, "")
        P.add(f"R{33 + i}", "R", "100k", "R", {"1": f"G_{led}", "2": GND}, "Sinaleiro apagado com o ESP32 em reset")
        P.add(f"Q{3 + i}", "NMOS", "IRLML0060", "SOT23", {"1": f"G_{led}", "3": sin, "2": GND},
              "MOSFET 60 V 2,7 A nivel logico: liga o sinaleiro 22 mm de 24 V (ate 200 mA)")
        P.add(f"D{33 + i}", "D", "SMAJ30A", "SMA", {"1": sin, "2": GND}, "TVS do fio do sinaleiro (protege o MOSFET)")
    P.add("D36", "D", "SMAJ30A", "SMA", {"1": "+24V_PAINEL", "2": GND}, "TVS do +24 V dos sinaleiros")

    P.bloco("PONTOS DE TESTE E FIDUCIAIS")
    for i, (rede, d) in enumerate([("+24V", "24 V depois do diodo"), ("+5V", "5 V"), (V3, "3,3 V"), (GND, "0 V"),
                                   ("SDA", "I2C"), ("SCL", "I2C"), ("~RST_SAIDAS", "reset das placas de reles"),
                                   ("WDI", "pulsos do watchdog")]):
        P.add(f"TP{i + 1}", "TP", rede.lstrip("~/"), "TP", {"1": rede}, f"Ponto de teste: {d}")
    for i in range(3):
        P.add(f"FID{i + 1}", "FID", "FIDUCIAL", "FID", {}, "Marca de alinhamento para montagem automatica")
    for i in range(4):
        P.add(f"H{i + 1}", "H", "M3", "FURO", {"1": None}, "Furo de fixacao")
    return P


# =============================================================================== placa de relés
def placa_reles():
    P = Placa("placa_reles", "Controlador de irrigacao - placa de 16 reles (I2C)", papel="A0")
    GND, V3, V24 = "GND", "+3V3", "+24V"
    P.bloco("ENTRADA E EXPANSOR I2C")
    cabo = {"1": V24, "2": GND, "3": V3, "4": GND, "5": "SDA", "6": "SCL", "7": GND, "8": "~RST"}
    P.add("J1", conector(8), "ENTRADA", "XH8", dict(cabo), "JST-XH 8 vias da placa CPU (ou da placa anterior)")
    P.add("J2", conector(8), "SAIDA", "XH8", dict(cabo), "JST-XH 8 vias para a proxima placa")
    P.add("C1", "CP", "100uF 50V", "CP8", {"1": V24, "2": GND}, "")
    P.add("D1", "D", "SMBJ30A", "SMB", {"1": V24, "2": GND}, "TVS 30 V")
    P.add("C2", "C", "100nF", "C", {"1": V3, "2": GND}, "")
    P.add("C3", "C", "10uF", "C", {"1": V3, "2": GND}, "")
    P.add("U1", "MCP23017", "MCP23017-E/SO", "SOIC28W", dict(
        {"9": V3, "10": GND, "12": "SCL", "13": "SDA", "15": "A0", "16": "A1", "17": "A2", "18": "~RST",
         "19": None, "20": None, "11": None, "14": None},
        **{str(21 + i): f"GPA{i}" for i in range(8)}, **{str(1 + i): f"GPB{i}" for i in range(8)}),
        "Expansor I2C 16 bits. Placa 1 = 0x20 (jumpers abertos), placa 2 = 0x21 (JP1), placa 3 = 0x22 (JP2). "
        "~RESET vem do watchdog da CPU: em reset todas as saidas ficam desligadas")
    P.add("R1", "R", "10k", "R", {"1": V3, "2": "~RST"}, "")
    P.add("C4", "C", "1nF", "C", {"1": "~RST", "2": GND}, "Filtro de ruido no reset")
    P.add("U4", "SRV05", "SRV05-4", "SOT23_6", {"1": "SDA", "3": "SCL", "4": "~RST", "6": None, "5": V3, "2": GND},
          "Protecao ESD do cabo (entrada e saida)")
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
            P.add(f"RV{k}", "MOV", "S07K275 (NAO MONTAR)", "MOV", {"1": f"COM{k}", "2": f"NA{k}"},
                  "Varistor no contato: montar so se a saida comandar bobina de 127/220 Vca sem supressor")
            P.add(f"J{2 + k}", conector(2), f"SAIDA {k}", "PLUG2", {"1": f"NA{k}", "2": f"COM{k}"},
                  "Borne plugavel 5,08 mm: 1 NA, 2 COM")
    P.bloco("FIXACAO E TESTE")
    for i in range(4):
        P.add(f"H{i + 1}", "HNP", "M3", "FURO_NP", {}, "Furo de fixacao sem cobre (longe do 220 V)")
    for i, (rede, d) in enumerate([(V24, "24 V das bobinas"), (V3, "3,3 V"), (GND, "0 V"),
                                   ("~RST", "reset (alto = saidas liberadas)")]):
        P.add(f"TP{i + 1}", "TP", rede.lstrip("~/"), "TP", {"1": rede}, f"Ponto de teste: {d}")
    for i in range(3):
        P.add(f"FID{i + 1}", "FID", "FIDUCIAL", "FID", {}, "Marca de alinhamento para montagem automatica")
    return P


# =============================================================================== regras de robustez
PROTECAO = ("SMAJ", "SMBJ", "SM712", "BAT54S", "SRV05", "USBLC6")


def regras_cpu(P):
    """Confere regras de projeto que já derrubaram placas em campo."""
    erros = []
    redes = P.redes()
    partes = {p["ref"]: p for p in P.partes}

    def tem_protecao(rede, via_ptc=True):
        if any(partes[r.split(".")[0]]["valor"].startswith(PROTECAO) for r in redes.get(rede, [])):
            return True
        # o TVS logo depois do fusivel rearmavel tambem vale (sobretensao continua desarma o PTC)
        if via_ptc:
            for r in redes.get(rede, []):
                ref = r.split(".")[0]
                if partes[ref]["simb"].nome == "PTC":
                    outra = [n for n in partes[ref]["lig"].values() if n != rede]
                    if outra and tem_protecao(outra[0], via_ptc=False):
                        return True
        return False

    # 1. todo fio que sai da placa (campo, porta, cabo dos reles, gravacao) passa por TVS ou protecao ESD
    for j in ["J1", "J2", "J3", "J4", "J5", "J6", "J7", "J8", "J9", "J10", "J11", "J12", "J13"]:
        for pino, rede in partes[j]["lig"].items():
            # CC1/CC2 da USB-C: so um resistor de 5,1 k ao GND, que absorve a descarga
            if rede in ("GND", "0V_ISO", "USB_CC1", "USB_CC2") or rede is None:
                continue
            if not tem_protecao(rede):
                erros.append(f"{j}.{pino} ({rede}) sai da placa sem TVS/protecao ESD")
    # 2. o 3V3 e o 5V nunca vao direto para um borne de campo ou da porta
    for j in ["J3", "J4", "J5", "J6", "J7", "J8", "J9", "J11"]:
        for pino, rede in partes[j]["lig"].items():
            if rede in ("+3V3", "+5V", "+24V"):
                erros.append(f"{j}.{pino}: {rede} direto no borne (use PTC ou resistor)")
    # 2b. borne do display/botoes so com 3,3 V: um fio trocado na porta nao leva 24 V ao ESP32
    for pino, rede in partes["J9"]["lig"].items():
        if "24V" in rede or "5V" in rede:
            erros.append(f"J9.{pino}: {rede} no borne do display (24 V e 5 V ficam no J11)")
    # 2c. sinais do painel e do cabo dos reles com resistor em serie antes do ESP32/RTC
    for rede_c, rede_esp in [("SDA_P_C", "SDA_P"), ("SCL_P_C", "SCL_P"), ("SDA_X", "SDA"), ("SCL_X", "SCL")]:
        if not any(set(partes[r.split(".")[0]]["lig"].values()) >= {rede_c, rede_esp} for r in redes.get(rede_c, [])):
            erros.append(f"{rede_c} sem resistor em serie ate {rede_esp}")
    # 2d. USB-C: o 5 V do computador so entra por Schottky (anodo na USB) e nada da placa
    #     volta para a porta do computador
    if "J12" in partes:
        alim = {"+5V", "+5V_LDO", "+3V3", "+24V", "+24V_F", "+24V_IN", "SW_5V"}
        for ref, p in partes.items():
            lig = set(p["lig"].values())
            if lig & {"VBUS", "VBUS_F"} and lig & alim:
                if not (p["simb"].nome == "D" and p["lig"].get("2") in ("VBUS", "VBUS_F")
                        and p["lig"].get("1") == "+5V_LDO"):
                    erros.append(f"{ref}: liga a USB direto na alimentacao da placa (use Schottky com o anodo na USB)")
        if not any(p["simb"].nome == "D" and p["lig"].get("2") == "+5V" and p["lig"].get("1") == "+5V_LDO"
                   for p in partes.values()):
            erros.append("+5V chega ao regulador sem o diodo que impede o 5 V da placa de voltar para a USB")
    # 3. pinos de boot do ESP32
    esp = partes["U3"]["lig"]
    if esp.get("14") is not None:
        erros.append("IO12 (MTDI) ligado: com pull-up o modulo nao da boot (flash a 1,8 V)")
    for pino, nome in [("24", "IO2")]:
        r = esp.get(pino)
        if r and any(partes[x.split(".")[0]]["lig"].get("1") == "+3V3" and partes[x.split(".")[0]]["simb"].nome == "R"
                     for x in redes[r]):
            erros.append(f"{nome} com pull-up: impede a gravacao pela serial")
    # 4. entradas isoladas: nada do lado do campo no GND logico
    for rede in ["DI_CHUVA", "DI_CONT", "DI_EMERG", "+24V_ISO"]:
        for r in redes[rede]:
            ref = r.split(".")[0]
            if "GND" in partes[ref]["lig"].values() and partes[ref]["simb"].nome not in ("PC817", "B2424S-1WR3"):  # os dois atravessam a isolacao
                erros.append(f"{ref} liga {rede} ao GND logico: quebra a isolacao")
    # 5. o reset das saidas chega ao cabo das placas de reles
    if partes["J10"]["lig"].get("8") != "~RST_SAIDAS":
        erros.append("J10 sem o reset do watchdog")
    return erros


def regras_reles(P):
    erros = []
    partes = {p["ref"]: p for p in P.partes}
    redes = P.redes()
    if partes["U1"]["lig"]["18"] != partes["J1"]["lig"]["8"]:
        erros.append("~RESET do MCP23017 nao vem do cabo (watchdog)")
    # sinais do cabo com protecao ESD
    for pino, rede in partes["J1"]["lig"].items():
        if rede == "GND":
            continue
        if not any(partes[r.split(".")[0]]["valor"].startswith(PROTECAO) for r in redes.get(rede, [])):
            erros.append(f"J1.{pino} ({rede}) sem TVS/protecao ESD")
    # ULN2803: COM no +24 V (diodos de roda livre das bobinas)
    for u in ("U2", "U3"):
        if partes[u]["lig"]["10"] != "+24V":
            erros.append(f"{u}: pino 10 (COM) fora do +24 V, sem diodo de roda livre nas bobinas")
    return erros


def main():
    falhou = False
    for P, pasta, regras in [(placa_cpu(), "placa_cpu", regras_cpu), (placa_reles(), "placa_reles", regras_reles)]:
        erros, sozinhas = P.conferir()
        erros += regras(P)
        falhou = falhou or bool(erros) or bool(sozinhas)
        for e in erros:
            print("ERRO", P.nome, e)
        if sozinhas:
            print("Redes com uma ligacao so em", P.nome, ":", sozinhas)
        P.gerar(os.path.join(AQUI, pasta))
        print(P.nome, ":", len(P.partes), "componentes,", len(P.redes()), "redes")
    if falhou:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
