# Arquitetura do sistema

```text
Navegador / Dashboard
        |
        | MQTT sobre WebSocket (WSS)
        v
     Broker MQTT
        |
        | MQTT
        v
       ESP32
        |
        +---- Sensor de movimento
        +---- Indicadores LED
        +---- Interface de acionamento (a projetar separadamente)
```

## Fluxo de monitoramento

1. O ESP32 lê as entradas e os estados dos LEDs.
2. Publica os estados nos tópicos documentados.
3. O broker distribui as mensagens aos clientes inscritos.
4. O dashboard atualiza os indicadores somente com dados recebidos.

## Fluxo de comando

1. O operador envia `OPEN` ou `CLOSE` ao tópico de comando.
2. O ESP32 recebe e valida o comando.
3. O firmware deve executar a lógica validada no controlador.
4. O dispositivo publica o estado confirmado em `cancela/estado`.

O exemplo fornecido não aciona um motor. A etapa física deve ser projetada e validada separadamente com dispositivos de segurança apropriados.


## Canal de segurança da passagem

O dashboard também assina `cancela/seguranca/estado`. Esse tópico é telemetria de um dispositivo de proteção físico, não uma substituição do intertravamento elétrico. O firmware deste pacote declara a segurança como desconhecida porque o material de hardware disponível não comprova um sensor antiesmagamento. O fechamento é bloqueado na interface enquanto não houver uma mensagem válida de área livre, sensor instalado e permissão do controlador. A proteção real deve atuar localmente no hardware mesmo sem rede ou dashboard.
