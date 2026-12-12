"""Leitor e escritor mínimo de S-expressions do KiCad."""
import re

_TOK = re.compile(r'\s*(?:(\()|(\))|("(?:[^"\\]|\\.)*")|([^\s()"]+))', re.S)


class Sym(str):
    """Átomo sem aspas (palavra-chave ou número)."""


def ler(texto):
    pilha = [[]]
    pos = 0
    n = len(texto)
    while pos < n:
        m = _TOK.match(texto, pos)
        if not m:
            if texto[pos:].strip() == "":
                break
            raise ValueError("S-expr inválida perto de %r" % texto[pos:pos + 40])
        pos = m.end()
        a, f, s, t = m.groups()
        if a:
            pilha.append([])
        elif f:
            x = pilha.pop()
            pilha[-1].append(x)
        elif s is not None:
            pilha[-1].append(s[1:-1].replace('\\"', '"').replace('\\\\', '\\'))
        elif t is not None:
            pilha[-1].append(Sym(t))
    return pilha[0][0]


def esc(v):
    if isinstance(v, Sym):
        return str(v)
    if isinstance(v, bool):
        return "yes" if v else "no"
    if isinstance(v, (int,)):
        return str(v)
    if isinstance(v, float):
        s = ("%.6f" % v).rstrip("0").rstrip(".")
        return "0" if s in ("-0", "") else s
    return '"' + str(v).replace("\\", "\\\\").replace('"', '\\"') + '"'


def escrever(e, nivel=0):
    if not isinstance(e, list):
        return esc(e)
    if not e:
        return "()"
    simples = all(not isinstance(x, list) for x in e)
    if simples:
        return "(" + " ".join(esc(x) for x in e) + ")"
    ind = "\t" * (nivel + 1)
    partes = [esc(x) if not isinstance(x, list) else None for x in e]
    cab = []
    i = 0
    while i < len(e) and not isinstance(e[i], list):
        cab.append(esc(e[i]))
        i += 1
    s = "(" + " ".join(cab)
    for x in e[i:]:
        s += "\n" + ind + escrever(x, nivel + 1)
    return s + "\n" + "\t" * nivel + ")"


def filhos(e, nome):
    return [x for x in e if isinstance(x, list) and x and x[0] == nome]


def filho(e, nome):
    for x in e:
        if isinstance(x, list) and x and x[0] == nome:
            return x
    return None
