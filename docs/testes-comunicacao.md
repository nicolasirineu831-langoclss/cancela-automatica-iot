# Testes de comunicação e bancada

1. Grave `esp32/firmware/firmware.ino` e abra o Monitor Serial em 115200 baud.
2. Confirme Wi-Fi, MQTT e assinatura de `cancela/comando`.
3. Confirme mensagens em `cancela/estado`, `cancela/sensor`, `cancela/led_verde/estado`, `cancela/led_vermelho/estado`, `esp32/status` e `cancela/seguranca/estado`.
4. Publique `{"command":"OPEN"}` em `cancela/comando`: o firmware deve receber e iniciar abertura.
5. Publique `{"command":"CLOSE"}`: o firmware deve recusar e informar `movement_zone_protection_not_installed`. Isso é intencional nesta montagem.
6. Para verificar o sentido do servo em bancada, remova o braço mecânico e use `esp32/servo_bench_test/servo_bench_test.ino`; envie `O` ou `F` no Monitor Serial.

Não tente fechar a cancela física até a proteção da zona de movimento estar instalada e validada presencialmente.
