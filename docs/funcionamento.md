# Funcionamento das páginas

- **Dashboard:** visão resumida dos estados recebidos.
- **Controle manual:** publica comandos MQTT e aguarda telemetria de confirmação.
- **Monitoramento:** mostra sensor e estados independentes dos LEDs.
- **Automação:** permanece desabilitada por padrão neste pacote.
- **Conexão MQTT:** parâmetros de conexão, estado e mensagens.
- **Histórico:** eventos recebidos durante a sessão.
- **Configurações:** preferências locais do dashboard.
- **Sobre:** identificação acadêmica do projeto.

O dashboard não inventa estados quando não recebe mensagens. “Desconhecido” e “Indisponível” são estados esperados antes da primeira telemetria.
