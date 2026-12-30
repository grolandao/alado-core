"""Cliente da API do alado-core em Python 3.8+, sem instalar nada. Entra sozinho e entra de novo quando o token vence.

    alado = Alado("http://127.0.0.1:8213", "bot", os.environ["ALADO_SENHA"])
    print(alado.fazer("jogador.listar"))
    for e in alado.eventos():            # para sempre, na ordem em que acontecem
        print(e["nome"], e["dados"])

Num bot assíncrono (discord.py), chame com asyncio.to_thread(alado.fazer, ...).
"""
import json
import time
import urllib.error
import urllib.request


class Alado:
    def __init__(self, endereco, usuario, senha, espera=10):
        self.endereco, self.usuario, self.senha, self.espera = endereco, usuario, senha, espera
        self.token = None

    def fazer(self, acao, dados=None, id=None):
        """Pede uma ação. Com `id`, repetir o mesmo pedido não faz duas vezes: sem resposta, repita com o mesmo id."""
        corpo = {"dados": dados or {}}
        if id is not None:
            corpo["id"] = str(id)
        return self._com_login("POST", f"/v1/acoes/{acao}", corpo)

    def eventos(self, desde=0):
        """Os eventos ainda na memória do servidor, e depois os novos. Guarde e["n"] para continuar de onde parou."""
        partida = None
        while True:
            r = self._com_login("GET", f"/v1/eventos?desde={desde}&espera_s=25", None, 30)
            if not r["ok"]:
                time.sleep(5)
                continue
            d = r["dados"]
            if partida not in (None, d["partida"]):  # o servidor reiniciou e a contagem recomeçou
                partida, desde = d["partida"], 0
                continue
            partida, desde = d["partida"], d["ate"]
            yield from d["eventos"]

    def _com_login(self, metodo, rota, corpo, a_mais=0):
        for vez in (0, 1):
            if self.token is None:
                r = self._http("POST", "/v1/login", {"usuario": self.usuario, "senha": self.senha})
                if not r["ok"]:
                    return r
                self.token = r["dados"]["token"]
            r = self._http(metodo, rota, corpo, a_mais)
            if r["codigo"] != 401:
                return r
            self.token = None  # venceu, ou o servidor reiniciou
        return r

    def _http(self, metodo, rota, corpo, a_mais=0):
        cab = {"Content-Type": "application/json"}
        if self.token:
            cab["Authorization"] = f"Bearer {self.token}"
        q = urllib.request.Request(self.endereco + rota, method=metodo, headers=cab, data=None if corpo is None else json.dumps(corpo).encode())
        try:
            with urllib.request.urlopen(q, timeout=self.espera + a_mais) as s:
                codigo, texto = s.status, s.read()
        except urllib.error.HTTPError as e:
            codigo, texto = e.code, e.read()
        except OSError as e:
            return {"ok": False, "codigo": 0, "erro": "sem_resposta", "mensagem": str(e)}
        try:
            return {**json.loads(texto), "codigo": codigo}
        except ValueError:
            return {"ok": False, "codigo": codigo, "erro": "resposta_invalida", "mensagem": texto[:200].decode("utf-8", "replace")}
