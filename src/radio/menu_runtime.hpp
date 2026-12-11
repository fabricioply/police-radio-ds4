#pragma once
#include "radio/shared.hpp"
namespace ds4::radio {
void initialize_menu(HMODULE self,HMODULE vicehook,SharedRing* ring,void(*log)(const char*));
void update_menu();
void shutdown_menu();
}
