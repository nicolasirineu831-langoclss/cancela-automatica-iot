// Copie este arquivo para "secrets.h" (mesma pasta) e preencha com os seus dados.
// "secrets.h" está no .gitignore: NUNCA envie esse arquivo para o GitHub.
#pragma once

#define WIFI_SSID      "NOME_DA_SUA_REDE_WIFI"
#define WIFI_PASSWORD  "SENHA_DO_WIFI"

// Credenciais do broker EMQX (Access Control -> Client Authentication no console da EMQX).
// Recomendado: criar um usuário só para o ESP32, diferente do usuário usado no dashboard.
#define MQTT_USER      "USUARIO_EMQX_DO_ESP32"
#define MQTT_PASSWORD  "SENHA_EMQX_DO_ESP32"

// Acesso ao painel web local do ESP32 e à atualização OTA.
// Troque por uma senha forte antes de gravar o firmware.
#define WEB_USER       "admin"
#define WEB_PASSWORD   "TROQUE_POR_UMA_SENHA_FORTE"
