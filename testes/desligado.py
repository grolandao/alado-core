#!/usr/bin/env python3
"""Com tudo desligado (testes/config-desligado.json), o servidor segue de pé e cada ação responde com um erro claro.

    python3 testes/desligado.py [http://127.0.0.1:8213]
"""
import json
import sys
import time
import urllib.error
import urllib.request

API = sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:8213"
erros = total = 0
PARTES = {
    "jogadores.ativo": "jogador.listar jogador.ver jogador.buscar jogador.desmontar jogador.renomear",
    "guildas.ativo": "guilda.listar guilda.renomear",
    "pals.ativo": "jogador.time jogador.caixa jogador.recolher_pal",
    "tabelas.pals": "pal.buscar",
    "progresso.ativo": "jogador.atributos jogador.mudar_atributos jogador.redistribuir jogador.dar_xp jogador.mudar_nivel",
    "itens.ativo": "item.ver item.dar item.contar item.cobrar jogador.inventario",
    "tabelas.itens": "item.buscar",
    "mensagem.ativo": "mensagem.avisar mensagem.janela mensagem.anunciar mensagem.falar",
    "teleporte.ativo": "jogador.teleportar jogador.ponto_seguro",
    "horario.ativo": "mundo.horario mundo.mudar_horario",
    "taxas.ativo": "mundo.taxas mundo.mudar_taxa",
    "log.registros": "registro.gravar registro.ler",
}


def confere(nome, certo, viu=""):
    global erros, total
    total += 1
    if not certo:
        erros += 1
        print(f"ERRO  {nome}: {str(viu)[:300]}")


def pedir(metodo, rota, corpo=None, token=None):
    q = urllib.request.Request(API + rota, None if corpo is None else json.dumps(corpo).encode(), {"Authorization": f"Bearer {token}"} if token else {}, method=metodo)
    try:
        with urllib.request.urlopen(q, timeout=20) as r:
            return r.status, json.load(r)
    except urllib.error.HTTPError as e:
        return e.code, json.load(e)


for _ in range(90):
    try:
        pedir("GET", "/v1/saude")
        break
    except OSError:
        time.sleep(1)
entrar = lambda u: pedir("POST", "/v1/login", {"usuario": u, "senha": "senha-de-teste-1"})[1]["dados"]
d = entrar("tudo")
tudo, pouco = d["token"], entrar("pouco")["token"]
confere("validade do token", d["validade_s"] == 60, d["validade_s"])

for opcao, nomes in PARTES.items():
    for n in nomes.split():
        c, j = pedir("POST", "/v1/acoes/" + n, {}, tudo)
        confere(n, c == 404 and j["erro"] == "acao_desligada" and f"({opcao})" in j["mensagem"], (c, j))
c, j = pedir("GET", "/v1/acoes/item.ver?item=PalSphere", None, tudo)
confere("pelo GET também", c == 404 and j["erro"] == "acao_desligada", j)
c, j = pedir("POST", "/v1/acoes/ola.dizer", {}, tudo)
confere("ação de módulo desligada pelo grupo", c == 404 and "(acoes.ola.*.ativa)" in j["mensagem"], j)
confere("sem permissão não fica sabendo", pedir("POST", "/v1/acoes/item.dar", {}, pouco)[0] == 403)

lista = {a["nome"] for a in pedir("GET", "/v1/acoes", None, tudo)[1]["dados"]}
confere("a lista só tem as ligadas", {"core.status", "log.ler", "log.escrever"} <= lista and not lista & set(" ".join(PARTES.values()).split()), sorted(lista))
s = pedir("GET", "/v1/acoes/core.status", None, tudo)[1]["dados"]
esperadas = set(" ".join(PARTES.values()).split())
confere("core.status diz o que está desligado", {a["acao"] for a in s["acoes_desligadas"] if not a["acao"].startswith("ola.")} == esperadas, s["acoes_desligadas"])
confere("os módulos continuam ligados", {"ola", "ola_unreal", "quebrado"} <= {m["modulo"] for m in s["modulos"]["ligados"]}, s["modulos"])
confere("o core não tem gancho", not any(q["modulo"] == "core" for g in s["ganchos"] for q in g["quem"]), s["ganchos"])
c, j = pedir("GET", "/v1/eventos", None, tudo)
confere("rota de eventos", c == 404 and j["erro"] == "eventos_desligados", (c, j))

# --- ajustes de uma ação
confere("log.escrever", pedir("POST", "/v1/acoes/log.escrever", {"dados": {"texto": "um"}}, tudo)[0] == 200)
confere("intervalo", pedir("POST", "/v1/acoes/log.escrever", {"dados": {"texto": "dois"}}, tudo)[0] == 429)
time.sleep(2.1)
confere("intervalo passou", pedir("POST", "/v1/acoes/log.escrever", {"dados": {"texto": "tres"}}, tudo)[0] == 200)
confere("valores", pedir("POST", "/v1/acoes/log.escrever", {"dados": {"texto": "x", "nivel": "erro"}}, tudo)[0] == 400)
confere("padrao", len(pedir("GET", "/v1/acoes/log.ler", None, tudo)[1]["dados"]) == 2)
confere("max", pedir("GET", "/v1/acoes/log.ler?quantos=6", None, tudo)[0] == 400 and pedir("GET", "/v1/acoes/log.ler?quantos=5", None, tudo)[0] == 200)
print(f"Desligado: {total} conferências, {erros} erros")
sys.exit(1 if erros else 0)
