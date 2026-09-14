# Guia Técnico e Arquitetura do Instalador Moderno (Inno Setup)

Este diretório contém uma solução completa, modular e desacoplada de instalador e desinstalador para Windows construída sobre o **Inno Setup 7 (Modern Wizard)**, com identidade visual inspirada no **Adobe Creative Suite / Windows 11 Fluent Dark UI**, tipografia embutida em tempo de execução, detecção automática do idioma do sistema operacional, e gerenciamento inteligente de ciclo de vida (instalação limpa, atualização, manutenção/reparo, downgrade e desinstalação).

O projeto foi intencionalmente arquitetado de forma modular para permitir **reutilização direta e imediata em qualquer outro projeto de software**.

---

## 1. Visão Geral da Arquitetura e Estrutura de Arquivos

O instalador é dividido em 9 módulos Pascal Script (`.iss`) e uma pasta de recursos visuais (`assets/`), separando regras de negócio, interface visual, tokens de design e chamadas Win32 nativas com forte desacoplamento:

```
installer/
├── README.md                      <- Este guia técnico de arquitetura e reutilização
├── installer.iss                  <- Arquivo principal: [Setup], [Files], [Languages], fluxo mestre
├── installer_constants.iss        <- Design tokens (cores BGR, dimensões, métricas e APP_NAME_STR)
├── installer_utils.iss            <- Chamadas Win32 (GDI, DWM, Registro, detecção de processos e fontes)
├── installer_components.iss       <- Componentes visuais (botões Fluent, cartões com borda, base para modais)
├── installer_dialogs.iss          <- Diálogos modais escuros (saída, app em execução, downgrade, desinstalação)
├── installer_language_dialog.iss  <- Diálogo modal dedicado para seleção e reconfiguração de idioma
├── installer_pages.iss            <- Construção individual e modular de cada página do assistente
├── installer_ui.iss               <- Orquestrador da interface, cabeçalhos, barra lateral CS5 e timers
├── installer_uninstaller_ui.iss   <- Interface e lógica de desinstalação integrada
└── assets/
    ├── LICENSE.rtf                <- Termos de licença de uso do software
    ├── installer_banner.bmp       <- Banner vertical atmosférico para a barra lateral (224x540)
    ├── app_icon_sidebar_64.bmp    <- Ícone da aplicação para a barra lateral
    ├── app_icon_modal_48.bmp      <- Ícone da aplicação para modais
    └── fonts/
        ├── NotoSans-Regular.ttf   <- Fonte Noto Sans carregada dinamicamente
        ├── NotoSans-Bold.ttf
        └── NotoSans-SemiBold.ttf
```

---

## 2. Responsabilidade de Cada Módulo

### 1. `installer.iss` (Ponto de Entrada Principal)
- Define as diretivas de compilação do Inno Setup (`AppName`, `AppVersion`, `AppPublisher`, `DefaultDirName`, `Compression=lzma2/ultra64`, etc.).
- Gerencia o empacotamento de arquivos (`[Files]`), incluindo a pasta de deploy e os assets com a flag `dontcopy`.
- Declara os idiomas suportados (`brazilianportuguese` e `english`) e sobrescreve a tabela `[Messages]` para eliminar strings legadas (ex: `StatusExtractFiles`).
- Implementa `InitializeSetup`, `InitializeWizard`, `ShouldSkipPage`, `CurPageChanged`, `CurStepChanged` e `CancelButtonClick`.

### 2. `installer_constants.iss` (Design Tokens e Parametrização Central)
- **`APP_NAME_STR`**: Constante com o nome comercial da aplicação, utilizada em todas as telas, caixas de diálogo, atalhos e logs.
- **Dimensões**: Largura da janela (860px), altura (540px), largura da barra lateral (224px).
- **Cores (formato Delphi BGR Hex `$BBGGRR`)**:
  - `COLOR_CANVAS_BG`: `#1E1E1E` (fundo principal escuro).
  - `COLOR_SIDEBAR_BG`: `#121212` (barra lateral profunda).
  - `COLOR_PRIMARY_BLUE`: `#0078D4` (azul accent Fluent para botões primários e seleções ativas).
  - `COLOR_CARD_SURFACE` e `COLOR_CARD_BORDER`: superfícies e bordas com sutileza e contraste.
- **Tipografia**: `FONT_FAMILY = 'Noto Sans'`.

### 3. `installer_utils.iss` (Integração com Win32 API e Sistema Operacional)
- **GDI e DWM**: Aplicação de cantos arredondados nativos via `CreateRoundRectRgn` / `SetWindowRgn` e ativação do modo escuro imersivo do Windows 11 (`DwmSetWindowAttribute`).
- **Fontes Privadas**: `LoadPrivateFonts` e `UnloadPrivateFonts` utilizam `AddFontResourceExW` com `FR_PRIVATE` para carregar as fontes `Noto Sans` em tempo de execução sem instalá-las no Windows do usuário.
- **Detecção de Processo em Execução**: Localiza executáveis em execução via `CreateToolhelp32Snapshot` para impedir instalações sobre arquivos travados.
- **Registro do Windows**: Localiza instalações existentes, lê a versão instalada e determina o modo:
  - `INSTALL_MODE_FRESH`: Primeira instalação.
  - `INSTALL_MODE_UPDATE`: Versão mais recente detectada.
  - `INSTALL_MODE_REINSTALL`: Mesma versão detectada (Modo de Manutenção).
  - `INSTALL_MODE_DOWNGRADE`: Instalador com versão inferior à instalada.

### 4. `installer_components.iss` (Biblioteca de Componentes Visuais Fluent)
- `CreateFluentButton`: Botão moderno com borda arredondada, estados de hover e texto estilizado.
- `CreateFluentCard`: Painel com borda externa e fundo interior com raios de curvatura configuráveis.
- `CreateFluentActionCard`: Cartão de ação interativo para a tela de Manutenção com ícone vetorial nativo Fluent UI (`Segoe Fluent Icons` / `Segoe MDL2 Assets`), 100% transparente (sem caixas pretas de bitmaps), título em negrito e subtítulo explicativo perfeitamente centralizados verticalmente, além de borda de seleção ativa (`#0078D4`) e superfície com tonalidade sutil.
- `CreateFluentProgressBar`: Barra de progresso moderna (trilho escuro + preenchimento em azul accent) substituindo a barra verde clássica do Windows.
- `CreateFluentCaptionButtons`: Botões nativos de minimizar e fechar estilizados no topo da janela.
- `CreateFluentModalBase`: Factory padronizado para janelas modais Fluent Dark com borda de 1px e cantos arredondados.
- `AttachModalKeyHandlers`: Injeção de atalhos nativos (`Enter` para Default/Confirmar e `Esc` para Cancelar/Fechar) em formulários modais.

### 5. `installer_pages.iss` (Construção das Páginas do Wizard)
- **Página 1 (Welcome / Manutenção / Atualização)**:
  - Decomposta em sub-procedimentos de responsabilidade única:
    - `BuildFreshWelcomeView`: Layout tradicional limpo com recomendação e instruções de navegação.
    - `BuildMaintenanceView`: Cartões interativos de **Reparar Instalação** e **Desinstalar o Aplicativo**.
    - `BuildUpdateView`: Resumo comparativo entre versão instalada e nova versão a ser instalada.
- **Página 2 (Software License)**: Apresentação do contrato RTF com seleção via rádio customizada.
- **Página 3 (Opções / Pasta / Tarefas)**: Seleção de diretório de instalação e atalhos de Área de Trabalho.
- **Página 4 (Instalando)**: Labels personalizadas com rastreamento por etapas contextuais e barra de progresso escura.
- **Página 5 (Concluído)**: Checkbox dedicado de alto contraste em branco puro para iniciar o aplicativo ao clicar em Concluir.

### 6. `installer_dialogs.iss` (Diálogos Modais Escuros)
- **Aviso de Aplicativo em Execução (`ShowAppRunningModal`)**: Dialog modal escuro instruindo a fechar o aplicativo com opções de tentar novamente ou cancelar.
- **Aviso de Downgrade (`ShowDowngradeConfirmModal`)**: Alerta explícito com botão de prosseguir ou abortar.
- **Confirmação de Saída (`ShowExitConfirmModal`)**: Modal escuro substituindo a caixa de mensagem branca padrão do Windows.
- **Confirmação de Desinstalação (`ShowUninstallConfirmModal`)**: Diálogo modal com opção de limpeza de configurações residuais.
- Todos os modais reutilizam `CreateFluentModalBase` e `AttachModalKeyHandlers`, garantindo consistência visual e código enxuto.

### 7. `installer_language_dialog.iss` (Módulo Especializado de Idioma)
- **Seleção de Idioma (`ShowLanguagePickerModal`)**:
  - Detecta o idioma nativo do Windows via `GetUserDefaultUILanguage`.
  - Exibe cartões limpos e sem barras bilíngues (*Português* e *Inglês*).
  - Se o usuário selecionar um idioma diferente do ativo, reinicia o instalador passando `/LANG=...` de forma transparente.

### 8. `installer_ui.iss` (Orquestrador Mestre da Interface)
- Constrói a janela sem bordas Win32 clássicas, montando a barra lateral CS5 com banner visual contínuo de 224x540.
- `SetPageHeader`: Atualiza dinamicamente os títulos e subtítulos de cada estágio de acordo com o idioma e modo detectado.
- `GetActiveStageIndex`: Mapeia de forma centralizada o número da etapa ativa de acordo com o total de estágios (4 ou 5).
- `UpdateSidebarStages`: Posiciona o **Pill de Estágio Ativo** (`ActiveStepPanel`) sobre a etapa atual.
- **Eliminação de "Extraindo arquivos..."**: Oculta os controles legados `StatusLabel` e `FileNameLabel` e executa um timer de 40ms que calcula a porcentagem (`(Position * 100) / Max`) e mapeia as 4 etapas de instalação:
  - 0% - 30%: Dependências e runtime do sistema.
  - 30% - 65%: Motores e bibliotecas centrais.
  - 65% - 85%: Binários do aplicativo.
  - 85% - 100%: Atalhos e finalização do registro.

### 9. `installer_uninstaller_ui.iss` (Desinstalador Integrado)
- Modal escuro com checkbox para perguntar se o usuário deseja remover também os dados de configuração e histórico.
- Execução silenciosa sem janelas brancas legadas.

---

## 3. Guia Passo a Passo para Reutilizar em Outro Projeto

Para aproveitar este instalador em qualquer outro aplicativo, siga este checklist:

### Passo 1: Atualizar o Nome do Software
Abra [`installer_constants.iss`](file:///d:/Development/projects/ExifGuiEditor/installer/installer_constants.iss) e altere:
```pascal
const
  APP_NAME_STR = 'Nome do Seu Software';
```

### Passo 2: Atualizar Identificadores e Diretórios em `installer.iss`
Abra [`installer.iss`](file:///d:/Development/projects/ExifGuiEditor/installer/installer.iss) e configure:
1. **AppId**: Gere um novo GUID único (pressione `Ctrl+Shift+G` no Inno Setup IDE):
   ```inno
   AppId={{SEU-NOVO-GUID-AQUI}}
   ```
2. **AppPublisher e Diretórios**:
   ```inno
   AppName=Nome do Seu Software
   AppPublisher=Sua Empresa / Seu Nome
   DefaultDirName={commonpf}\Sua Empresa\Nome do Seu Software
   OutputBaseFilename=SeuSoftware_Setup
   ```
3. **Origem dos Arquivos (`[Files]`)**:
   Aponte a pasta de saída do seu build (ex: `..\bin\Release\*` ou `..\Deploy\*`):
   ```inno
   Source: "..\Caminho\Para\Deploy\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
   ```
4. **Ícone e Atalhos**:
   Substitua o ícone `.ico` principal e aponte o executável correto em `[Icons]`.

### Passo 3: Substituir ou Ajustar os Assets Visuais (`installer/assets/`)
1. **`installer_banner.bmp`**: Banner vertical da barra lateral. Dimensão ideal: **224 x 540 pixels** (formato BMP ou PNG convertido em BMP).
2. **`app_icon_sidebar_64.bmp`** e **`app_icon_modal_48.bmp`**: Ícones do logotipo da aplicação.
3. **`LICENSE.rtf`**: Texto dos termos de licença da sua aplicação.
4. **Iconografia Vetorial Nativa**: Os ícones da tela de manutenção utilizam glifos nativos de alta fidelidade do Windows (`Segoe Fluent Icons` com fallback para `Segoe MDL2 Assets`), garantindo transparência perfeita sem necessidade de bitmaps externos.

### Passo 4: Ajustar os Padrões de Arquivos da Barra de Progresso
Em [`installer_ui.iss`](file:///d:/Development/projects/ExifGuiEditor/installer/installer_ui.iss), na rotina `OnHoverTimerTick`, personalize as descrições das etapas de 0% a 100% de acordo com as dependências do seu aplicativo (ex: se seu app usa .NET, Python ou Unreal Engine, altere os textos das faixas percentuais).

---

## 4. Regras do Fluxo Inteligente de Atualização e Licença

- **Instalação Nova**: Apresenta as 5 etapas completas (*1. Início*, *2. Licença*, *3. Opções*, *4. Instalando*, *5. Concluído*).
- **Atualização (`INSTALL_MODE_UPDATE`) ou Manutenção (`INSTALL_MODE_REINSTALL`)**:
  - A função `ShouldSkipPage(wpLicense)` detecta automaticamente que a licença já foi aceita anteriormente na máquina.
  - A página `wpLicense` é **pulada de forma transparente**, marcando internamente o aceite.
  - A barra lateral CS5 adapta-se dinamicamente para **4 etapas limpas**:
    - **1. Atualização** (ou **1. Manutenção**)
    - **2. Opções**
    - **3. Instalando**
    - **4. Concluído**
  - O indicador visual (*pill*) sincroniza perfeitamente de 1 a 4.

---

## 5. Como Compilar o Instalador

Para compilar via terminal PowerShell:
```powershell
& "C:\Program Files\Inno Setup 7\ISCC.exe" "installer\installer.iss"
```

O executável final com compressão LZMA2 ultra solid será gerado em `dist/`.
