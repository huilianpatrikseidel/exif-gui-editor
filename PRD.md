# PRD — EXIF GUI Editor
**Documento de Requisitos do Produto (Product Requirements Document)**

---

## 1. Visão Geral do Produto
O **EXIF GUI Editor** é um utilitário desktop profissional, ultrarrápido e não-destrutivo desenvolvido para Windows (com suporte multiplataforma), voltado para fotógrafos, videomakers, criadores de conteúdo e colecionadores de mídia digital.

Seu propósito central é inspecionar, corrigir datas/fusos horários, renomear em lote, geolocalizar mídias (incluindo vídeos de grande porte superiores a 4 GB) e proteger a privacidade mediante remoção seletiva de metadados, com garantia matemática de integridade dos arquivos originais e suporte a arquivos *sidecar* (`.xmp`) e cópias de segurança (`.bak`) sob demanda.

---

## 2. Personas e Casos de Uso Principais

### 2.1. Fotógrafo Profissional (Sincronização de Câmeras e RAW)
* **Cenário:** O usuário descarrega 3.000 fotos de um casamento gravadas em câmeras diferentes (Canon RAW `.cr2` e Sony `.arw`). O relógio de uma das câmeras estava defasado em 14 minutos e 32 segundos.
* **Ação do Usuário:** Seleciona a pasta no aplicativo; filtra apenas a câmera descalibrada; define o deslocamento temporal (*Time Shift*) desejado; pré-visualiza a nova data e o novo nome dos arquivos diretamente na grade antes de executar; e aplica a correção com um único clique.
* **Resultado:** Todas as fotos ganham a nova data de captura uniforme sem qualquer perda de qualidade ou alteração na imagem binária.

### 2.2. Videomaker / Criador com Drones e Câmeras de Ação (Vídeos Grandes > 4 GB)
* **Cenário:** Gravou clipes MP4 4K de 10 GB com drone e câmera de ação sem coordenadas de GPS embutidas. Utilitários tradicionais de mercado (como o EXIF Date Changer Pro) falham ou corrompem vídeos maiores que 4 GB ao encontrar átomos QuickTime de 64 bits (`mdat`).
* **Ação do Usuário:** Importa o arquivo de trajeto GPX gerado pelo relógio inteligente ou ciclocomputador. O aplicativo interpola a posição geográfica segundo o horário de cada segundo e grava as coordenadas nos três átomos QuickTime obrigatórios (`UserData`, `Keys` e `ItemList`).
* **Resultado:** O vídeo de 10 GB é atualizado em segundos sem re-codificação, com suporte nativo a 64 bits (`LargeFileSupport=1`), sendo reconhecido no Google Fotos, Apple Fotos e Windows Fotos.

### 2.3. Usuário Consciente de Privacidade (Limpeza de Dados Pessoais)
* **Cenário:** Deseja compartilhar fotos de viagens ou de família em fóruns e redes sociais sem expor a localização exata de sua residência ou o número de série da câmera.
* **Ação do Usuário:** Abre as fotos e clica na seção de Privacidade para remover em lote as coordenadas de GPS e os identificadores do dispositivo (MakerNotes, número de série).
* **Resultado:** O aplicativo remove exclusivamente as informações privadas, preservando a data de criação, descrição artística e direitos autorais.

### 2.4. Fotógrafo Comercial (Marca d'Água e Direitos Autorais)
* **Cenário:** Precisa enviar prévias de 200 fotos para um cliente com o nome do fotógrafo e ano carimbados no canto inferior direito.
* **Ação do Usuário:** Ativa a seção de Marca d'Água, digita o texto com tags dinâmicas (`{year} © {artist}`), ajusta opacidade e sombra, e exporta as fotos.
* **Resultado:** As fotos recebem a marca d'água com substituição estritamente atômica (sem nunca apagar o arquivo original antes da validação do novo) e preservando todos os metadados EXIF/IPTC.

### 2.5. Fluxo Profissional Não-Destrutivo (Arquivos Sidecar `.xmp`)
* **Cenário:** O usuário não deseja que seus arquivos RAW originais de câmera sejam tocados em disco, preferindo manter os metadados em arquivos auxiliares padronizados.
* **Ação do Usuário:** Escolhe a opção *"Salvar alterações em arquivo sidecar (.xmp) sem alterar as fotos originais"*.
* **Resultado:** O aplicativo cria ou atualiza os arquivos `.xmp` ao lado de cada foto, mantendo os arquivos RAW com checksum binário intocado. Ao reabrir a pasta, o aplicativo detecta o `.xmp` e dá prioridade aos dados nele contidos.

---

## 3. Formatos de Arquivo Suportados

### 3.1. Imagens Estáticas (Leitura e Gravação Completa de Metadados)
- **Formatos Padrão:** JPEG (`.jpg`, `.jpeg`, `.jpe`), PNG (`.png`), TIFF (`.tif`, `.tiff`), HEIC/HEIF (`.heic`, `.heif`), AVIF (`.avif`), WebP (`.webp`).
- **Arquivos RAW de Fabricantes:** 
  - Canon (`.cr2`, `.cr3`)
  - Nikon (`.nef`, `.nrw`)
  - Sony (`.arw`, `.srf`, `.sr2`)
  - Olympus / OM System (`.orf`, `.ori`)
  - Panasonic / Lumix (`.rw2`)
  - Fujifilm (`.raf`)
  - Adobe Digital Negative (`.dng`)
  - Pentax (`.pef`), Hasselblad (`.3fr`), Phase One (`.iiq`), Minolta (`.mrw`).

### 3.2. Contêineres de Vídeo (Datas e Geolocalização em Átomos QuickTime)
- **Formatos Graváveis:** QuickTime MOV (`.mov`, `.qt`), MPEG-4 (`.mp4`, `.m4v`), 3GP (`.3gp`, `.3g2`), Áudio M4A (`.m4a`).
- **Capacidade Especial:** Suporte verificado a arquivos superiores a 4 GB e átomos de 64 bits via `-api LargeFileSupport=1`.

### 3.3. Vídeos Somente Leitura (Aviso Explícito na Interface)
- **Formatos:** MKV (`.mkv`), WebM (`.webm`), AVI (`.avi`), WMV (`.wmv`), ASF (`.asf`), MTS/M2TS (`.mts`, `.m2ts`), MPEG (`.mpg`, `.mpeg`).
- **Comportamento:** O aplicativo exibe um selo visual *"Somente Leitura"* na grade, explicando detalhadamente ao usuário a razão pela qual o formato não suporta regravação segura de cabeçalhos.

### 3.4. Arquivos Auxiliares (Sidecars e Trajetos)
- **Sidecars de Metadados:** `.xmp` (suporte a `foto.ext.xmp` e `foto.xmp`).
- **Trilhas de Geolocalização:** GPX (`.gpx`), NMEA (`.nmea`, `.log`), KML (`.kml`).

---

## 4. Regras de Experiência do Usuário (UX) e Interface

1. **Varredura Não-Bloqueante:** A leitura de pastas com milhares de itens roda em segundo plano. Os itens surgem na grade progressivamente e o usuário possui um botão visível de "Cancelar" para interromper a qualquer momento sem travar a interface.
2. **Visualização em Grade Fluida (Fluent UI):** Interface moderna seguindo o estilo FluentWinUI3 (com efeito Mica/Acrylic nativo do Windows 11), com miniaturas carregadas sob demanda (*lazy loading*) e cache em memória limitado a 256 MB.
3. **Barra de Filtros Dinâmica:** Filtragem instantânea no topo por tipo de mídia (Todas / Fotos / Vídeos), marca de câmera, status de alteração, busca textual e geolocalização.
4. **Modos de Saída e Proteção de Dados:**
   - *Sobrescrita Local:* Grava no mesmo arquivo de forma estritamente atômica.
   - *Cópia de Segurança Sob Demanda:* Checkbox `[ ] Criar cópia de segurança (.bak) antes de regravar`, garantindo a preservação do original pristino da câmera.
   - *Gravação em Nova Pasta:* Exporta as mídias para diretório independente, mantendo a pasta de origem intacta.
   - *Gravação Sidecar (.xmp):* Salva as alterações em arquivos externos `.xmp`.
   - *Preservação de Datas do SO:* Opção de manter intacta a data de modificação original do arquivo (`-P`).
5. **Pré-Voo de Segurança (Pre-Flight Check):** Validação automática de espaço livre em disco e integridade estrutural de arquivos antes do início de qualquer gravação em lote.
