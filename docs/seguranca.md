# Segurança da passagem e proteção contra obstáculos

## Situação do hardware entregue

O firmware de exemplo disponível neste pacote lê um sensor de movimento no GPIO configurado e os estados dos LEDs. Não existe, nos arquivos fornecidos, comprovação de sensor de presença de veículo, barreira fotoelétrica, borda sensível, fim de curso ou circuito de segurança dedicado. Portanto, o sensor de movimento não pode ser tratado como proteção antiesmagamento.

## Comportamento implementado no software

- O tópico `cancela/seguranca/estado` foi reservado para telemetria de segurança.
- O firmware de exemplo publica `unknown`, `sensor_installed=false` e `close_permitted=false`.
- O dashboard apresenta a condição como desconhecida e bloqueia o botão FECHAR.
- Se uma mensagem indicar obstáculo, falha ou bloqueio, a interface mantém o fechamento bloqueado.
- O firmware demonstrativo não aciona motor, relé ou servo e rejeita comandos de fechamento enquanto não houver integração de segurança.

## O que falta para proteção física real

A equipe e o responsável técnico precisam identificar o mecanismo, avaliar riscos e selecionar dispositivos de segurança adequados à instalação. A proteção deve atuar diretamente no circuito/controlador da cancela, com comportamento seguro em falha e independente do navegador, Wi-Fi, broker MQTT ou celular. O controlador deve impedir o fechamento e executar a resposta segura definida pelo fabricante quando houver obstáculo ou falha.

Não basta acrescentar um sensor genérico ou publicar `close_permitted=true`. A mensagem MQTT deve refletir uma condição física efetivamente validada. Não conecte motores diretamente aos GPIOs do ESP32.

## Validação

Antes de habilitar movimento real, solicite avaliação presencial de pessoa qualificada, teste todos os modos de falha e confirme que o sistema físico impede movimento perigoso mesmo com o dashboard desligado ou sem conexão.
