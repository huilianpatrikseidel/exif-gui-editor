# CODING_STANDARDS — Padrões de Desenvolvimento C++20 e Qt 6

---

## 1. Padrão da Linguagem (C++20 Mandatório)

O projeto adota formalmente o padrão **C++20**:
- No `CMakeLists.txt`:
  ```cmake
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  ```
- **Recursos C++20 Incentivados:**
  - `std::span` (e `QSpan` do Qt) para visualização não-alocadora de buffers contíguos (ex: parsing binário de átomos MP4 em `PreflightCheck`).
  - Conceitos (`concepts`) para restrição de templates genéricos.
  - Ranges e visualizações (`std::views`) integrados ao modelo `QRangeModel`.
  - Operador de três vias (`operator<=>` / spaceship operator) para simplificar ordenações de estruturas de dados (ex: `GeoPoint`, chaves de cache).
  - Melhorias de calendário e fuso horário com `std::chrono`.

---

## 2. Nível de Rigor do Compilador (Zero Warnings)

Todo código adicionado ou revisado deve compilar com rigor máximo e **zero alertas (warnings)**:

- **MSVC (Windows):**
  ```cmake
  add_compile_options(/W4 /permissive- /utf-8)
  ```
- **GCC / Clang / MinGW:**
  ```cmake
  add_compile_options(-Wall -Wextra -Wpedantic)
  ```
- Conversões implícitas com perda de dados, variáveis não utilizadas e parâmetros ignorados devem ser tratados ou explicitamente silenciados via `[[maybe_unused]]`.

---

## 3. Gestão de Memória, Recursos e RAII

1. **Smart Pointers:**
   - Usar `std::unique_ptr` para objetos com posse exclusiva fora da árvore de objetos do Qt.
   - Evitar `std::shared_ptr` a menos que haja compartilhamento de posse comprovadamente indispensável entre threads.
2. **Hierarquia de Objetos Qt (`QObject`):**
   - Todo `QObject` alocado dinamicamente no heap via `new` deve receber um ponteiro para seu objeto pai (`parent`) imediatamente no construtor.
   - Objetos pertencentes a workers de threads secundárias nunca devem receber um `parent` pertencente à thread principal (GUI Thread), evitando conflitos na destruição entre threads.
3. **Limites Rígidos de Cache de Memória:**
   - O cache de imagens e miniaturas deve utilizar `QCache` com limite explícito medido em bytes reais:
     ```cpp
     m_cache.setMaxCost(256 * 1024 * 1024); // Teto rígido de 256 MB
     m_cache.insert(key, ptr, image.sizeInBytes());
     ```
4. **Fechamento Automático de Recursos (RAII):**
   - Handles de arquivos, objetos COM (`ComScope`), arquivos temporários e buffers devem ser liberados automaticamente ao sair do escopo (RAII).

---

## 4. Concorrência e Diretrizes de Threads no Qt

1. **Proibição Rígida de I/O na Main Thread:**
   - Nenhuma chamada a `std::ifstream`, `QFile`, abertura de imagens, verificação de tamanho de arquivo (`QFileInfo::size`) ou parsing de cabeçalhos pode ocorrer dentro de funções da janela principal.
2. **Comunicação Segura Entre Threads:**
   - A comunicação entre threads de trabalho (`MetadataWorker`, `ExportController`, `Scanner`) e a interface gráfica deve ocorrer estritamente através de sinais e slots (`signals` e `slots`) com conexões enfileiradas automáticas (`Qt::AutoConnection` ou `Qt::QueuedConnection`).
   - Dados passados através de sinais entre threads devem ser passados por valor ou ponteiros imutáveis seguros, com tipos registrados via `qRegisterMetaType`.
3. **Cancelamento Responsivo:**
   - Operações longas em segundo plano devem consultar periodicamente sinalizadores de cancelamento atômico (`std::atomic_bool* cancelled`) para interrupção instantânea a pedido do usuário.

---

## 5. Boas Práticas de Integração com o CMake

1. **Portabilidade:**
   - É expressamente proibido fixar caminhos absolutos locais do computador nos arquivos `CMakeLists.txt`.
   - Localização de dependências via `find_package(Qt6 ...)` ou variáveis relativas a `${CMAKE_CURRENT_SOURCE_DIR}`.
2. **Bibliotecas Dinâmicas e Símbolos:**
   - Bibliotecas internas devem expor cabeçalhos com macros de exportação formais (ex.: `CORELIB_EXPORT`, `APPLIB_EXPORT`).
