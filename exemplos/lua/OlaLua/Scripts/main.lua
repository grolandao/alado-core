-- OlaLua: um mod Lua que usa o AladoCore. Copie a pasta OlaLua para Mods/: o enabled.txt dela já liga o mod.
local alado = require("alado")

alado.ouvir("core.pronto", function(e)
  print("[OlaLua] core " .. e.dados.versao .. " pronto\n")
  alado.chamar("item.buscar", { texto = "esfera", quantos = 3 }, function(r)
    for _, i in ipairs(r.dados or {}) do print("[OlaLua] " .. i.id .. " = " .. i.nome .. "\n") end
  end)
end)

alado.ouvir("jogador.pronto", function(e)
  alado.chamar("mensagem.anunciar", { texto = e.dados.nome .. " entrou no servidor", onde = "chat" })
end)
