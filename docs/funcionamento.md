# Funcionamento das páginas

- **Dashboard:** mostra MQTT, ESP32, sensor, cancela, LEDs e segurança.
- **Controle manual:** ABRIR publica comando MQTT; FECHAR permanece desabilitado nesta montagem por falta de proteção da zona de movimento.
- **Monitoramento:** distância do HC-SR04, LEDs, segurança e mensagens MQTT.
- **Automação:** o sensor de aproximação pode solicitar abertura; não existe fechamento automático enquanto a proteção adequada não estiver instalada e validada.
- **Diagnóstico:** mostra mensagens recebidas por tópico e confirmação dos comandos.
