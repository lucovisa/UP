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
        "settings.language": "Язык интерфейса", "config.import": "Импорт конфигурации", "dashboard.mode": "Режим работы", "dashboard.localDns": "Локальный DNS", "dns.enabled": "Включён", "dns.disabled": "Выключен", "theme.system": "Системная", "theme.auto": "Авто", "theme.dark": "Тёмная", "theme.light": "Светлая"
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
        "settings.language": "Interface language", "config.import": "Import configuration", "dashboard.mode": "Operation mode", "dashboard.localDns": "Local DNS", "dns.enabled": "Enabled", "dns.disabled": "Disabled", "theme.system": "System", "theme.auto": "Auto", "theme.dark": "Dark", "theme.light": "Light"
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
        "settings.language": "Oberflächensprache", "config.import": "Konfiguration importieren", "dashboard.mode": "Betriebsmodus", "dashboard.localDns": "Lokales DNS", "dns.enabled": "Aktiviert", "dns.disabled": "Deaktiviert", "theme.system": "System", "theme.auto": "Auto", "theme.dark": "Dunkel", "theme.light": "Hell"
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
        "settings.language": "Langue de l’interface", "config.import": "Importer la configuration", "dashboard.mode": "Mode de fonctionnement", "dashboard.localDns": "DNS local", "dns.enabled": "Activé", "dns.disabled": "Désactivé", "theme.system": "Système", "theme.auto": "Auto", "theme.dark": "Sombre", "theme.light": "Clair"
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
        "settings.language": "Idioma de la interfaz", "config.import": "Importar configuración", "dashboard.mode": "Modo de operación", "dashboard.localDns": "DNS local", "dns.enabled": "Activado", "dns.disabled": "Desactivado", "theme.system": "Sistema", "theme.auto": "Automático", "theme.dark": "Oscuro", "theme.light": "Claro"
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
