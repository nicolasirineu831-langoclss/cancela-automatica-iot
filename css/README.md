# Cancela Automática IoT — IFPA Bragança

Estrutura-base para organizar dashboard, firmware ESP32, documentação e futura integração OTA.

## Atenção
Este pacote **não contém OTA funcional**. A pasta `esp32/ota` e `js/ota.js` são pontos reservados para implementação. O firmware incluído foi recuperado do projeto e não contém as rotinas OTA usuais. Não anuncie atualização OTA até implementar e testar no ESP32.

## Firmware
Abra `esp32/firmware/cancela_automatica_IFPA_ESP32.ino` no Arduino IDE. Revise credenciais e configurações antes de gravar. Não publique senhas.

## GitHub Pages
Publique a raiz do repositório como site estático. Os arquivos de integração MQTT ainda precisam ser conectados ao dashboard existente.
