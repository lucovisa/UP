.pragma library

var languages = [
    { code: "auto", name: "Auto" },
    { code: "en", name: "English" },
    { code: "ru", name: "Русский" },
    { code: "de", name: "Deutsch" },
    { code: "fr", name: "Français" },
    { code: "es", name: "Español" }
]

var strings = {
    ru: {
        "nav.home": "Обзор", "nav.servers": "Серверы", "nav.settings": "Настройки",
        "status.connected": "Подключено", "status.disconnected": "Не подключено",
        "header.subtitle": "Управление защищённым подключением",
        "dashboard.eyebrow": "ЗАЩИЩЁННОЕ СОЕДИНЕНИЕ", "dashboard.connected": "Вы в сети",
        "dashboard.ready": "Готово к подключению", "dashboard.connect": "Выбрать конфигурацию",
        "dashboard.disconnect": "Отключиться", "servers.import": "Импортировать",
        "servers.ping": "Проверить задержку", "servers.search": "Поиск серверов",
        "servers.placeholder": "URL подписки",
        "settings.appearance": "Внешний вид", "settings.themeHint": "Системная тема используется по умолчанию",
        "settings.connection": "Подключение", "settings.mode": "Режим", "settings.dns": "Локальный DNS",
        "settings.privacy": "Конфиденциальность",
        "settings.privacyText": "Телеметрия отключена. Сетевые запросы выполняются только для выбранных функций.",
        "settings.language": "Язык интерфейса", "config.import": "Импорт конфигурации", "dashboard.mode": "Режим работы", "dashboard.localDns": "Локальный DNS", "dns.enabled": "Включён", "dns.disabled": "Выключен", "theme.system": "Системная", "theme.auto": "Авто", "theme.dark": "Тёмная", "theme.light": "Светлая", "servers.refresh": "Обновить подписку", "servers.subscription": "Подписка", "servers.loaded": "Загружена", "servers.notLoaded": "Не загружена", "servers.available": "ДОСТУПНЫЕ СЕРВЕРЫ", "servers.overview": "Все серверы", "servers.overviewHint": "Выберите сервер в списке слева, чтобы открыть его на главном экране.", "nav.routing": "Маршрутизация", "nav.logs": "Журнал", "dashboard.noServer": "Сервер не выбран", "servers.sidebarHint": "Подписка и доступные узлы", "dashboard.selectedServer": "Выбранный сервер готов к проверке задержки", "dashboard.pickServerHint": "Добавьте подписку и выберите сервер слева", "dashboard.activeServer": "ВЫБРАННЫЙ СЕРВЕР", "dashboard.notSelected": "Сервер не выбран", "dashboard.connectionNote": "Выбор сервера доступен. Подключение из URI подписки ещё не реализовано.", "logs.copy": "Выделить журнал", "connection.unavailableTitle": "Подключение пока недоступно", "connection.unavailableText": "Подписка загружена и сервер выбран, но запуск подключения непосредственно из URI ещё не реализован в сетевом ядре UP."
    },
    en: {
        "nav.home": "Overview", "nav.servers": "Servers", "nav.settings": "Settings",
        "status.connected": "Connected", "status.disconnected": "Disconnected",
        "header.subtitle": "Manage your private connection", "dashboard.eyebrow": "PRIVATE CONNECTION",
        "dashboard.connected": "You are connected", "dashboard.ready": "Ready to connect",
        "dashboard.connect": "Choose configuration", "dashboard.disconnect": "Disconnect",
        "servers.import": "Import", "servers.ping": "Check latency", "servers.search": "Search servers",
        "servers.placeholder": "Subscription URL", "settings.appearance": "Appearance",
        "settings.themeHint": "Use the system theme by default", "settings.connection": "Connection",
        "settings.mode": "Mode", "settings.dns": "Local DNS", "settings.privacy": "Privacy",
        "settings.privacyText": "Telemetry is disabled. Network requests are made only for selected features.",
        "settings.language": "Interface language", "config.import": "Import configuration", "dashboard.mode": "Operation mode", "dashboard.localDns": "Local DNS", "dns.enabled": "Enabled", "dns.disabled": "Disabled", "theme.system": "System", "theme.auto": "Auto", "theme.dark": "Dark", "theme.light": "Light", "servers.refresh": "Refresh subscription", "servers.subscription": "Subscription", "servers.loaded": "Loaded", "servers.notLoaded": "Not loaded", "servers.available": "AVAILABLE SERVERS", "servers.overview": "All servers", "servers.overviewHint": "Choose a server in the list on the left to view it on the connection screen.", "nav.routing": "Routing", "nav.logs": "Logs", "dashboard.noServer": "No server selected", "servers.sidebarHint": "Subscription and available nodes", "dashboard.selectedServer": "Selected server is ready for a latency check", "dashboard.pickServerHint": "Add a subscription and choose a server on the left", "dashboard.activeServer": "SELECTED SERVER", "dashboard.notSelected": "No server selected", "dashboard.connectionNote": "Server selection is available. Connecting directly from subscription URIs is not implemented yet.", "logs.copy": "Select log", "connection.unavailableTitle": "Connection is not available yet", "connection.unavailableText": "The subscription is loaded and a server can be selected, but starting a connection directly from its URI is not yet implemented in the UP network core."
    },
    de: {
        "nav.home": "Übersicht", "nav.servers": "Server", "nav.settings": "Einstellungen",
        "status.connected": "Verbunden", "status.disconnected": "Nicht verbunden",
        "header.subtitle": "Private Verbindung verwalten", "dashboard.eyebrow": "PRIVATE VERBINDUNG",
        "dashboard.connected": "Verbunden", "dashboard.ready": "Bereit zum Verbinden",
        "dashboard.connect": "Konfiguration wählen", "dashboard.disconnect": "Trennen",
        "servers.import": "Importieren", "servers.ping": "Latenz prüfen", "servers.search": "Server suchen",
        "servers.placeholder": "Abonnement-URL", "settings.appearance": "Darstellung",
        "settings.themeHint": "Systemdesign standardmäßig verwenden", "settings.connection": "Verbindung",
        "settings.mode": "Modus", "settings.dns": "Lokales DNS", "settings.privacy": "Datenschutz",
        "settings.privacyText": "Telemetrie ist deaktiviert. Netzwerkanfragen erfolgen nur für ausgewählte Funktionen.",
        "settings.language": "Oberflächensprache", "config.import": "Konfiguration importieren", "dashboard.mode": "Betriebsmodus", "dashboard.localDns": "Lokales DNS", "dns.enabled": "Aktiviert", "dns.disabled": "Deaktiviert", "theme.system": "System", "theme.auto": "Auto", "theme.dark": "Dunkel", "theme.light": "Hell", "servers.refresh": "Abonnement aktualisieren", "servers.subscription": "Abonnement", "servers.loaded": "Geladen", "servers.notLoaded": "Nicht geladen", "servers.available": "VERFÜGBARE SERVER", "servers.overview": "Alle Server", "servers.overviewHint": "Wählen Sie links einen Server aus, um ihn auf dem Verbindungsbildschirm anzuzeigen.", "nav.routing": "Routing", "nav.logs": "Protokoll", "dashboard.noServer": "Kein Server ausgewählt", "servers.sidebarHint": "Abonnement und verfügbare Server", "dashboard.selectedServer": "Ausgewählter Server kann geprüft werden", "dashboard.pickServerHint": "Abonnement hinzufügen und links einen Server wählen", "dashboard.activeServer": "AUSGEWÄHLTER SERVER", "dashboard.notSelected": "Kein Server ausgewählt", "dashboard.connectionNote": "Die Serverauswahl ist verfügbar. Eine direkte Verbindung über Abonnement-URIs ist noch nicht implementiert.", "logs.copy": "Protokoll auswählen", "connection.unavailableTitle": "Verbindung noch nicht verfügbar", "connection.unavailableText": "Das Abonnement wurde geladen und ein Server kann ausgewählt werden. Das Starten einer Verbindung direkt über seine URI ist im UP-Netzwerkkern noch nicht implementiert."
    },
    fr: {
        "nav.home": "Accueil", "nav.servers": "Serveurs", "nav.settings": "Paramètres",
        "status.connected": "Connecté", "status.disconnected": "Déconnecté",
        "header.subtitle": "Gérer la connexion privée", "dashboard.eyebrow": "CONNEXION PRIVÉE",
        "dashboard.connected": "Vous êtes connecté", "dashboard.ready": "Prêt à se connecter",
        "dashboard.connect": "Choisir une configuration", "dashboard.disconnect": "Déconnecter",
        "servers.import": "Importer", "servers.ping": "Vérifier la latence", "servers.search": "Rechercher des serveurs",
        "servers.placeholder": "URL d’abonnement", "settings.appearance": "Apparence",
        "settings.themeHint": "Utiliser le thème système par défaut", "settings.connection": "Connexion",
        "settings.mode": "Mode", "settings.dns": "DNS local", "settings.privacy": "Confidentialité",
        "settings.privacyText": "La télémétrie est désactivée. Les requêtes réseau ne sont effectuées que pour les fonctions choisies.",
        "settings.language": "Langue de l’interface", "config.import": "Importer la configuration", "dashboard.mode": "Mode de fonctionnement", "dashboard.localDns": "DNS local", "dns.enabled": "Activé", "dns.disabled": "Désactivé", "theme.system": "Système", "theme.auto": "Auto", "theme.dark": "Sombre", "theme.light": "Clair", "servers.refresh": "Actualiser l’abonnement", "servers.subscription": "Abonnement", "servers.loaded": "Chargé", "servers.notLoaded": "Non chargé", "servers.available": "SERVEURS DISPONIBLES", "servers.overview": "Tous les serveurs", "servers.overviewHint": "Choisissez un serveur à gauche pour l’afficher sur l’écran de connexion.", "nav.routing": "Routage", "nav.logs": "Journaux", "dashboard.noServer": "Aucun serveur sélectionné", "servers.sidebarHint": "Abonnement et serveurs disponibles", "dashboard.selectedServer": "Le serveur sélectionné peut être testé", "dashboard.pickServerHint": "Ajoutez un abonnement et choisissez un serveur à gauche", "dashboard.activeServer": "SERVEUR SÉLECTIONNÉ", "dashboard.notSelected": "Aucun serveur sélectionné", "dashboard.connectionNote": "La sélection du serveur est disponible. La connexion directe depuis les URI d’abonnement n’est pas encore implémentée.", "logs.copy": "Sélectionner le journal", "connection.unavailableTitle": "Connexion pas encore disponible", "connection.unavailableText": "L’abonnement est chargé et un serveur peut être sélectionné, mais le démarrage direct depuis son URI n’est pas encore implémenté dans le moteur réseau UP."
    },
    es: {
        "nav.home": "Inicio", "nav.servers": "Servidores", "nav.settings": "Ajustes",
        "status.connected": "Conectado", "status.disconnected": "Desconectado",
        "header.subtitle": "Gestionar la conexión privada", "dashboard.eyebrow": "CONEXIÓN PRIVADA",
        "dashboard.connected": "Estás conectado", "dashboard.ready": "Listo para conectar",
        "dashboard.connect": "Elegir configuración", "dashboard.disconnect": "Desconectar",
        "servers.import": "Importar", "servers.ping": "Comprobar latencia", "servers.search": "Buscar servidores",
        "servers.placeholder": "URL de suscripción", "settings.appearance": "Apariencia",
        "settings.themeHint": "Usar el tema del sistema por defecto", "settings.connection": "Conexión",
        "settings.mode": "Modo", "settings.dns": "DNS local", "settings.privacy": "Privacidad",
        "settings.privacyText": "La telemetría está desactivada. Solo se realizan solicitudes de red para las funciones elegidas.",
        "settings.language": "Idioma de la interfaz", "config.import": "Importar configuración", "dashboard.mode": "Modo de operación", "dashboard.localDns": "DNS local", "dns.enabled": "Activado", "dns.disabled": "Desactivado", "theme.system": "Sistema", "theme.auto": "Automático", "theme.dark": "Oscuro", "theme.light": "Claro", "servers.refresh": "Actualizar suscripción", "servers.subscription": "Suscripción", "servers.loaded": "Cargada", "servers.notLoaded": "No cargada", "servers.available": "SERVIDORES DISPONIBLES", "servers.overview": "Todos los servidores", "servers.overviewHint": "Elige un servidor a la izquierda para verlo en la pantalla de conexión.", "nav.routing": "Enrutamiento", "nav.logs": "Registros", "dashboard.noServer": "Ningún servidor seleccionado", "servers.sidebarHint": "Suscripción y servidores disponibles", "dashboard.selectedServer": "El servidor seleccionado está listo para probarse", "dashboard.pickServerHint": "Añade una suscripción y elige un servidor a la izquierda", "dashboard.activeServer": "SERVIDOR SELECCIONADO", "dashboard.notSelected": "Ningún servidor seleccionado", "dashboard.connectionNote": "La selección de servidores está disponible. La conexión directa desde URI de suscripción aún no está implementada.", "logs.copy": "Seleccionar registro", "connection.unavailableTitle": "Conexión aún no disponible", "connection.unavailableText": "La suscripción se ha cargado y se puede seleccionar un servidor, pero el inicio de conexión directamente desde su URI aún no está implementado en el núcleo de red de UP."
    }
}

function resolveLanguage(value, systemName) {
    if (value && value !== "auto" && value !== "system")
        return strings[value] ? value : "en"
    var localeName = systemName && systemName.length ? systemName : Qt.locale().name
    var systemCode = localeName.substring(0, 2).toLowerCase()
    return strings[systemCode] ? systemCode : "en"
}

function text(language, key) {
    var dictionary = strings[language] || strings.en
    return dictionary[key] || strings.en[key] || key
}
