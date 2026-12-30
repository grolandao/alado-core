#!/usr/bin/env python3
"""Bateria da API contra um servidor de TESTE no ar, sem precisar de jogador. Usa testes/config.json.

    python3 testes/api.py [http://127.0.0.1:8213] [itens.json]
"""
import http.client
import json
import os
import sys
import threading
import time
import urllib.parse

API = urllib.parse.urlparse(sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:8213")
erros = total = 0


def confere(nome, certo, viu=""):
    global erros, total
    total += 1
    if not certo:
        erros += 1
        print(f"ERRO  {nome}: {str(viu)[:300]}")


class Cliente:
    """Uma conexão que fica aberta"""

    def __init__(self, token=None):
        self.c, self.token = http.client.HTTPConnection(API.hostname, API.port, timeout=40), token

    def __call__(self, metodo, rota, corpo=None, cru=None):
        cab = {"Authorization": f"Bearer {self.token}"} if self.token else {}
        self.c.request(metodo, rota, body=cru if cru is not None else None if corpo is None else json.dumps(corpo), headers=cab)
        r = self.c.getresponse()
        t = r.read()
        return r.status, json.loads(t), r.headers


def esperar():
    for _ in range(90):
        try:
            return Cliente()("GET", "/v1/saude")
        except OSError:
            time.sleep(1)
    sys.exit("a API não respondeu")


confere("saude", esperar()[0] == 200)
s = Cliente()


def entrar(u, senha="senha-de-teste-1"):
    return s("POST", "/v1/login", {"usuario": u, "senha": senha})


# --- login
c, j, _ = entrar("tudo")
confere("login", c == 200 and len(j["dados"]["token"]) >= 32, j)
tudo = Cliente(j["dados"]["token"])
pouco = Cliente(entrar("pouco")[1]["dados"]["token"])
confere("sem token", s("GET", "/v1/acoes")[0] == 401)
confere("cabecalho 401", s("GET", "/v1/acoes")[2]["WWW-Authenticate"] == "Bearer")
confere("token inventado", Cliente("a" * 64)("GET", "/v1/acoes")[0] == 401)
confere("inativo não entra", entrar("inativo")[0] == 401)
confere("quem não existe", entrar("ninguem")[0] == 401)
confere("login torto", s("POST", "/v1/login", {"usuario": 1})[0] == 400)
confere("rota desconhecida", s("GET", "/nada")[1]["erro"] == "rota_desconhecida")
codigos = [entrar("bloqueia", "errada-errada-1")[0] for _ in range(6)]
confere("bloqueio", codigos[:4] == [401] * 4 and codigos[-1] == 429, codigos)
confere("bloqueado mesmo com a senha certa", entrar("bloqueia")[0] == 429)

# --- ações
c, j, _ = tudo("GET", "/v1/acoes")
nomes = {a["nome"] for a in j["dados"]}
if os.environ.get("ACOES"):  # para scripts/gerar-acoes.py
    json.dump(j["dados"], open(os.environ["ACOES"], "w"), ensure_ascii=False)
confere("lista", {"core.status", "jogador.teleportar", "item.dar", "mensagem.avisar", "ola.dizer", "ola_unreal.contar"} <= nomes, sorted(nomes))
confere("a interna não aparece", "quebrado.interna" not in nomes and "lanca.sobra" not in nomes)
confere("a interna não roda", tudo("POST", "/v1/acoes/quebrado.interna", {})[0] == 404)
c, j, _ = pouco("GET", "/v1/acoes")
confere("lista só o permitido", {a["nome"] for a in j["dados"]} == {"item.buscar", "item.ver"}, j)
confere("sem permissão", pouco("GET", "/v1/acoes/core.status")[0] == 403)
c, st, _ = tudo("GET", "/v1/acoes/core.status")
confere("status", c == 200 and st["dados"]["versao"], st)
print("status:", json.dumps({k: v for k, v in st["dados"].items() if k != "ganchos"}, ensure_ascii=False))
confere("jogadores", tudo("GET", "/v1/acoes/jogador.listar")[1]["dados"] == [])
c, j, _ = tudo("GET", "/v1/acoes/guilda.listar")
confere("guildas", c == 200 and isinstance(j["dados"], list), j)
print("guildas:", len(j["dados"]))
confere("busca com acento e número na url", len(tudo("GET", "/v1/acoes/item.buscar?texto=" + urllib.parse.quote("poção") + "&quantos=3")[1]["dados"]) == 3)
confere("GET em ação que muda", tudo("GET", "/v1/acoes/item.dar?item=PalSphere")[0] == 405)
confere("ação que não existe", tudo("POST", "/v1/acoes/nada.nada", {})[0] == 404)
for d, cod in [({}, 400), ({"jogador": "Fulano", "item": "PalSphere"}, 409), ({"jogador": "0" * 31 + "1", "item": "PalSphere"}, 409), ({"jogador": 5, "item": "PalSphere"}, 400)]:
    c, j, _ = tudo("POST", "/v1/acoes/item.dar", {"dados": d})
    confere(f"item.dar {d}", c == cod, (c, j))
for n, d, cod in [("mensagem.anunciar", {"texto": "oi", "onde": "lua"}, 400), ("mensagem.anunciar", {"texto": "x" * 5000}, 400), ("mensagem.anunciar", {"texto": "oi", "sobra": 1}, 400),
                  ("item.ver", {"item": "NaoExiste"}, 404), ("item.ver", {"item": "a b"}, 400), ("guilda.renomear", {"guilda": "F" * 32, "nome": "x"}, 404), ("mensagem.anunciar", {"texto": "olá 🦅"}, 200)]:
    c, j, _ = tudo("POST", "/v1/acoes/" + n, {"dados": d})
    confere(f"{n} {str(d)[:60]}", c == cod, (c, j))
confere("ação que muda aceita só objeto", tudo("POST", "/v1/acoes/mensagem.anunciar", {"dados": [1]})[0] == 400)
confere("json quebrado", tudo("POST", "/v1/acoes/item.ver", cru="{oi")[0] == 400)
confere("campo a mais", tudo("POST", "/v1/acoes/item.ver", {"dado": {}})[0] == 400)
confere("corpo grande", Cliente(tudo.token)("POST", "/v1/acoes/item.ver", cru='{"dados":{"item":"' + "a" * 100000 + '"}}')[0] == 413)

# --- consultas e log
c, j, _ = tudo("GET", "/v1/acoes/pal.buscar?texto=anubis")
confere("pal.buscar", c == 200 and any(p["especie"] == "Anubis" for p in j["dados"]), j)
c, j, _ = tudo("GET", "/v1/acoes/jogador.buscar?texto=a")  # o mundo de teste pode ter guildas de quem já entrou
confere("jogador.buscar", c == 200 and all("a" in x["nome"].lower() and x["uid"] for x in j["dados"]), j)
confere("jogador.buscar sem ninguém", tudo("GET", "/v1/acoes/jogador.buscar?texto=zz-ninguem-zz")[1]["dados"] == [])
for n in ("jogador.ver", "jogador.inventario", "jogador.time", "jogador.caixa", "item.contar"):
    c, j, _ = tudo("GET", f"/v1/acoes/{n}?jogador=Fulano" + ("&item=PalSphere" if n == "item.contar" else ""))
    confere(n + " de quem não está", c == 409 and j["erro"] == "jogador_offline", j)
confere("log.escrever", tudo("POST", "/v1/acoes/log.escrever", {"dados": {"texto": "linha\nda api", "nome": "teste"}})[0] == 200)
confere("log.escrever fora da pasta", tudo("POST", "/v1/acoes/log.escrever", {"dados": {"texto": "x", "nome": "../x"}})[0] == 400)
c, j, _ = tudo("GET", "/v1/acoes/log.ler?modulo=api-teste")
confere("log.ler", j["dados"][-1]["texto"] == "linha da api", j)
confere("registro.gravar", tudo("POST", "/v1/acoes/registro.gravar", {"dados": {"tipo": "teste_api", "dados": {"valor": 7, "senha": "segredo"}}})[0] == 200)
time.sleep(0.3)
c, j, _ = tudo("GET", "/v1/acoes/registro.ler?tipo=teste_api&quantos=1")
confere("registro.ler", j["dados"][0]["dados"] == {"valor": 7, "senha": "***"} and j["dados"][0]["modulo"] == "api-tudo", j)
confere("registro.ler fora da pasta", tudo("GET", "/v1/acoes/registro.ler?tipo=..%2Fx")[1]["dados"] == [])
c, j, _ = tudo("GET", "/v1/acoes/registro.ler?tipo=api&quantos=1000")
confere("a API registra o que fez", any(x["dados"]["acao"] == "item.dar" and x["dados"]["codigo"] == 409 for x in j["dados"]), j)

# --- módulo que falha
confere("ação que lança", tudo("POST", "/v1/acoes/quebrado.acao", {})[0] == 500)
confere("ação com tipo errado", tudo("POST", "/v1/acoes/quebrado.tipo", {})[0] == 500)
confere("ação em círculo", tudo("POST", "/v1/acoes/quebrado.circulo", {})[0] == 500)
confere("o relógio dele segue", tudo("GET", "/v1/acoes/quebrado.vezes")[1]["dados"] > 0)
confere("módulo com Unreal", tudo("GET", "/v1/acoes/ola_unreal.contar")[0] == 200)

# --- mesmo id não faz duas vezes
um = f"teste-{time.time()}"
a = tudo("POST", "/v1/acoes/mensagem.anunciar", {"id": um, "dados": {"texto": "uma vez"}})
b = tudo("POST", "/v1/acoes/mensagem.anunciar", {"id": um, "dados": {"texto": "uma vez"}})
confere("id repetido", a[0] == b[0] == 200 and not a[1].get("repetido") and b[1].get("repetido"), (a, b))
confere("id com outro conteúdo", tudo("POST", "/v1/acoes/mensagem.anunciar", {"id": um, "dados": {"texto": "outra"}})[0] == 409)

# --- eventos
c, j, _ = tudo("GET", "/v1/eventos?quantos=1000")
confere("eventos", c == 200 and any(e["nome"] == "core.pronto" for e in j["dados"]["eventos"]), j)
confere("eventos sem permissão vêm vazios", pouco("GET", "/v1/eventos")[1]["dados"]["eventos"] == [])
confere("desde torto", tudo("GET", "/v1/eventos?desde=-1")[0] == 400)
t = time.time()
r = tudo("GET", f"/v1/eventos?desde={j['dados']['ate']}&espera_s=2")
confere("espera por evento", r[0] == 200 and (r[1]["dados"]["eventos"] or 1.5 < time.time() - t < 4), (time.time() - t, r[1]))

# --- muitos ao mesmo tempo
tempos, ruins = [], []


def martelar(quantos):
    x = Cliente(tudo.token)
    for _ in range(quantos):
        t = time.time()
        c, j, _ = x("GET", "/v1/acoes/item.buscar?texto=esfera")
        tempos.append(time.time() - t)
        if c != 200 and c != 503:
            ruins.append((c, j))


ts = [threading.Thread(target=martelar, args=(50,)) for _ in range(20)]
t = time.time()
[x.start() for x in ts]
[x.join() for x in ts]
tempos.sort()
print(f"1000 pedidos de 20 clientes: {time.time() - t:.1f} s, metade em até {tempos[len(tempos) // 2] * 1000:.0f} ms, 99% em até {tempos[int(len(tempos) * .99)] * 1000:.0f} ms")
confere("simultâneos", len(tempos) == 1000 and not ruins, ruins[:3])

# --- taxas e horário
tudo = Cliente(tudo.token)


def fazer(nome, dados=None):
    c, j, _ = tudo("POST", "/v1/acoes/" + nome, {"dados": dados or {}})
    return c, j.get("dados")


taxas = {x["taxa"]: x for x in fazer("mundo.taxas")[1]}
confere("as cinco taxas", set(taxas) == {"xp", "spawn", "drop", "coleta", "captura"} and all(x["base"] >= 0 for x in taxas.values()), taxas)
for nome, x in taxas.items():
    c, r = fazer("mundo.mudar_taxa", {"taxa": nome, "multiplicador": 2, "nome": "a"})
    confere(nome + " em dobro", c == 200 and abs(r["valor"] - x["base"] * 2) < 1e-3, r)
    c, r = fazer("mundo.mudar_taxa", {"taxa": nome, "multiplicador": 0.5, "nome": "b"})
    confere(nome + " com dois pedidos", c == 200 and abs(r["valor"] - x["base"]) < 1e-3 and len(r["pedidos"]) == 2, r)
    fazer("mundo.mudar_taxa", {"taxa": nome, "multiplicador": 1, "nome": "a"})
    c, r = fazer("mundo.mudar_taxa", {"taxa": nome, "multiplicador": 1, "nome": "b"})
    confere(nome + " de volta", c == 200 and abs(r["valor"] - x["base"]) < 1e-3 and not r["pedidos"], r)
fazer("mundo.mudar_taxa", {"taxa": "xp", "multiplicador": 2, "minutos": 0.02})
time.sleep(3)
confere("o pedido vence sozinho", {x["taxa"]: x for x in fazer("mundo.taxas")[1]}["xp"]["multiplicador"] == 1)
confere("taxa que não existe", fazer("mundo.mudar_taxa", {"taxa": "nada", "multiplicador": 2})[0] == 400)
for h in (0, 12):
    c, r = fazer("mundo.mudar_horario", {"hora": h})
    confere(f"hora {h}", c == 200 and r["agora"]["hora"] == h, r)
confere("hora 24", fazer("mundo.mudar_horario", {"hora": 24})[0] == 400)
for nome in ("jogador.atributos", "jogador.dar_xp", "jogador.mudar_nivel", "jogador.mudar_atributos", "jogador.redistribuir"):
    c, _ = fazer(nome, {"jogador": "ninguem", "quantidade": 1} if nome.endswith("xp") else {"jogador": "ninguem", "nivel": 2} if nome.endswith("nivel") else {"jogador": "ninguem"})
    confere(nome + " sem o jogador", c in (400, 404, 409), c)

# --- todos os itens da tabela existem no jogo?
if len(sys.argv) > 2:
    ids, falta, pilha0 = list(json.load(open(sys.argv[2]))), [], []

    def ver(parte):
        x = Cliente(tudo.token)
        for i in parte:
            c, j, _ = x("GET", "/v1/acoes/item.ver?item=" + urllib.parse.quote(i))
            if c != 200:
                falta.append(i)
            elif not j["dados"]["pilha"]:
                pilha0.append(i)

    ts = [threading.Thread(target=ver, args=(ids[k::6],)) for k in range(6)]
    [x.start() for x in ts]
    [x.join() for x in ts]
    print(f"itens: {len(ids)} na tabela, {len(falta)} que o jogo não conhece, {len(pilha0)} sem pilha")
    if os.environ.get("FALTA"):
        json.dump(sorted(falta), open(os.environ["FALTA"], "w"))

tudo = Cliente(tudo.token)  # a outra conexão ficou parada mais de 5 s e o servidor fechou
confere("sair", tudo("POST", "/v1/sair", {})[0] == 200 and tudo("GET", "/v1/acoes")[0] == 401)
print(f"API: {total} conferências, {erros} erros")
sys.exit(1 if erros else 0)
