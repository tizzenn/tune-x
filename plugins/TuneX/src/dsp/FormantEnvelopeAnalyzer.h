#pragma once
#include <cstdint>
namespace tunex {
class FormantEnvelopeAnalyzer {
public:
 static constexpr int MaxFrameSize=4096, LpcOrder=48, SpectrumBins=512, MaxFormants=4;
 struct Formant { float frequencyHz=0, bandwidthHz=0, prominenceDb=0, confidence=0; };
 struct Result { bool valid=false; float rms=0, confidence=0; std::uint64_t centerSample=0; int formantCount=0; Formant formants[MaxFormants]{}; float envelopeDb[SpectrumBins]{}; };
 Result process(const float* samples,int sampleCount,float sampleRate,float voicedConfidence,std::uint64_t centerSample,int lpcOrderOverride=0) const noexcept;
};
}
