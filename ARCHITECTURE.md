# ARCHITECTURE — Arquitetura Técnica do Sistema

---

## 1. Visão Geral da Arquitetura

O **EXIF GUI Editor** adota uma arquitetura em camadas estritamente desacopladas, compiladas como bibliotecas compartilhadas dinâmicas (`DLLs` no Windows) sob o ecossistema **Qt 6** e o padrão **C++20**.

O design visa desacoplar de ponta a ponta as rotinas de I/O de disco, a decodificação de formatos de mídia e o Scene Graph de renderização da interface gráfica:

```
[ Camada de Apresentação (Qt Quick / QML / FluentWinUI3) ]
                           │
[ AppLib (egeApp.dll) ] ── Controller de UI, Modelos e Proxies
   │                    │                    │
[ CoreLib ]          [ GeoLib ]          [ ImagingLib ]
 (Regras, Filtros,    (GPX, Trajetos,     (Thumbnails,
  Pre-flight, Lote,    Interpolação)       Watermark)
  Atomic FileUtils)         │                    │
   │                        │                    │
   └───────────┬────────────┘                    │
          [ ExifToolLib ]                        │
       (Sessão -stay_open 1,                     │
        Processos, Job Object)                   │
               │                                 │
     [ Subprocesso ExifTool ]       [ Win32 Shell / QImageReader ]
```

---

## 2. Divisão Modular das Bibliotecas Dinâmicas

Para garantir compilação rápida, separação estrita de responsabilidades e facilidade de testes automatizados, o código é particionado em 5 bibliotecas dinâmicas mais o executável:

| Biblioteca | DLL Gerada | Responsabilidades | Dependências |
|---|---|---|---|
| **`ExifToolLib`** | `egeExifTool.dll` | Gerenciamento do ciclo de vida do processo ExifTool, localização de executáveis, pipes assíncronos (stdin/stdout em UTF-8) e protocolo persistente `-stay_open 1`. Protegido por Windows Job Object para encerramento limpo sem processos zumbis. | `Qt6::Core` |
| **`GeoLib`** | `egeGeo.dll` | Parser de trajetos GPX (`TrackLog`), cálculo de interpolação/extrapolação geográfica, receitas de tags GPS para contêineres de foto e vídeo (`GeoTagRecipe`), e resolução reversa de nomes de cidades offline via `PlaceLookup`. | `Qt6::Core`, `ExifToolLib` |
| **`CoreLib`** | `egeCore.dll` | Modelos centrais de arquivo (`MediaFile`), verificação estrutural de pré-voo (`PreflightCheck`), receitas de tags EXIF/IPTC/XMP (`TagRecipe`), agendador de datas (`DatePlanner`), executor de lote (`BatchRunner`) e utilitários atômicos de arquivo (`FileUtils`). | `Qt6::Core`, `ExifToolLib` |
| **`ImagingLib`** | `egeImaging.dll` | Renderização e aplicação de marcas d'água vetoriais/texto (`WatermarkRenderer`) e extração de miniaturas rápidas via Windows Shell API (IExtractImage / IShellItemImageFactory) com fallback para decodificação Qt (`ThumbnailProvider`). | `Qt6::Core`, `Qt6::Gui` |
| **`AppLib`** | `egeApp.dll` | Ponte entre C++ e QML: `AppController`, `FileGridModel` (`QAbstractListModel`), `FileFilterProxy` (`QSortFilterProxyModel`), `ExportController` e provedor de imagens sob demanda `ThumbnailImageProvider`. | `Qt6::Core`, `Qt6::Gui`, `Qt6::Quick`, `Qt6::Concurrent` e libs internas |
| **`ExifGuiEditor`** | `ExifGuiEditor.exe` | Ponto de entrada da aplicação, inicialização de recursos, estilização FluentWinUI3 e integração nativa com o Windows 11 (efeitos Mica/Acrylic e Snap Layouts via `QWindowKit`). | Todas as bibliotecas internas |

---

## 3. Modelo de Concorrência e Isolamento de Threads

O aplicativo adota a regra inviolável de **Interface Gráfica Não-Bloqueante (Non-Blocking GUI)**:

```
[ GUI Thread (Main) ]
  │
  ├─► [ Scanner Worker ] (QtConcurrent / QThread)
  │     └─► Varredura recursiva de diretórios, descoberta O(1) de sidecars .xmp
  │
  ├─► [ MetadataWorker Thread ] (QThread)
  │     └─► Sessão ExifTool persistente (-stay_open 1), lotes de 200 arquivos
  │
  ├─► [ Export Worker Thread ] (QThread / ExportController)
  │     └─► Orquestra BatchRunner: preAction (backup .bak), ExifTool write, postAction (ReplaceFileW)
  │
  └─► [ Thumbnail Provider Thread Pool ] (QThreadPool)
        └─► Shell COM / QImageReader assíncrono para células visíveis no viewport
```

### 3.1. Thread Principal (GUI Thread)
- Executa exclusivamente o loop de eventos de apresentação e o renderizador Qt Quick Scene Graph.
- **Proibição Rígida de I/O:** Nenhuma leitura de arquivo, abertura de imagem, cálculo de tamanho em disco (`QFileInfo::size`), exclusão de arquivo ou parsing pode ocorrer na thread visual.

### 3.2. Worker de Varredura (`FileScanner`)
- Percorre a árvore de diretórios recursivamente.
- Opera de forma cancelável através de sinalizador atômico (`std::atomic_bool m_scanCancelled`).
- Descoberta de arquivos sidecar `.xmp` realizada em memória com tempo $O(1)$, evitando overhead de chamadas síncronas ao sistema de arquivos.

### 3.3. Worker de Metadados (`MetadataWorker`)
- Mantém uma sessão persistente do ExifTool rodando em background.
- Extrai metadados em blocos de 200 arquivos por comando JSON, emitindo atualizações graduais para a grade sem re-filtrar itens desnecessários.

### 3.4. Worker de Exportação e Gravação (`ExportController` / `BatchRunner`)
- Executa a gravação sequencial ou em lote dos arquivos.
- Cada arquivo processado passa pelo ciclo de segurança atômica:
  1. `preAction`: Geração da cópia de segurança (`.bak`) sob demanda se habilitada, preservando o original pristino.
  2. `command`: Execução do ExifTool ou renderizador gráfico em arquivo temporário isolado.
  3. `postAction`: Substituição atômica no Windows através de `ReplaceFileW` / `MoveFileExW` com flags `WRITE_THROUGH`.

### 3.5. Cache e Thread Pool de Miniaturas (`ThumbnailImageProvider`)
- As miniaturas são requisitadas exclusivamente para as células visíveis na tela (`asynchronous: true`).
- Armazenamento em memória através de **`QCache<QString, QImage>`** com limite rígido de consumo em bytes (máximo de 256 MB de RAM).

---

## 4. Regras de Precedência de Metadados e Sidecars (MWG Standard)

Em conformidade com as especificações do **Metadata Working Group (MWG)** adotadas por Adobe Lightroom, Darktable e Capture One:

1. **Precedência na Leitura:**
   Quando uma foto possui um arquivo sidecar `.xmp` associado (`foto.CR2.xmp` ou `foto.xmp`), os metadados contidos no `.xmp` **têm precedência sobre as tags embutidas** no arquivo original.
   - *Data e Hora:* Tags `XMP-exif:DateTimeOriginal` e `XMP-xmp:CreateDate` do sidecar sobrepõem as tags EXIF do RAW.
   - *Geolocalização:* Coordenadas GPS do sidecar sobrepõem os metadados do container de mídia.
   - *Campos Descritivos:* Autor, copyright, título e palavras-chave do sidecar têm prioridade absoluta.
2. **Gravação Diferenciada:**
   - Ao optar pelo modo sidecar, o aplicativo grava diretamente no arquivo `.xmp` existente ou compila um novo via `-tagsfromfile <source> -srcfile %d%f.xmp`, deixando o binário RAW intocado.
3. **Sincronização na Renomeação:**
   - Ao renomear uma mídia em lote, o arquivo `.xmp` associado é renomeado atomicamente em sincronia no `postAction` para evitar órfãos.

---

## 5. Padrões de Projeto (Design Patterns) Adotados

| Padrão | Onde é Aplicado | Benefício Arquitetural |
|---|---|---|
| **Facade (Fachada)** | `ExifToolSession`, `BatchRunner` e `FileUtils` | Escondem a complexidade do protocolo de texto do ExifTool e das APIs nativas do Win32 (`ReplaceFileW`), expondo interfaces limpas e testáveis em C++. |
| **Model/View (Qt)** | `FileGridModel` (`QAbstractListModel`) e `FileFilterProxy` | Permite exibir dezenas de milhares de fotos consumindo memória irrisória, desenhando apenas as células visíveis no viewport QML. |
| **Command Pattern (Desfazer/Refazer)** | Planejado (`QUndoStack` / `QUndoCommand`) | Encapsula alterações de metadados, fusos horários e renomeações em ações reversíveis via `Ctrl+Z` / `Ctrl+Y`. |
| **Strategy Pattern** | `TagRecipe`, `GeoTagRecipe`, `MetadataReader` | Separa a lógica de formatação de tags entre fotos estáticas (EXIF/IPTC/XMP), contêineres QuickTime/MP4 (átomos `udta`/`Keys`/`moov`) e sidecars `.xmp`. |
