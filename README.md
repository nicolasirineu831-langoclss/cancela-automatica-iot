# Sistema IoT de Controle de Cancela Automática — IFPA
**Instituição:** IFPA — Campus Bragança  
**Projeto:** Informática 2025  
**Professor orientador:** Marcus Vinicius Brito  
**Equipe:** Nicolas Almeida, Dilvana, Emiliane e Jonilson

## Versão 2.4.0 — fechamento automático da maquete
O dashboard mantém o layout, abas, ícones, cores e identidade visual originais. O firmware pode ser atualizado sozinho para corrigir o fechamento automático; atualize também o site para exibir os novos estados e liberar o botão manual.

### Broker de bancada
| Configuração | Site | ESP32 |
|---|---|---|
| Host | broker.hivemq.com | broker.hivemq.com |
| Transporte | WSS | MQTT TCP |
| Porta | 8884 | 1883 |
| Caminho | /mqtt | não se aplica |
| Usuário / senha | vazios | vazios |
| Client ID | prefixo + sufixo exclusivo por conexão | exclusivo por placa |

O site abre automaticamente a conexão anônima com HiveMQ. Se havia configuração antiga do EMQX, ela é migrada para HiveMQ. Para conectar manualmente, abra **Conexão MQTT**, confira os parâmetros acima e clique em Conectar. A biblioteca MQTT.js 5.18.0 está na pasta vendor; sem dependência de CDN.

**Atenção:** HiveMQ público é anônimo, compartilhado e sem garantia de disponibilidade. Use somente para a maquete acadêmica em bancada, com o braço mecânico removido do servo e sem conexão a uma cancela real. O prefixo de tópico evita colisões acidentais, não é autenticação. Para operação real, use broker privado autenticado por TLS, ACLs e dispositivos físicos de segurança apropriados validados por responsável técnico. O painel local é destinado à rede privada; não o exponha à internet. A telemetria pública pode ser lida por terceiros, inclusive o IP local.

### MQTT
Prefixo comum: `ifpa/braganca/info25/cancela-nicolas831`. Os tópicos são idênticos em `js/config.js` e `esp32/firmware/firmware.ino`. Se modificar o prefixo, altere nos dois arquivos.

- Comandos OPEN, CLOSE, AUTO e MANUAL: QoS 1, sem retenção, ID, sessão e validade baseada no tempo de atividade do ESP32.
- O ESP32 confirma o comando no tópico de eventos; o site não confunde PUBACK ou telemetria com confirmação de execução.
- A cada 5 s, heartbeat e snapshot de estado, modo, LEDs e segurança; sensor aproximadamente a cada 2 s.
- Comandos só ficam habilitados após heartbeat ao vivo. A perda de conexão ou sessão invalida a confirmação pendente.
- Na maquete, em modo AUTO, fecha após cinco segundos consecutivos sem aproximação, com a cancela totalmente aberta. Nova aproximação reinicia a contagem ou reabre durante o movimento. O modo MANUAL aguarda comando CLOSE após o mesmo intervalo. A ausência breve de eco após presença confirmada pode simular a saída do veículo; falha prolongada impede o fechamento. O HC-SR04 não protege a área móvel de uma cancela real.
- A lógica do sensor, abertura automática e painel web/OTA permanece no firmware, preservando pinagem e parâmetros.

Consulte [contrato MQTT](docs/topicos-mqtt.md), [instalação ESP32](esp32/README.md) e [roteiro de testes](docs/testes-comunicacao.md).

## Atualizar o repositório e GitHub Pages
1. Extraia o ZIP e substitua os arquivos do repositório pela versão corrigida; mantenha a estrutura, inclusive `.github/workflows/`.
2. Remova os arquivos antigos duplicados: `firmware.ino`, `ca_cert.h`, `secrets.example.h` na raiz e `esp32/firmware/cancela_automatica_IFPA_ESP32.ino`. O único sketch principal deve ser `esp32/firmware/firmware.ino`.
3. **Nunca envie o sketch com credenciais reais nem secrets.h ao GitHub.** Se credenciais reais estavam no sketch antigo publicado, troque-as; a exclusão do arquivo não apaga o histórico Git.
4. Configure **Settings → Pages → Source → GitHub Actions** para usar o workflow existente. Alternativamente, use publicação da branch main na raiz, sem workflow.
5. Após o deploy, recarregue a página. Para PWA instalado/cache antigo, feche e reabra o app; se necessário, limpe os dados do site. O cache foi versionado para a nova release.
6. Grave o firmware atualizado; acompanhe o Monitor Serial em 115200.

Teste local:
```sh
python -m http.server 8080
```
Abra http://localhost:8080/ no navegador. Não execute por duplo clique no HTML.

## Testes automatizados
```sh
node tests/protocolo.mjs
node tests/integracao.mjs
g++ -std=c++11 -Wall -Wextra tests/comandos.cpp -o teste-comandos
./teste-comandos
```
Os testes verificam contrato dos tópicos, validação, eventos do dashboard com cliente simulado e lógica C++ de comandos. O firmware completo só pode ser confirmado após compilação para a placa e teste físico em bancada.

## Referências
- https://hivemq.mqtt-dashboard.com/
- https://www.hivemq.com/mqtt/public-mqtt-broker/
- https://github.com/mqttjs/MQTT.js
