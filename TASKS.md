# TASKS — Plano de Ação Sequencial e Status de Desenvolvimento

> **Status Geral do Projeto:**
> - **Fase 1 (Integridade de Dados & Segurança):** [X] CONCLUÍDA (100% dos testes unitários validados)
> - **Fase 2 (Sistema Mandatório de Documentação):** [X] CONCLUÍDA
> - **Fase 3 (Suporte a Arquivos Sidecar .xmp):** [X] CONCLUÍDA (100% dos testes unitários validados)
> - **Fase 4 (Concorrência e Responsividade da Interface):** [ ] PRÓXIMA FASE
> - **Fase 5 (Atualização Qt 6.12 LTS e Padrão C++20):** [ ] PLANEJADA

---

### Fase 1: Integridade de Dados e Segurança de Arquivos [CONCLUÍDA]
- [x] `TASK-01`: **Substituição Atômica no Windows (Win32):** Eliminar a exclusão prévia do arquivo original em [`FileGridModel.cpp:851-863`](file:///z:/Development%20Projects/ExifGuiEditor/src/ui/FileGridModel.cpp#L851-L863). Implementada a função centralizada [`FileUtils::atomicReplaceFile()`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/FileUtils.cpp) utilizando `ReplaceFileW` com as flags `REPLACEFILE_WRITE_THROUGH | REPLACEFILE_IGNORE_MERGE_ERRORS`, tratamento seguro de arquivos somente leitura e fallback para `MoveFileExW`.
- [x] `TASK-02`: **Limpeza Segura (RAII) de Arquivos Temporários:** Encapsular arquivos temporários de marca d'água (`.ege_wm_tmp.jpg`) garantindo exclusão automática imediata em caso de falha de renderização, erro de processo ou cancelamento do lote pelo usuário.
- [x] `TASK-03`: **Cópia de Segurança / Backup Sob Demanda (`.bak`):** Adicionar controle `[ ] Criar cópia de segurança (.bak) antes de regravar` no painel de saída [`OutputSection.qml`](file:///z:/Development%20Projects/ExifGuiEditor/src/ui/qml/sections/OutputSection.qml), expor a propriedade reativa no [`AppController.h`](file:///z:/Development%20Projects/ExifGuiEditor/src/ui/AppController.h) e implementar a criação atômica no hook `preAction` do [`BatchRunner::Item`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/BatchRunner.h) seguindo estritamente a **política de original pristino** (`!QFile::exists(bakPath)`).
- [x] `TASK-04`: **Preservação de Datas Originais do Sistema de Arquivos (`-P`):** Expor a opção de preservação da data de modificação original (`preserveFileModified` / flag `-P` do ExifTool) no `AppController` e nas preferências da interface gráfica.

---

### Fase 2: Sistema Mandatório de Documentação [CONCLUÍDA]
- [x] `TASK-12`: **Estruturação da Pasta `/decisions`:** Criação da pasta de Decisões de Arquitetura canônica e registro do primeiro ADR formal ([`decisions/ADR-001-exiftool-subprocess.md`](file:///z:/Development%20Projects/ExifGuiEditor/decisions/ADR-001-exiftool-subprocess.md)).
- [x] `TASK-13`: **Publicação dos 5 Documentos Canônicos:**
  - [x] [`PRD.md`](file:///z:/Development%20Projects/ExifGuiEditor/PRD.md): Requisitos de produto, personas, formatos suportados e regras de UX.
  - [x] [`ARCHITECTURE.md`](file:///z:/Development%20Projects/ExifGuiEditor/ARCHITECTURE.md): Arquitetura modular, modelo de concorrência e threads, regras MWG e design patterns.
  - [x] [`DATA_INTEGRITY.md`](file:///z:/Development%20Projects/ExifGuiEditor/DATA_INTEGRITY.md): Diretrizes de substituição atômica, backup pristino e proteção de arquivos.
  - [x] [`CODING_STANDARDS.md`](file:///z:/Development%20Projects/ExifGuiEditor/CODING_STANDARDS.md): Padrões C++20, zero warnings, RAII e boas práticas Qt 6.
  - [x] [`TASKS.md`](file:///z:/Development%20Projects/ExifGuiEditor/TASKS.md): Roteiro sequencial de desenvolvimento e progresso em tempo real.

---

### Fase 3: Suporte Bidirecional a Arquivos Sidecar (.xmp) [CONCLUÍDA]
- [x] `TASK-14`: **Descoberta O(1) de Sidecars no Scanner:** Adaptar o [`FileScanner.cpp`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/FileScanner.cpp) para mapear arquivos `.xmp` existentes em memória durante a caminhada de diretórios, vinculando `sidecarPath` em [`MediaFile.h`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/MediaFile.h) (priorizando `foto.CR2.xmp` e aceitando `foto.xmp`).
- [x] `TASK-15`: **Precedência MWG no Leitor de Metadados:** Configurar o [`MetadataReader.cpp`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/MetadataReader.cpp) para ler o arquivo `.xmp` associado e sobrepor seus dados aos metadados binários embutidos da foto/vídeo, identificando a fonte como `"XMP Sidecar"`.
- [x] `TASK-16`: **Modo de Gravação Não-Destrutiva em Sidecar:** Adicionar opção de exportação em [`OutputSection.qml`](file:///z:/Development%20Projects/ExifGuiEditor/src/ui/qml/sections/OutputSection.qml) para salvar alterações em `.xmp`. No [`TagRecipe.cpp`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/TagRecipe.cpp), gravar diretamente no `.xmp` ou compilar novo sidecar via `-tagsfromfile <src> -srcfile %d%f.xmp`.
- [x] `TASK-17`: **Sincronização de Sidecars na Renomeação:** No `postAction` do lote, renomear simultaneamente o arquivo `.xmp` correspondente ao renomear arquivos de mídia, mantendo o vínculo 100% íntegro.

---

### Fase 4: Concorrência e Responsividade da Interface [PRÓXIMA FASE]
- [ ] `TASK-05`: **Botão Cancelar Leitura na Interface:** Adicionar botão de ação "Cancelar" visível na barra de progresso indeterminada de [`FileGrid.qml`](file:///z:/Development%20Projects/ExifGuiEditor/src/ui/qml/FileGrid.qml), conectado a `AppController::cancelScan()`.
- [ ] `TASK-06`: **Varredura Incremental em Lotes:** Refatorar o `FileScanner` para emitir sinais a cada bloco de 50 a 100 arquivos encontrados, preenchendo a grade aos poucos em pastas gigantes ou unidades de rede.
- [ ] `TASK-07`: **Isolamento de I/O Fora da GUI Thread:** Mover as exclusões pós-exportação e verificações de tamanho de arquivos em progresso (`pollCurrentFile`) de [`AppController.cpp`](file:///z:/Development%20Projects/ExifGuiEditor/src/ui/AppController.cpp) para o worker thread de exportação.

---

### Fase 5: Atualização Qt 6.12 (LTS) e Padrão C++20
- [ ] `TASK-08`: **Elevação para C++20 no CMake:** Configurar `CMAKE_CXX_STANDARD 20` e adicionar flags de compilação estrita (`/W4` no MSVC e `-Wall -Wextra` no GCC/Clang).
- [ ] `TASK-18`: **Recompilação do QWindowKit:** Recompilar `vendor/qwindowkit` contra os cabeçalhos privados do Qt 6.12 (`tools/fetch-qwindowkit.ps1`), garantindo compatibilidade perfeita com os backdrops Mica e Acrylic no Windows 11.
- [ ] `TASK-19`: **Adoção de `QImageReader::effectiveSize()`:** Atualizar [`ThumbnailProvider.cpp`](file:///z:/Development%20Projects/ExifGuiEditor/src/imaging/ThumbnailProvider.cpp) para utilizar `effectiveSize()`, sanando distorções de proporção em fotos com orientação vertical EXIF.
- [ ] `TASK-20`: **Otimização de Re-Filtragem com `dataChangeRelevanceFlags`:** Configurar o `FileFilterProxy` para filtrar apenas mudanças de dados relevantes, acelerando a rolagem da grade com milhares de arquivos.
