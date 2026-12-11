# Arquitetura do sistema

```text
Dashboard (GitHub Pages)  --WSS 8084 /mqtt-->  Broker EMQX Cloud  <--MQTT TLS 8883--  ESP32
                                                                                         |
                                                                       HC-SR04, servo, LED verde, LED vermelho
```

## Firmware (duas partes independentes)

- **Loop principal:** lê o HC-SR04 a cada 100 ms (mediana de 3), move o servo em passos de 1° sem bloquear, controla LEDs, decide obstáculo/falha e executa comandos.
- **Tarefa de rede (FreeRTOS):** Wi-Fi, NTP, TLS e MQTT. Reconecta sozinha com espera crescente (5 s a 60 s). As duas partes conversam por filas, então uma queda de Wi-Fi/MQTT não para sensor, servo nem LEDs. Ao reconectar, o firmware republica estado, LEDs, segurança e sensor.

## Fluxo de comando

1. O dashboard publica `{"command":"OPEN"}` em `cancela/comando`.
2. O ESP32 recebe, publica o evento `command_received` e move o servo (`OPENING` -> `OPEN`).
3. O dashboard considera o comando confirmado ao ver `command_received` (ou a mudança de estado). Sem resposta em 5 s, mostra "SEM confirmação do ESP32".

## Fluxo de monitoramento

O ESP32 publica distância (a cada 2 s ou variação >= 2 cm), estado da cancela, LEDs e segurança apenas quando mudam, e o status (heartbeat) a cada 10 s. O dashboard separa visualmente: broker MQTT, ESP32, sensor, cancela e LEDs.
