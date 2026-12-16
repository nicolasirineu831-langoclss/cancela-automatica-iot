# Firmware ESP32 — Cancela IoT IFPA

1. Abra **esp32/firmware/firmware.ino** na Arduino IDE. O sketch é autossuficiente e contém as configurações Wi-Fi, MQTT e protocolo. O arquivo de firmware antigo duplicado foi removido.
2. Instale o pacote de placas ESP32 da Espressif Systems. Instale **PubSubClient 2.8+**, **ESP32Servo** compatível com o pacote de placas e **ArduinoJson 7.x**.
3. Preencha WIFI_SSID e WIFI_PASSWORD no início do próprio firmware.ino para a rede Wi-Fi de 2,4 GHz. Edite também WEB_USER/WEB_PASSWORD com senha exclusiva para o painel local. Para HiveMQ público deixe MQTT_USE_TLS=0, host broker.hivemq.com, porta 1883 e usuário/senha MQTT vazios.
4. Confira os pinos reais, compile e grave para seu modelo ESP32. Os pinos foram preservados da última versão do repositório:

| Sinal | GPIO |
|---|---:|
| HC-SR04 TRIG | 14 |
| HC-SR04 ECHO | 27 |
| Servo | 26 |
| LED verde | 32 |
| LED vermelho | 33 |

Ângulo fechado: 90°; aberto: 0°. Teste com o braço mecânico removido do eixo. O ECHO precisa de adequação de tensão à entrada de 3,3 V; use montagem validada e alimentação do servo adequada. A placa não tem sensor de confirmação de posição mecânica.

5. Monitor Serial em **115200**. Procure Wi-Fi conectado, IP, conexão MQTT e solicitação de assinatura do comando.
6. O HiveMQ TCP não depende de NTP. A validade dos comandos usa o tempo de atividade recebido no heartbeat e um identificador de sessão. Um broker privado TLS é opcional: altere host, porta, MQTT_USE_TLS=1, autenticação e CA do deployment na constante do sketch; nesse caso NTP é necessário para validar o certificado.

## Diagnóstico
| Resultado | Próximo passo |
|---|---|
| Wi-Fi OFF | Verifique rede 2,4 GHz, SSID/senha e alcance. |
| MQTT rc=-2/-4 | Verifique host, portas, rede/firewall e disponibilidade do broker. Se TLS privado, confira NTP e CA. |
| MQTT rc=4/5 | Confira autenticação/ACL; no HiveMQ público usuário e senha ficam vazios. |
| Broker conectado, ESP32 sem resposta | Confira se foi gravado este firmware e ambos usam host e prefixo dos tópicos iguais. |
| ESP32 online, sem confirmação | Confira aba Conexão MQTT, Monitor Serial e mensagens de evento. |
| Reinício ao mover servo | Interrompa teste, confira alimentação e montagem com o braço mecânico desconectado. |

O painel local e OTA continuam disponíveis em http://IP_DO_ESP32/ na mesma rede, com credenciais WEB_USER/WEB_PASSWORD. Não o exponha à internet. Para OTA, compile o novo firmware para a placa e exporte o .bin antes de enviar. Recomenda-se a primeira gravação desta versão por USB.
