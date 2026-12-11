# Contrato de tópicos MQTT

Os nomes e formatos abaixo são idênticos em `js/config.js` (dashboard) e `esp32/firmware/firmware.ino` (firmware).
Se mudar um tópico, mude nos dois lugares.

| Tópico | Direção | Retido | Payload |
|---|---|---|---|
| `cancela/comando` | Dashboard → ESP32 | não | `{"command":"OPEN"}` ou `{"command":"CLOSE"}` (o dashboard também envia `source` e `timestamp`). O firmware aceita também o texto puro `OPEN` / `CLOSE`. |
| `cancela/estado` | ESP32 → Dashboard | sim | `{"state":"CLOSED\|OPENING\|OPEN\|CLOSING","angle":90}` |
| `cancela/sensor` | ESP32 → Dashboard | não | `{"distance_cm":23.4,"valid":true}` ou `{"distance_cm":null,"valid":false}` (sem eco). O dashboard também aceita um número puro (`23.4`). |
| `cancela/led_verde/estado` | ESP32 → Dashboard | sim | `{"state":true}` / `{"state":false}` (estado real do pino) |
| `cancela/led_vermelho/estado` | ESP32 → Dashboard | sim | `{"state":true}` / `{"state":false}` |
| `esp32/status` | ESP32 → Dashboard | sim | `{"online":true,"ip":"...","rssi":-58,"uptime_s":120,"fw":"2.0.0"}` a cada 10 s. Last Will (broker publica se o ESP32 cair): `{"online":false}` |
| `cancela/eventos` | ESP32 → Dashboard | não | `{"event":"command_received","command":"OPEN","uptime_s":12}`. Eventos: `esp32_connected`, `command_received`, `command_invalid`, `command_unknown`, `already_open`, `already_closed`, `close_rejected` (com `reason`), `close_aborted`, `obstacle_detected`, `obstacle_cleared`, `sensor_fault`. |
| `cancela/seguranca/estado` | ESP32 → Dashboard | sim | `{"state":"free\|obstacle\|fault","sensor_installed":true,"obstacle":false,"close_permitted":true,"distance_cm":60.0,"detail":"..."}` |

## Regras de interpretação no dashboard

- **Valor retido não é valor ao vivo.** Mensagens retidas entregues ao assinar mostram o último estado conhecido, mas só mensagens não retidas provam que o ESP32 está falando agora. Sem mensagens ao vivo por 25 s, o dashboard mostra o ESP32 como "Sem resposta" e marca cancela, LEDs e sensor como desatualizados.
- Leitura do sensor sem atualização por 8 s é mostrada como "Sensor sem resposta".
- O dashboard só libera FECHAR com ESP32 ao vivo e `state=free`, `sensor_installed=true`, `obstacle=false` e `close_permitted=true`. O firmware também recusa o CLOSE localmente.
- Nunca publique `cancela/comando` com a flag *retain*: o ESP32 repetiria o comando a cada reconexão.
- Configure ACLs no EMQX: o usuário do dashboard só precisa publicar em `cancela/comando` e assinar os demais; o usuário do ESP32 faz o inverso.
