-- alado.lua: chame o AladoCore de um mod Lua. O core põe este arquivo em Mods/shared/alado/ quando liga, e aí basta:
--
--   local alado = require("alado")
--   alado.chamar("mensagem.anunciar", { texto = "Olá, servidor!" }, function(r) print(r.codigo) end)
--   alado.ouvir("chat.mensagem", function(e) print(e.dados.nome, e.dados.texto) end)
--
-- Chame alado.ouvir no carregamento do mod (é ele que cria o relógio). alado.chamar serve em qualquer lugar.
local alado = {}

-- --- JSON -------------------------------------------------------------------------------------------------
local lista_mt = {}
function alado.lista(t) return setmetatable(t or {}, lista_mt) end -- para mandar uma lista vazia: alado.lista{}
alado.nulo = setmetatable({}, { __tostring = function() return "nulo" end })

local trocas = { ['"'] = '\\"', ["\\"] = "\\\\", ["\n"] = "\\n", ["\r"] = "\\r", ["\t"] = "\\t" }
local function texto(s)
  return '"' .. s:gsub('[%c"\\]', function(c) return trocas[c] or string.format("\\u%04x", c:byte()) end) .. '"'
end

function alado.para_json(v, fundo)
  fundo = (fundo or 0) + 1
  if fundo > 50 then error("alado: tabela dentro dela mesma") end
  local t = type(v)
  if v == nil or v == alado.nulo then return "null" end
  if t == "boolean" then return tostring(v) end
  if t == "string" then return texto(v) end
  if t == "number" then
    if v ~= v or v == math.huge or v == -math.huge then error("alado: número inválido") end
    return math.type(v) == "integer" and tostring(v) or (string.format("%.14g", v):gsub(",", "."))
  end
  if t ~= "table" then error("alado: não dá para mandar " .. t) end
  local r = {}
  if #v > 0 or getmetatable(v) == lista_mt then
    for i = 1, #v do r[i] = alado.para_json(v[i], fundo) end
    return "[" .. table.concat(r, ",") .. "]"
  end
  for k, x in pairs(v) do r[#r + 1] = texto(tostring(k)) .. ":" .. alado.para_json(x, fundo) end
  return "{" .. table.concat(r, ",") .. "}"
end

local volta = { b = "\b", f = "\f", n = "\n", r = "\r", t = "\t" }
local valor
local function pular(s, i) return s:find("[^ \n\r\t]", i) or #s + 1 end
local function ler_texto(s, i)
  local r = {}
  while true do
    local a = s:find('["\\]', i)
    if not a then error("alado: JSON cortado") end
    r[#r + 1] = s:sub(i, a - 1)
    if s:sub(a, a) == '"' then return table.concat(r), a + 1 end
    local c = s:sub(a + 1, a + 1)
    if c == "u" then
      local n = tonumber(s:sub(a + 2, a + 5), 16)
      i = a + 6
      if n >= 0xD800 and n < 0xDC00 and s:sub(i, i + 1) == "\\u" then
        n = 0x10000 + (n - 0xD800) * 0x400 + (tonumber(s:sub(i + 2, i + 5), 16) - 0xDC00)
        i = i + 6
      end
      r[#r + 1] = utf8.char(n)
    else
      r[#r + 1] = volta[c] or c
      i = a + 2
    end
  end
end
function valor(s, i)
  i = pular(s, i)
  local c = s:sub(i, i)
  if c == '"' then return ler_texto(s, i + 1) end
  if c == "{" or c == "[" then
    local r, fim = c == "[" and alado.lista({}) or {}, c == "{" and "}" or "]"
    i = pular(s, i + 1)
    if s:sub(i, i) == fim then return r, i + 1 end
    while true do
      local k, v
      if c == "{" then
        k, i = ler_texto(s, pular(s, i) + 1)
        i = pular(s, i) + 1
      else
        k = #r + 1
      end
      v, i = valor(s, i)
      r[k] = v == nil and c == "[" and alado.nulo or v
      i = pular(s, i)
      local d = s:sub(i, i)
      i = i + 1
      if d == fim then return r, i end
      if d ~= "," then error("alado: JSON inválido") end
    end
  end
  if s:sub(i, i + 3) == "true" then return true, i + 4 end
  if s:sub(i, i + 4) == "false" then return false, i + 5 end
  if s:sub(i, i + 3) == "null" then return nil, i + 4 end
  local a, b = s:find("^-?[%d.eE+-]+", i)
  if not a then error("alado: JSON inválido") end
  local n = s:sub(a, b)
  return math.tointeger(tonumber(n)) or tonumber(n), b + 1
end
function alado.de_json(s) return (valor(s, 1)) end

-- --- Ações ------------------------------------------------------------------------------------------------

-- Já dentro da thread do jogo (ExecuteInGameThread, RegisterHook): devolve a resposta na hora.
-- r = { ok, codigo, dados } ou { ok = false, codigo, erro, mensagem }
function alado.agora(nome, dados)
  if type(Alado_Chamar) ~= "function" then
    return { ok = false, codigo = 503, erro = "sem_core", mensagem = "o AladoCore não está ligado" }
  end
  return alado.de_json(Alado_Chamar(nome, alado.para_json(dados or {})))
end

-- De qualquer lugar: vai para a thread do jogo e entrega a resposta em depois(r), se houver
function alado.chamar(nome, dados, depois)
  ExecuteInGameThread(function()
    local r = alado.agora(nome, dados)
    if depois then depois(r) end
  end)
end

-- --- Log ----------------------------------------------------------------------------------------------------
-- local log = alado.log("MeuMod")
-- log.info("ligou")                              logs/lua-MeuMod-<dia>.log (também: log.erro, log.aviso, log.detalhe)
-- log.registrar("compra", { valor = 10 })        logs/registros/compra-<dia>.jsonl
function alado.log(nome)
  local l = {}
  for _, nivel in ipairs({ "erro", "aviso", "info", "detalhe" }) do
    l[nivel] = function(t) alado.chamar("log.escrever", { texto = tostring(t), nivel = nivel, nome = nome }) end
  end
  function l.registrar(tipo, dados) alado.chamar("registro.gravar", { tipo = tipo, dados = dados, nome = nome }) end
  return l
end

-- --- Eventos ----------------------------------------------------------------------------------------------
local ouvintes, desde = nil, -1

local function serve(padrao, nome)
  return padrao == "*" or padrao == nome or (padrao:sub(-2) == ".*" and nome:sub(1, #padrao - 1) == padrao:sub(1, -2))
end

-- f(evento), com evento = { n, nome, quando, dados }. padrao aceita "jogador.*" e "*"
function alado.ouvir(padrao, f)
  if ouvintes then ouvintes[#ouvintes + 1] = { padrao, f } return end
  ouvintes = { { padrao, f } }
  LoopAsync(200, function()
    ExecuteInGameThread(function()
      if type(Alado_Eventos) ~= "function" then return end
      local r = alado.de_json(Alado_Eventos(desde))
      if not r.ate then return end
      desde = r.ate
      for _, e in ipairs(r.eventos) do
        for _, o in ipairs(ouvintes) do
          if serve(o[1], e.nome) then
            local certo, erro = pcall(o[2], e)
            if not certo then print("[alado] erro ouvindo " .. e.nome .. ": " .. tostring(erro) .. "\n") end
          end
        end
      end
    end)
    return false
  end)
end

return alado
