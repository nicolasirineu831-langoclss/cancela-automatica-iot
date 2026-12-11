# Procedimento de teste: dashboard <-> EMQX <-> ESP32

Marque cada item. Se um item falhar, o diagnóstico indica onde procurar.

| # | Teste | Resultado esperado | Se falhar |
|---|---|---|---|
| 1 | Grave o firmware e abra o Monitor Serial (115200) | `Iniciando sistema`, `Wi-Fi conectado`, `MQTT conectado`, `Inscrito no topico cancela/comando` | Veja a tabela de erros no `esp32/README.md` |
| 2 | Dashboard: Conexão MQTT -> Conectar | Broker "Conectado" | Usuário/senha do dashboard, porta 8084, WSS |
| 3 | Dashboard, aba Diagnóstico | `esp32/status` e `cancela/sensor` "Recebido ao vivo"; chip ESP32 "Conectado" | Se o broker está conectado mas nada chega ao vivo, o problema é o ESP32 (Wi-Fi, credenciais, TLS/horário) |
| 4 | Aproxime/afaste a mão do HC-SR04 | Distância no dashboard acompanha o serial em ~2 s | Pinos TRIG/ECHO, divisor de tensão |
| 5 | Clique ABRIR | Serial: `Comando recebido: OPEN`; servo abre; dashboard: comando "confirmou", cancela Aberta, LED verde ligado, vermelho desligado | "SEM confirmação": o ESP32 não está assinado em `cancela/comando` (ACL) ou está offline |
| 6 | Coloque a mão a < 15 cm e tente FECHAR | Botão bloqueado (obstáculo); se enviar do MQTTX, serial mostra `CLOSE recusado: obstaculo` | Limite `OBSTACLE_ON_CM` |
| 7 | Retire a mão e clique FECHAR | `Comando recebido: CLOSE`; Fechando -> Fechada; LED vermelho ligado | Pino/ângulos do servo |
| 8 | Mão na frente durante o fechamento | Cancela para e reabre (`close_aborted`) | - |
| 9 | Desligue o roteador/hotspot por 30 s e religue | Serial: `ERRO: Wi-Fi desconectado` e depois reconexão automática; dashboard passa a "Sem resposta"/"Desconectado" e volta a "Conectado" | - |
| 10 | Desligue a alimentação do ESP32 | Em até ~45 s o dashboard mostra ESP32 "Desconectado" (Last Will) e valores como desatualizados | Keep alive / LWT |

Teste extra sem o dashboard: no EMQX (Diagnose -> WebSocket Client) ou no MQTTX, assine `#` e publique `{"command":"OPEN"}` em `cancela/comando`.

**Importante:** os testes automáticos feitos durante o desenvolvimento usaram simuladores (firmware compilado no PC com Arduino/ESP32 simulados; dashboard em navegador headless com MQTT simulado). O teste na placa real, na rede do IFPA e no EMQX real precisa ser feito por você com esta lista.
