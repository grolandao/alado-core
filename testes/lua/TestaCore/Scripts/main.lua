-- TestaCore: confere, de dentro do jogo, o Lua, o gancho e o chat sem precisar de jogador.
local alado = require("alado")
local function diga(t) print("[TESTE] " .. t .. "\n") end
local vistos, feito = {}, false
alado.ouvir("*", function(e) vistos[e.nome] = (vistos[e.nome] or 0) + 1 end)
alado.ouvir("core.pronto", function() error("erro de propósito no Lua") end)
diga(alado.agora("core.status").codigo == 503 and "ok antes de ligar" or "FALHA antes de ligar")
local ida = { a = { 1, 2.5, "ç\"\\\n🦅" }, b = true, c = alado.lista({}), d = { x = -3 } }
local v = alado.de_json(alado.para_json(ida))
diga((v.a[1] == 1 and v.a[2] == 2.5 and v.a[3] == ida.a[3] and v.b and #v.c == 0 and v.d.x == -3) and "ok json" or "FALHA json")
diga(alado.de_json('"\\ud83e\\udd85\\u00e7"') == "🦅ç" and "ok unicode" or "FALHA unicode")

local n = 0
LoopAsync(1000, function()
  n = n + 1
  if n < 12 or feito then return feito end
  feito = true
  diga("fora da thread do jogo: " .. alado.agora("core.status").erro)
  ExecuteInGameThread(function()
    local r = alado.agora("item.ver", { item = "palsphere" })
    diga("item.ver " .. r.codigo .. " " .. tostring(r.dados and r.dados.id) .. " " .. tostring(r.dados and r.dados.nome) .. " pilha " .. tostring(r.dados and r.dados.pilha))
    r = alado.agora("item.dar", { jogador = "ninguem", item = "PalSphere" })
    diga("item.dar sem jogador " .. r.codigo .. " " .. r.erro)
    r = alado.agora("mensagem.anunciar", { texto = "teste 🦅 ação", onde = "chat" })
    diga("anunciar no chat " .. r.codigo)
    r = alado.agora("mensagem.anunciar", { texto = "teste na tela" })
    diga("anunciar na tela " .. r.codigo)
    -- O objeto padrão da classe: o módulo ola segura "!ola" antes de o jogo ver
    local pc = StaticFindObject("/Script/Pal.Default__PalPlayerController")
    pc:EnterChat_Receive("!ola", 1)
    diga("log " .. alado.agora("log.escrever", { texto = "linha do Lua", nome = "TestaCore" }).codigo .. " registro " .. alado.agora("registro.gravar", { tipo = "teste", dados = { a = 1, senha = "x" }, nome = "TestaCore" }).codigo)
    r = alado.agora("core.status")
    for _, g in ipairs(r.dados.ganchos) do diga("gancho " .. g.funcao .. " chamadas " .. g.chamadas .. " canceladas " .. g.canceladas) end
    for _, m in ipairs(r.dados.modulos.ligados) do diga("ligado " .. m.modulo) end
    for _, m in ipairs(r.dados.modulos.desligados) do diga("desligado " .. m.modulo .. ": " .. m.motivo) end
    local l = {}
    for k, q in pairs(vistos) do l[#l + 1] = k .. "=" .. q end
    table.sort(l)
    diga("eventos " .. table.concat(l, " "))
    diga("fim")
  end)
  return true
end)
