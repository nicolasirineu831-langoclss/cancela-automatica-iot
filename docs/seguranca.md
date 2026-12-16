# Segurança
- HiveMQ público aceita clientes anônimos; qualquer pessoa pode observar/publicar tópicos. Use somente em bancada acadêmica sem cancela real conectada; prefixo personalizado não é autorização. Para operação real, broker privado autenticado, TLS, ACLs e proteções físicas independentes são obrigatórios.
- secrets.h não deve ser versionado. Se credenciais estavam em sketches antigos do GitHub, troque-as.
- O único HC-SR04 mede a aproximação, não a zona de movimento. CLOSE permanece bloqueado; não habilite fechamento sem proteção apropriada validada. A posição exibida é a comandada do servo, não confirmação mecânica. Teste com braço mecânico removido.
- A conexão local do ESP32 possui autenticação; não exponha a porta HTTP/OTA à internet. Use senha forte e rede confiável.
- A telemetria do broker público não é confidencial. Use broker privado para qualquer informação ou comando real.
