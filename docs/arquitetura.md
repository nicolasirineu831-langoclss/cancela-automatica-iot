# Arquitetura
Dashboard GitHub Pages (HiveMQ WSS :8884/mqtt) ↔ broker.hivemq.com ↔ ESP32 (MQTT TCP :1883). O painel web/OTA utiliza a rede local. O broker público serve apenas a demonstração de bancada. A sessão e o ID dos comandos evitam confirmação indevida, não autenticam o dispositivo.
