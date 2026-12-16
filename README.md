# Sistema IoT de Controle de Cancela Automática — IFPA

Dashboard acadêmico para acompanhar uma cancela automática por meio de ESP32 e MQTT.

**Instituição:** IFPA — Campus Bragança  
**Projeto:** Informática 2025  
**Professor orientador:** Marcus Vinicius Brito  
**Equipe:** Nicolas Almeida, Dilvana, Emiliane e Jonilson

## O que está incluído

- Dashboard responsivo com estados da cancela, sensor, LEDs e ESP32.
- Controle manual que publica comandos MQTT e aguarda confirmação do dispositivo.
- Página de configuração MQTT por WebSocket.
- Histórico e monitor de mensagens.
- Indicadores compactos de MQTT, ESP32, cancela e segurança.
- Estado de segurança via `cancela/seguranca/estado`; nesta montagem o fechamento permanece bloqueado porque o HC-SR04 mede apenas a aproximação.
- Estrutura PWA com manifesto, service worker, ícones e screenshots ilustrativas.
- Firmware ESP32 com painel web local autenticado, parâmetros editáveis em memória e atualização OTA por arquivo `.bin`.
- Documentação dos tópicos e da arquitetura.

## Publicar no GitHub Pages

1. Crie um repositório chamado `cancela-automatica-iot`.
2. Envie todos os arquivos desta pasta para a raiz do repositório.
3. No GitHub, acesse **Settings → Pages**.
4. Em **Build and deployment**, selecione **Deploy from a branch**.
5. Escolha `main` e `/ (root)`, depois salve.
6. Aguarde a publicação e abra a URL informada pelo GitHub.

O arquivo `.github/workflows/pages.yml` também contém um fluxo opcional de publicação automática por GitHub Actions. Se optar por ele, habilite Pages com a origem **GitHub Actions** nas configurações do repositório.

## Configurar o MQTT

Na página **Conexão MQTT**, informe os dados WebSocket fornecidos pelo administrador do broker. Para um site publicado em HTTPS, utilize WSS. O caminho mais comum é `/mqtt`, mas depende do broker.

O dashboard assina os tópicos descritos em [`docs/topicos-mqtt.md`](docs/topicos-mqtt.md). Os nomes e formatos devem coincidir com o firmware.

**Não coloque senhas, tokens ou certificados privados em arquivos versionados.** A senha digitada no dashboard permanece somente na memória da página e não é salva no navegador. Para um projeto real com vários usuários, use um backend intermediário com autenticação e autorização.

## Firmware

O firmware em `esp32/firmware.ino` é um exemplo educacional de conectividade, leitura do sensor de movimento e telemetria dos LEDs. Ele publica segurança como desconhecida porque não há sensor de proteção física documentado. O acionamento do mecanismo móvel da cancela está intencionalmente desabilitado: a integração física exige projeto de segurança, sensores apropriados, circuito de potência adequado e validação presencial por profissional responsável.

Consulte `esp32/README.md` antes de adaptar o exemplo.

## Limitações importantes

- O dashboard não controla diretamente o motor; ele publica mensagens MQTT.
- A tela só altera o estado da cancela quando recebe uma mensagem em `cancela/estado`.
- Um sensor de movimento comum não deve ser tratado como sensor antiesmagamento.
- Sem broker e ESP32 conectados, os estados permanecem como desconhecidos/indisponíveis. Não há dados fictícios apresentados como reais.
- GitHub Pages hospeda arquivos estáticos. Não é adequado para guardar segredos de produção.

## Estrutura

```text
assets/                 (recursos visuais opcionais)
css/                    estilos
js/                     lógica do dashboard e MQTT
esp32/                  exemplo de firmware
docs/                   documentação técnica
.github/workflows/      publicação GitHub Pages
```


## Segurança da passagem

Consulte [`docs/seguranca.md`](docs/seguranca.md). O dashboard bloqueia FECHAR sem confirmação explícita de sensor de segurança instalado, área livre e permissão do controlador. O firmware demonstrativo não aciona o mecanismo e não simula proteção. A segurança real precisa ser implementada no hardware, independentemente do MQTT.

## PWA e PWABuilder

O projeto inclui `manifest.json`, `service-worker.js` e `assets/icons/`. Abra a URL HTTPS publicada no GitHub Pages e valide o PWA antes de fornecer a URL ao PWABuilder. As imagens em `assets/screenshots/` são mockups ilustrativos; substitua-as por capturas reais antes de divulgar o aplicativo.


## Painel web do ESP32 e OTA

O dashboard ganhou o botão **Abrir painel do ESP32**. Com o dashboard conectado ao MQTT, o botão utiliza o IP recebido em `esp32/status`; se ainda não houver IP, permite informá-lo manualmente. O computador/celular precisa estar na mesma rede Wi-Fi do ESP32.

No firmware, crie `secrets.h` a partir de `esp32/firmware/secrets.example.h` e defina também `WEB_USER` e `WEB_PASSWORD` com uma senha forte. Após gravar o firmware inicial por USB, abra `http://IP_DO_ESP32/`. O painel salva configurações na memória do ESP32 sem recompilar. Para alterar o código C++, compile e exporte o `.bin` no Arduino IDE e envie pelo painel OTA; OTA substitui o cabo USB, mas não substitui a compilação.
