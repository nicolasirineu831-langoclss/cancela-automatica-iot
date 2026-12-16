# Segurança
- HiveMQ público aceita clientes anônimos; qualquer pessoa pode observar/publicar tópicos. Use somente em bancada acadêmica sem cancela real conectada; prefixo personalizado não é autorização. Para operação real, broker privado autenticado, TLS, ACLs e proteções físicas independentes são obrigatórios.
- O sketch com credenciais reais e secrets.h não devem ser versionados. Se credenciais estavam em sketches antigos do GitHub, troque-as.
- O único HC-SR04 mede a aproximação, não a zona de movimento. A opção de maquete permite fechamento após cinco segundos sem aproximação; ausência de eco não comprova área livre. Não use esta lógica em uma cancela real. Teste apenas com o servo sem braço mecânico e sob supervisão. A posição exibida é a comandada do servo, não confirmação mecânica. Teste com braço mecânico removido.
- A conexão local do ESP32 possui autenticação; não exponha a porta HTTP/OTA à internet. Use senha forte e rede confiável.
- A telemetria do broker público não é confidencial. Use broker privado para qualquer informação ou comando real.
