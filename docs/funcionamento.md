# Funcionamento das páginas

- **Dashboard:** chips separados para MQTT (broker), ESP32, SENSOR, CANCELA, LEDs e SEGURANÇA, mais a distância do HC-SR04.
- **Controle manual:** publica OPEN/CLOSE e mostra se o ESP32 confirmou, recusou ou não respondeu.
- **Monitoramento:** distância, estado dos LEDs, segurança e mensagens recebidas.
- **Conexão MQTT:** parâmetros do broker, estado do broker e do ESP32, **diagnóstico de comunicação** (última mensagem por tópico e situação do último comando) e monitor de mensagens enviadas/recebidas.
- **Histórico:** mudanças de estado e eventos (leituras do sensor não entram no histórico).
- **Automação / Configurações / Sobre:** inalteradas.

O dashboard não inventa estados: sem mensagens ao vivo do ESP32 os valores aparecem como "Desconhecido", "Sem leitura" ou "Sem confirmação", com o último valor conhecido em texto pequeno.
