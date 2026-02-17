#pragma once

#include "ll/api/mod/NativeMod.h"

#include <ixwebsocket/IXWebSocketServer.h>

namespace my_mod {


class MyMod {
public:
    static MyMod& getInstance();

    MyMod() : mSelf(*ll::mod::NativeMod::current()), server(8008, "127.0.0.1") {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();
private:
    ll::mod::NativeMod& mSelf;
    ix::WebSocketServer server; // 使用圆括号初始化
};
};
// namespace my_mod
