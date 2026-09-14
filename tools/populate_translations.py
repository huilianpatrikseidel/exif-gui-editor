# -*- coding: utf-8 -*-
import xml.etree.ElementTree as ET
import os
import sys

translations_pt_BR = {
    # AppController
    "ExifTool unavailable": "ExifTool indisponível",
    "Cannot start ExifTool": "Não foi possível iniciar o ExifTool",
    "ExifTool %1": "ExifTool %1",
    "ExifTool not found": "ExifTool não encontrado",
    "No files loaded.": "Nenhum arquivo carregado.",
    "%n file(s)": ("%n arquivo", "%n arquivos"),
    "%n cannot be written": ("%n não pode ser gravado", "%n não podem ser gravados"),
    "%n file(s) will change": ("%n arquivo será modificado", "%n arquivos serão modificados"),
    " to rewrite": " para regravar",
    "Reading metadata…": "Lendo metadados…",
    "%n file(s) loaded": ("%n arquivo carregado", "%n arquivos carregados"),
    "Click the map to choose a position.": "Clique no mapa para escolher uma localização.",
    "Every file here already carries a position.": "Todos os arquivos já possuem localização.",
    "No file is close enough in time to be given a position.": "Nenhum arquivo está próximo o suficiente no tempo para receber uma localização.",
    "%n file(s) will get a position.": ("%n arquivo receberá uma localização.", "%n arquivos receberão uma localização."),
    "Map unavailable": "Mapa indisponível",
    "The map needs Qt Location, which is not present in this installation. Everything else, including the track log and interpolation, works without it.":
        "O mapa requer o módulo Qt Location, que não está presente nesta instalação. Todas as outras funções (incluindo trilhas GPX e interpolação) continuam funcionando normalmente.",
    "%n file(s) will be rewritten in place, %1 in total.\n\nThe originals are replaced. Continue?":
        ("%n arquivo será regravado no local original, %1 no total.\n\nOs arquivos originais serão substituídos. Continuar?",
         "%n arquivos serão regravados no local original, %1 no total.\n\nOs arquivos originais serão substituídos. Continuar?"),
    "%n of these file(s) were already written once in this session.\n\nThis is a relative adjustment, so it applies on top of the change already made rather than replacing it.\n\n":
        ("%n destes arquivos já foi modificado nesta sessão.\n\nEste é um ajuste relativo, portanto será aplicado sobre a alteração já feita em vez de substituí-la.\n\n",
         "%n destes arquivos já foram modificados nesta sessão.\n\nEste é um ajuste relativo, portanto será aplicado sobre as alterações já feitas em vez de substituí-las.\n\n"),
    "Every date will be removed as well. Photos will no longer know when they were taken.":
        "Todas as datas também serão removidas. As fotos não conterão mais o momento em que foram tiradas.",
    "A video keeps its QuickTime creation date either way - it is part of the file's structure, not metadata.":
        "Vídeos mantêm sua data de criação QuickTime de qualquer forma — ela faz parte da estrutura do arquivo, não dos metadados.",
    "Every file matches.": "Todos os arquivos correspondem ao filtro.",
    "No file matches. Nothing will be written.": "Nenhum arquivo corresponde ao filtro. Nada será gravado.",
    "%n file(s) hidden.": ("%n arquivo oculto.", "%n arquivos ocultos."),
    "Not enough space": "Espaço insuficiente em disco",
    "Cancelled after %n file(s).": ("Cancelado após %n arquivo.", "Cancelado após %n arquivos."),
    "%n written": ("%n gravado com sucesso", "%n gravados com sucesso"),
    "%n failed — see the tiles marked in red": ("%n falhou — veja o item marcado em vermelho", "%n falharam — veja os itens marcados em vermelho"),

    # BatchRunner
    "Pre-processing action failed.": "Falha na ação de pré-processamento.",
    "Post-processing action failed.": "Falha na ação de pós-processamento.",
    "The ExifTool session is not running.": "A sessão do ExifTool não está em execução.",

    # DatePlanner
    "no date to shift from": "nenhuma data para calcular o deslocamento",
    "no existing date to keep": "nenhuma data existente para manter",
    "no existing time to keep": "nenhuma hora existente para manter",
    "no date in the filename": "nenhuma data encontrada no nome do arquivo",
    "format cannot be written": "formato não suporta gravação",
    "already at this date": "já está nesta data",

    # DateSection
    "Leave dates alone": "Não alterar datas",
    "Adjust by": "Deslocar por",
    "Days": "Dias",
    " d": " d",
    "Hours": "Horas",
    " h": " h",
    "Minutes": "Minutos",
    " m": " m",
    "Seconds": "Segundos",
    " s": " s",
    "Set to": "Definir data exata",
    "Date": "Data",
    "Time": "Hora",
    "Read from the filename": "Obter do nome do arquivo",
    "Recognises: %1": "Reconhece: %1",
    "Add per file": "Incrementar por arquivo",
    "Spreads files that share one timestamp into a sequence, in grid order.":
        "Distribui arquivos com o mesmo carimbo de data/hora em uma sequência contínua na ordem da grade.",
    "Also set the file's modified date": "Ajustar também a data de modificação do arquivo no sistema",
    "Also set the file's created date": "Ajustar também a data de criação do arquivo no sistema",

    # EmptyDropView
    "Drop photos or videos here": "Arraste fotos ou vídeos para cá",
    "Folders are scanned; sub-folders are included.\nJPEG, HEIC, raw, MP4 and MOV are read and written.":
        "Pastas e subpastas são verificadas automaticamente.\nSuporta leitura e gravação em JPEG, HEIC, RAW, MP4 e MOV.",
    "Open folder…": "Abrir pasta…",
    "Open files…": "Abrir arquivos…",
    "Choose a folder": "Escolha uma pasta",
    "Choose files": "Escolha os arquivos",
    "Photos and videos (*.jpg *.jpeg *.heic *.tif *.tiff *.png *.dng *.cr2 *.cr3 *.nef *.arw *.orf *.rw2 *.raf *.mp4 *.mov *.m4v *.3gp)":
        "Fotos e vídeos (*.jpg *.jpeg *.heic *.tif *.tiff *.png *.dng *.cr2 *.cr3 *.nef *.arw *.orf *.rw2 *.raf *.mp4 *.mov *.m4v *.3gp)",
    "All files (*)": "Todos os arquivos (*)",

    # ExifToolSession
    "ExifTool crashed.": "O ExifTool encerrou inesperadamente (crash).",
    "ExifTool exited unexpectedly with code %1.": "O ExifTool encerrou inesperadamente com código %1.",
    "Could not start '%1': %2": "Não foi possível iniciar '%1': %2",
    "'%1' started but did not answer: %2": "'%1' iniciou mas não respondeu: %2",
    "Could not write to ExifTool's stdin.": "Não foi possível enviar comandos para a entrada padrão do ExifTool.",
    "ExifTool exited while handling the command.": "O ExifTool encerrou enquanto processava o comando.",
    "ExifTool did not answer within %1 s.": "O ExifTool não respondeu dentro de %1 s.",
    "ExifTool returned malformed JSON: %1": "O ExifTool retornou JSON inválido: %1",

    # FileGridModel
    "%1 → %2": "%1 → %2",
    "to %1": "para %1",
    "to %1 (nearest fix)": "para %1 (ponto mais próximo)",
    "renamed to %1": "renomeado para %1",
    "Free disk space on %1 is low: %2 remaining. Writing in place needs enough room for a copy of the largest file (%3).":
        "Espaço livre em %1 está baixo: %2 restantes. A regravação requer espaço para cópia temporária do maior arquivo (%3).",
    "Free disk space on %1 is low: %2 remaining. Writing this batch needs %3.":
        "Espaço livre em %1 está baixo: %2 restantes. A gravação deste lote requer %3.",

    # FileTile
    "Open with default app": "Abrir no aplicativo padrão",

    # FilenameDateParser
    "8 digits, optional separators": "8 dígitos, separadores opcionais",
    "date and time": "data e hora",
    "date, hour and minute": "data, hora e minuto",
    "timestamp without separators": "carimbo sem separadores",
    "17 digits, including milliseconds": "17 dígitos, incluindo milissegundos",

    # FiltersSection
    "All kinds": "Todos os tipos",
    "Photos only": "Apenas fotos",
    "Videos only": "Apenas vídeos",
    "All cameras": "Todas as câmeras",
    "Containing text": "Contendo texto",
    "From": "De",
    "To": "Até",
    "Clear filters": "Limpar filtros",
    "No cameras recognised": "Nenhuma câmera identificada",
    "Camera": "Câmera",
    "Show place names in the grid": "Exibir nomes de locais na grade",

    # GeoPlace
    "near %1": "perto de %1",

    # GeoResolver
    "the track has no timestamped points": "a trilha não possui pontos com carimbo de tempo",
    "outside the track: %1 min after the end": "fora da trilha: %1 min após o término",
    "outside the track: %1 min before the start": "fora da trilha: %1 min antes do início",
    "time falls in a gap of %1 h in the track": "o horário cai em uma lacuna de %1 h na trilha",
    "time falls in a gap of %1 min in the track": "o horário cai em uma lacuna de %1 min na trilha",
    "no date to match against the track": "nenhuma data para correlacionar com a trilha",
    "no neighbouring files with GPS": "nenhum arquivo vizinho com dados GPS",
    "time falls in a gap of %1 min between anchors": "o horário cai em uma lacuna de %1 min entre os pontos",

    # LocationSection
    "Leave location alone": "Não alterar localização",
    "From GPS track log": "De trilha GPS (GPX)",
    "Choose a track log": "Escolha um arquivo de trilha",
    "GPS track logs (*.gpx *.kml)": "Trilhas GPS (*.gpx *.kml)",
    "All files (*)": "Todos os arquivos (*)",
    "Max time between photo and track": "Tempo máximo entre foto e trilha",
    "Allow extrapolation beyond the track ends": "Permitir extrapolação além dos limites da trilha",
    "Interpolate from neighbouring files": "Interpolar a partir de arquivos vizinhos",
    "Uses photos in the same batch that already carry a GPS position, and estimates the ones in between.":
        "Utiliza fotos do mesmo lote que já possuem GPS para estimar as posições das fotos intermediárias.",
    "Placed manually": "Posicionado manualmente",
    "Clear pin": "Remover pin",
    "Show map": "Exibir mapa",
    "Hide map": "Ocultar mapa",
    "Reading track…": "Lendo trilha GPS…",

    # Main
    "An error occurred": "Ocorreu um erro",
    "Confirm Export": "Confirmar Exportação",
    "Export completed": "Exportação concluída",
    "Cancel": "Cancelar",
    "Export": "Exportar",
    "OK": "OK",

    # MapPanel
    "Drop pin": "Inserir pin",
    "Remove pin": "Remover pin",
    "Batch (%1)": "Lote (%1)",
    "Center on batch": "Centralizar no lote",
    "Tile loading error": "Erro ao carregar mapa",
    "Custom URL Map": "Mapa OpenStreetMap",

    # MetadataReader
    "no ExifTool executable available": "nenhum executável ExifTool disponível",
    "ExifTool returned an empty reply": "o ExifTool retornou uma resposta vazia",

    # MetadataSection
    "Copyright": "Direitos autorais (Copyright)",
    "Creator / Artist": "Criador / Artista",
    "Credit": "Créditos",
    "Caption / Description": "Legenda / Descrição",
    "Keywords (comma-separated)": "Palavras-chave (separadas por vírgula)",
    "e.g. © 2026 Author Name": "ex.: © 2026 Nome do Autor",
    "e.g. Author Name": "ex.: Nome do Autor",
    "e.g. Agency or Publication": "ex.: Agência ou Publicação",
    "e.g. Description of the image": "ex.: Descrição da foto",
    "e.g. nature, travel, summer": "ex.: natureza, viagem, férias",

    # OptionsColumn
    "Output": "Destino",
    "Rewrite the originals, or write copies elsewhere.": "Regravar os originais ou exportar cópias para outra pasta.",
    "Date and time": "Data e hora",
    "Shift by an offset, set an absolute date, or read it from the filename.":
        "Deslocar por intervalo, definir data absoluta ou ler a partir do nome do arquivo.",
    "Location": "Localização",
    "From a GPS track log, or interpolated between files that already have one.":
        "A partir de trilha GPS ou interpolada entre arquivos com coordenadas existentes.",
    "Rename": "Renomear",
    "Build filenames from the capture date.": "Formatar nomes de arquivo com base na data de captura.",
    "Metadata": "Metadados",
    "Copyright, credit, keywords and caption.": "Direitos autorais, créditos, palavras-chave e legenda.",
    "Privacy": "Privacidade",
    "Strip EXIF, camera identification or GPS.": "Remover metadados EXIF, identificação da câmera ou GPS.",
    "Filters": "Filtros",
    "Narrow the batch by camera or by date.": "Filtrar o lote por câmera, data ou texto.",
    "Watermark": "Marca d'água",
    "Stamp a caption onto JPEGs.": "Estampar legenda ou data em fotos JPEG.",
    "Exporting…": "Exportando…",

    # OutputSection
    "Rewrite originals in place": "Regravar arquivos originais no local",
    "Save to a folder": "Salvar cópias em uma pasta",
    "Choose a destination folder": "Escolha a pasta de destino",
    "Browse…": "Procurar…",
    "Delete original files after writing": "Excluir arquivos originais após exportação com sucesso",
    "Destination": "Pasta de destino",

    # PreflightCheck
    "file does not exist": "arquivo não encontrado",
    "file has zero size": "arquivo está vazio (0 bytes)",
    "file is smaller than its header claims": "arquivo menor do que o cabeçalho indica",
    "atom header claims an impossible size": "cabeçalho de átomo com tamanho inválido",
    "QuickTime container is fragmented (moof/mfra) and cannot be rewritten in place":
        "container QuickTime está fragmentado (moof/mfra) e não suporta regravação no local",
    "file larger than 4 GB carries 32-bit chunk offsets (stco); ExifTool cannot yet promote them":
        "arquivo maior que 4 GB usa offsets de 32 bits (stco); o ExifTool ainda não suporta promovê-los",

    # PrivacySection
    "Remove all metadata": "Remover todos os metadados",
    "Keep capture dates": "Preservar datas de captura",
    "Remove camera make, model and serial number": "Remover marca, modelo e número de série da câmera",
    "Remove GPS location": "Remover localização GPS",

    # RenameMask
    "mask cannot be empty": "a máscara não pode estar vazia",
    "mask must end with the file extension (.%e)": "a máscara deve terminar com a extensão do arquivo (.%e)",
    "mask cannot contain path separators (/ or \\)": "a máscara não pode conter separadores de caminho (/ ou \\)",
    "dangling '%' at end of mask": "'%' sem correspondência no fim da máscara",
    "unknown escape '%%%1'": "sequência de escape desconhecida '%%%1'",
    "unknown token '%%%1'": "marcador desconhecido '%%%1'",

    # RenameSection
    "Rename files": "Renomear arquivos",

    # TitleBar
    "Minimize": "Minimizar",
    "Maximize": "Maximizar",
    "Restore": "Restaurar",
    "Close": "Fechar",

    # TrackLog
    "XML syntax error: %1": "Erro de sintaxe XML: %1",
    "no timestamped points found": "nenhum ponto com carimbo de tempo encontrado",
    "no <trkpt> or <wpt> elements found": "nenhum elemento <trkpt> ou <wpt> encontrado",

    # WatermarkSection
    "Stamp watermark on JPEGs": "Estampar marca d'água em JPEGs",
    "Text template": "Modelo de texto",
    "e.g. {date} - {caption}": "ex.: {date} - {caption}",
    "Insert:": "Inserir:",
    "Position": "Posição",
    "Bottom-Right": "Inferior Direito",
    "Bottom-Left": "Inferior Esquerdo",
    "Top-Right": "Superior Direito",
    "Top-Left": "Superior Esquerdo",
    "Center": "Centro",
    "Size: ": "Tamanho: ",
    "Opacity: ": "Opacidade: ",
    "Contrast shadow": "Sombra de contraste",
    "Watermarks are stamped directly onto JPEG photos. Original EXIF and metadata are preserved.":
        "A marca d'água é estampada diretamente nos pixels de fotos JPEG. Todos os metadados e EXIF originais são preservados.",

    # Remaining contexts & strings
    "%1 — %2": "%1 — %2",
    "%1  →  %2": "%1  →  %2",
    "no date": "sem data",
    "unchanged — %1": "inalterado — %1",
    "This format cannot be previewed here, but ExifTool will still read it when writing.":
        "Este formato não pode ser pré-visualizado aqui, mas o ExifTool ainda o lerá durante a gravação.",
    "No file in this batch has a position to work from.":
        "Nenhum arquivo neste lote possui localização de referência.",
    "Location: %1": "Localização: %1",
    "YYYYMMDD_HHMMSS": "AAAAMMDD_HHMMSS",
    "YYYYMMDD-HHMMSS": "AAAAMMDD-HHMMSS",
    "YYYY-MM-DD HH.MM.SS": "AAAA-MM-DD HH.MM.SS",
    "YYYYMMDD (date only)": "AAAAMMDD (somente data)",
    "YYYY-MM-DD (date only)": "AAAA-MM-DD (somente data)",
    "Show": "Exibir",
    "Photos and videos": "Fotos e vídeos",
    "Any camera": "Qualquer câmera",
    "Name contains": "Nome contém",
    "Taken from": "Tirada a partir de",
    "yyyy-mm-dd": "aaaa-mm-dd",
    "Taken to": "Tirada até",
    "A file with no date cannot match a date range, so it is left out.":
        "Arquivos sem data não correspondem a intervalos de data e são excluídos do filtro.",
    "Clear": "Limpar",
    "%1 s": "%1 s",
    "%1 min": "%1 min",
    "%1 h": "%1 h",
    "no positions to work from": "nenhuma coordenada de referência",
    "%1 outside the track": "%1 fora da trilha",
    "gap of %1 between fixes": "lacuna de %1 entre os pontos",
    "the surrounding positions are unusable": "as coordenadas vizinhas são inutilizáveis",
    "Leave locations alone": "Não alterar localizações",
    "Fill gaps from neighbouring files": "Preencher lacunas com arquivos vizinhos",
    "Files that already carry a position become the reference points. Files without one are placed between them, by time. Nothing that already has a position is touched.":
        "Arquivos que já possuem localização servem como pontos de referência. Os arquivos intermediários são posicionados proporcionalmente no tempo. Arquivos já geolocalizados não são modificados.",
    "From a GPS track log": "De uma trilha GPS (GPX/KML)",
    "no track chosen": "nenhuma trilha selecionada",
    "Choose…": "Escolher…",
    "Pin a position on the map": "Fixar posição no mapa",
    "Click the map to drop a pin. Every file without a position of its own is placed there; files that already have one are left alone, as with the other sources.":
        "Clique no mapa para marcar um local. Todos os arquivos sem coordenadas próprias receberão essa posição; arquivos já geolocalizados serão preservados.",
    "%1  (%2, %3)": "%1  (%2, %3)",
    "%1, %2": "%1, %2",
    "Between two fixes, at most": "Máximo entre dois pontos",
    " min": " min",
    "Beyond the ends, at most": "Máximo além dos limites",
    "Show the map": "Exibir o mapa",
    "Looks up the town each position falls in, using the database bundled with ExifTool. Nothing is written into the files, and nothing is sent over the network.":
        "Identifica o município e região de cada posição utilizando o banco de dados incluído no ExifTool. Nada é gravado nos arquivos e nada é enviado pela rede.",
    "GPS track logs (*.gpx *.kml *.tcx *.log *.txt *.csv *.json)": "Trilhas GPS (*.gpx *.kml *.tcx *.log *.txt *.csv *.json)",
    "EXIF GUI Editor": "EXIF GUI Editor",
    "Write changes": "Gravar alterações",
    "Writing": "Gravando",
    "Writing %1 of %2 — %3": "Gravando %1 de %2 — %3",
    "Preparing…": "Preparando…",
    "This file: %1%": "Este arquivo: %1%",
    "Export finished": "Exportação concluída",
    "%1 — %n file(s)": ("%1 — %n arquivo", "%1 — %n arquivos"),
    "Pin: %1": "Ponto: %1",
    "Pin: %1, %2": "Ponto: %1, %2",
    "Fit to files": "Ajustar aos arquivos",
    "ExifTool is not running.": "O ExifTool não está em execução.",
    "ExifTool returned no metadata for this file.": "O ExifTool não retornou metadados para este arquivo.",
    "© 2026 Your Name": "© 2026 Seu Nome",
    "Creator": "Criador",
    "who took it": "quem tirou a foto",
    "who should be credited": "quem deve receber créditos",
    "Caption": "Legenda",
    "what this is": "descrição do conteúdo",
    "Keywords": "Palavras-chave",
    "beach, family, 2026": "praia, família, 2026",
    "Separated by commas. Replaces the keywords a file already has rather than adding to them.":
        "Separadas por vírgula. Substitui as palavras-chave existentes em vez de adicioná-las.",
    "An empty box leaves that field as it is. To remove what a file already carries, use Privacy.":
        "Campos em branco mantêm o valor atual. Para apagar dados existentes, utilize a seção Privacidade.",
    "Rewrite the originals": "Regravar os originais",
    "Write copies to a folder": "Salvar cópias em uma pasta",
    "no folder chosen": "nenhuma pasta selecionada",
    "Delete each original after it is copied": "Excluir cada arquivo original após cópia concluída",
    "file no longer exists": "o arquivo não existe mais",
    "ExifTool cannot write this format": "o ExifTool não suporta gravação neste formato",
    "fragmented MP4 — cannot be rewritten": "MP4 fragmentado — não suporta regravação",
    "over 4 GB with 32-bit offsets — remux required": "acima de 4 GB com offsets de 32 bits — remux necessário",
    "Not enough free space on %1: %2 needed, %3 available.": "Espaço livre insuficiente em %1: %2 necessários, %3 disponíveis.",
    "Keep the capture date": "Preservar a data de captura",
    "Writes the date back after the strip, so the file still knows when it was taken.":
        "Grava a data de volta após a limpeza, mantendo o momento em que foi tirada.",
    "Remove camera identification": "Remover identificação da câmera",
    "Make, model, lens, software and the serial numbers that tie a set of photos to one physical camera.":
        "Marca, modelo, lente, software e números de série que identificam a câmera física.",
    "Remove location": "Remover localização",
    "Every place a position hides, including the XMP copy and all three QuickTime atoms in a video.":
        "Todos os locais com coordenadas, incluindo cópias XMP e os três átomos QuickTime em vídeos.",
    "'%1' did not answer -ver in time.": "'%1' não respondeu ao teste de versão em tempo hábil.",
    "'%1 -ver' exited with code %2.": "'%1 -ver' encerrou com código %2.",
    "'%1 -ver' produced no output.": "'%1 -ver' não produziu nenhuma saída.",
    "configured path": "caminho configurado",
    "bundled copy": "cópia integrada",
    "PATH": "variável PATH",
    "%1: '%2' does not exist": "%1: '%2' não existe",
    "%1: %2": "%1: %2",
    "%1: version %2 is older than the required %3": "%1: versão %2 é anterior à necessária %3",
    "No exiftool binary was found.": "Nenhum executável do ExifTool foi encontrado.",
    "No usable exiftool binary was found:\n%1": "Nenhum executável funcional do ExifTool foi encontrado:\n%1",
    "!": "!",
    "BLOCKED": "BLOQUEADO",
    "VIDEO": "VÍDEO",
    "READ-ONLY": "SOMENTE LEITURA",
    "no date — %1": "sem data — %1",
    "%1 (file date)": "%1 (data do arquivo)",
    "reading…": "lendo…",
    "→ %1": "→ %1",
    "the mask is empty": "a máscara está vazia",
    "'%1' cannot appear in a filename": "'%1' não pode constar em um nome de arquivo",
    "the mask ends with a stray '%'": "a máscara termina com um '%' sem marcador",
    "'%%' must be followed by an ExifTool token": "'%%' deve ser seguido de um marcador do ExifTool",
    "unknown token '%%1'": "marcador desconhecido '%%1'",
    "the mask would remove the file extension — add %%e": "a máscara removeria a extensão do arquivo — inclua %%e",
    "%Y — year (2026)": "%Y — ano com 4 dígitos (2026)",
    "%y — year (26)": "%y — ano com 2 dígitos (26)",
    "%m — month": "%m — mês (01-12)",
    "%d — day": "%d — dia (01-31)",
    "%H — hour": "%H — hora (00-23)",
    "%M — minute": "%M — minuto (00-59)",
    "%S — second": "%S — segundo (00-59)",
    "%%f — original name": "%%f — nome original",
    "%%e — extension": "%%e — extensão do arquivo",
    "%%-c — number, if a name repeats": "%%-c — índice sequencial se houver duplicata",
    "Derived from file positions": "Derivada das localizações dos arquivos",
    "none of the files carry a usable position": "nenhum dos arquivos contém uma localização utilizável",
    "could not write the temporary track": "não foi possível gravar a trilha temporária",
    "Minimise": "Minimizar",
    "Maximise": "Maximizar",
    "could not open the track file": "não foi possível abrir o arquivo de trilha",
    "the track file is not valid XML": "o arquivo de trilha não é um XML válido",
    "the track file has no timestamped points": "o arquivo de trilha não contém pontos com carimbo de tempo",

    # FilterBar & Settings
    "All": "Todos",
    "Photos": "Fotos",
    "Videos": "Vídeos",
    "Search by name…": "Buscar por nome…",
    "From:": "De:",
    "To:": "Até:",
    "Settings": "Configurações",
    "Appearance & Language": "Aparência & Idioma",
    "Language": "Idioma",
    "System Default": "Padrão do Sistema",
    "Theme": "Tema",
    "Dark": "Escuro",
    "Light": "Claro",
    "Language changes will take full effect upon restarting the application.":
        "Alterações de idioma terão efeito completo após reiniciar o aplicativo.",
    "Behavior & Metadata": "Comportamento & Metadados",
    "Treat QuickTime and MP4 timestamps as UTC (-api QuickTimeUTC=1)":
        "Tratar datas de QuickTime e MP4 como UTC (-api QuickTimeUTC=1)",
    "Show offline city and place names in the grid":
        "Exibir nomes offline de cidades e locais na grade",
    "ExifTool Engine": "Motor ExifTool",
    "Bundled ExifTool (Default)": "ExifTool Integrado (Padrão)",
    "Status: %1": "Status: %1",
    "About EXIF GUI Editor": "Sobre o EXIF GUI Editor",
    "Version 1.0 • Built with Qt 6 & FluentWinUI3":
        "Versão 1.0 • Desenvolvido com Qt 6 & FluentWinUI3",
    "Version %1 (Build %2) • Built with Qt 6 & FluentWinUI3":
        "Versão %1 (Compilação %2) • Desenvolvido com Qt 6 & FluentWinUI3",
    "License: GNU Lesser General Public License v3 (LGPL v3)":
        "Licença: GNU Lesser General Public License v3 (LGPL v3)",
    "Powered by ExifTool by Phil Harvey":
        "Powered by ExifTool by Phil Harvey",
    "ExifTool is open-source software distributed under the Perl Artistic License or GNU GPL.":
        "O ExifTool é um software de código aberto distribuído sob a Perl Artistic License ou GNU GPL.",
    "Third-Party Licenses & Dependencies":
        "Licenças de Terceiros & Dependências",
    "Choose ExifTool Executable": "Escolher Executável do ExifTool",
    "Appearance & Personalization": "Aparência & Personalização",
    "Backdrop effect": "Efeito de fundo",
    "Acrylic (Frosted Glass Blur)": "Acrílico (Desfoque Vidro Fosco)",
    "Mica (Wallpaper Tint)": "Mica (Coloração do Papel de Parede)",
    "Mica Alt (Tabbed)": "Mica Alt (Abas)",
    "None (Solid)": "Nenhum (Sólido)"
}

def translate_file(ts_path):
    tree = ET.parse(ts_path)
    root = tree.getroot()

    translated_count = 0
    for ctx in root.findall('context'):
        for msg in ctx.findall('message'):
            src_elem = msg.find('source')
            if src_elem is None or not src_elem.text:
                continue
            src = src_elem.text
            num = msg.get('numerus') == 'yes'

            if src in translations_pt_BR:
                trans = translations_pt_BR[src]
                trans_elem = msg.find('translation')
                if trans_elem is None:
                    trans_elem = ET.SubElement(msg, 'translation')

                # Clear unfinished flag
                if 'type' in trans_elem.attrib:
                    del trans_elem.attrib['type']

                if num and isinstance(trans, tuple):
                    trans_elem.text = None
                    for child in list(trans_elem):
                        trans_elem.remove(child)
                    n1 = ET.SubElement(trans_elem, 'numerusform')
                    n1.text = trans[0]
                    n2 = ET.SubElement(trans_elem, 'numerusform')
                    n2.text = trans[1]
                else:
                    trans_elem.text = trans if isinstance(trans, str) else trans[0]
                translated_count += 1

    tree.write(ts_path, encoding='utf-8', xml_declaration=True)
    print(f"Updated {translated_count} translations in {ts_path}")

if __name__ == '__main__':
    translate_file('translations/exifguieditor_pt_BR.ts')
