#pragma once
#include <QString>

namespace up::app {
enum class Mode { Proxy, XrayTun, SingBox, Tun2Proxy, Invalid };

inline Mode parseMode(const QString& name){
    if(name=="proxy") return Mode::Proxy;
    if(name=="xray") return Mode::XrayTun;
    if(name=="sing") return Mode::SingBox;
    if(name=="tun2proxy") return Mode::Tun2Proxy;
    return Mode::Invalid;
}

inline QString helperPath(Mode mode){
    switch(mode){
        case Mode::SingBox: return QStringLiteral("bin/sing-box");
        case Mode::Tun2Proxy: return QStringLiteral("bin/tun2proxy-bin");
        default: return {};
    }
}
}
