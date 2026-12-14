#pragma once

#include <span>

namespace cyfrin { struct Preset; }

void analyzeReferenceCommand(std::span<char*> arguments);
void calibrateToneCommand(const cyfrin::Preset& preset, const char* reference, const char* dry, std::span<char*> options);
