# Arquitetura e Guia de Reuso do Instalador (Inno Setup)

O instalador do **EXIF GUI Editor** foi construído a partir de uma arquitetura modular de alto nível, desacoplada e baseada nos padrões visuais do **Windows 11 Fluent Dark UI** e **Adobe Creative Suite 5**.

A documentação técnica completa, detalhamento dos arquivos e instruções passo a passo para portabilidade e reuso em qualquer outro projeto de software estão centralizados em:

👉 **[`installer/README.md`](../../installer/README.md)**

---

## Destaques da Arquitetura

1. **Separação de Camadas**:
   - `installer_constants.iss`: Tokens de design (paleta BGR, métricas e nome da aplicação via `APP_NAME_STR`).
   - `installer_utils.iss`: Interop Win32 (GDI, DWM dark mode, registro, detecção de processos e fontes Noto Sans).
   - `installer_components.iss`: Primitivas visuais reutilizáveis (botões com hover, cartões com borda de seleção, barra de progresso escura).
   - `installer_pages.iss`: Estrutura de cada tela (boas-vindas tradicional, manutenção, opções, instalação e conclusão).
   - `installer_dialogs.iss`: Modais escuros (seletor reativo de idioma, alertas de aplicativo em execução e confirmações).
   - `installer_ui.iss`: Orquestrador mestre da interface, barra lateral CS5 e timers de instalação.

2. **Fluxo Inteligente de Atualização e Manutenção**:
   - Detecção automática de versão existente via Registro do Windows.
   - Em cenários de **Atualização** (`INSTALL_MODE_UPDATE`) e **Manutenção/Reparo** (`INSTALL_MODE_REINSTALL`), a etapa de Licença é automaticamente ignorada (`ShouldSkipPage`), marcando o aceite internamente para evitar fricção desnecessária com o usuário.
   - A barra lateral de etapas adapta-se dinamicamente para 4 fases limpas (*1. Atualização/Manutenção*, *2. Opções*, *3. Instalando*, *4. Concluído*).

3. **Cartões de Ação com Alto Contraste**:
   - Estrutura com borda de seleção em azul accent (`#0078D4`) e superfície com tonalidade sutil.
   - Ícones vetoriais nativos de alta fidelidade Fluent UI (`Segoe Fluent Icons` / `Segoe MDL2 Assets`) com transparência total nativa.
   - Alinhamento vertical preciso dos blocos de título, subtítulo e ícone dentro do cartão.
