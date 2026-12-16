# Contrato MQTT v2.4.0

Prefixo de todos os tópicos: `ifpa/braganca/info25/cancela-nicolas831`. Acrescente cada sufixo da tabela ao prefixo, com uma barra. Site: MQTT.js por WSS em broker.hivemq.com:8884/mqtt. ESP32: PubSubClient TCP em broker.hivemq.com:1883.

| Sufixo | Direção | Retenção | Payload |
|---|---|---|---|
| comando | site → ESP32 | não, QoS1 | JSON com command, request_id, session, issued_uptime_s |
| estado | ESP32 → site | sim | {"state":"OPEN","angle":0} |
| sensor | ESP32 → site | não | {"distance_cm":23.4,"valid":true} |
| led_verde/estado | ESP32 → site | sim | {"state":true} |
| led_vermelho/estado | ESP32 → site | sim | {"state":false} |
| esp32/status | ESP32 → site | sim | {"online":true,"uptime_s":120,"session":"ABCDEF1234567890-00000001","fw":"2.4.0"} |
| eventos | ESP32 → site | não | {"event":"command_accepted","command":"OPEN","request_id":"id-original","session":"sessao-original","reason":"opening_requested"} |
| seguranca/estado | ESP32 → site | sim | demo_mode, obstacle, close_permitted e state (demo_wait, demo_ready, obstacle ou fault) |
| modo | ESP32 → site | sim | {"mode":"AUTO"} ou {"mode":"MANUAL"} |

O comando deve usar a sessão atual recebida em heartbeat não retido e tempo de atividade estimado a partir de uptime_s (não depende de NTP). Sessões antigas, payloads inválidos e comandos fora da janela de validade são rejeitados; pequenos reenvios do mesmo ID recebem o resultado em cache. O site usa o mesmo ID e sessão na confirmação. Texto puro e JSON antigos sem identificação não são mais aceitos.

O Last Will publica {"online":false}. O heartbeat online é periódico (5 s); dados antigos retidos não habilitam controles. Sem heartbeat por 25 s, comandos ficam bloqueados. O firmware publica estados completos periodicamente, além das mudanças.

CLOSE solicita movimentação apenas na maquete aberta e após cinco segundos sem aproximação; OPEN solicita a abertura comandada do servo e não comprova posição mecânica.
