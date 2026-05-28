#pragma once
#include <variant>
#include <string>

struct Tombstone {};
using LookupResult = std::variant<std::monostate, std::string, Tombstone>;
