#!/usr/bin/env python3
"""Refaz a lista de ações de docs/acoes.md a partir do que o core responde em GET /v1/acoes.

Uso: ACOES=/tmp/acoes.json python3 testes/api.py ...   (guarda a resposta de um servidor de teste)
     python3 scripts/gerar-acoes.py /tmp/acoes.json
"""
import json
import pathlib
import sys

acoes = [a for a in json.load(open(sys.argv[1])) if a["modulo"] == "core"]
linhas, grupo = [], None
for a in sorted(acoes, key=lambda a: a["nome"]):
    g = a["nome"].split(".")[0]
    if g != grupo:
        linhas += ["", f"### `{g}`", "", "| Ação | O que faz | Parâmetros |", "|---|---|---|"]
        grupo = g
    ps = []
    for nome, p in a["parametros"].items():
        d = [p["tipo"]]
        if p.get("obrigatorio"):
            d.append("obrigatório")
        if "valores" in p:
            d.append(" ou ".join(p["valores"]))
        elif p["tipo"] in ("inteiro", "numero") and "min" in p:
            d.append(f"{p['min']} a {p['max']}")
        if p.get("padrao") not in (None, ""):
            d.append("padrão " + json.dumps(p["padrao"], ensure_ascii=False).strip('"'))
        ps.append(f"`{nome}` ({', '.join(d)})")
    linhas.append(f"| `{a['nome']}`{' 👁' if a['leitura'] else ''} | {a['descricao'].replace('<', '&lt;')} | {'<br>'.join(ps)} |")
arq = pathlib.Path(__file__).resolve().parent.parent / "docs/acoes.md"
t = arq.read_text()
ini, fim = "<!-- acoes -->\n", "<!-- fim das acoes -->"
arq.write_text(t[: t.index(ini) + len(ini)] + "\n".join(linhas) + "\n\n" + t[t.index(fim):])
print(len(acoes), "ações")
