"""Escreve o arquivo .kicad_pcb (formato do KiCad 8, que o KiCad 10 abre e converte)."""
import copy
import json
import uuid as _uuid

from sexpr import Sym, escrever, filho

VERSAO = 20240108
DESLOC = (40.0, 40.0)   # posição da placa na folha (mm)

CAMADAS_KICAD8 = [
    (0, "F.Cu", "signal", None), (31, "B.Cu", "signal", None),
    (32, "B.Adhes", "user", "B.Adhesive"), (33, "F.Adhes", "user", "F.Adhesive"),
    (34, "B.Paste", "user", None), (35, "F.Paste", "user", None),
    (36, "B.SilkS", "user", "B.Silkscreen"), (37, "F.SilkS", "user", "F.Silkscreen"),
    (38, "B.Mask", "user", None), (39, "F.Mask", "user", None),
    (40, "Dwgs.User", "user", "User.Drawings"), (41, "Cmts.User", "user", "User.Comments"),
    (42, "Eco1.User", "user", "User.Eco1"), (43, "Eco2.User", "user", "User.Eco2"),
    (44, "Edge.Cuts", "user", None), (45, "Margin", "user", None),
    (46, "B.CrtYd", "user", "B.Courtyard"), (47, "F.CrtYd", "user", "F.Courtyard"),
    (48, "B.Fab", "user", None), (49, "F.Fab", "user", None),
]

_semente = [0]


def uid(chave):
    return str(_uuid.uuid5(_uuid.NAMESPACE_URL, "siir-renew-pcb/" + chave))


def S(x):
    return Sym(x)


def num(v):
    return round(float(v), 4)


def _limpar(e):
    """Remove itens que o formato do KiCad 8 não conhece e ajusta preenchimentos."""
    if not isinstance(e, list):
        return e
    fora = {"version", "generator", "generator_version", "duplicate_pad_numbers_are_jumpers",
            "embedded_fonts", "point"}
    out = []
    for x in e:
        if isinstance(x, list) and x and str(x[0]) in fora:
            continue
        if isinstance(x, list) and x and x[0] == "property" and len(x) > 1 and str(x[1]).startswith("KiLib"):
            continue
        out.append(_limpar(x))
    if out and out[0] == "fill" and len(out) == 2 and not isinstance(out[1], list):
        if str(out[1]) == "no":
            out[1] = S("none")
        elif str(out[1]) == "yes" and True:
            out[1] = S("solid")
    return out


def _rot_at(at, rot):
    """(at x y [a]) de texto/pad: soma a rotação do componente ao ângulo."""
    a = float(at[3]) if len(at) > 3 else 0.0
    na = (a + rot) % 360
    return [S("at"), num(at[1]), num(at[2]), num(na)] if na else [S("at"), num(at[1]), num(at[2])]


def _ref_na_borda(inst, at, tam):
    """Posição do texto de referência longe da borda: espelha para o outro lado do componente
    ou esconde (furos de fixação). Retorna (at, esconder)."""
    from fp import girar
    W, H = tam
    lx, ly = float(at[1]), float(at[2])
    perto = lambda px, py: px < 1.5 or py < 1.5 or px > W - 1.5 or py > H - 1.5
    gx, gy = girar(lx, ly, inst.rot)
    if not perto(inst.x + gx, inst.y + gy):
        return at, False
    if inst.lib.startswith("MountingHole:"):
        return at, True
    gx, gy = girar(-lx, -ly, inst.rot)
    if not perto(inst.x + gx, inst.y + gy):
        return [at[0], num(-lx), num(-ly)] + list(at[3:]), False
    return at, True


def footprint(inst, redes_id, dnp=False, tam=None):
    raw = _limpar(copy.deepcopy(inst.fp.raw))
    rot = inst.rot
    x, y = inst.x + DESLOC[0], inst.y + DESLOC[1]
    corpo = []
    props = {"Reference": inst.ref, "Value": inst.valor, "Footprint": inst.lib, "Datasheet": "",
             "Description": inst.desc}
    vistos = set()
    for item in raw[2:]:
        if not isinstance(item, list) or not item:
            continue
        k = str(item[0])
        if k == "layer":
            continue
        if k == "property":
            nome = str(item[1])
            if nome in props:
                item[2] = props[nome]
                vistos.add(nome)
            at = filho(item, "at")
            camada = filho(item, "layer")
            if at and tam and nome == "Reference" and camada and "SilkS" in str(camada[1]):
                novo, esconder = _ref_na_borda(inst, at, tam)
                item[item.index(at)] = novo
                at = novo
                if esconder and not filho(item, "hide"):
                    item.insert(item.index(camada) + 1, [S("hide"), S("yes")])
            if at:
                item[item.index(at)] = _rot_at(at, rot)
            item.append([S("uuid"), uid(f"{inst.ref}/prop/{nome}")])
        elif k == "fp_text":
            at = filho(item, "at")
            if at:
                item[item.index(at)] = _rot_at(at, rot)
        elif k == "pad":
            at = filho(item, "at")
            item[item.index(at)] = _rot_at(at, rot)
            numero = str(item[1])
            rede = inst.redes.get(numero) if numero else None
            if rede and rede in redes_id:
                # a rede vai logo depois do tamanho/furo, antes de opções
                item.append([S("net"), redes_id[rede], rede])
            item.append([S("uuid"), uid(f"{inst.ref}/pad/{numero}/{len(corpo)}")])
        elif k == "attr":
            if dnp and S("dnp") not in item:
                item.append(S("dnp"))
        corpo.append(item)
    # propriedades que a biblioteca não tinha
    for nome in ("Footprint", "Datasheet", "Description"):
        if nome not in vistos:
            corpo.insert(0, [S("property"), nome, props[nome], [S("at"), 0, 0, num(rot) if rot else 0],
                             [S("layer"), "F.Fab"], [S("hide"), S("yes")], [S("uuid"), uid(f"{inst.ref}/prop/{nome}")],
                             [S("effects"), [S("font"), [S("size"), 1, 1], [S("thickness"), 0.15]]]])
    at = [S("at"), num(x), num(y)] + ([num(rot)] if rot else [])
    cab = [S("footprint"), inst.lib, [S("layer"), "F.Cu"], [S("uuid"), uid(f"fp/{inst.ref}")], at]
    return cab + corpo


def escrever_placa(placa, trilhas, vias, zonas, caminho, titulo, rev="v2", textos=()):
    dx, dy = DESLOC
    redes = set()
    for i in placa.inst.values():
        redes |= set(i.redes.values())
    for t in trilhas:
        redes.add(t["rede"])
    for z in zonas:
        if z.get("rede"):
            redes.add(z["rede"])
    nomes = sorted(redes)
    redes_id = {n: k + 1 for k, n in enumerate(nomes)}

    e = [S("kicad_pcb"), [S("version"), VERSAO], [S("generator"), "pcbnew"], [S("generator_version"), "8.0"],
         [S("general"), [S("thickness"), 1.6], [S("legacy_teardrops"), S("no")]],
         [S("paper"), "A3"],
         [S("title_block"), [S("title"), titulo], [S("date"), "2026-12-11"], [S("rev"), rev],
          [S("company"), "siir-renew"], [S("comment"), 1, "Gerado por hardware/gerar_pcb.py"]]]
    lay = [S("layers")]
    for n, nome, tipo, apelido in CAMADAS_KICAD8:
        lay.append([n, nome, S(tipo)] + ([apelido] if apelido else []))
    e.append(lay)
    e.append([S("setup"), [S("pad_to_mask_clearance"), 0], [S("allow_soldermask_bridges_in_footprints"), S("no")]])
    e.append([S("net"), 0, ""])
    for n in nomes:
        e.append([S("net"), redes_id[n], n])

    for ref in placa.ordem:
        i = placa.inst[ref]
        if i.colocado:
            e.append(footprint(i, redes_id, dnp=i.dnp, tam=(placa.W, placa.H)))

    # contorno e recortes
    e.append([S("gr_rect"), [S("start"), num(dx), num(dy)], [S("end"), num(dx + placa.W), num(dy + placa.H)],
              [S("stroke"), [S("width"), 0.1], [S("type"), S("default")]], [S("fill"), S("none")],
              [S("layer"), "Edge.Cuts"], [S("uuid"), uid("contorno")]])
    for k, (x0, y0, x1, y1) in enumerate(placa.furos_borda):
        e.append([S("gr_rect"), [S("start"), num(dx + x0), num(dy + y0)], [S("end"), num(dx + x1), num(dy + y1)],
                  [S("stroke"), [S("width"), 0.1], [S("type"), S("default")]], [S("fill"), S("none")],
                  [S("layer"), "Edge.Cuts"], [S("uuid"), uid(f"rasgo/{k}")]])
    for k, (x, y, t, tam, cam, rot) in enumerate(list(placa.textos) + list(textos)):
        at = [S("at"), num(dx + x), num(dy + y)] + ([num(rot)] if rot else [])
        e.append([S("gr_text"), t, at, [S("layer"), cam], [S("uuid"), uid(f"texto/{k}/{t}")],
                  [S("effects"), [S("font"), [S("size"), tam, tam], [S("thickness"), round(tam * 0.15, 3)]]]])

    for k, t in enumerate(trilhas):
        e.append([S("segment"), [S("start"), num(dx + t["x0"]), num(dy + t["y0"])],
                  [S("end"), num(dx + t["x1"]), num(dy + t["y1"])], [S("width"), num(t["w"])],
                  [S("layer"), t["camada"]], [S("net"), redes_id[t["rede"]]], [S("uuid"), uid(f"seg/{k}")]])
    for k, v in enumerate(vias):
        e.append([S("via"), [S("at"), num(dx + v["x"]), num(dy + v["y"])], [S("size"), num(v["d"])],
                  [S("drill"), num(v["furo"])], [S("layers"), "F.Cu", "B.Cu"], [S("net"), redes_id[v["rede"]]],
                  [S("uuid"), uid(f"via/{k}")]])

    for k, z in enumerate(zonas):
        pts = [S("pts")] + [[S("xy"), num(dx + x), num(dy + y)] for x, y in z["pts"]]
        if z.get("proibida"):
            k_ = z["proibida"]
            zona = [S("zone"), [S("net"), 0], [S("net_name"), ""], [S("layers")] + list(z["camadas"]),
                    [S("uuid"), uid(f"zona/{k}")], [S("name"), z.get("nome", f"proibida{k}")],
                    [S("hatch"), S("edge"), 0.5], [S("connect_pads"), [S("clearance"), 0]],
                    [S("min_thickness"), 0.25], [S("filled_areas_thickness"), S("no")],
                    [S("keepout"), [S("tracks"), S(k_.get("tracks", "allowed"))],
                     [S("vias"), S(k_.get("vias", "allowed"))], [S("pads"), S("allowed")],
                     [S("copperpour"), S(k_.get("copperpour", "not_allowed"))], [S("footprints"), S("allowed")]],
                    [S("fill"), [S("thermal_gap"), 0.5], [S("thermal_bridge_width"), 0.5]],
                    [S("polygon"), pts]]
        else:
            rede = z["rede"]
            zona = [S("zone"), [S("net"), redes_id[rede]], [S("net_name"), rede], [S("layer"), z["camadas"][0]],
                    [S("uuid"), uid(f"zona/{k}")], [S("name"), z.get("nome", f"zona{k}")],
                    [S("hatch"), S("edge"), 0.5], [S("priority"), z.get("prioridade", 0)],
                    [S("connect_pads"), S("thru_hole_only"), [S("clearance"), z.get("folga", 0.3)]],
                    [S("min_thickness"), 0.25], [S("filled_areas_thickness"), S("no")],
                    [S("fill"), S("yes"), [S("thermal_gap"), 0.4], [S("thermal_bridge_width"), 0.5]],
                    [S("polygon"), pts]]
        e.append(zona)
    with open(caminho, "w", encoding="utf-8", newline="\n") as f:
        f.write(escrever(e) + "\n")
    return redes_id


def escrever_projeto(caminho, nome, classes, padroes, regras):
    """Projeto (.kicad_pro) com classes de rede e regras mínimas da fábrica."""
    pro = {
        "board": {
            "design_settings": {
                "defaults": {"copper_line_width": 0.2, "silk_line_width": 0.12, "silk_text_size_h": 1.0,
                             "silk_text_size_v": 1.0, "silk_text_thickness": 0.15},
                "rules": regras,
                "track_widths": [0.0, 0.25, 0.4, 0.5, 0.8, 1.0, 2.0],
                "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.6, "drill": 0.3}],
            },
        },
        "meta": {"filename": nome + ".kicad_pro", "version": 1},
        "net_settings": {
            "classes": classes,
            "meta": {"version": 3},
            "netclass_patterns": [{"netclass": c, "pattern": p} for p, c in padroes],
        },
        "sheets": [],
    }
    with open(caminho, "w", encoding="utf-8", newline="\n") as f:
        json.dump(pro, f, indent=2, ensure_ascii=False)
        f.write("\n")


def classe(nome, folga, largura, via_d=0.6, via_furo=0.3, prioridade=0):
    return {"name": nome, "clearance": folga, "track_width": largura, "via_diameter": via_d, "via_drill": via_furo,
            "microvia_diameter": 0.3, "microvia_drill": 0.1, "diff_pair_width": 0.2, "diff_pair_gap": 0.25,
            "diff_pair_via_gap": 0.25, "wire_width": 6, "bus_width": 12, "line_style": 0,
            "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)", "priority": prioridade}
