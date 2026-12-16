# Testes em bancada (sem mecanismo real conectado)
1. Grave esp32/firmware/firmware.ino com secrets.h próprio e abra Monitor Serial a 115200.
2. Confirme Wi-Fi e broker.hivemq.com:1883; o ESP32 solicita assinatura dos comandos no prefixo da equipe.
3. No site, abra Conexão MQTT: broker.hivemq.com, 8884, WSS, /mqtt, usuário e senha vazios.
4. Aguarde status ESP32 Conectado e estado ao vivo do sensor/LEDs (em até alguns segundos).
5. Na aba Controle manual, clique ABRIR e confira a confirmação do ID no monitor e estado comandado do servo. Teste AUTO/MANUAL e sensor de aproximação. FECHAR deve permanecer desabilitado.
6. Desligue o Wi-Fi da placa: o site deve bloquear comandos quando o heartbeat perder validade. Reconecte; aguarde nova sessão e snapshot.
7. Teste o site em outro dispositivo: Client IDs exclusivos evitam que uma aba derrube outra.
8. Confira painel local e OTA apenas em rede confiável. Teste exclusivamente em bancada, sem braço mecânico.
