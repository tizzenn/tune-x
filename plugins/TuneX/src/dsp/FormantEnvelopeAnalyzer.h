#pragma once
#include <cstdint>
namespace tunex {
class FormantEnvelopeAnalyzer {
public:
 static constexpr int MaxFrameSize=2048, LpcOrder=12, SpectrumBins=256, MaxFormants=4;
 struct Formant { float frequencyHz=0, bandwidthHz=0, prominenceDb=0, confidence=0; };
 struct Result { bool valid=false; float rms=0, confidence=0; std::uint64_t centerSample=0; int formantCount=0; Formant formants[MaxFormants]{}; float envelopeDb[SpectrumBins]{}; };
 Result process(const float* samples,int sampleCount,float sampleRate,float voicedConfidence,std::uint64_t centerSample) const noexcept;
};
}
