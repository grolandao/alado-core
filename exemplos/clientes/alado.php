<?php
// Cliente da API do alado-core em PHP 8.1+, só com o curl. Entra sozinho e entra de novo quando o token vence.
//
//   $alado = new Alado('http://127.0.0.1:8213', 'loja', getenv('ALADO_SENHA'));
//   $r = $alado->fazer('item.dar', ['jogador' => $uid, 'item' => 'PalSphere', 'quantidade' => 10], "pedido-$id");
//   if ($r['ok']) { ... $r['dados']['entregue'] ... } else { ... $r['erro'] ... }

final class Alado
{
    private ?string $token = null;

    public function __construct(private string $endereco, private string $usuario, private string $senha, private int $espera = 10) {}

    /**
     * Pede uma ação. $id é o número do pedido no seu sistema: repetir com o mesmo id não entrega duas vezes.
     * Sem resposta (codigo 0), repita com o MESMO id: se já tinha sido feito, volta a resposta guardada.
     */
    public function fazer(string $acao, array $dados = [], ?string $id = null): array
    {
        $corpo = ['dados' => (object) $dados] + ($id === null ? [] : ['id' => $id]);
        return $this->comLogin(fn() => $this->http('POST', "/v1/acoes/$acao", $corpo));
    }

    public function eventos(int $desde = 0, int $esperaS = 0): array
    {
        return $this->comLogin(fn() => $this->http('GET', '/v1/eventos?' . http_build_query(['desde' => $desde, 'espera_s' => $esperaS]), null, $esperaS));
    }

    private function comLogin(callable $pedir): array
    {
        for ($vez = 0; ; $vez++) {
            if ($this->token === null) {
                $r = $this->http('POST', '/v1/login', ['usuario' => $this->usuario, 'senha' => $this->senha]);
                if (!($r['ok'] ?? false)) return $r;
                $this->token = $r['dados']['token'];
            }
            $r = $pedir();
            if ($r['codigo'] !== 401 || $vez > 0) return $r;
            $this->token = null; // venceu, ou o servidor reiniciou
        }
    }

    private function http(string $metodo, string $rota, ?array $corpo, int $aMais = 0): array
    {
        $c = curl_init($this->endereco . $rota);
        $cabecalhos = ['Content-Type: application/json'];
        if ($this->token !== null) $cabecalhos[] = "Authorization: Bearer {$this->token}";
        curl_setopt_array($c, [
            CURLOPT_RETURNTRANSFER => true, CURLOPT_CUSTOMREQUEST => $metodo, CURLOPT_HTTPHEADER => $cabecalhos,
            CURLOPT_CONNECTTIMEOUT => 3, CURLOPT_TIMEOUT => $this->espera + $aMais,
        ]);
        if ($corpo !== null) curl_setopt($c, CURLOPT_POSTFIELDS, json_encode($corpo, JSON_THROW_ON_ERROR | JSON_UNESCAPED_UNICODE));
        $texto = curl_exec($c);
        $r = is_string($texto) ? json_decode($texto, true) : null;
        if (!is_array($r)) $r = ['ok' => false, 'erro' => 'sem_resposta', 'mensagem' => curl_error($c)];
        $r['codigo'] = curl_getinfo($c, CURLINFO_RESPONSE_CODE);
        return $r;
    }
}
