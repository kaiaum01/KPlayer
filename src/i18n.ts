import type { LanguageCode } from './types';

export const LANGUAGE_NAMES: readonly [string, string, string, string, string, string] = [
  'Português (BR)',
  'English',
  'Español',
  'Русский',
  'Français',
  'Deutsch',
];

export const LANGUAGE_SHORT_NAMES: readonly [string, string, string, string, string, string] = [
  'PT-BR',
  'EN',
  'ES',
  'RU',
  'FR',
  'DE',
];

export interface LanguageRegionConfig {
  code: LanguageCode;
  bcp47: string;
  apiLang: 'pt' | 'en' | 'es' | 'ru' | 'fr' | 'de';
  iptvLangKey: string;
  radioCountryCode: string;
  radioRegionLabel: string;
}

export const LANGUAGE_REGIONS: readonly LanguageRegionConfig[] = [
  {
    code: 0,
    bcp47: 'pt-BR',
    apiLang: 'pt',
    iptvLangKey: 'Portuguese',
    radioCountryCode: 'BR',
    radioRegionLabel: 'Brasil',
  },
  {
    code: 1,
    bcp47: 'en-US',
    apiLang: 'en',
    iptvLangKey: 'English',
    radioCountryCode: 'US',
    radioRegionLabel: 'United States',
  },
  {
    code: 2,
    bcp47: 'es-ES',
    apiLang: 'es',
    iptvLangKey: 'Spanish',
    radioCountryCode: 'ES',
    radioRegionLabel: 'España',
  },
  {
    code: 3,
    bcp47: 'ru-RU',
    apiLang: 'ru',
    iptvLangKey: 'Russian',
    radioCountryCode: 'RU',
    radioRegionLabel: 'Россия',
  },
  {
    code: 4,
    bcp47: 'fr-FR',
    apiLang: 'fr',
    iptvLangKey: 'French',
    radioCountryCode: 'FR',
    radioRegionLabel: 'France',
  },
  {
    code: 5,
    bcp47: 'de-DE',
    apiLang: 'de',
    iptvLangKey: 'German',
    radioCountryCode: 'DE',
    radioRegionLabel: 'Deutschland',
  },
];

export function getRegionForLanguage(lang: LanguageCode): LanguageRegionConfig {
  return LANGUAGE_REGIONS[lang] ?? LANGUAGE_REGIONS[0];
}

export function getLocaleForLanguage(lang: LanguageCode): string {
  return getRegionForLanguage(lang).bcp47;
}

export function detectRegionalLanguage(): LanguageCode {
  if (typeof navigator === 'undefined') return 0;
  const candidates =
    Array.isArray(navigator.languages) && navigator.languages.length > 0
      ? navigator.languages
      : navigator.language
      ? [navigator.language]
      : [];
  for (const raw of candidates) {
    const lc = String(raw || '').trim().toLowerCase();
    if (!lc) continue;
    if (lc.startsWith('pt')) return 0;
    if (lc.startsWith('en')) return 1;
    if (lc.startsWith('es')) return 2;
    if (lc.startsWith('ru') || lc.startsWith('uk') || lc.startsWith('be')) return 3;
    if (lc.startsWith('fr')) return 4;
    if (lc.startsWith('de')) return 5;
  }
  return 0;
}

// Tuple order: [English, Español, Русский, Français, Deutsch]
type TranslationTuple = readonly [string, string, string, string, string];

const DICTIONARY: Record<string, TranslationTuple> = {
  // General & Navigation
  'Pasta': ['Folder', 'Carpeta', 'Папка', 'Dossier', 'Ordner'],
  'Músicas': ['Music', 'Música', 'Музыка', 'Musique', 'Musik'],
  'Vídeos': ['Videos', 'Vídeos', 'Видео', 'Vidéos', 'Videos'],
  'Rádio Online': ['Online Radio', 'Radio Online', 'Онлайн-радио', 'Radio en ligne', 'Webradio'],
  'Rádio': ['Radio', 'Radio', 'Радио', 'Radio', 'Radio'],
  'IPTV': ['IPTV', 'IPTV', 'IPTV', 'IPTV', 'IPTV'],
  'Clima': ['Weather', 'Clima', 'Погода', 'Météo', 'Wetter'],
  'Clássico': ['Classic', 'Clásico', 'Классика', 'Classique', 'Klassisch'],
  'Console Blade • Tema Oficial': ['Console Blade • Official Theme', 'Console Blade • Tema oficial', 'Console Blade • Официальная тема', 'Console Blade • Thème officiel', 'Console Blade • Offizielles Design'],
  'Cor anterior': ['Previous color', 'Color anterior', 'Предыдущий цвет', 'Couleur précédente', 'Vorherige Farbe'],
  'Próxima cor': ['Next color', 'Siguiente color', 'Следующий цвет', 'Couleur suivante', 'Nächste Farbe'],
  'Bom dia': ['Good morning', 'Buenos días', 'Доброе утро', 'Bonjour', 'Guten Morgen'],
  'Boa tarde': ['Good afternoon', 'Buenas tardes', 'Добрый день', 'Bon après-midi', 'Guten Tag'],
  'Boa noite': ['Good evening', 'Buenas noches', 'Добрый вечер', 'Bonsoir', 'Guten Abend'],
  'Episódios': ['Episodes', 'Episodios', 'Эпизоды', 'Épisodes', 'Folgen'],
  'Pesquisar podcasts': ['Search podcasts', 'Buscar pódcasts', 'Поиск подкастов', 'Rechercher des podcasts', 'Podcasts suchen'],
  'Não foi possível carregar os podcasts.': ['Could not load podcasts.', 'No se pudieron cargar los pódcasts.', 'Не удалось загрузить подкасты.', 'Impossible de charger les podcasts.', 'Podcasts konnten nicht geladen werden.'],
  'Nenhum resultado': ['No results', 'Sin resultados', 'Нет результатов', 'Aucun résultat', 'Keine Ergebnisse'],
  'Seu som.': ['Your sound.', 'Tu sonido.', 'Ваш звук.', 'Votre son.', 'Dein Sound.'],
  'Sua tela.': ['Your screen.', 'Tu pantalla.', 'Ваш экран.', 'Votre écran.', 'Dein Bildschirm.'],
  'Notícias': ['News', 'Noticias', 'Новости', 'Actualités', 'Nachrichten'],
  'Notícias & Placar': ['News & Scores', 'Noticias y Marcador', 'Новости и счёт', 'Actus & Scores', 'News & Ergebnisse'],
  'Placar da Bola': ['Live Scores', 'Marcador en Vivo', 'Футбол Live', 'Scores en Direct', 'Fußball Live'],
  'Casa Smart': ['Smart Home', 'Casa Inteligente', 'Умный дом', 'Maison Connectée', 'Smart Home'],
  'Arquivos': ['Files', 'Archivos', 'Файлы', 'Fichiers', 'Dateien'],
  'Gerenciador': ['File Manager', 'Gestor de Archivos', 'Файловый менеджер', 'Gestionnaire', 'Dateimanager'],
  'Opções': ['Settings', 'Opciones', 'Настройки', 'Paramètres', 'Einstellungen'],
  'Favoritas': ['Favorites', 'Favoritas', 'Избранное', 'Favoris', 'Favoriten'],
  'Favoritos': ['Favorites', 'Favoritos', 'Избранное', 'Favoris', 'Favoriten'],
  'Letras': ['Lyrics', 'Letras', 'Текст', 'Paroles', 'Songtext'],
  'Fila': ['Queue', 'Cola', 'Очередь', 'File d’attente', 'Warteschlange'],
  'Voltar': ['Back', 'Volver', 'Назад', 'Retour', 'Zurück'],
  'Abrir': ['Open', 'Abrir', 'Открыть', 'Ouvrir', 'Öffnen'],
  'Navegar': ['Navigate', 'Navegar', 'Навигация', 'Naviguer', 'Navigieren'],
  'Mover': ['Move', 'Mover', 'Выбор', 'Déplacer', 'Bewegen'],
  'Ajustar': ['Adjust', 'Ajustar', 'Изменить', 'Ajuster', 'Anpassen'],
  'Confirmar': ['Confirm', 'Confirmar', 'Подтвердить', 'Confirmer', 'Bestätigen'],
  'Cancelar': ['Cancel', 'Cancelar', 'Отмена', 'Annuler', 'Abbrechen'],
  'Fechar': ['Close', 'Cerrar', 'Закрыть', 'Fermer', 'Schließen'],
  'Atualizar': ['Refresh', 'Actualizar', 'Обновить', 'Actualiser', 'Aktualisieren'],
  'Aba': ['Tab', 'Pestaña', 'Вкладка', 'Onglet', 'Tab'],
  'Faixa': ['Track', 'Pista', 'Трек', 'Piste', 'Titel'],
  'Pausar': ['Pause', 'Pausar', 'Пауза', 'Pause', 'Pause'],
  'Tocar': ['Play', 'Reproducir', 'Играть', 'Lire', 'Abspielen'],
  'Anterior': ['Previous', 'Anterior', 'Назад', 'Précédent', 'Zurück'],
  'Próxima': ['Next', 'Siguiente', 'Далее', 'Suivant', 'Weiter'],
  'Ativo': ['Active', 'Activo', 'Активно', 'Actif', 'Aktiv'],
  'Ligado': ['On', 'Activado', 'Вкл.', 'Activé', 'Ein'],
  'Desligado': ['Off', 'Desactivado', 'Выкл.', 'Désactivé', 'Aus'],
  'Sair': ['Exit', 'Salir', 'Выход', 'Quitter', 'Beenden'],
  'Páginas': ['Pages', 'Páginas', 'Страницы', 'Pages', 'Seiten'],
  'Selecionado': ['Selected', 'Seleccionado', 'Выбрано', 'Sélectionné', 'Ausgewählt'],
  'Canal': ['Channel', 'Canal', 'Канал', 'Chaîne', 'Kanal'],
  'Pressione B para abrir': ['Press B to open', 'Pulsa B para abrir', 'Нажмите B для открытия', 'Appuyez sur B pour ouvrir', 'B drücken zum Öffnen'],
  'TOCANDO': ['PLAYING', 'REPRODUCIENDO', 'ИГРАЕТ', 'LECTURE', 'LÄUFT'],
  'PAUSADO': ['PAUSED', 'EN PAUSA', 'ПАУЗА', 'EN PAUSE', 'PAUSIERT'],
  'PLAYER': ['PLAYER', 'REPRODUCTOR', 'ПЛЕЕР', 'LECTEUR', 'PLAYER'],
  'DECK PRONTO': ['DECK READY', 'DECK LISTO', 'ДЕКА ГОТОВА', 'PLATINE PRÊTE', 'DECK BEREIT'],
  'AO VIVO': ['LIVE', 'EN VIVO', 'ЭФИР', 'EN DIRECT', 'LIVE'],
  'Ao vivo': ['Live', 'En vivo', 'В эфире', 'En direct', 'Live'],

  // Hub & Redesigned UI subtitles
  'Biblioteca de áudio': ['Audio library', 'Biblioteca de audio', 'Аудиотека', 'Bibliothèque audio', 'Audiothek'],
  'Cinema local': ['Local cinema', 'Cine local', 'Локальное кино', 'Cinéma local', 'Lokales Kino'],
  'Estações ao vivo': ['Live stations', 'Emisoras en vivo', 'Прямые станции', 'Stations en direct', 'Live-Sender'],
  'TV ao vivo & VOD': ['Live TV & VOD', 'TV en vivo y VOD', 'ТВ и фильмы', 'TV en direct & VOD', 'Live-TV & VOD'],
  'Idiomas · Brasil Saimo': ['Languages · Brazil Saimo', 'Idiomas · Brasil Saimo', 'Языки · Бразилия Saimo', 'Langues · Brésil Saimo', 'Sprachen · Brasilien Saimo'],
  'Manchetes & Placar': ['Headlines & Scores', 'Titulares y Marcador', 'Заголовки и счёт', 'Titres & Scores', 'Schlagzeilen & Ergebnisse'],
  'Ao vivo · Região': ['Live · Region', 'En vivo · Región', 'Эфир · Регион', 'En direct · Région', 'Live · Region'],
  'Tuya · Luzes & Tomadas': ['Tuya · Lights & Plugs', 'Tuya · Luces y Enchufes', 'Tuya · Свет и розетки', 'Tuya · Lampes & Prises', 'Tuya · Licht & Steckdosen'],
  'Raiz · Editor · 7-Zip': ['Root · Editor · 7-Zip', 'Raíz · Editor · 7-Zip', 'Корень · Редактор · 7-Zip', 'Racine · Éditeur · 7-Zip', 'Root · Editor · 7-Zip'],
  'Previsão & Ajustes': ['Forecast & Settings', 'Pronóstico y Ajustes', 'Прогноз и настройки', 'Météo & Paramètres', 'Wetter & Einstellungen'],
  'Temas · Áudio · Sistema': ['Themes · Audio · System', 'Temas · Audio · Sistema', 'Темы · Аудио · Система', 'Thèmes · Audio · Système', 'Themes · Audio · System'],
  'Sistema & Clima': ['System & Weather', 'Sistema y Clima', 'Система и погода', 'Système & Météo', 'System & Wetter'],
  'Idiomas de TV': ['TV Languages', 'Idiomas de TV', 'Языки ТВ', 'Langues TV', 'TV-Sprachen'],

  // Home & Media status
  'Escolha sua mídia': ['Choose your media', 'Elige tu contenido', 'Выберите медиа', 'Choisissez vos médias', 'Medien auswählen'],
  'Biblioteca': ['Library', 'Biblioteca', 'Библиотека', 'Bibliothèque', 'Mediathek'],
  'Arquivos locais': ['Local files', 'Archivos locales', 'Локальные файлы', 'Fichiers locaux', 'Lokale Dateien'],
  'Pronto para dar o play': ['Ready to play', 'Listo para reproducir', 'Готово к воспроизведению', 'Prêt à lire', 'Bereit zur Wiedergabe'],
  'Nenhum arquivo encontrado': ['No files found', 'No se encontraron archivos', 'Файлы не найдены', 'Aucun fichier trouvé', 'Keine Dateien gefunden'],
  'Pasta vazia': ['Empty folder', 'Carpeta vacía', 'Пустая папка', 'Dossier vide', 'Leerer Ordner'],
  'Sem músicas nesta pasta': ['No music in this folder', 'Sin música en esta carpeta', 'В этой папке нет музыки', 'Aucune musique dans ce dossier', 'Keine Musik in diesem Ordner'],
  'Sem vídeos nesta pasta': ['No videos in this folder', 'Sin vídeos en esta carpeta', 'В этой папке нет видео', 'Aucune vidéo dans ce dossier', 'Keine Videos in diesem Ordner'],
  'Adicione músicas ou vídeos nas pastas': ['Add music or videos to the folders', 'Agrega música o vídeos en las carpetas', 'Добавьте музыку или видео в папки', 'Ajoutez des musiques ou vidéos dans les dossiers', 'Füge Musik oder Videos zu den Ordnern hinzu'],
  'Artista não informado': ['Unknown artist', 'Artista desconocido', 'Неизвестный исполнитель', 'Artiste inconnu', 'Unbekannter Künstler'],
  'Reprodução local': ['Local playback', 'Reproducción local', 'Локальное воспроизведение', 'Lecture locale', 'Lokale Wiedergabe'],
  'Abrindo...': ['Opening...', 'Abriendo...', 'Открытие...', 'Ouverture...', 'Wird geöffnet...'],
  'Sem conexão': ['No connection', 'Sin conexión', 'Нет подключения', 'Aucune connexion', 'Keine Verbindung'],
  'Conectando...': ['Connecting...', 'Conectando...', 'Подключение...', 'Connexion...', 'Verbinden...'],
  'Carregando...': ['Loading...', 'Cargando...', 'Загрузка...', 'Chargement...', 'Wird geladen...'],
  'Carregando estações...': ['Loading stations...', 'Cargando emisoras...', 'Загрузка станций...', 'Chargement des stations...', 'Sender werden geladen...'],
  'Carregando canais...': ['Loading channels...', 'Cargando canales...', 'Загрузка каналов...', 'Chargement des chaînes...', 'Kanäle werden geladen...'],
  'Nenhuma estação disponível': ['No stations available', 'No hay emisoras disponibles', 'Нет доступных станций', 'Aucune station disponible', 'Keine Sender verfügbar'],
  'Nenhum canal disponível': ['No channels available', 'No hay canales disponibles', 'Нет доступных каналов', 'Aucune chaîne disponible', 'Keine Kanäle verfügbar'],
  'Não foi possível abrir': ['Could not open', 'No se pudo abrir', 'Не удалось открыть', 'Impossible d’ouvrir', 'Konnte nicht geöffnet werden'],
  'Conecte o Wi-Fi para ouvir rádios online': ['Connect to Wi-Fi to listen to online radio', 'Conecta el Wi-Fi para escuchar radio online', 'Подключите Wi-Fi для прослушивания онлайн-радио', 'Connectez le Wi-Fi pour écouter la radio en ligne', 'WLAN verbinden, um Webradio zu hören'],
  'Conecte o Wi-Fi para assistir canais': ['Connect to Wi-Fi to watch live channels', 'Conecta el Wi-Fi para ver canales en vivo', 'Подключите Wi-Fi для просмотра каналов', 'Connectez le Wi-Fi pour regarder les chaînes', 'WLAN verbinden, um Kanäle anzusehen'],
  'Ouvindo agora': ['Now playing', 'Escuchando ahora', 'Сейчас играет', 'En cours d’écoute', 'Läuft gerade'],
  'Ao vivo agora': ['Live now', 'En vivo ahora', 'Сейчас в эфире', 'En direct maintenant', 'Jetzt live'],
  'Sem letra': ['No lyrics', 'Sin letra', 'Нет текста', 'Sans paroles', 'Kein Songtext'],
  'Sem letra para esta música': ['No lyrics for this song', 'Sin letra para esta canción', 'Нет текста для этой песни', 'Pas de paroles pour ce titre', 'Kein Songtext für diesen Titel'],
  'Aguardando a letra...': ['Waiting for lyrics...', 'Esperando la letra...', 'Ожидание текста...', 'En attente des paroles...', 'Warte auf Songtext...'],
  'Letras sincronizadas (.lrc) prontas': ['Synced lyrics (.lrc) ready', 'Letras sincronizadas (.lrc) listas', 'Синхронные тексты (.lrc) готовы', 'Paroles synchronisées (.lrc) prêtes', 'Synchronisierte Texte (.lrc) bereit'],
  'Adicione um arquivo .lrc na pasta da música': ['Add a .lrc file in the music folder', 'Añade un archivo .lrc en la carpeta de música', 'Добавьте файл .lrc в папку с музыкой', 'Ajoutez un fichier .lrc dans le dossier musical', 'Lege eine .lrc-Datei im Musikordner ab'],

  // Radio Categories
  'Brasil': ['Brazil', 'Brasil', 'Бразилия', 'Brésil', 'Brasilien'],
  'Mais ouvidas': ['Top Played', 'Más escuchadas', 'Популярные', 'Les plus écoutées', 'Meistgehört'],
  'Pop': ['Pop', 'Pop', 'Поп', 'Pop', 'Pop'],
  'Rock': ['Rock', 'Rock', 'Рок', 'Rock', 'Rock'],
  'Rádio do Usuário': ['User Radio', 'Radio del Usuario', 'Моё радио', 'Radio utilisateur', 'Eigene Radios'],

  // IPTV Tabs & Labels
  'Canais': ['Channels', 'Canales', 'Каналы', 'Chaînes', 'Sender'],
  'Filmes': ['Movies', 'Películas', 'Фильмы', 'Films', 'Filme'],
  'Séries': ['Series', 'Series', 'Сериалы', 'Séries', 'Serien'],
  'Usuário': ['User', 'Usuario', 'Мои списки', 'Utilisateur', 'Benutzer'],
  'Atualizado': ['Updated', 'Actualizado', 'Обновлено', 'Mis à jour', 'Aktualisiert'],
  'Estação salva nos favoritos': ['Station saved to favorites', 'Emisora guardada en favoritos', 'Станция добавлена в избранное', 'Station ajoutée aux favoris', 'Sender zu Favoriten hinzugefügt'],
  'Estação removida dos favoritos': ['Station removed from favorites', 'Emisora quitada de favoritos', 'Станция удалена из избранного', 'Station retirée des favoris', 'Sender aus Favoriten entfernt'],
  'Canal salvo nos favoritos': ['Channel saved to favorites', 'Canal guardado en favoritos', 'Канал добавлен в избранное', 'Chaîne ajoutée aux favoris', 'Sender zu Favoriten hinzugefügt'],
  'Canal removido dos favoritos': ['Channel removed from favorites', 'Canal quitado de favoritos', 'Канал удалён из избранного', 'Chaîne retirée des favoris', 'Sender aus Favoriten entfernt'],

  // Options & Settings
  'Tema': ['Theme', 'Tema', 'Тема', 'Thème', 'Design'],
  'Temas': ['Themes', 'Temas', 'Темы', 'Thèmes', 'Designs'],
  'Idioma': ['Language', 'Idioma', 'Язык', 'Langue', 'Sprache'],
  'Tela': ['Display', 'Pantalla', 'Экран', 'Écran', 'Anzeige'],
  'Visualizador': ['Visualizer', 'Visualizador', 'Визуализатор', 'Visualiseur', 'Visualizer'],
  'Ajustar à tela': ['Fit to screen', 'Ajustar a pantalla', 'По размеру экрана', 'Ajuster à l’écran', 'An Bildschirm anpassen'],
  'Preencher tela': ['Fill screen', 'Llenar pantalla', 'Заполнить экран', 'Remplir l’écran', 'Bildschirm füllen'],
  'Tamanho original': ['Original size', 'Tamaño original', 'Исходный размер', 'Taille d’origine', 'Originalgröße'],
  'Ajuste': ['Aspect', 'Ajuste', 'Масштаб', 'Format', 'Bildformat'],
  'Áudio': ['Audio', 'Audio', 'Аудио', 'Audio', 'Audio'],
  'Áudio padrão': ['Default audio', 'Audio predeterminado', 'Аудио по умолчанию', 'Audio par défaut', 'Standard-Audio'],
  'Legenda': ['Subtitles', 'Subtítulos', 'Субтитры', 'Sous-titres', 'Untertitel'],
  'Desativada': ['Off', 'Desactivada', 'Выкл.', 'Désactivé', 'Aus'],
  'Repetir': ['Repeat', 'Repetir', 'Повтор', 'Répéter', 'Wiederholen'],
  'Repetir faixa': ['Repeat track', 'Repetir pista', 'Повтор трека', 'Répéter la piste', 'Titel wiederholen'],
  'Repetir fila': ['Repeat queue', 'Repetir cola', 'Повтор очереди', 'Répéter la file', 'Liste wiederholen'],
  'Aleatório': ['Shuffle', 'Aleatorio', 'Случайно', 'Aléatoire', 'Zufällig'],
  'Equalizador': ['Equalizer', 'Ecualizador', 'Эквалайзер', 'Égaliseur', 'Equalizer'],
  'Velocidade': ['Speed', 'Velocidad', 'Скорость', 'Vitesse', 'Tempo'],
  'Sleep Timer': ['Sleep Timer', 'Temporizador', 'Таймер сна', 'Minuterie', 'Sleep-Timer'],
  'Brilho': ['Brightness', 'Brillo', 'Яркость', 'Luminosité', 'Helligkeit'],
  'Volume': ['Volume', 'Volumen', 'Громкость', 'Volume', 'Lautstärke'],
  'Protetor de Tela': ['Screensaver', 'Protector de Pantalla', 'Заставка', 'Écran de veille', 'Bildschirmschoner'],
  'Transferência Wi-Fi': ['Wi-Fi Transfer', 'Transferencia Wi-Fi', 'Передача по Wi-Fi', 'Transfert Wi-Fi', 'WLAN-Übertragung'],
  'Diagnóstico': ['Diagnostics', 'Diagnóstico', 'Диагностика', 'Diagnostics', 'Diagnose'],
  'Termos de uso': ['Terms of Use', 'Términos de Uso', 'Условия использования', 'Conditions d’utilisation', 'Nutzungsbedingungen'],
  'Y  Termos de uso': ['Y  Terms of Use', 'Y  Términos de Uso', 'Y  Условия использования', 'Y  Conditions d’utilisation', 'Y  Nutzungsbedingungen'],
  'Favorita': ['Favorite', 'Favorita', 'Избранное', 'Favori', 'Favorit'],
  'Adicionar': ['Add', 'Añadir', 'Добавить', 'Ajouter', 'Hinzufügen'],
  'Remover': ['Remove', 'Quitar', 'Удалить', 'Retirer', 'Entfernen'],
  'Sair do aplicativo': ['Exit app', 'Salir de la aplicación', 'Выйти из приложения', 'Quitter l’application', 'App beenden'],
  'Abra uma mídia': ['Open a media file first', 'Abre un archivo primero', 'Сначала откройте медиафайл', 'Ouvrez d’abord un média', 'Öffne zuerst eine Datei'],
  'Toque para entrar': ['Tap to continue', 'Toca para entrar', 'Нажмите для входа', 'Appuyez pour entrer', 'Zum Fortfahren tippen'],
  'Pressione B para continuar': ['Press B to continue', 'Pulsa B para continuar', 'Нажмите B для продолжения', 'Appuyez sur B pour continuer', 'B drücken zum Fortfahren'],
  'Personalize seu reprodutor': ['Customize your player', 'Personaliza tu reproductor', 'Настройте свой плеер', 'Personnalisez votre lecteur', 'Passe deinen Player an'],
  'Escolha idioma e tema': ['Choose language and theme', 'Elige idioma y tema', 'Выберите язык и тему', 'Choisissez la langue et le thème', 'Sprache und Design wählen'],
  'Tudo pronto': ['All set', 'Todo listo', 'Всё готово', 'Tout est prêt', 'Alles bereit'],
  'Aviso importante': ['Important notice', 'Aviso importante', 'Важное уведомление', 'Avis important', 'Wichtiger Hinweis'],
  'Continuar': ['Continue', 'Continuar', 'Продолжить', 'Continuer', 'Weiter'],
  'Ler termos': ['Read terms', 'Leer términos', 'Читать условия', 'Lire les conditions', 'Bedingungen lesen'],
  'Sobre o aplicativo': ['About the application', 'Acerca de la aplicación', 'О приложении', 'À propos de l’application', 'Über die Anwendung'],
  'Transparência: IPTV e Rádio': ['Transparency: IPTV & Radio', 'Transparencia: IPTV y Radio', 'Прозрачность: IPTV и Радио', 'Transparence : IPTV et Radio', 'Transparenz: IPTV & Radio'],
  'Seus arquivos e preferências': ['Your files and preferences', 'Tus archivos y preferencias', 'Ваши файлы и настройки', 'Vos fichiers et préférences', 'Deine Dateien & Einstellungen'],
  'Licenças e avisos': ['Licenses and notices', 'Licencias y avisos', 'Лицензии и уведомления', 'Licences et mentions', 'Lizenzen und Hinweise'],
  'Seção +18 (Opcional — API Externa)': ['18+ Section (Optional — External API)', 'Sección +18 (Opcional — API Externa)', 'Раздел 18+ (Опционально — Внешний API)', 'Section 18+ (Optionnelle — API Externe)', '18+ Bereich (Optional — Externe API)'],
  'Sim': ['Yes', 'Sí', 'Да', 'Oui', 'Ja'],
  'Não': ['No', 'No', 'Нет', 'Non', 'Nein'],
  'Som ao navegar': ['Navigation sounds', 'Sonidos de navegación', 'Звуки навигации', 'Sons de navigation', 'Navigationstöne'],
  'Localização por IP': ['Location by IP', 'Ubicación por IP', 'Геолокация по IP', 'Position par IP', 'Standort per IP'],
  'Configurar': ['Configure', 'Configurar', 'Настроить', 'Configurer', 'Einrichten'],
  'Padrão': ['Default', 'Predeterminado', 'Стандартный', 'Par défaut', 'Standard'],
  'Inverter Menu Inicial': ['Flip Home Layout', 'Invertir Menú Inicial', 'Перевернуть главное меню', 'Inverser l’accueil', 'Startmenü spiegeln'],
  'Verificando...': ['Checking...', 'Comprobando...', 'Проверка...', 'Vérification...', 'Wird geprüft...'],
  'Atualização disponível': ['Update available', 'Actualización disponible', 'Доступно обновление', 'Mise à jour disponible', 'Update verfügbar'],
  'Atualizado na última versão': ['Up to date', 'Actualizado a la última versión', 'Установлена последняя версия', 'À jour', 'Auf dem neuesten Stand'],
  'Baixando atualização...': ['Downloading update...', 'Descargando actualización...', 'Загрузка обновления...', 'Téléchargement de la mise à jour...', 'Update wird heruntergeladen...'],
  'Reinstalar': ['Reinstall', 'Reinstalar', 'Переустановить', 'Réinstaller', 'Neu installieren'],
  'Atualizar KPlayer': ['Update KPlayer', 'Actualizar KPlayer', 'Обновить KPlayer', 'Mettre à jour KPlayer', 'KPlayer aktualisieren'],
  'Guia de Controles': ['Controls Guide', 'Guía de Controles', 'Гид по управлению', 'Guide des contrôles', 'Steuerungs-Guide'],
  'Novidades da Versão': ['What’s New', 'Novedades de la Versión', 'Что нового', 'Nouveautés', 'Was ist neu'],
  'Manual R36S': ['R36S Manual', 'Manual R36S', 'Инструкция R36S', 'Manuel R36S', 'R36S-Handbuch'],

  // Visualizer Modes
  'Barras Dinâmicas': ['Dynamic Bars', 'Barras Dinámicas', 'Динамические полосы', 'Barres dynamiques', 'Dynamische Balken'],
  'Onda Sonora': ['Sound Wave', 'Onda Sonora', 'Звуковая волна', 'Onde sonore', 'Schallwelle'],
  'Pulso Radial': ['Radial Pulse', 'Pulso Radial', 'Радиальный импульс', 'Impulsion radiale', 'Radialer Puls'],
  'Espelho Neon': ['Neon Mirror', 'Espejo Neón', 'Неоновое зеркало', 'Miroir néon', 'Neon-Spiegel'],
  'Picos Clássicos': ['Classic Peaks', 'Picos Clásicos', 'Классические пики', 'Pics classiques', 'Klassische Spitzen'],
  'Espectro Suave': ['Smooth Spectrum', 'Espectro Suave', 'Плавный спектр', 'Spectre doux', 'Sanftes Spektrum'],

  // Public Themes (14) + Secret Themes (4)
  'Obsidiana': ['Obsidian', 'Obsidiana', 'Обсидиан', 'Obsidienne', 'Obsidian'],
  'Grafite': ['Graphite', 'Grafito', 'Графит', 'Graphite', 'Graphit'],
  'Branco': ['White', 'Blanco', 'Белый', 'Blanc', 'Weiß'],
  'Claro': ['Light', 'Claro', 'Светлая', 'Clair', 'Hell'],
  'Cobalto': ['Cobalt', 'Cobalto', 'Кобальт', 'Cobalt', 'Kobalt'],
  'Esmeralda': ['Emerald', 'Esmeralda', 'Изумруд', 'Émeraude', 'Smaragd'],
  'Rubi': ['Ruby', 'Rubí', 'Рубин', 'Rubis', 'Rubin'],
  'Âmbar': ['Amber', 'Ámbar', 'Янтарь', 'Ambre', 'Bernstein'],
  'Ametista': ['Amethyst', 'Amatista', 'Аметист', 'Améthyste', 'Amethyst'],
  'Meia-Noite': ['Midnight', 'Medianoche', 'Полночь', 'Minuit', 'Mitternacht'],
  'Oceano': ['Ocean', 'Océano', 'Океан', 'Océan', 'Ozean'],
  'Pôr do Sol': ['Sunset', 'Atardecer', 'Закат', 'Coucher de soleil', 'Sonnenuntergang'],
  'Neve': ['Snow', 'Nieve', 'Снег', 'Neige', 'Schnee'],
  'Cyberpunk': ['Cyberpunk', 'Cyberpunk', 'Киберпанк', 'Cyberpunk', 'Cyberpunk'],
  'Console Blade': ['Console Blade', 'Console Blade', 'Console Blade', 'Console Blade', 'Console Blade'],
  'Hi-Fi Deck': ['Hi-Fi Deck', 'Hi-Fi Deck', 'Hi-Fi Deck', 'Hi-Fi Deck', 'Hi-Fi Deck'],
  'Editorial Claro': ['Editorial Light', 'Editorial Claro', 'Светлая редакция', 'Éditorial Clair', 'Editorial Hell'],
  'Cinema Glass': ['Cinema Glass', 'Cinema Glass', 'Кино-стекло', 'Cinéma Verre', 'Kino-Glas'],

  // Display Modes
  'Auto (Adaptativo)': ['Auto (Adaptive)', 'Auto (Adaptativo)', 'Авто (адаптивно)', 'Auto (Adaptatif)', 'Auto (Adaptiv)'],
  'Clássico 4:3': ['Classic 4:3', 'Clásico 4:3', 'Классика 4:3', 'Classique 4:3', 'Klassisch 4:3'],
  'R36S Plus 1:1 (720×720)': ['R36S Plus 1:1 (720×720)', 'R36S Plus 1:1 (720×720)', 'R36S Plus 1:1 (720×720)', 'R36S Plus 1:1 (720×720)', 'R36S Plus 1:1 (720×720)'],
  'Widescreen 16:9 (960×540)': ['Widescreen 16:9 (960×540)', 'Panorámica 16:9 (960×540)', 'Широкий 16:9 (960×540)', 'Écran large 16:9 (960×540)', 'Breitbild 16:9 (960×540)'],
  'Vídeos online': ['Online videos', 'Vídeos en línea', 'Онлайн-видео', 'Vidéos en ligne', 'Onlinevideos'],
  'Link ou ID do vídeo': ['Video link or ID', 'Enlace o ID del vídeo', 'Ссылка или ID видео', 'Lien ou ID de la vidéo', 'Videolink oder Video-ID'],
  'Use um link ou ID válido do YouTube.': ['Use a valid YouTube link or ID.', 'Usa un enlace o ID válido de YouTube.', 'Введите действительную ссылку или ID YouTube.', 'Utilisez un lien ou un ID YouTube valide.', 'Gib einen gültigen YouTube-Link oder eine gültige ID ein.'],
  'Abrir no YouTube': ['Open in YouTube', 'Abrir en YouTube', 'Открыть на YouTube', 'Ouvrir sur YouTube', 'Auf YouTube öffnen'],
  'QR Google · Playlists': ['Google QR · Playlists', 'QR Google · Playlists', 'Google QR · Плейлисты', 'QR Google · Playlists', 'Google QR · Playlists'],
  'Entrar com QR': ['Sign in with QR', 'Entrar con QR', 'Войти по QR', 'Connexion QR', 'Per QR anmelden'],
  'Conectar conta Google': ['Connect Google account', 'Conectar cuenta Google', 'Подключить аккаунт Google', 'Connecter un compte Google', 'Google-Konto verbinden'],
  'Login por QR Code para acessar suas playlists e músicas curtidas': ['QR Code sign-in to access your playlists and liked music', 'Inicio por código QR para tus playlists y canciones que te gustan', 'Вход по QR-коду для доступа к плейлистам и понравившимся трекам', 'Connexion par QR code pour accéder à vos playlists et titres aimés', 'QR-Code-Anmeldung für deine Playlists und gemochten Songs'],
  'Escaneie o QR Code com o celular e autorize sua conta Google.': ['Scan the QR Code with your phone and authorize your Google account.', 'Escanea el código QR con tu móvil y autoriza tu cuenta de Google.', 'Отсканируйте QR-код телефоном и подтвердите вход в Google.', 'Scannez le QR code avec votre téléphone et autorisez Google.', 'Scanne den QR-Code mit dem Handy und bestätige dein Google-Konto.'],
  'Aguardando confirmação no celular...': ['Waiting for confirmation on your phone...', 'Esperando confirmación en el móvil...', 'Ожидание подтверждения на телефоне...', 'En attente de confirmation sur votre téléphone...', 'Warte auf Bestätigung auf dem Handy...'],
  'Código expirado. Gere um novo QR Code.': ['Code expired. Generate a new QR Code.', 'Código caducado. Genera un nuevo código QR.', 'Код истёк. Создайте новый QR-код.', 'Code expiré. Générez un nouveau QR code.', 'Code abgelaufen. Neuen QR-Code erstellen.'],
  'Gerar novo QR Code': ['Generate new QR Code', 'Generar nuevo código QR', 'Создать новый QR-код', 'Générer un nouveau QR code', 'Neuen QR-Code erstellen'],
  'Gerar QR Code': ['Generate QR Code', 'Generar código QR', 'Создать QR-код', 'Générer un QR code', 'QR-Code erstellen'],
  'Acesso somente leitura às suas playlists e curtidas. O token fica seguro no servidor.': ['Read-only access to your playlists and likes. Tokens stay on the server.', 'Acceso de solo lectura a tus playlists y me gusta. El token permanece en el servidor.', 'Доступ только для чтения к плейлистам и лайкам. Токен хранится на сервере.', 'Accès en lecture seule à vos playlists et favoris. Le jeton reste sur le serveur.', 'Nur-Lese-Zugriff auf Playlists und Likes. Tokens bleiben auf dem Server.'],
  'A seguir': ['Up next', 'A continuación', 'Далее', 'À suivre', 'Als Nächstes'],
  'Explorar músicas': ['Explore music', 'Explorar música', 'Искать музыку', 'Explorer la musique', 'Musik entdecken'],
  'Nenhuma música em reprodução': ['Nothing playing', 'Nada en reproducción', 'Сейчас ничего не играет', 'Aucune lecture en cours', 'Keine Wiedergabe'],
  'Tocar tudo': ['Play all', 'Reproducir todo', 'Воспроизвести всё', 'Tout lire', 'Alle abspielen'],
  'Tocar fila': ['Play queue', 'Reproducir cola', 'Играть очередь', 'Lire la file', 'Warteschlange abspielen'],
  'Adicionar à fila': ['Add to queue', 'Añadir a la cola', 'Добавить в очередь', 'Ajouter à la file', 'Zur Warteschlange'],
  'Adicionado à fila': ['Added to queue', 'Añadido a la cola', 'Добавлено в очередь', 'Ajouté à la file', 'Zur Warteschlange hinzugefügt'],
  'Remover da fila': ['Remove from queue', 'Quitar de la cola', 'Удалить из очереди', 'Retirer de la file', 'Aus Warteschlange entfernen'],
  'Músicas curtidas': ['Liked music', 'Música que te gusta', 'Понравившаяся музыка', 'Titres aimés', 'Gemochte Musik'],
  'Suas playlists': ['Your playlists', 'Tus playlists', 'Ваши плейлисты', 'Vos playlists', 'Deine Playlists'],
  'Canais inscritos': ['Subscribed channels', 'Canales suscritos', 'Подписки', 'Chaînes suivies', 'Abonnierte Kanäle'],
  'Ouvidas recentemente': ['Recently played', 'Escuchado recientemente', 'Недавно прослушано', 'Écoutés récemment', 'Zuletzt gehört'],
  'Conectado como': ['Connected as', 'Conectado como', 'Вход выполнен как', 'Connecté en tant que', 'Verbunden als'],
  'Conta Google desconectada.': ['Google account disconnected.', 'Cuenta de Google desconectada.', 'Аккаунт Google отключён.', 'Compte Google déconnecté.', 'Google-Konto getrennt.'],
  'Tocando': ['Playing', 'Sonando', 'Играет', 'Lecture', 'Läuft'],
  'Início': ['Home', 'Inicio', 'Главная', 'Accueil', 'Start'],
  'faixas': ['tracks', 'pistas', 'треков', 'titres', 'Titel'],
  'itens': ['items', 'elementos', 'элементов', 'éléments', 'Elemente'],
  'resultados': ['results', 'resultados', 'результатов', 'résultats', 'Ergebnisse'],
};

export function tr(key: string, lang: LanguageCode): string {
  if (lang === 0) return key;
  const entry = DICTIONARY[key];
  if (!entry) return key;
  const idx = lang - 1;
  return entry[idx] ?? key;
}

export interface TermsPage {
  title: string;
  body: readonly [string, string, string, string, string, string];
}

export const TERMS_PAGES: TermsPage[] = [
  {
    title: 'Sobre o aplicativo',
    body: [
      'K PLAYER v2.2.1 é um reprodutor independente para suas músicas, vídeos, rádios e listas IPTV. O aplicativo não hospeda, armazena nem distribui conteúdo próprio. Use mídias que você tenha direito de acessar. A compatibilidade e o desempenho dependem do arquivo, dos codecs e do aparelho.',
      'K PLAYER v2.2.1 is an independent player for your music, videos, online radio, and IPTV playlists. The application does not host, store, or distribute its own media content. Only use media you have the right to access. Compatibility and performance depend on the file, codecs, and device.',
      'K PLAYER v2.2.1 es un reproductor independiente para tu música, vídeos, radio y listas IPTV. La aplicación no aloja, almacena ni distribuye contenido propio. Usa únicamente medios a los que tengas derecho de acceso. La compatibilidad y el rendimiento dependen del archivo, los códecs y el dispositivo.',
      'K PLAYER v2.2.1 — независимый проигрыватель для вашей музыки, видео, онлайн-радио и IPTV-плейлистов. Приложение не размещает, не хранит и не распространяет собственный контент. Используйте медиафайлы, к которым у вас есть право доступа. Совместимость зависит от файла, кодеков и устройства.',
      'K PLAYER v2.2.1 est un lecteur indépendant pour votre musique, vos vidéos, vos radios en ligne et vos listes IPTV. L’application n’héberge, ne stocke et ne distribue aucun contenu propre. Utilisez uniquement des médias auxquels vous avez le droit d’accéder. La compatibilité dépend du fichier, des codecs et de l’appareil.',
      'K PLAYER v2.2.1 ist ein unabhängiger Player für deine Musik, Videos, Webradios und IPTV-Listen. Die App hostet, speichert und verbreitet keine eigenen Medieninhalte. Nutze nur Medien, auf die du zugreifen darfst. Kompatibilität und Leistung hängen von Datei, Codecs und Gerät ab.',
    ],
  },
  {
    title: 'Transparência: IPTV e Rádio',
    body: [
      'Todos os dados de IPTV e Rádio são retirados de agregadores públicos da internet ou de fontes abertas (como iptv-org, Radio-Browser e catálogos web públicos). Você tem total direito de colocar seu próprio link ou arquivo (.m3u/.m3u8 pelo teclado na tela ou em iptv_usuario/, e .pls/.m3u em radios_usuario/), sempre com transparência.',
      'All IPTV and Radio data comes from public internet aggregators and open sources (such as iptv-org, Radio-Browser, and public web catalogs). You have full freedom to add your own link or playlist file (.m3u/.m3u8 via the on-screen keyboard or iptv_usuario/, and .pls/.m3u in radios_usuario/) with full transparency.',
      'Todos los datos de IPTV y Radio provienen de agregadores públicos de internet y fuentes abiertas (como iptv-org, Radio-Browser y catálogos web públicos). Tienes total libertad para añadir tu propio enlace o archivo (.m3u/.m3u8 desde el teclado en pantalla o en iptv_usuario/, y .pls/.m3u en radios_usuario/), siempre con transparencia.',
      'Все данные IPTV и Радио получены из открытых агрегаторов и публичных источников (таких как iptv-org, Radio-Browser и открытые веб-каталоги). Вы можете свободно добавлять собственные ссылки или плейлисты (.m3u/.m3u8 через экранную клавиатуру или iptv_usuario/, и .pls/.m3u в radios_usuario/).',
      'Toutes les données IPTV et Radio proviennent d’agrégateurs publics et de sources ouvertes (comme iptv-org, Radio-Browser et des catalogues web publics). Vous êtes libre d’ajouter votre propre lien ou fichier (.m3u/.m3u8 via le clavier virtuel ou iptv_usuario/, et .pls/.m3u dans radios_usuario/), en toute transparence.',
      'Alle IPTV- und Radiodaten stammen aus öffentlichen Aggregatoren und offenen Quellen (wie iptv-org, Radio-Browser und öffentlichen Webkatalogen). Du kannst jederzeit eigene Links oder Dateien hinzufügen (.m3u/.m3u8 über die Bildschirmtastatur oder iptv_usuario/, sowie .pls/.m3u in radios_usuario/).',
    ],
  },
  {
    title: 'Seus arquivos e preferências',
    body: [
      'O explorador lê apenas as pastas dedicadas (/roms(2)/bgmusic e /roms(2)/videos) e suas pastas de playlists (iptv_usuario/ e radios_usuario/). Idioma, tema, opções e favoritos são salvos localmente. Preserve seus arquivos ao atualizar.',
      'The file browser reads only dedicated folders (/roms(2)/bgmusic and /roms(2)/videos) and your playlist folders (iptv_usuario/ and radios_usuario/). Language, theme, settings, and favorites are stored locally. Keep your files safe when updating.',
      'El explorador solo lee las carpetas dedicadas (/roms(2)/bgmusic y /roms(2)/videos) y tus carpetas de listas (iptv_usuario/ y radios_usuario/). Idioma, tema, opciones y favoritos se guardan localmente. Conserva tus archivos al actualizar.',
      'Проводник читает только выделенные папки (/roms(2)/bgmusic и /roms(2)/videos) и папки ваших плейлистов (iptv_usuario/ и radios_usuario/). Язык, тема, настройки и избранное сохраняются локально. Сохраняйте ваши файлы при обновлении.',
      'L’explorateur lit uniquement les dossiers dédiés (/roms(2)/bgmusic et /roms(2)/videos) et vos dossiers de listes (iptv_usuario/ et radios_usuario/). La langue, le thème, les options et les favoris sont enregistrés localement. Conservez vos fichiers lors des mises à jour.',
      'Der Explorer liest nur die vorgesehenen Ordner (/roms(2)/bgmusic und /roms(2)/videos) sowie deine Playlist-Ordner (iptv_usuario/ und radios_usuario/). Sprache, Design, Optionen und Favoriten werden lokal gespeichert. Sichere deine Dateien bei Updates.',
    ],
  },
  {
    title: 'Licenças e avisos',
    body: [
      'Este software é fornecido sem garantia, nos limites das licenças aplicáveis (GPL-2.0-or-later). O K PLAYER utiliza VLC/libVLC, SDL2, stb e fontes livres. As licenças estão na pasta licencas e o código-fonte acompanha o pacote. Sem afiliação com VideoLAN, PortMaster ou SofaScore.',
      'This software is provided without warranty, within the limits of applicable licenses (GPL-2.0-or-later). K PLAYER uses VLC/libVLC, SDL2, stb, and free fonts. Licenses are in the licencas folder and the source code is included. Not affiliated with VideoLAN, PortMaster, or SofaScore.',
      'Este software se proporciona sin garantía, dentro de los límites de las licencias aplicables (GPL-2.0-or-later). K PLAYER utiliza VLC/libVLC, SDL2, stb y fuentes libres. Las licencias están en la carpeta licencas y el código fuente acompaña al paquete. Sin afiliación con VideoLAN, PortMaster ni SofaScore.',
      'Данное программное обеспечение предоставляется без гарантий в рамках применимых лицензий (GPL-2.0-or-later). K PLAYER использует VLC/libVLC, SDL2, stb и свободные шрифты. Лицензии находятся в папке licencas, исходный код включён в пакет. Не связано с VideoLAN, PortMaster или SofaScore.',
      'Ce logiciel est fourni sans garantie, dans les limites des licences applicables (GPL-2.0-or-later). K PLAYER utilise VLC/libVLC, SDL2, stb et des polices libres. Les licences se trouvent dans le dossier licencas et le code source accompagne le paquet. Sans affiliation avec VideoLAN, PortMaster ou SofaScore.',
      'Diese Software wird ohne Gewährleistung im Rahmen der geltenden Lizenzen (GPL-2.0-or-later) bereitgestellt. K PLAYER nutzt VLC/libVLC, SDL2, stb und freie Schriftarten. Die Lizenzen liegen im Ordner licencas und der Quellcode ist enthalten. Keine Verbindung zu VideoLAN, PortMaster oder SofaScore.',
    ],
  },
  {
    title: 'Seção +18 (Opcional — API Externa)',
    body: [
      'A Seção +18 vem BLOQUEADA por padrão e só pode ser desbloqueada nas Opções do IPTV por maiores de 18 anos após aceitar o aviso prévio e confirmar um PIN no gamepad. Quando desbloqueada, exibe a aba +18 no IPTV com escolha entre PornHub e XVideos. O K PLAYER não hospeda, modera nem se responsabiliza por conteúdo de terceiros; você pode bloquear novamente a qualquer momento.',
      'The 18+ Section is LOCKED by default and can only be unlocked in IPTV Settings by adults aged 18+ after accepting the disclaimer and confirming a gamepad PIN. When unlocked, it displays the 18+ tab in IPTV with a choice between PornHub and XVideos. K PLAYER does not host, moderate, or take responsibility for third-party content; you can lock it again at any time.',
      'La Sección +18 viene BLOQUEADA de forma predeterminada y solo puede desbloquearse en las Opciones de IPTV por mayores de 18 años tras aceptar el aviso previo y confirmar un PIN en el mando. Al desbloquearse, muestra la pestaña +18 en IPTV para elegir entre PornHub y XVideos. K PLAYER no aloja, modera ni se responsabiliza por contenido de terceros; puedes volver a bloquearla en cualquier momento.',
      'Раздел 18+ ЗАБЛОКИРОВАН по умолчанию и может быть разблокирован в настройках IPTV только совершеннолетними (18+) после принятия предупреждения и ввода PIN на геймпаде. После разблокировки появляется вкладка 18+ с выбором между PornHub и XVideos. K PLAYER не размещает и не модерирует сторонний контент; раздел можно заблокировать снова в любой момент.',
      'La section 18+ est VERROUILLÉE par défaut et ne peut être déverrouillée dans les paramètres IPTV que par des adultes (18+) après acceptation de l’avertissement et confirmation d’un code PIN à la manette. Une fois déverrouillée, l’onglet 18+ apparaît avec le choix entre PornHub et XVideos. K PLAYER n’héberge ni ne modère aucun contenu tiers ; vous pouvez la reverrouiller à tout moment.',
      'Der 18+-Bereich ist standardmäßig GESPERRT und kann nur in den IPTV-Einstellungen von Erwachsenen (18+) nach Bestätigung des Hinweises und einer Gamepad-PIN freigeschaltet werden. Nach dem Entsperren erscheint der 18+-Tab mit Auswahl zwischen PornHub und XVideos. K PLAYER hostet oder moderiert keine Drittinhalte; der Bereich kann jederzeit wieder gesperrt werden.',
    ],
  },
];
