# Segurança

## Credenciais e certificados

- O dashboard recebe a senha MQTT digitada na tela; não coloque credenciais no JavaScript público. O ESP32 lê Wi-Fi e MQTT de `esp32/firmware/secrets.h`, ignorado pelo Git.
- O firmware valida TLS com o certificado raiz em `ca_cert.h` e sincroniza o horário por NTP. `TLS_INSECURE_DEBUG` deve permanecer em `0`.
- Use Client IDs diferentes para dashboard e ESP32.

## Limite físico desta montagem

- O único HC-SR04 está voltado para detectar a aproximação do veículo. Ele não monitora toda a zona de movimento da cancela.
- Portanto, o firmware publica `state=unknown`, `sensor_installed=false`, `close_permitted=false` e recusa todo comando `CLOSE`. O dashboard também bloqueia FECHAR.
- O modo automático pode solicitar abertura, mas nunca fecha automaticamente nesta configuração.
- O servo não possui realimentação de posição: ABERTA/FECHADA representa o ângulo comandado, não uma confirmação mecânica.
- Para habilitar fechamento, um responsável técnico deve instalar e validar dispositivos apropriados de proteção da zona de movimento, fim de curso e parada de emergência. O HC-SR04 não substitui sensores de segurança certificados.
- Para testes de direção do servo, remova o braço mecânico do eixo e use o sketch de bancada.
- Alimente o servo com fonte adequada e GND comum ao ESP32. O ECHO do HC-SR04 pode fornecer 5 V: use divisor de tensão antes do GPIO do ESP32.
