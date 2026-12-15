#pragma once

#include <span>

namespace cyfrin { struct Preset; }

/// Read the requested file and optional time range and print measured reference features.
void analyzeReferenceCommand(std::span<char*> arguments);
/// Compare the dry passage against the reference and report or render the suggested rig changes.
void calibrateToneCommand(const cyfrin::Preset& preset, const char* reference, const char* dry, std::span<char*> options);
