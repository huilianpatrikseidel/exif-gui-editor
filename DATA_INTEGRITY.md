# DATA_INTEGRITY — A Constituição da Proteção de Dados

---

## 1. O Princípio da Gravação Atômica (Zero Data Corruption)

Ao editar metadados EXIF, IPTC ou XMP, o software frequentemente precisa reescrever cabeçalhos embutidos em arquivos de dezenas de megabytes (ou gigabytes, no caso de vídeos). Se o computador desligar, faltar bateria, o aplicativo for forçadamente encerrado ou o antivírus bloquear o arquivo no meio da gravação, **o arquivo original do usuário nunca pode ser corrompido, truncado ou perdido**.

A integridade dos arquivos do usuário é a prioridade número um do **EXIF GUI Editor**, sobrepondo-se a qualquer otimização de velocidade ou conveniência de interface.

---

## 2. Diretrizes Invioláveis de I/O (Regras de Ouro)

### 2.1. Proibição Absoluta de Exclusão Prévia do Arquivo Original
É expressamente proibido no código-fonte executar chamadas como `QFile::remove(originalPath)` ou `std::filesystem::remove(originalPath)` antes de concluir e validar a gravação do novo arquivo.
- *Justificativa:* No Windows, `QFile::rename` falha se o arquivo de destino já existir. Apagar o arquivo original para "abrir caminho" para o novo é uma falha fatal: se o processo for interrompido entre o `remove` e o `rename`, o arquivo original foi destruído e o novo se perde.

### 2.2. Substituição Atômica Transacional no Sistema de Arquivos
Toda sobrescrita de arquivo local deve ocorrer através da classe centralizadora [`FileUtils::atomicReplaceFile()`](file:///z:/Development%20Projects/ExifGuiEditor/src/core/FileUtils.cpp):
1. **Localização no Mesmo Volume:** O arquivo temporário (ex.: `foto.jpg.ege_wm_tmp.jpg`) deve ser gerado obrigatoriamente no mesmo diretório e volume físico do arquivo original.
2. **Uso da API Win32 Nativa (`ReplaceFileW`):**
   - No Windows, a substituição é realizada pela API de sistema `ReplaceFileW` configurada com as flags `REPLACEFILE_WRITE_THROUGH | REPLACEFILE_IGNORE_MERGE_ERRORS`.
   - `ReplaceFileW` garante transacionalidade atômica: a troca ocorre no nível da tabela do sistema de arquivos (MFT do NTFS), sem nenhum instante de tempo em que nenhum dos dois arquivos exista.
   - Preserva os atributos originais do sistema de arquivos, descritores de segurança (ACLs), streams alternativos e data de criação original.
3. **Tratamento de Arquivos Somente Leitura:**
   - Se o arquivo de destino possuir o atributo `FILE_ATTRIBUTE_READONLY`, o `FileUtils` remove temporariamente o atributo apenas para a substituição atômica e o restaura imediatamente em seguida, mantendo a proteção definida pelo usuário.
4. **Fallback Seguro com `MoveFileExW`:**
   - Caso o arquivo de destino não existisse previamente, a API utiliza `MoveFileExW` com `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`.

### 2.3. Cópia de Segurança / Backup Sob Demanda (`.bak`)
O aplicativo oferece a opção ativada sob demanda:  
`[ ] Criar cópia de segurança (.bak) antes de regravar`

**A Política do Original Pristino:**
- Antes de qualquer operação de gravação, o hook `preAction` verifica se o arquivo `foto.jpg.bak` já existe no disco.
- Se o `.bak` já existir, **ele NÃO é sobrescrito**. Isso garante que, mesmo que o usuário edite o mesmo lote várias vezes na mesma sessão ou em dias diferentes, a cópia de segurança guardará para sempre o arquivo original vindo da câmera, prevenindo substituição por estados intermediários alterados.
- Se a criação do backup falhar (ex.: disco cheio ou falta de permissão), a operação é abortada imediatamente antes que qualquer gravação seja iniciada no original.

### 2.4. Alternativa Não-Destrutiva: Arquivos Sidecar (`.xmp`)
Para formatos proprietários RAW (Canon CR2/CR3, Nikon NEF, Sony ARW) e usuários que não desejam qualquer alteração binária em seus arquivos, o software oferece o modo de gravação sidecar:
- As alterações são gravadas exclusivamente no arquivo auxiliar `foto.CR2.xmp` ou `foto.xmp`.
- O arquivo binário bruto permanece intacto com seu checksum SHA-256 inalterado.

### 2.5. Preservação de Atributos do Sistema de Arquivos (`-P`)
Ao regravar metadados em fotos e vídeos, o aplicativo oferece a opção de preservar as datas originais de modificação (`st_mtime`) e criação (`st_ctime`) do sistema operacional.
- No ExifTool, isso é garantido pela passagem do argumento `-P` (`preserveFileModified`), evitando que o Windows Explorer desorganize a ordenação de pastas por data do arquivo.

### 2.6. Limpeza Segura por RAII (Sem Arquivos Temporários Órfãos)
Qualquer arquivo temporário gerado durante o processamento (como imagens temporárias de marca d'água ou arquivos temporários do ExifTool) deve ser encapsulado em estruturas de escopo seguro (RAII).
- Se a operação for cancelada pelo usuário ou falhar por erro de processo, o arquivo temporário é apagado imediatamente no destruidor do objeto ou no tratamento de erro, evitando sujeira no disco do usuário.
