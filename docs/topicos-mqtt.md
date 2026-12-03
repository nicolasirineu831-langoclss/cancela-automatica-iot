# Contrato de tópicos MQTT

Os nomes abaixo são a convenção inicial do projeto. Mantenha-os iguais no dashboard e no firmware.

| Tópico | Direção | Payload sugerido |
|---|---|---|
| `cancela/comando` | Dashboard → ESP32 | `{"command":"OPEN"}` ou `{"command":"CLOSE"}` |
| `cancela/estado` | ESP32 → Dashboard | `{"state":"OPEN"}`, `{"state":"CLOSED"}` ou `{"state":"UNKNOWN"}` |
| `cancela/sensor` | ESP32 → Dashboard | `{"motion":true}` ou `{"motion":false}` |
| `cancela/led_verde/estado` | ESP32 → Dashboard | `{"state":true}` ou `{"state":false}` |
| `cancela/led_vermelho/estado` | ESP32 → Dashboard | `{"state":true}` ou `{"state":false}` |
| `esp32/status` | ESP32 → Dashboard | `{"online":true}` |
| `cancela/eventos` | ESP32 → Dashboard | texto ou objeto JSON de evento |

## Observações

- O estado da cancela deve representar uma confirmação do equipamento, nunca apenas o recebimento de um comando.
- O dashboard interpreta os estados `OPEN`/`ABERTA`, `CLOSED`/`FECHADA` e `MOVING`/`EM MOVIMENTO`.
- O firmware de exemplo publica telemetria do sensor e LEDs. Ele não confirma abertura/fechamento porque não aciona o mecanismo.
- Configure ACLs no broker para limitar quais clientes podem publicar e assinar cada tópico.


## Tópico adicional de segurança

- `cancela/seguranca/estado` — estado informado pelo dispositivo de proteção da passagem.

Formato recomendado quando houver hardware de segurança validado:

```json
{
  "state": "free",
  "sensor_installed": true,
  "obstacle": false,
  "close_permitted": true,
  "detail": "Protecao validada e area livre"
}
```

Estados possíveis: `free`, `obstacle`, `blocked`, `fault` e `unknown`. O dashboard só libera o botão FECHAR quando recebe explicitamente `state=free`, `sensor_installed=true`, `obstacle=false` e `close_permitted=true`. Ausência de mensagem, valores incompletos ou estado desconhecido bloqueiam o fechamento.

**Atenção:** o firmware de exemplo publica `unknown`, pois o projeto fornecido só documenta um sensor de movimento comum e não comprova a existência de um dispositivo de proteção contra esmagamento. Não altere esses valores para `free` sem instalar e validar fisicamente o sensor/circuito de segurança.
