# Exemplo ESP32

Este firmware é uma base didática para conectar o ESP32 ao Wi-Fi e ao broker MQTT, ler um sensor digital e publicar o estado dos LEDs.

## Antes de compilar

1. Confirme com o professor o modelo exato da placa e dos componentes.
2. Instale a biblioteca `PubSubClient` pela Library Manager da Arduino IDE.
3. Preencha SSID, senha Wi-Fi e dados do broker no arquivo `.ino`.
4. Ajuste os GPIOs de entrada/saída de acordo com a placa e o circuito real.
5. Configure o broker e os tópicos conforme `../docs/topicos-mqtt.md`.

## Limite de segurança

O acionamento do motor/cancela está deliberadamente fora deste firmware. Não conecte motor, relé de potência ou carga diretamente a GPIO. Uma cancela real requer circuito de acionamento apropriado, limites de curso, parada de emergência e sensores de segurança adequados, projetados e validados por pessoa qualificada. Um sensor PIR/de movimento não substitui sensor de presença/antiesmagamento.

O callback reconhece comandos, mas responde que o atuador não está integrado. Isso evita que um exemplo genérico movimente um mecanismo físico sem conhecer o hardware.


## Proteção da passagem — limitação importante

O sensor configurado em `PIN_SENSOR` é tratado apenas como sensor de movimento. Ele não comprova a presença de veículo nem constitui proteção antiesmagamento. O firmware publica o tópico `cancela/seguranca/estado` como `unknown`, sem sensor de proteção instalado e sem permissão para fechar. O comando CLOSE é rejeitado.

Para integrar proteção real, o hardware deve ser avaliado e projetado por pessoa qualificada, com sensor/dispositivo de segurança apropriado e circuito de intertravamento diretamente no controlador. Somente depois de validar fisicamente esse circuito o firmware poderá publicar um estado seguro verdadeiro. Não basta alterar o JSON para liberar o botão.
