#pragma once

#include <string>
#include <vector>

namespace mich {

// Decode a WAV (PCM 8/16/24/32 or float32) or AIFF (PCM 8/16/24/32)
// file into mono float samples. The source sample rate is returned so the
// sampler can compensate without resampling.
bool loadAudioFile(const std::string& path, std::vector<float>& out,
                   int& sampleRate, std::string& error);

}  // namespace mich
