#pragma once
namespace tunex {
class VibratoDetector {
public:
 struct Result { float confidence=0.0f; float amplitudeCents=0.0f; float frequencyHz=0.0f; };
 Result process(float residualCents,float frameDurationMs);
 void reset();
private:
 static constexpr int HistorySize=192;
 float history_[HistorySize]{};
 int writeIndex_=0;
 int count_=0;
 float baselineCents_=0.0f;
 float quietDurationMs_=0.0f;
 bool baselineReady_=false;
};
}
