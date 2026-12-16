# Firmware do ESP32 — Cancela IoT IFPA

Arquivos (todos na pasta `esp32/firmware/`, o Arduino IDE exige que a pasta tenha o mesmo nome do `.ino`):

- `firmware.ino`: firmware completo.
- `ca_cert.h`: certificados raiz públicos (DigiCert) para validar o EMQX.
- `secrets.example.h`: modelo. Copie para `secrets.h` e preencha (Wi-Fi e usuário/senha do EMQX). **`secrets.h` nunca vai para o GitHub.**

## Antes de gravar — CONFIRME OS PINOS

No começo do `firmware.ino` está o bloco de configuração. Os pinos TRIG (25), ECHO (26) e SERVO (13) são valores de exemplo: **troque pelos pinos que você realmente usou**. LEDs usam 18 (verde) e 19 (vermelho), como no firmware original do projeto. Ajuste também `ANGLE_CLOSED` (0) e `ANGLE_OPEN` (90) ao movimento da sua cancela.

## Gravação (computador com Arduino IDE 2.x)

1. Instale o pacote de placas **esp32 (Espressif)** em Ferramentas -> Placa -> Gerenciador de placas.
2. Em Gerenciar Bibliotecas instale **PubSubClient** (Nick O'Leary) e **ESP32Servo**.
3. Abra `esp32/firmware/firmware.ino`, copie `secrets.example.h` para `secrets.h` (mesma pasta) e preencha.
4. Placa: **ESP32 Dev Module**; escolha a porta; clique em Carregar. Se o upload ficar em "Connecting...", segure o botão BOOT.
5. Abra o Monitor Serial em **115200**. Esperado:

```
=== Iniciando sistema: Cancela IoT IFPA Braganca ===
[WIFI] Conectando ao Wi-Fi "..."
[WIFI] Wi-Fi conectado. IP: ...
[NTP] Sincronizando horario...
[MQTT] Conectando ao MQTT e5a11b91.aka.us-east-1.emqxsl.com:8883 (TLS)...
[MQTT] MQTT conectado.
[MQTT] Inscrito no topico cancela/comando
[SENSOR] Distancia: 23.4 cm | Obstaculo: nao | Cancela: FECHADA | ... | Wi-Fi: ok | MQTT: ok
[CMD] Comando recebido: OPEN
[CANCELA] Estado atual: ABRINDO ...
```

## Erros comuns no Monitor Serial

| Mensagem | Causa provável |
|---|---|
| `rc=-2 (falha ao abrir conexao TCP/TLS...)` | Host/porta errados, certificado não confere, ou horário não sincronizado. Teste com `TLS_INSECURE_DEBUG 1` **só para diagnosticar**: se conectar, o problema é o certificado; volte para `0`. |
| `rc=4 (usuario ou senha INVALIDOS)` | `MQTT_USER`/`MQTT_PASSWORD` em `secrets.h` errados (Client Authentication do EMQX). |
| `rc=5 (NAO AUTORIZADO)` | ACL do EMQX bloqueando o usuário. |
| `Aguardando sincronizacao de horario` repetido | A rede bloqueia NTP (porta UDP 123). Tente outro Wi-Fi/hotspot. |
| `Obstaculo detectado` sempre | Sensor apontado para algo a menos de 15 cm; ajuste a posição ou `OBSTACLE_ON_CM`. |
| `HC-SR04 sem eco ha 10 s` | Fiação TRIG/ECHO, falta de 5 V no sensor, ou nada a menos de ~4 m na frente. O fechamento fica bloqueado por segurança. |
| ESP32 reinicia ao mover o servo | Alimente o servo por fonte 5 V separada (GND comum). |

## Limite de segurança

Veja `../docs/seguranca.md`: o HC-SR04 serve para a maquete, não substitui sensores de segurança certificados em uma cancela real, e o servo não tem realimentação de posição.


## Painel web local e OTA

Depois de gravar o firmware inicial por USB e conectar o ESP32 ao Wi-Fi, consulte o IP no Monitor Serial ou no tópico `esp32/status`. Abra `http://IP_DO_ESP32/` na mesma rede Wi-Fi. O navegador solicitará usuário e senha definidos por `WEB_USER` e `WEB_PASSWORD` em `secrets.h`.

O painel permite salvar distância de detecção/liberação, tempo de confirmação e ângulos do servo na memória Preferences, sem recompilar. Esses parâmetros são aplicados no funcionamento do firmware. A função OTA aceita um firmware `.bin` compilado no Arduino IDE: em **Sketch > Export Compiled Binary**, localize o `.bin` da placa e envie pelo painel. O OTA evita a conexão USB para futuras gravações, mas o código C++ precisa ser compilado para gerar cada novo `.bin`.

Por segurança, troque a senha padrão do painel, não exponha a porta 80 à internet e use somente em rede local confiável. O fechamento continua bloqueado no firmware enquanto não existir proteção física adequada.
