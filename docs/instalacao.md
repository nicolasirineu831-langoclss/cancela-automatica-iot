# Instalação e configuração

## Dashboard local

Abra `index.html` por um servidor HTTP local (por exemplo, extensão Live Server no VS Code). A biblioteca MQTT.js é carregada por CDN, então é necessária conexão com a internet.

## GitHub Pages

Envie a pasta para um repositório GitHub e habilite Pages. Veja o passo a passo no README.

## Broker

Use um broker MQTT que ofereça WebSocket. Para site HTTPS, configure endpoint WSS com certificado válido. Informe host, porta, protocolo e caminho na tela MQTT.

Não use broker público sem autenticação para controlar hardware real. Configure usuário, senha, ACLs e tópicos exclusivos do projeto.

## Hardware

Consulte `../esp32/README.md`. Confirme modelo exato da placa, sensor e LEDs com o professor antes de definir pinos e conexões.
