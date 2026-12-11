# Instalação e configuração

## Dashboard
1. Publique a pasta no GitHub Pages (veja o README) ou abra com um servidor local (Live Server).
2. Na página **Conexão MQTT** os campos de host, porta 8084, WSS, caminho `/mqtt`, Client ID e keep alive 60 já vêm preenchidos. Digite **usuário e senha** e clique em Conectar. "Salvar parâmetros" guarda tudo, menos a senha, neste navegador.
3. A biblioteca MQTT.js é carregada de unpkg (versão fixa 5.14.1) com jsdelivr como reserva.

## Firmware
Veja `esp32/README.md`.

## Broker EMQX
- Em **Access Control -> Client Authentication** crie um usuário para o ESP32 (e o do dashboard).
- Deployments Serverless só aceitam TLS: use 8883 (MQTT) e 8084 (WSS).
