# Pacote PWA — Cancela Automática IoT

Este pacote contém os arquivos PWA para adicionar ao repositório do site existente e depois analisar no PWABuilder.

## Conteúdo
- `manifest.json`: nome, cores, modo de exibição, ícones e screenshots.
- `service-worker.js`: cache básico do app shell e fallback offline.
- `assets/icons/`: ícones PNG 32, 180, 192 e 512 px, incluindo versões maskable.
- `assets/screenshots/`: imagens ilustrativas desktop e mobile.
- `INTEGRACAO-INDEX.html`: trechos para adicionar ao `index.html` existente.

## Como instalar no repositório
1. Extraia o ZIP.
2. Envie `manifest.json` e `service-worker.js` para a raiz do repositório (mesma pasta do `index.html`).
3. Envie a pasta `assets` para a raiz, mesclando com a pasta `assets` que já existir. Não apague imagens existentes.
4. Abra `INTEGRACAO-INDEX.html` e copie os trechos indicados para o `index.html` existente:
   - links e metatags dentro de `<head>`;
   - registro do service worker antes de `</body>`.
5. Faça commit e aguarde o GitHub Pages publicar.
6. Abra a URL HTTPS publicada e valide o manifesto e o service worker no navegador.
7. Informe a URL do site no PWABuilder.

## Importante
- Não substitua o `index.html` inteiro pelo arquivo de integração: ele contém apenas trechos para copiar.
- Se o projeto já tiver um `manifest.json` ou service worker, revise e integre as configurações em vez de criar duplicatas.
- O service worker oferece cache básico; a comunicação MQTT em tempo real exige internet e broker acessível por WebSocket seguro (WSS).
- As screenshots incluídas são imagens ilustrativas do layout, não capturas do site em execução. Substitua-as por capturas reais antes de publicar como material oficial.
- O pacote não contém credenciais MQTT. Nunca publique usuário/senha do broker em repositório público.
- O funcionamento PWA não comprova que o hardware da cancela está conectado nem que o acionamento físico é seguro.
