#pragma once

#include "game.hpp"

namespace tideward {

Input replayInput(const Battle& battle, bool* warning = nullptr);
bool sampleReplays(const std::filesystem::path& captures);

} // namespace tideward
