#pragma once
#include "radio/route_discovery.hpp"
#include <chrono>
namespace ds4::discovery {
struct BackendSnapshot {
    bool available=false;
    std::vector<ControllerSnapshot> controllers;
    std::string diagnostic;
};
// The only permitted commands are fixed Query.<slot>.<property> reads.
// No Start/Stop/Profile/OutputSlot commands are sent by this client.
BackendSnapshot query_ds4windows(std::chrono::milliseconds budget=std::chrono::milliseconds(700));
}
