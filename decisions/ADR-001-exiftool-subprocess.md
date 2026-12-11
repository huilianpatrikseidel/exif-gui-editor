# ADR-001: Utilização do ExifTool como Subprocesso Persistente (-stay_open)

## Status
Aprovado e Implementado

---

## Contexto
O **EXIF GUI Editor** necessita ler e gravar dezenas de formatos complexos de fotos e contêineres de vídeo, incluindo arquivos proprietários RAW de fabricantes (Canon CR2/CR3, Sony ARW, Nikon NEF, Fujifilm RAF) e contêineres QuickTime/MP4 de alta capacidade superiores a 4 GB.

A implementação de decodificadores e re-encapsuladores próprios em C++ para cada um desses padrões exigiria mais de 30.000 linhas de código binário de parsing de altíssima complexidade e com elevado risco de corrupção de arquivos dos usuários.

Além disso, inicializar uma nova instância de executável para cada foto ou vídeo em lotes de milhares de itens causa um atraso inaceitável (aproximadamente 300 ms por arquivo, totalizando 15 minutos apenas em inicialização de processos para um lote de 3.000 fotos).

---

## Decisão
Adotou-se a biblioteca/executável **ExifTool** (versão 13.59+) mantida em um **subprocesso persistente** através do parâmetro `-stay_open 1`, gerenciada pela classe [`ExifToolSession`](file:///z:/Development%20Projects/ExifGuiEditor/src/exiftool/ExifToolSession.h).

A comunicação é realizada através de pipes assíncronos padrão (`stdin`/`stdout`) codificados em UTF-8:
1. Os comandos de leitura e gravação são despachados como argumentos textuais terminados por `-execute`.
2. A leitura em lote processa blocos de até 200 arquivos por comando JSON (`-json -G1`), garantindo máxima taxa de transferência.
3. Para mitigar o risco de processos órfãos em caso de travamento ou fechamento forçado da janela principal, o subprocesso no Windows é imediatamente associado a um **Windows Job Object** configurado com a flag `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`.

---

## Consequências

### Positivas
- **Desempenho Extremo em Lotes:** A latência de comunicação cai de ~300 ms por arquivo para aproximadamente **5 ms por arquivo**, permitindo que milhares de fotos sejam lidas em poucos segundos.
- **Suporte Abrangente a Formatos:** Suporte imediato a mais de 100 formatos multimídia sem necessidade de código binário proprietário.
- **Suporte Comprovado a Vídeos > 4 GB:** Funcionamento seguro em vídeos de 64 bits de qualquer tamanho através da flag `-api LargeFileSupport=1`.
- **Estabilidade do Processo Principal:** Se um arquivo corrompido causar uma falha interna no parser do ExifTool, o processo principal do aplicativo e a interface gráfica permanecem 100% íntegros.

### Negativas e Mitigações
- **Dependência do Runtime Perl:** O ExifTool é empacotado como um executável autônomo na pasta `vendor/exiftool/` distribuído lado a lado com a aplicação, dispensando qualquer instalação prévia pelo usuário.
- **Alarme Falso de Antivírus:** Devido ao comportamento de um executável unsigned gerar subprocessos que regravam múltiplos arquivos em disco, mitigou-se a questão preparando o pipeline de publicação para assinatura digital de código (Code Signing).
