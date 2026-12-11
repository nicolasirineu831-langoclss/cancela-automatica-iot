# Segurança

## Credenciais e certificados

- Nenhuma senha está no repositório. O dashboard recebe a senha digitada na tela (fica só na memória da página). O ESP32 lê usuário/senha/Wi-Fi de `esp32/firmware/secrets.h`, que está no `.gitignore`.
- O ESP32 valida o certificado do servidor EMQX (TLS, porta 8883) com os certificados raiz da DigiCert em `ca_cert.h` e exige horário sincronizado por NTP. A opção `TLS_INSECURE_DEBUG` existe só para diagnóstico e deve ficar em `0`.
- Use usuários diferentes para dashboard e ESP32 e restrinja os tópicos por ACL no EMQX.
- O dashboard é um site estático público: quem tiver a senha MQTT digitada num navegador pode publicar comandos. Não compartilhe a senha.
- Client ID fixo no dashboard (`ifpa-dashboard-nicolas-01`): abrir o dashboard em dois aparelhos/abas com o mesmo ID faz o broker derrubar um deles repetidamente. Use um Client ID diferente em cada aparelho.

## Segurança da passagem (maquete)

O firmware usa o único HC-SR04 como proteção da maquete:

- Distância <= 15 cm = obstáculo; >= 18 cm = livre (histerese). Valores em `firmware.ino`.
- CLOSE é recusado com obstáculo ou falha do sensor (10 s sem eco), e a decisão é local no ESP32, independente do dashboard.
- Se surgir obstáculo durante o fechamento, a cancela para e reabre (`close_aborted`).
- Sem ESP32 ao vivo, o dashboard mostra segurança "desconhecida" e bloqueia FECHAR.

Limites que precisam ficar claros:

- Um HC-SR04 apontado numa direção não enxerga tudo na passagem e não é um sensor de segurança certificado. Para uma cancela real são necessários fotocélulas/borda sensível, fim de curso e parada de emergência, projetados por pessoa qualificada.
- O servo não informa a posição real: ABERTA/FECHADA significa "ângulo comandado alcançado". Ao ligar, o firmware assume e posiciona a cancela como FECHADA.
- Alimente o servo por fonte 5 V própria (GND comum com o ESP32); servo no 3V3/USB do ESP32 causa reinícios e quedas de Wi-Fi.
- O ECHO do HC-SR04 responde com 5 V: use divisor de tensão (ex.: 1 kΩ + 2 kΩ) ou um módulo HC-SR04 de 3,3 V.
