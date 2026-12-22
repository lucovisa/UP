#pragma once

namespace up::core {

// Режимы работы прокси клиента
enum class RunMode {
    SingBox,
    Proxy,
    Tun,
    XrayTun,
    Tun2Proxy
};

// Тип используемого сетевого ядра
enum class CoreKind {
    SingBox,
    Xray
};

}
